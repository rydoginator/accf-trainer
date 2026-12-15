#!/usr/bin/env python3
"""Build the ACCF trainer for a selected disc revision."""
import argparse
import datetime
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

from profiles import load, discover, offset, from_maps
from region import REGIONS, ROOT, header, branch, require, rel_bytes, REL_ENTRIES, action_table
from signatures import Rel
from native_seeds import HOOKS
from trainer_version import project_version
from package_paths import asset_root, xml_name, region_tag
VERSION = os.environ.get("VERSION", "").strip() or project_version(ROOT)


def U(b,o):
    return struct.unpack_from('>I', b, o)[0]
def W(*n):
    return struct.pack('>' + str(len(n)) + 'I', *n)
def selector(region):
    return (region[:4], int(region.split('_')[1]) if '_' in region else 0)

def dol_sections(dol):
    require(len(dol) >= 0x100, 'Truncated DOL')
    s = [(i, U(dol, 4 * i), U(dol, 0x48 + 4 * i), U(dol, 0x90 + 4 * i)) for i in range(18) if U(dol, 0x90 + 4 * i)]
    for i,o,v,n in s:
        require(o >= 0x100 and o + n <= len(dol) and (v >= 0x80004000) and (v + n <= 0x81800000), 'Invalid DOL section')
        require(not any((j < i and (max(o, p) < min(o + n, p + m) or max(v, w) < min(v + n, w + m)) for (j, p, w, m) in s)), 'Overlapping DOL sections')
    return s

def patch_zip(directory):
    target = Path(str(directory) + '.zip')
    with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted(directory.rglob('*')):
            if f.is_file():
                z.write(f, f.relative_to(directory))
    return target

def bootstrap_header(profile):
    entry = profile["entry"]
    lines = [f"#define TR_ORIGINAL_ENTRY 0x{entry:x}",
             f"#define TR_ENTRY_HI 0x{entry>>16:x}", f"#define TR_ENTRY_LO 0x{entry&65535:x}",
             f"#define TR_INIT_REGISTERS 0x{profile['init_registers']:x}",
             f"#define TR_INIT_WORDS {profile['init_words']}",
             f"#define TR_NATIVE_STACK 0x{profile['stack']:x}", "static const BootCheck boot_checks[] = {"]
    for row in profile["checks"]:
        lines.append("{" + ", ".join(hex(value) for value in row) + "},")
    lines.extend(["};", "static const BootHook boot_hooks[] = {"])
    for key, pattern in profile["hooks"].items():
        old, name, link, callee = HOOKS.get(key, (0, "__arena_guard", 1, "TR_OSSetMEM1ArenaLo"))
        target = profile["addresses"][callee] if callee else 0
        require(name.isidentifier(), "Invalid hook name")
        fields = [*(hex(value) for value in pattern), hex(old), hex(target), "(u32)"+name, str(link), str(int(callee is None))]
        lines.append("{" + ", ".join(fields) + "},")
    return "\n".join(lines + ["};", ""])


def villager_bindings(region, profile):
    # Optional native service: resolve its region-specific symbols from the
    # generated map and verify the full routine at use time, never at boot.
    config = json.loads((ROOT / "src/villager_native.json").read_text())[region]
    data = config["functions"]
    lines = [f"#define VR_NATIVE_PACK 0x{config['pack']:08x}u"]
    for name, row in sorted((data | config.get("extra_functions", {})).items()):
        start, count, _, _ = row
        require(count > 0, f"{name}: invalid function size")
        offset(profile, start)
        offset(profile, start + 4 * (count - 1))
        lines.append(f"#define VR_NATIVE_{name} 0x{start:08x}u")
    lines.append("static const u32 vr_native_checks[][4] = {")
    extra = {"CLEAR", "COMPACT", "REMOVE_HOUSE", "HOUSE_POS", "SET_HOUSE_POS", "PUSH_MOVED"}
    lines.extend("{" + ", ".join(f"0x{x:x}u" for x in row) + "}," for name, row in data.items() if name not in extra)
    lines.extend(["};", "static const u32 vr_action_checks[][4] = {"])
    lines.extend("{" + ", ".join(f"0x{x:x}u" for x in row) + "}," for name, row in data.items() if name in extra)
    lines.append("};")
    for label, predicate in (("sd_directory", lambda name: name.startswith("SD_")),
                             ("properties", lambda name: not name.startswith(("SD_", "MOOD_", "GATHER_", "EDIT_", "LOCK_", "QUEST_NICK", "QUEST_GREET", "QUEST_WISH_", "QUEST_MATCH", "QUEST_APPT_", "QUEST_HIDE_", "QUEST_OFFER_"))),
                             ("mood", lambda name: name.startswith("MOOD_")),
                             ("edit", lambda name: name.startswith("EDIT_")),
                             ("gather", lambda name: name.startswith("GATHER_")),
                             ("lock", lambda name: name.startswith("LOCK_")),
                             ("quest", lambda name: name in ('QUEST_NICK', 'QUEST_GREET', 'QUEST_WISH_ITEM', 'QUEST_MATCH', 'QUEST_APPT_CAN', 'QUEST_APPT_START', 'QUEST_HIDE_CAN', 'QUEST_HIDE_ASK', 'QUEST_OFFER_SET', 'QUEST_OFFER_CLEAR', 'QUEST_WISH_SET'))):
        lines.append(f"static const u32 vr_{label}_checks[][4] = {{")
        lines.extend("{" + ", ".join(f"0x{x:x}u" for x in row) + "}," for name, row in config["extra_functions"].items() if predicate(name))
        lines.append("};")
    lines.append("static const u32 vr_extra_branch_checks[][3] = {")
    lines.extend("{" + ", ".join(f"0x{x:x}u" for x in row) + "}," for row in config["extra_branches"].values())
    lines.append("};")
    return "\n".join(lines) + "\n"


