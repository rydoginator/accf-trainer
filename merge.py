#!/usr/bin/env python3
"""Merge the trainer with offset-only RUUE Rev0 Riivolution mods. Refuse unsafe overlaps."""
import argparse, hashlib, pathlib, struct, zipfile, xml.etree.ElementTree as ET, posixpath
P = pathlib.Path
ORIG_SIZE = 0x567680
HASH = '408a386fad63ba3e22118fda01ca22b9ef1779e3916d239533477ea447d53ddd'
from region import resolve
from profiles import load
U = lambda b, o=0: struct.unpack_from('>I', b, o)[0]
W = lambda *v: struct.pack('>' + str(len(v)) + 'I', *v)
def require(c,m):
    if not c:
        raise ValueError(m)
def branch(a,b,lk=0):
    d = b - a
    require(not d % 4 and -(1 << 25) <= d < 1 << 25, 'Branch out of range')
    return 0x48000000 | d & 0x03fffffc | lk
def target(a,w):
    require(w >> 26 == 18 and (not w & 2) and w & 1, 'Unsupported startup branch')
    d = w & 0x3fffffc
    return a + d - (0x4000000 if d & 0x2000000 else 0)
def sections(d):
    return [(i, U(d, 4 * i), U(d, 0x48 + 4 * i), U(d, 0x90 + 4 * i)) for i in range(18) if U(d, 0x90 + 4 * i)]
def check_sections(d):
    ss = sections(d)
    for i,f,v,n in ss:
        require(f >= 0x100 and f + n <= len(d) and (v >= 0x80004000) and (v + n <= 0x81800000), f'Invalid DOL section {i}')
        require(i in (0, 1, 7, 8, 9, 10, 11, 12, 13, 14) or not (v < U(d, 0xd8) + U(d, 0xdc) and U(d, 0xd8) < v + n), f'Section {i} overlaps BSS')
        for j,g,w,m in ss:
            if j<i:
                require(not (v < w + m and w < v + n) and (not (f < g + m and g < f + n)), f'DOL section {i} overlaps section {j}')
    return ss

def read_package(path,choices,trainer=False):
    z = zipfile.ZipFile(path)
    names = [n for n in z.namelist() if n.lower().endswith('.xml') and (not n.startswith('__MACOSX/'))]
    require(len(names) == 1, f'{path.name}: expected exactly one Riivolution XML')
    xml = names[0]
    root = ET.fromstring(z.read(xml))
    directory = posixpath.dirname(xml)
    require(root.tag == 'wiidisc' and root.get('version') == '1', 'Unknown Riivolution XML')
    ident = root.find('id')
    require(ident is not None and ident.get('game') == 'RUUE' and (ident.get('developer') == '01') and (ident.get('version') == '0'), f'{path.name}: not RUUE Rev 0')
    require(not root.findall('./id/*') and (not root.findall('./options/*/option/choice/*/*')), 'Unsupported disc selector / choice')
    byid = {p.get('id'): p for p in root.findall('patch')}
    ids = []
    labels = []
    for opt in root.findall('./options/section/option'):
        key = opt.get('id')
        options = opt.findall('choice')
        sel = choices.get(key, 1)
        if sel==0:
            continue
        require(0 < sel <= len(options), f'{path.name}: invalid choice {key}={sel}')
        ch = options[sel - 1]
        labels.append(opt.get('name', 'Mod') + ' / ' + ch.get('name', 'Enabled'))
        for el in ch.findall('patch'):
            x = el.get('id')
            require(x in byid, 'Missing patch ID')
            if x not in ids:
                ids.append(x)
    require(ids, 'No enabled patches')
    def external(e):
        name = e.get('external', '')
        require(name and (not name.startswith('/')) and ('\\' not in name) and ('..' not in name.split('/')), 'Unsupported external path')
        return posixpath.join(directory, name)
    writes = []
    other = []
    for k in ids:
        for el in byid[k]:
            require(el.tag in ('file', 'folder'), f'{path.name}: unsupported patch element {el.tag}')
            require(not set(el.attrib) - {'disc', 'external', 'offset', 'resize', 'create', 'recursive', 'length'}, f'{path.name}: unsupported patch attributes')
            require('length' not in el.attrib, 'Length-limited patches unsupported')
            d = el.get('disc', '')
            p = external(el)
            if el.tag=='file' and d.lstrip('/')=='main.dol':
                require('offset' in el.attrib and el.get('create', 'false') == 'false', 'Full replacement DOL unsupported')
                writes.append((int(el.get('offset'), 0), z.read(p), el.get('resize') == 'true'))
            else:
                require(d and d.lstrip('/') != 'main.dol', 'Unsupported DOL folder')
                if el.tag=='file':
                    other.append((dict(el.attrib), z.read(p)))
                else:
                    pre = p.rstrip('/') + '/'
                    members = {n[len(pre):]: z.read(n) for n in z.namelist() if n.startswith(pre) and (not n.endswith('/'))}
                    require(members, f'Empty folder asset {p}')
                    require(all(('..' not in k.split('/') and '\\' not in k and (not k.startswith('/')) for k in members)), 'Unsafe folder path')
                    other.append((dict(el.attrib), members))
    return (writes, other, labels)

