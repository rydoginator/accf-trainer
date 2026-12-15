#!/usr/bin/env python3
"""Install the most recently modified trainer package into Dolphin or Riivolution."""
import argparse, os, shutil, zipfile, datetime, tempfile
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath
from package_paths import is_trainer_xml, is_asset_root
ROOT = Path(__file__).resolve().parent

def default_destination():
    candidates = []
    if os.environ.get('APPDATA'):
        candidates.append(Path(os.environ['APPDATA']) / 'Dolphin Emulator' / 'Load' / 'Riivolution')
    candidates.extend((Path.home() / 'Documents' / 'Dolphin Emulator' / 'Load' / 'Riivolution', Path.home() / '.local/share/dolphin-emu/Load/Riivolution', Path.home() / 'Library/Application Support/Dolphin/Load/Riivolution'))
    return next((x for x in candidates if x.is_dir()), candidates[0])

def members(package):
    if package.is_dir():
        base = package / 'riivolution' if (package / 'riivolution').is_dir() else package
        return {f.relative_to(base).as_posix(): f.read_bytes() for f in base.rglob('*') if f.is_file() and (is_asset_root(f.relative_to(base).parts[0]) or (len(f.relative_to(base).parts) == 1 and is_trainer_xml(f.name)))}
    with zipfile.ZipFile(package) as z:
        out = {}
        for i in z.infolist():
            if i.is_dir() or not i.filename.startswith('riivolution/'):
                continue
            rel = i.filename[len('riivolution/'):]
            p = PurePosixPath(rel)
            if p.is_absolute() or '..' in p.parts or '\\' in rel or ':' in rel or not p.parts:
                raise ValueError('Unsafe archive path')
            if is_asset_root(p.parts[0]) or (len(p.parts)==1 and is_trainer_xml(p.name)):
                if rel in out:
                    raise ValueError('Duplicate archive path')
                out[rel] = z.read(i)
        return out

def disc_selector(root):
    ident = root.find('id')
    if root.tag != 'wiidisc' or ident is None:
        raise ValueError("Missing Riivolution disc selector")
    return tuple(ident.get(field) for field in ('game', 'developer', 'version'))


def install(package,destination,dry_run=False):
    if not destination.is_dir():
        raise ValueError(f'Create or select an existing Riivolution directory: {destination}')
    if (destination/'riivolution').is_dir():
        destination = destination / 'riivolution'
    files = members(package)
    xml = [n for n in files if n.endswith('.xml') and '/' not in n]
    if not xml:
        raise ValueError('No standalone regional trainer XML found')
    selectors = set()
    for n in xml:
        r = ET.fromstring(files[n])
        selector = disc_selector(r)
        if selector in selectors:
            raise ValueError(f'Duplicate trainer disc selector: {selector}')
        selectors.add(selector)
        for el in r.findall('./patch/file'):
            ext = el.get('external', '')
            if ext not in files:
                raise ValueError(f'Missing patch asset {ext}')
    previous = {destination/n for n in xml if (destination/n).is_file()}
    for path in destination.iterdir():
        if not path.is_file() or not is_trainer_xml(path.name):
            continue
        try:
            root = ET.parse(path).getroot()
            sections = root.findall('./options/section')
            owned = len(sections) == 1 and sections[0].get('name') == 'ACCF Trainer'
            if owned and disc_selector(root) in selectors:
                previous.add(path)
        except (ET.ParseError, ValueError):
            continue
    print('Package:', package, '\nDestination:', destination, '\nXML:', ', '.join(xml))
    if dry_run:
        return
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    backup = destination / 'trainer_backup' / stamp
    for path in previous:
        backup.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, backup / (path.name + '.bak'))
    for name, data in sorted(files.items(), key=lambda item: item[0] in xml):
        path = destination / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
            temporary = Path(stream.name)
            try:
                stream.write(data)
                stream.close()
                temporary.replace(path)
            finally:
                temporary.unlink(missing_ok=True)
    for path in previous:
        if path.name not in xml:
            path.unlink(missing_ok=True)
    print('Installed. Start with Riivolution Patches and enable ACCF Trainer.')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive', nargs='?', type=Path, help='Optional drag-and-drop ZIP')
    p.add_argument('--package', type=Path)
    p.add_argument('--destination', type=Path, default=default_destination())
    p.add_argument('--dry-run', action='store_true')
    a = p.parse_args()
    package = a.package or a.archive
    if not package:
        z = [p for p in (ROOT / 'dist').glob('ACCF_Trainer_v*') if p.is_dir() and (p / 'riivolution').is_dir() or (p.suffix == '.zip' and zipfile.is_zipfile(p) and ('Source' not in p.name))]
        if not z:
            p.error('No built trainer package in dist/')
        package = max(z, key=lambda x: x.stat().st_mtime_ns)
    install(package, a.destination, a.dry_run)
if __name__=='__main__':
    main()