def build(region, profile, args, dol=None):
    addresses = profile['addresses']
    sections = profile['sections']
    stack = profile['stack']
    payload_base = profile['base']

    def off(address):
        return offset(profile, address)
    guarded = 'hooks' in profile
    arena = addresses.get('TR_HOOK_ARENA_INIT')
    setter = addresses['TR_OSSetMEM1ArenaLo']
    hooks = {addresses[key]: (name, lk) for (key, (_, name, lk, _)) in HOOKS.items() if not guarded}
    require(guarded or len(hooks) == len(HOOKS), 'Overlapping hooks')
    with tempfile.TemporaryDirectory() as temp:
        t = Path(temp)
        obj = t / 'trainer.o'
        elf = t / 'trainer.elf'
        raw = t / 'trainer.bin'
        (t / "villager_bindings.h").write_text(villager_bindings(region, profile))
        if guarded:
            (t / "bootstrap_data.h").write_text(bootstrap_header(profile))
        build_suffix = '' if args.public else ' local-' + args.build_id
        # Write the build and version header for the trainer build.
        (t / 'native_addresses.h').write_text(
            header(addresses | profile['layout'], region, VERSION)
            + f'#define TRAINER_BUILD_SUFFIX "{build_suffix}"\n'
        )
        subprocess.run([args.clang, '--target=powerpc-unknown-none-eabi', '-mcpu=750', '-Os', '-ffreestanding', '-fno-builtin', '-fno-strict-aliasing', '-fno-pic', '-fno-pie', '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', *(['-DTRAINER_GUARDED_BOOT'] if guarded else []), '-Wall', '-Wextra', '-Werror', '-I', str(t), '-c', str(ROOT / 'src/trainer.c'), '-o', str(obj)], check=True)
        subprocess.run([args.ld, '-m', 'elf32ppc', f'--defsym=__trainer_base={payload_base}', '-T', str(ROOT / 'src/link.ld'), '-o', str(elf), str(obj)], check=True)
        subprocess.run([args.objcopy, '-O', 'binary', '--only-section=.payload', str(elf), str(raw)], check=True)
        symbols = {}
        for line in subprocess.check_output([args.readelf,'-Ws',str(elf)],text=True).splitlines():
            p = line.split()
            if len(p)>=8 and p[0].endswith(':'):
                try:
                    symbols[p[-1]] = int(p[1], 16)
                except ValueError:
                    pass
        payload = bytearray(raw.read_bytes())
    require(all((payload_base <= symbols[n] < payload_base + len(payload) for (n, _) in hooks.values())), 'Hook outside payload')
    require(payload[symbols['lines'] - payload_base:symbols['lines'] - payload_base + 9 * 64] == bytes(9 * 64), 'Uninitialized GUI buffer')
    guard = payload_base + len(payload)
    end = guard + 24 + 4095 & ~4095
    require(symbols['__trainer_reserved_end'] == end, 'Linker and arena reservation disagree')
    # The stack grows downward. Reserve the overlay above both the stack and BSS.
    require(payload_base > stack and payload_base >= profile['bss_end'] and (end < 0x81800000), 'Payload overlaps native stack, BSS or MEM1 limit')
    require(not any((max(payload_base, v) < min(end, v + n) for (_, _, v, n) in sections)), 'Payload overlaps an original section')
    payload += W(0x3c800000 | end >> 16, 0x60840000 | end & 65535, 0x7c032040, 0x40800008, 0x7c832378, branch(guard + 20, setter))
    payload += bytes(end - payload_base - len(payload))
    free = [i for i in range(2, 7) if all((section[0] != i for section in sections))]
    require(free, 'No spare executable DOL section')
    slot = 3 if 3 in free else free[0]
    f = profile['size']
    require(f % 32 == 0, 'DOL file end is not aligned')
    changes = {4 * slot: f, 0x48 + 4 * slot: payload_base, 0x90 + 4 * slot: len(payload)}
    if guarded:
        require(payload_base <= symbols["trainer_boot"] < guard, "Bootstrap outside payload")
        changes[0xe0] = symbols["trainer_boot"]
    else:
        changes[off(arena)] = branch(arena, guard, 1)
    for addr,(name,lk) in hooks.items():
        changes[off(addr)] = branch(addr, symbols[name], lk)
    label = f'ACCF_Trainer_v{VERSION}' + ('' if region == 'RUUE01' else '_' + region) + ('' if args.public else '-local-' + args.build_id)
    out = args.output / label
    riiv = out / 'riivolution'
    dirname = f'{asset_root(region)}/{args.build_id}'
    assets = riiv / dirname
    # Never overwrite another mod directory. Only replace this build's own output.
    if out.exists():
        shutil.rmtree(out)
    assets.mkdir(parents=True)
    (game, revision) = selector(region)
    root = ET.Element('wiidisc', version='1')
    ET.SubElement(root, 'id', game=game, developer='01', version=str(revision))
    opts = ET.SubElement(root, 'options')
    sec = ET.SubElement(opts, 'section', name='ACCF Trainer')
    opt = ET.SubElement(sec, 'option', name=f'Trainer v{VERSION}' + ('' if args.public else ' local-' + args.build_id), id='tr' + region_tag(region), default='1')
    choice = ET.SubElement(opt, 'choice', name='Enabled')
    patch_id = 'tr' + region_tag(region) + args.build_id
    ET.SubElement(choice, 'patch', id=patch_id)
    ET.SubElement(opt, 'choice', name='Disabled')
    patch = ET.SubElement(root, 'patch', id=patch_id)
    expected = bytearray(dol) if dol is not None else None
    for o,v in sorted(changes.items()):
        name = f'{o:08X}.bin'
        data = W(v)
        (assets / name).write_bytes(data)
        if expected is not None:
            expected[o:o + 4] = data
        ET.SubElement(patch, 'file', disc='main.dol', external=dirname + '/' + name, offset=hex(o), resize='false')
    (assets / 'payload.bin').write_bytes(payload)
    if expected is not None:
        expected += payload
    ET.SubElement(patch, 'file', disc='main.dol', external=dirname + '/payload.bin', offset=hex(f), resize='true')
    ET.indent(root)
    ET.ElementTree(root).write(riiv / xml_name(region), encoding='utf-8', xml_declaration=True)
    # Keep the reconstruction assertion in the build, not args generated report.
    if dol is not None:
        rebuilt = bytearray(dol)
        for elem in patch.findall('file'):
            o = int(elem.get('offset'), 0)
            data = (riiv / elem.get('external')).read_bytes()
            rebuilt[o:o + len(data)] = data
        require(rebuilt == expected and U(rebuilt, 4 * slot) == f and (U(rebuilt, 0x48 + 4 * slot) == payload_base) and (U(rebuilt, 0x90 + 4 * slot) == len(payload)), 'Patch reconstruction mismatch')
        require(all((U(rebuilt, off(addr)) == branch(addr, symbols[name], lk) for (addr, (name, lk)) in hooks.items())), 'Hook reconstruction mismatch')
        dol_sections(rebuilt)
    shutil.copy2(ROOT / 'README.md', out / 'README.md')
    shutil.copytree(ROOT / 'docs', out / 'docs')
    result = patch_zip(out)
    print(f'{region}: {result} ({len(payload) // 1024} KiB payload)')
    return (out, result)