def replay(base,writes):
    b = bytearray(base)
    ranges = []
    for o,data,resize in writes:
        end = o + len(data)
        require(o >= 0 and o <= len(b) and (end <= len(b) or resize), f'Invalid DOL write {o:x}')
        require(not any((o < y and x < end for (x, y) in ranges)), f'Overlapping DOL writes at {o:x}')
        ranges.append((o, end))
        b[o:end] = data
    return b

def merge(dol,rels,trainer,mods,out,choices):
    base = dol.read_bytes()
    require(len(base) == ORIG_SIZE and hashlib.sha256(base).hexdigest() in (HASH, '88726ce42699b55fa67f7848c97d9f85cad4ba337e0484c3b4e7f7a86f2ca6db'), 'Legacy combined mods require pristine USA Rev0 main.dol')
    (native, _) = resolve(base, rels, 'RUUE01')
    ARENA_ADDR = native['TR_HOOK_ARENA_INIT']
    SETTER = native['TR_OSSetMEM1ArenaLo']
    ARENA_OFF = next((f + ARENA_ADDR - v for (_, f, v, n) in sections(base) if v <= ARENA_ADDR < v + n))
    hud_hooks = tuple((native['TR_HOOK_' + x + '_0'] for x in ('CLOCK_DRAW', 'ICONS_DRAW', 'KEYBOARD_DRAW', 'MONEY_DRAW')))
    (tw, to, tl) = read_package(trainer, {}, True)
    require(not to, 'Unexpected trainer non-DOL assets')
    td = replay(base, tw)
    ts = check_sections(td)
    new = [x for x in ts if x[0] not in {y[0] for y in sections(base)}]
    require(len(new) == 1 and new[0][2] == load('RUUE01')['base'], 'Expected standalone trainer package')
    (_, tf, tv, tn) = new[0]
    payload = bytearray(td[tf:tf + tn])
    guard = target(ARENA_ADDR, U(td, ARENA_OFF))
    go = guard - tv
    end = tv + tn
    require(0 <= go <= tn - 24 and payload[go:go + 24] == W(0x3c800000 | end >> 16, 0x60840000 | end & 65535, 0x7c032040, 0x40800008, 0x7c832378, branch(guard + 20, SETTER)), 'Trainer arena guard mismatch')
    # Merge independent vanilla deltas and keep each prelinked mod at its original address.
    b = bytearray(base)
    claimed = {}
    extra = []
    other = []
    labels = []
    arena = SETTER
    vanilla_slots = {i for (i, _, _, _) in sections(base)}
    for mod in mods:
        (mw, mo, ml) = read_package(mod, choices)
        md = replay(base, mw)
        ss = check_sections(md)
        labels += ml
        other += mo
        for i,f,v,n in ss:
            if i in vanilla_slots:
                require((i, f, v, n) in sections(base), f'{mod.name}: changes original DOL layout')
            else:
                require(f >= len(base), 'Non-appended mod section')
                extra.append((v, bytes(md[f:f + n]), mod.name))
        # Every changed byte in original DOL body must be disjoint or equal.
        for o,data,_ in mw:
            if o>=len(base):
                continue
            for k,val in enumerate(data):
                at = o + k
                if at>=len(base):
                    raise ValueError('Mixed body and append patch')
                if at<0x100:
                    require(at < 0xd8 and any((at in range(q + 4 * i, q + 4 * i + 4) for (i, _, _, _) in ss if i not in vanilla_slots for q in (0, 0x48, 0x90))), f'Unsupported DOL header edit {at:x}')
                    continue
                if ARENA_OFF<=at<ARENA_OFF+4:
                    continue
                require(at not in claimed or claimed[at] == val, f'Conflicting DOL bytes at file offset 0x{at:x}')
                claimed[at] = val
                b[at] = val
        w = U(md, ARENA_OFF)
        if w!=U(base,ARENA_OFF):
            require(arena == SETTER, 'Multiple custom arena guards: existing mods must be merged first')
            arena = target(ARENA_ADDR, w)
            found = [(v, x) for (v, x, _) in extra if v <= arena <= v + len(x) - 24]
            require(len(found) == 1, 'Arena guard not in appended mod section')
            (gv, gx) = found[0]
            g = gx[arena - gv:arena - gv + 24]
            floor = (U(g) & 65535) << 16 | U(g, 4) & 65535
            require(g == W(0x3c800000 | floor >> 16, 0x60840000 | floor & 65535, 0x7c032040, 0x40800008, 0x7c832378, branch(arena + 20, SETTER)) and floor >= gv + len(gx) and (floor < 0x81800000), 'Unsupported existing arena guard')
    # Require original instructions intact at trainer hooks, regardless of patch-byte coincidences.
    for o,data,_ in tw:
        if 0x100<=o<len(base) and o!=ARENA_OFF:
            if b[o:o+len(data)]!=base[o:o+len(data)]:
                vas = [v + o - f for (_, f, v, n) in sections(base) if f <= o and o + 4 <= f + n]
                require(len(data) == 4 and len(vas) == 1 and (vas[0] in hud_hooks), f'Trainer hook conflict at DOL offset 0x{o:x}')
                va = vas[0]
                w = U(b, o)
                require(w >> 26 == 18 and (not w & 3), 'HUD overlap is not an entry branch')
                disp = w & 0x3fffffc
                dest = va + disp - (0x4000000 if disp & 0x2000000 else 0)
                require(any((v <= dest < v + len(x) and 'Resetti-Boss-v0.0.14' in name for (v, x, name) in extra)), 'Unrecognized HUD hook owner')
                cont = va + 4
                pat = W(0x9421fff0, 0x3d800000 | cont >> 16, 0x618c0000 | cont & 65535, 0x7d8903a6, 0x4e800420)
                ix = payload.find(pat)
                require(ix >= 0 and ix % 4 == 0 and (payload.find(pat, ix + 4) < 0), 'Trainer HUD trampoline not unique')
                payload[ix:ix + 4] = W(branch(tv + ix, dest))
            b[o:o + len(data)] = data
    require(all((v + len(p) <= tv or v >= end for (v, p, _) in extra)), 'Existing payload overlaps trainer reserved range')
    if arena!=SETTER:
        payload[go + 20:go + 24] = W(branch(guard + 20, arena))
    extra.append((tv, bytes(payload), 'trainer'))
    free = [i for i in range(7) if i not in vanilla_slots]
    require(len(extra) <= len(free), 'Not enough DOL text slots')
    # Preserve old sections and remap only file offsets/slots; code VAs never move.
    for slot,(v,p,name) in zip(free,extra):
        require(len(b) % 32 == 0 and len(p) % 32 == 0, 'Unaligned payload')
        f = len(b)
        b.extend(p)
        for o,val in [(4*slot,f),(0x48+4*slot,v),(0x90+4*slot,len(p))]:
            b[o:o + 4] = W(val)
    b[ARENA_OFF:ARENA_OFF + 4] = W(branch(ARENA_ADDR, guard, 1))
    check_sections(b)
    # A file/folder overlap in other mods is rejected rather than relying on load order.
    seen = {}
    filtered = []
    for attr,data in other:
        d = attr['disc'].lstrip('/')
        if isinstance(data,dict):
            for k in data:
                targetpath = d.rstrip('/') + '/' + k
                require(targetpath not in seen, f'Overlapping asset {targetpath}')
                seen[targetpath] = [(0, 1 << 60)]
        else:
            o = int(attr.get('offset', '0'), 0)
            endoff = o + len(data) if 'offset' in attr and attr.get('resize', 'false') == 'false' else 1 << 60
            require(not any((o < y and x < endoff for (x, y) in seen.get(d, []))), f'Overlapping asset {d}')
            seen.setdefault(d, []).append((o, endoff))
        filtered.append((attr, data))
    require(not out.exists(), 'Output ZIP already exists')
    r = ET.Element('wiidisc', version='1')
    ET.SubElement(r, 'id', game='RUUE', developer='01', version='0')
    op = ET.SubElement(ET.SubElement(ET.SubElement(r, 'options'), 'section', name='Combined ACCF debug'), 'option', name='Trainer + ' + (' / '.join(labels) or 'base game'), id='combined_trainer', default='1')
    ch = ET.SubElement(op, 'choice', name='Enabled')
    ET.SubElement(ch, 'patch', id='combined')
    patch = ET.SubElement(r, 'patch', id='combined')
    entries = {}
    pref = 'combined_trainer/'
    def emit(o,p,resize=False):
        n = pref + f'dol_{o:08x}.bin'
        entries[n] = p
        ET.SubElement(patch, 'file', disc='main.dol', external=n, offset=hex(o), resize=str(resize).lower())
    for o in range(0,len(base),4):
        if b[o:o+4]!=base[o:o+4]:
            emit(o, bytes(b[o:o + 4]))
    emit(len(base), bytes(b[len(base):]), True)
    for i,(attr,data) in enumerate(filtered):
        attr = dict(attr)
        name = pref + f'asset_{i:04d}'
        attr['external'] = name
        if isinstance(data,dict):
            for k,v in data.items():
                entries[name + '/' + k] = v
            ET.SubElement(patch, 'folder', attr)
        else:
            entries[name] = data
            ET.SubElement(patch, 'file', attr)
    ET.indent(r)
    xml = ET.tostring(r, encoding='utf-8', xml_declaration=True)
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('riivolution/ACCF_Combined_Trainer.xml', xml)
        for n,p in entries.items():
            z.writestr('riivolution/' + n, p)
        z.writestr('README.txt', 'Combined trainer patch. Disable the individual trainer and every mod included in this ZIP; enable only this combined option.\nSelected: ' + ', '.join(labels) + '\nUse a fresh boot and back up your town.\n')
    (cw, _, _) = read_package(out, {})
    require(replay(base, cw) == b, 'Combined XML reconstruction failed')
    print('Built', out, 'with', len(extra), 'injected sections')
if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dol', required=True, type=P)
    p.add_argument('--rels', required=True, type=P)
    p.add_argument('--trainer', required=True, type=P)
    p.add_argument('--mod', action='append', type=P, required=True)
    p.add_argument('--choice', action='append', default=[], help='option_id=1-based choice; 0 disables option')
    p.add_argument('--output', required=True, type=P)
    a = p.parse_args()
    merge(a.dol, a.rels, a.trainer, a.mod, a.output, dict(((k, int(v)) for (k, v) in (s.split('=', 1) for s in a.choice))))
