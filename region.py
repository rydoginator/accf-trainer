"""Build-time region resolver. Runtime code sees only resolved names.

The signature catalog contains short masked PowerPC patterns and instruction
operand references, not executable files. No regional address-delta fallback.
"""
from pathlib import Path
import hashlib, json, struct, zipfile, collections
from signatures import Dol, Rel, Resolver, norm, words, s16, u32
from native_seeds import CODE_SEEDS, DATA_SEEDS, HOOKS, CONTINUATIONS

ROOT = Path(__file__).resolve().parent
REGIONS = ('RUUE01', 'RUUE01_01', 'RUUP01', 'RUUP01_01', 'RUUJ01_01', 'RUUJ01_02', 'RUUK01_01')
KNOWN_MD5 = {'f67f22b221b4889d36bac6ec1368a884': 'RUUE01', 'e9c4140a6d979784d980faa84be64943': 'RUUE01_01', '3217a17c769c0e57787c27ecb6ac54bb': 'RUUE01', '03353cb85d294627a619a1acae9a50ee': 'RUUP01'}
REL_ENTRIES={
 'PLAYER':('d_a_playerNP.rel',{'SET_ACTION':0x23de4,'SET_ANIMATION':0x24628,
   **{f'ACTION_CB_{i}':a for i,a in enumerate((0x2ff4,0x319c,0x3124,0x35a0,0x384c,0x3704,0x53a4,0x5564,0x5024))}}),
 'FISH':('d_fish_fieldNP.rel',{'CREATE':0x6b4,'EXECUTE':0xaec,'DELETE':0x13a8,'SPAWN':0x16bc,'WATER_CHECK':0x450}),
 'INSECT':('d_insect_fieldNP.rel',{'CREATE':0x85c,'EXECUTE':0x52c,'DRAW':0x7a0,'SPAWN':0xb28,'DELETE':0x1688}),
}
# These are fields within the same native dBgm::Mgr_c, not separate globals.
BGM_FIELDS = {'TR_BGM_PENDING_FLAG': 0x29c, 'TR_BGM_REQUEST_QUEUE': 0x2a0, 'TR_BGM_TRANSITION_STATE': 0x4b0}

def require(ok,msg):
    if not ok:
        raise ValueError(msg)

def rel_bytes(path,name):
    path = Path(path)
    if path.is_dir():
        matches = [p for p in path.rglob(name) if p.is_file()]
        require(len(matches) == 1, f'Expected one {name} in {path}')
        return matches[0].read_bytes()
    with zipfile.ZipFile(path) as z:
        matches = [n for n in z.namelist() if n.rsplit('/', 1)[-1] == name]
        require(len(matches) == 1, f'Expected one {name} in {path}')
        return z.read(matches[0])