def bundle(outputs,a):
    suffix = 'MultiRegion' if len(outputs) == len(REGIONS) else 'MultiRegion_' + '-'.join((region for region in REGIONS if any(((out / 'riivolution' / asset_root(region)).is_dir() for (out, _) in outputs))))
    name = f'ACCF_Trainer_v{VERSION}_{suffix}' + ('' if a.public else '-local-' + a.build_id)
    d = a.output / name
    if d.exists():
        shutil.rmtree(d)
    (d / 'riivolution').mkdir(parents=True)
    for out,_ in outputs:
        shutil.copytree(out / 'riivolution', d / 'riivolution', dirs_exist_ok=True)
    for f in outputs[0][0].iterdir():
        if f.is_file():
            shutil.copy2(f, d / f.name)
        elif f.name=='docs':
            shutil.copytree(f, d / f.name)
    return patch_zip(d)

def find_tool(name):
    binary = shutil.which(name)
    if not binary and os.name == "nt" and Path(name).name == name:
        # Support the standard MSYS2 install when launched from PowerShell.
        root = Path(os.environ.get("SystemDrive", "C:") + "/") / "msys64"
        binary = shutil.which(name, path=os.pathsep.join(str(root / triplet / "bin")
                              for triplet in ("clang64", "ucrt64", "mingw64")))
    return binary or name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument("--region", choices=REGIONS, default="RUUE01")
    targets.add_argument("--all-regions", action="store_true")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    parser.add_argument("--cf-decomp", type=Path)
    parser.add_argument("--dol", type=Path)
    parser.add_argument("--rels", type=Path)
    parser.add_argument("--public", action="store_true")
    parser.add_argument("--clean", action="store_true", help="Build in a fresh temporary directory (the default)")
    parser.add_argument("--test-only", action="store_true")
    parser.add_argument("--clang", default="clang")
    parser.add_argument("--ld-lld", "--ld", dest="ld", default="ld.lld")
    parser.add_argument("--llvm-objcopy", "--objcopy", dest="objcopy", default="llvm-objcopy")
    parser.add_argument("--readelf", default="llvm-readelf")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    args = parser.parse_args()
    for attr in ("ld", "clang", "readelf", "objcopy", "cc"):
        name = getattr(args, attr)
        setattr(args, attr, find_tool(name))
    if args.all_regions and (args.dol or args.rels):
        parser.error("Select one region when supplying originals")
    if args.rels and not args.dol:
        parser.error("--rels requires --dol")
    if args.test_only:
        if args.cf_decomp:
            for region in REGIONS if args.all_regions else (args.region,):
                profile = load(region)
                mapped = from_maps(region, args.cf_decomp)
                require(all(profile["addresses"].get(k) == v for k,v in mapped["addresses"].items()),
                        f"{region}: cf-decomp maps disagree with profile")
        env = dict(os.environ, CC=args.cc)
        if args.dol:
            verify_inputs(args, load(args.region))
        return subprocess.call([sys.executable, "-m", "unittest", "discover", "-s", "tests", "-v"], cwd=ROOT, env=env)
    args.build_id = hashlib.sha256(datetime.datetime.now(datetime.timezone.utc).isoformat().encode()).hexdigest()[:8]
    results = []
    failed = []
    for region in REGIONS if args.all_regions else (args.region,):
        try:
            profile = load(region)
            if args.cf_decomp:
                mappings = from_maps(region, args.cf_decomp)
                require(all(profile["addresses"].get(key) == value for key, value in mappings["addresses"].items()),
                        "Symbol maps disagree with shipped profile")
            dol = verify_inputs(args, profile) if args.dol else None
            results.append(build(region, profile, args, dol))
        except (OSError, ValueError, subprocess.CalledProcessError) as error:
            failed.append(region)
            print(f'{region}: {error}', file=sys.stderr)
    if args.all_regions and results:
        print("Bundled " + ", ".join((r for r in REGIONS if r not in failed)), bundle(results, args))
    return int(bool(failed))