def pattern_set(image,address):
    (v, ws, n, i) = image.loc(address)
    result = []
    for size in (32,24,16,12,8,6):
        for shift in (0,-size//2,-size+1,2,-2,4,-4):
            j = i + shift
            if j<0 or j+size>len(ws):
                continue
            p = n[4 * j:4 * (j + size)]
            if len(set(words(p)))<4 or image.matches(p)!=[v+4*j]:
                continue
            result.append([shift, p.hex()])
    require(result, f'No unique reference pattern for {address:08x}')
    return {'word': norm(ws[i]), 'patterns': result}

def find_signature(image,sig):
    votes = collections.Counter()
    last = None
    for shift,p in sig['patterns']:
        p = bytes.fromhex(p)
        size = len(p) // 4
        if last is not None and size!=last and len(votes)==1 and sum(votes.values())>=24:
            break
        last = size
        m = image.matches(p)
        if len(m)!=1:
            continue
        a = m[0] - shift * 4
        try:
            image.loc(a)
            if norm(image.word(a))==sig['word']:
                votes[a] += size
        except ValueError:
            continue
    require(len(votes) == 1 and sum(votes.values()) >= 24, f'Unresolved or ambiguous signature ({dict(votes)})')
    return next(iter(votes))

def sdk_registers(image,a):
    result = []
    for i,reg in ((0,1),(8,2),(16,13)):
        (hi, lo) = (image.word(a + i), image.word(a + i + 4))
        require(hi & 0xffff0000 == 0x3c000000 | reg << 21 and lo & 0xffff0000 == 0x60000000 | reg << 21 | reg << 16, 'SDK register setup changed')
        result.append((hi & 65535) << 16 | lo & 65535)
    return result

def operand(image,regs,low,high,reg):
    w = image.word(low)
    if reg is not None:
        require(w >> 16 & 31 == (2 if reg == 1 else 13), 'SDA operand register changed')
        return regs[reg] + s16(w)
    h = image.word(high)
    r = h >> 21 & 31
    require(h >> 26 == 15 and h >> 16 & 31 == 0, 'Global upper address is not lis')
    op = w >> 26
    require(op == 24 and w >> 21 & 31 == r or ((op == 14 or 32 <= op <= 55) and w >> 16 & 31 == r), 'Global low operand changed')
    return (h & 65535) << 16 | w & 65535 if op == 24 else ((h & 65535) << 16) + s16(w)

def reference_operands(ref,addresses,regs):
    wanted = set(addresses)
    for start,ws,_ in ref.code:
        for i,w in enumerate(ws):
            op = w >> 26
            ra = w >> 16 & 31
            rt = w >> 21 & 31
            if (op==14 or 32<=op<=55) and ra in (2,13):
                reg = 1 if ra == 2 else 2
                a = regs[reg] + s16(w)
                if a in wanted:
                    yield (a, start + i * 4, None, reg)
            if op==15 and ra==0 and 0x8000<=w&65535<=0x807f:
                hi = (w & 65535) << 16
                for j in range(i+1,min(i+13,len(ws))):
                    v = ws[j]
                    o = v >> 26
                    r = v >> 16 & 31
                    if r==rt and (o==14 or 32<=o<=55):
                        a = hi + s16(v)
                    elif o==24 and ((v>>21)&31)==rt:
                        a = hi | v & 65535
                    else:
                        continue
                    if a in wanted:
                        yield (a, start + j * 4, start + i * 4, None)

def self_relocations(rel):
    b = rel.b
    (imp, size) = (u32(b, 0x28), u32(b, 0x2c))
    out = {}
    require(imp + size <= len(b) and size % 8 == 0, 'Invalid REL import table')
    for i in range(imp,imp+size,8):
        (mid, off) = struct.unpack_from('>II', b, i)
        if mid!=rel.module:
            continue
        sec = pos = 0
        while off+8<=len(b):
            (d, t, s, a) = struct.unpack_from('>HBBI', b, off)
            off += 8
            if t==202:
                sec = s
                pos = 0
                continue
            if t==203:
                break
            pos += d
            if t==1 and s==1:
                out[sec, pos] = a
        else:
            raise ValueError('Unterminated REL relocation list')
    return out

def action_table(rel,callbacks):
    refs = self_relocations(rel)
    hits = []
    # Each action has three PPC member-function descriptors (36 bytes),
    # and each descriptor's relocated code pointer is at +8.
    for (sec,pos),target in refs.items():
        if target!=callbacks[0] or pos<8:
            continue
        if any(refs.get((sec,pos+12*j))!=a for j,a in enumerate(callbacks)):
            continue
        (o, n) = rel.parts[sec]
        base = pos - 8
        if base+108>n:
            continue
        w = words(rel.b[o + base:o + base + 108])
        if all(w[j*3]==0 and w[j*3+1]==0xffffffff for j in range(9)):
            hits.append((sec, base))
    require(len(hits) == 1, 'Player action table signature is not unique')
    return hits[0]

def create_catalog(reference_dol,reference_rels,pal_dol=None):
    """Regenerate signatures from the original US reference. PAL, if provided,
 is used to select relocation anchors that work across both supplied regions."""
    r = Dol(Path(reference_dol).read_bytes())
    p = Dol(Path(pal_dol).read_bytes()) if pal_dol else r
    require(KNOWN_MD5.get(hashlib.md5(r.b).hexdigest()) == 'RUUE01', 'Use the pristine US Rev 0 reference to regenerate')
    db = {'format': 1, 'code': {}, 'data': {}, 'rels': {}}
    for name,a in CODE_SEEDS.items():
        db['code'][name] = pattern_set(r, a)
    s = Resolver(r, p)
    rr = sdk_registers(r, CODE_SEEDS['TR_SDK_STACK_SETUP'])
    pr = sdk_registers(p, s.code(CODE_SEEDS['TR_SDK_STACK_SETUP']))
    addresses = {a: n for (n, a) in DATA_SEEDS.items() if n not in BGM_FIELDS}
    expected = s.data(addresses)
    require(set(expected) == set(addresses), 'Missing native data references')
    for a,lo,hi,reg in reference_operands(r,addresses,rr):
        n = addresses[a]
        anchors = db['data'].setdefault(n, [])
        if len(anchors)>=4:
            continue
        try:
            pl = s.code(lo)
            ph = s.code(hi) if hi is not None else None
            if hi is not None and pl-ph!=lo-hi:
                continue
            if operand(p,pr,pl,ph,reg)!=expected[a]:
                continue
            ls = pattern_set(r, lo)
            hs = pattern_set(r, hi) if hi is not None else None
            if find_signature(p,ls)!=pl or (hs and find_signature(p,hs)!=ph):
                continue
            record = {'low': ls, 'high': hs, 'distance': lo - hi if hi is not None else 0, 'reg': reg}
            if record not in anchors:
                anchors.append(record)
        except ValueError:
            continue
    for n in addresses.values():
        require(db['data'].get(n), f'No data signature for {n}')
    for group,(file,entries) in REL_ENTRIES.items():
        image = Rel(rel_bytes(reference_rels, file))
        db['rels'][group] = {'file': file, 'entries': {n: pattern_set(image, a) for (n, a) in entries.items()}}
    return db

def resolve(dol,rels,region,experimental=False,catalog=None):
    """Resolve every entry before compiling. Refuse mismatched known disc IDs,
 nonunique signatures, changed hook instructions, and missing REL files."""
    known = KNOWN_MD5.get(hashlib.md5(dol).hexdigest())
    require(region in REGIONS, 'Unknown game/revision selector')
    if known:
        require(region == known, f'DOL is {known}, not {region}')
    else:
        require(experimental and region not in KNOWN_MD5.values(), 'Unknown pristine DOL; use an explicit experimental target only for another revision')
    db = catalog or json.loads((ROOT / 'src/native_signatures.json').read_text())
    require(db['format'] == 1, 'Unsupported signature catalog')
    img = Dol(dol)
    a = {}
    for name,sig in db['code'].items():
        try:
            a[name] = find_signature(img, sig)
        except ValueError as e:
            raise ValueError(f'{name}: {e}') from e
    require(len(set(a.values())) == len(a), 'Distinct native signatures resolved to the same address')
    regs = sdk_registers(img, a['TR_SDK_STACK_SETUP'])
    for name,anchors in db['data'].items():
        hits = []
        for x in anchors:
            try:
                lo = find_signature(img, x['low'])
                hi = find_signature(img, x['high']) if x['high'] else None
                if hi is not None and lo-hi!=x['distance']:
                    continue
                p = operand(img, regs, lo, hi, x['reg'])
                if img.contains(p):
                    hits.append(p)
            except ValueError:
                pass
        require(hits and len(set(hits)) == 1, f'{name}: missing/conflicting global references {hits}')
        a[name] = hits[0]
    for n,offset in BGM_FIELDS.items():
        a[n] = a['TR_l_mgr__4dBgm'] + offset
        require(img.contains(a[n]), f'{n}: outside mapped data')
    for group,x in db['rels'].items():
        r = Rel(rel_bytes(rels, x['file']))
        resolved = {n: find_signature(r, sig) for (n, sig) in x['entries'].items()}
        require(len(set(resolved.values())) == len(resolved), f'{group}: overlapping REL signatures')
        a.update({f'REL_{group}_{n}': v for (n, v) in resolved.items()})
        a[f'REL_{group}_MODULE'] = r.module
        a[f'REL_{group}_TEXT_SIZE'] = r.parts[1][1]
        if group=='PLAYER':
            (sec, off) = action_table(r, [resolved[f'ACTION_CB_{i}'] for i in range(9)])
            a['REL_PLAYER_ACTION_SECTION'] = sec
            a['REL_PLAYER_ACTION_TABLE'] = off
            require(r.word(resolved['SET_ACTION']) == 0x9421ffe0 and r.word(resolved['SET_ANIMATION']) & 0xffff0000 == 0x3ce00000, 'Player REL entry ABI changed')
        if group=='INSECT':
            require(r.word(resolved['SPAWN']) == 0x9421ffc0 and r.word(resolved['DELETE']) == 0x9421ffe0, 'Insect REL entry ABI changed')
    for name,(old,_,lk,target) in HOOKS.items():
        w = img.word(a[name])
        require(w == branch(a[name], a[target], lk) if target else w == old, f'{name}: hook instruction changed')
    require(img.word(a['TR_HOOK_ARENA_INIT']) == branch(a['TR_HOOK_ARENA_INIT'], a['TR_OSSetMEM1ArenaLo'], 1), 'Arena initialization no longer calls native setter')
    # Keep the same native stack-load form and ensure it agrees with SDK setup.
    q = a['TR_SDK_ARENA_SETUP']
    (h, l) = (img.word(q), img.word(q + 4))
    require(h & 0xffff0000 == 0x3c600000 and l & 0xffff0000 == 0x38630000 and (((h & 65535) << 16) + s16(l) == regs[0]), 'Arena/stack setup changed')
    return (a, regs[0])

def branch(a,b,lk=0):
    d = b - a
    require(d % 4 == 0 and -(1 << 25) <= d < 1 << 25, 'PPC branch out of range')
    return 0x48000000 | d & 0x3fffffc | lk

def header(addresses,region,version):
    lines=['#pragma once','#define TR_STRING_INNER(x) #x','#define TR_STRING(x) TR_STRING_INNER(x)',f'#define TRAINER_REGION "{region}"',f'#define TRAINER_VERSION "{version}"']
    lines += [f'#define {n} 0x{v:X}' for n,v in sorted(addresses.items())]
    for label,name in CONTINUATIONS.items():
        c = addresses[name] + 4
        lines.extend((f'#define TR_CONT_{label}_HI 0x{c>>16:X}',f'#define TR_CONT_{label}_LO 0x{c&65535:X}'))
    return '\n'.join(lines) + '\n'

if __name__=='__main__':
    import argparse
    p = argparse.ArgumentParser(description='Regenerate the native signature catalog')
    p.add_argument('--reference-dol', type=Path, required=True)
    p.add_argument('--reference-rels', type=Path, required=True)
    p.add_argument('--pal-dol', type=Path)
    x = p.parse_args()
    db = create_catalog(x.reference_dol, x.reference_rels, x.pal_dol)
    (ROOT / 'src/native_signatures.json').write_text(json.dumps(db, separators=(',', ':')) + '\n')
    print(f"Saved {len(db['code'])} DOL code signatures, {len(db['data'])} global reference sets and {sum((len(x['entries']) for x in db['rels'].values()))} REL signatures")