def verify_inputs(args, profile):
    dol = args.dol.read_bytes()
    require(hashlib.sha1(dol).hexdigest() == profile["sha1"], "DOL does not match profile")
    require([list(row) for row in dol_sections(dol)] == profile["sections"] and len(dol) == profile["size"],
            "DOL sections disagree with profile")
    if "hooks" in profile:
        require(U(dol, 0xe0) == profile["entry"], "Original entry mismatch")
        if args.rels:
            for group, (name, _) in REL_ENTRIES.items():
                data = rel_bytes(args.rels, name)
                require(hashlib.sha1(data).hexdigest() == profile["rel_sha1"][name], f"{name}: hash mismatch")
                rel = Rel(data)
                addresses = profile["addresses"]
                require(rel.module == addresses[f"REL_{group}_MODULE"] and
                        rel.parts[1][1] == addresses[f"REL_{group}_TEXT_SIZE"], f"{name}: section mismatch")
                if group == "PLAYER":
                    table = action_table(rel, [addresses[f"REL_PLAYER_ACTION_CB_{i}"] for i in range(9)])
                    require(table == (addresses["REL_PLAYER_ACTION_SECTION"], addresses["REL_PLAYER_ACTION_TABLE"]),
                            "Player action table mismatch")
    elif args.rels:
        require(discover(profile["region"], args.dol, args.rels, args.cf_decomp or ROOT/"cf-decomp") == profile,
                "Original inputs disagree with shipped profile")
    return dol


if __name__ == "__main__":
    raise SystemExit(main())
