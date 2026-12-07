#!/usr/bin/env python3
"""Extract sound metadata and exact native labels from a user-supplied RSAR 1.4."""
import argparse, csv, struct, pathlib, collections
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('rsar', type=pathlib.Path)
p.add_argument('--output', type=pathlib.Path, default=pathlib.Path(__file__).parent / 'src')
a = p.parse_args()
b = a.rsar.read_bytes()
U = lambda o: struct.unpack_from('>I', b, o)[0]
assert b[:4] == b'RSAR' and b[6:8] == b'\x01\x04'
s = U(0x10) + 8
i = U(0x18) + 8
se = s + U(0x14) - 8
ie = i + U(0x1c) - 8
assert b[s - 8:s - 4] == b'SYMB' and b[i - 8:i - 4] == b'INFO'
def ref(o,size=4):
    assert i <= o <= ie - 8 and b[o] == 1
    x = i + U(o + 4)
    assert i <= x <= ie - size and x % 4 == 0
    return x
def table(o):
    t = ref(o)
    assert U(t) <= 65536 and t + 4 + U(t) * 8 <= ie
    return t
def entry(t,n,size):
    assert n < U(t)
    return ref(t + 4 + n * 8, size)
st = table(i)
bt = table(i + 8)
ft = table(i + 0x18)
gt = table(i + 0x20)
sy = s + U(s)
assert s <= sy < se and sy + 4 + U(sy) * 4 <= se
aliases={0x19c3:'Title screen',0x1a79:'Town hall day',0x1a8c:'Town hall night',0x1a7d:'Attic',0x1a7f:"Nook's Cranny",0x1a80:"Nook 'n' Go",0x1a81:'Nookway',0x1a82:"Nookington's",0x1a83:'Nook closing',0x1a84:'Shampoodle',0x1a85:'Able Sisters',0x1a86:'Museum',0x1a87:'Cafe / Roost',0x1a88:'Town gate',0x1a89:'Halloween',0x1a8a:'Crazy Redd',0x1a8b:'Katrina',0x1a93:'Resetti',0x1a94:'Bee chase',0x1a95:'Bee sting',0x1a96:'Spider sting',0x1a97:'Axe broken',0x1a98:'Birthday',0x1a99:'Fireworks',0x1aa1:'Auction house',0x1aa2:'City theme',0x1aa3:'City early',0x1aa4:'City day',0x1aa5:'City night',0x1aa6:'City midnight',0x1aab:'Happy Room Academy',0x1aac:'GracieGrace',0x1ab1:'Festivale',0x1ab2:'Harvest Festival',0x1ab3:'Christmas / Toy Day',0x1ab5:'Rover player selection',0x1ab6:'Kappn bus',0x1ab7:'City first visit',0x1ab8:'My home',0x17ba:'Tree crush / impact',0x1991:'Katrina head impact',0x1992:'Katrina roll'}
for n in range(24):
    aliases[0x1a11 + n] = f'Town {n:02d}:00'
# English song titles follow the numbered MU/KK native sequences. ASCII
# spellings are intentional: the trainer's built-in bitmap font is ASCII.
# Three invalid-request songs retain native-number-based names, not guessed titles.
kk_titles = ['K.K. Chorale', 'K.K. March', 'K.K. Waltz', 'K.K. Swing', 'K.K. Jazz', 'K.K. Fusion', 'K.K. Etude', 'K.K. Lullaby', 'K.K. Aria', 'K.K. Samba', 'K.K. Bossa', 'K.K. Calypso', 'K.K. Salsa', 'K.K. Mambo', 'K.K. Reggae', 'K.K. Ska', 'K.K. Tango', 'K.K. Faire', 'Aloha K.K.', 'Lucky K.K.', 'K.K. Condor', 'K.K. Steppe', 'Imperial K.K.', 'K.K. Casbah', 'K.K. Safari', 'K.K. Folk', 'K.K. Rock', "Rockin' K.K.", 'K.K. Ragtime', 'K.K. Gumbo', 'The K. Funk', 'K.K. Blues', 'Soulful K.K.', 'K.K. Soul', "K.K. Cruisin'", 'K.K. Love Song', 'K.K. D & B', 'K.K. Technopop', 'DJ K.K.', 'Only Me', 'K.K. Country', "Surfin' K.K.", 'K.K. Ballad', 'Comrade K.K.', 'K.K. Lament', 'Go K.K. Rider!', 'K.K. Dirge', 'K.K. Western', 'Mr. K.K.', 'Cafe K.K.', 'K.K. Parade', 'Senor K.K.', 'K.K. Song', 'I Love You', 'Two Days Ago', 'My Place', 'Forest Life', 'To the Edge', 'Pondering', 'K.K. Dixie', 'K.K. Marathon', 'King K.K.', 'Mountain Song', 'Marine Song 2001', 'Neapolitan', 'Steep Hill', 'K.K. Rockabilly', 'Agent K.K.', 'K.K. Rally', 'K.K. Metal', 'Stale Cupcakes', 'Spring Blossoms', 'Wandering', 'K.K. House', 'K.K. Sonata']
for n,title in enumerate(kk_titles,1):
    aliases[0x19c5 + n] = title + ' (Aircheck)'
    aliases[0x1a29 + n] = title + ' (Live)'
aliases.update({0x1a29:'K.K. test sequence',0x1a75:'Invalid request 1 (Dozing dream)',0x1a76:'Invalid request 2 (Stroll)',0x1a77:'Invalid request 3 (Animal island)',0x1a78:'Arrival in town',0x1a7a:'Before working for Nook',0x1a7b:'Opening - meeting Nook',0x1a7c:'Working for Nook',0x1a7e:'Communication / connection',0x1a8d:'Item acquisition fanfare',0x1a8e:'Fish collection complete',0x1a8f:'Insect collection complete',0x1a90:'Money completion fanfare',0x1a91:'Nook job complete',0x1a92:'Coffee completion fanfare',0x1a9a:'New Year countdown 23:00',0x1a9b:'New Year countdown 23:30',0x1a9c:'New Year countdown 23:50',0x1a9d:'New Year countdown 23:55',0x1a9e:'New Year intro',0x1a9f:'New Year loop',0x1aa0:'New Year all day',0x1aa7:'Marquee opening',0x1aa8:'Marquee closing',0x1aa9:'Marquee first visit explanation',0x1aaa:'Marquee first visit ending',0x1aad:'Marquee entrance',0x1aae:'Marquee show opening (Shrunk)',0x1aaf:'Marquee show closing (Shrunk)',0x1ab0:'Don Resetti (Racket)',0x1ab4:'Resetti scramble sequence'})
for n in range(24):
    aliases[0x1a11 + n] = f'Town {n:02d}:00 (Hourly)'
rows = []
labels = []
music = []
counts = collections.Counter()
for n in range(U(st)):
    x = entry(st, n, 0x2c)
    k = U(x)
    assert k < U(sy)
    o = s + U(sy + 4 + k * 4)
    assert s <= o < se
    l = b[o:b.index(b'\0', o, se)].decode('ascii')
    assert l and all((32 <= ord(c) < 127 for c in l))
    typ = b[x + 0x16]
    kind = {1: 'Sequence', 2: 'Stream', 3: 'Wave'}[typ]
    category = 'Music' if l.startswith(('BGM_', 'STRM_')) else 'TV' if l.startswith('TV_') else 'Voice' if l.startswith('DOUBUTSUGO_') else 'Sequence / jingle' if l.startswith('SEQ_') else 'Sound effect'
    files = [U(x + 4)]
    bank = None
    if typ==1:
        bank = U(ref(x + 0x18, 0x14) + 4)
        files.append(U(entry(bt, bank, 0xc) + 4))
    fs = []
    groups = set()
    for f in dict.fromkeys(files):
        y = entry(ft, f, 0x1c)
        fs.append(f'{f:04X}')
        pos = table(y + 0x14)
        for j in range(U(pos)):
            q = entry(pos, j, 8)
            g = U(q)
            gg = entry(gt, g, 0x28)
            it = entry(table(gg + 0x20), U(q + 4), 0x18)
            assert U(it) == f
            groups.add(g)
    alias = aliases.get(n, '')
    if category=='Music':
        assert alias, (n, l)
    rows.append([f'0x{n:04X}', l, category, kind, alias, 'Native label; alias interpreted, not auditioned' if alias else 'Native label; not auditioned', ';'.join(fs), '' if bank is None else str(bank), ';'.join(map(str, sorted(groups)))])
    labels.append(l)
    music.append(category == 'Music')
    counts[category] += 1
# Store exact strings in blocks of 16. 16-bit offsets within each block are unnecessary;
# skip at most 15 NUL strings, saving ~35 KiB compared to a pointer per sound.
import json
out = a.output
out.mkdir(parents=True, exist_ok=True)
with (out/'AUDIO_IDS.csv').open('w',encoding='utf-8',newline='') as f:
    w = csv.writer(f)
    w.writerow(['sound_id', 'native_label', 'category', 'format', 'readable_alias', 'identification', 'file_ids_hex', 'instrument_bank_index', 'group_ids_decimal'])
    w.writerows(rows)
with (out/'audio_catalog.h').open('w') as f:
    f.write('/* Generated from original RUUE01 RSAR SYMB and INFO; labels only, no audio. */\n')
    f.write(f'#define CATALOG_COUNT {len(labels)}u\nstatic const u32 catalog_blocks[]={{\n')
    o = 0
    packed = []
    previous = ''
    for n,l in enumerate(labels):
        if n%16==0:
            f.write(f'{o},')
            previous = ''
        common = 0
        while common<min(len(l),len(previous)) and l[common]==previous[common]:
            common += 1
        suffix = l[common:]
        packed.append((common, suffix))
        o += 2 + len(suffix)
        previous = l
        if n%256==255:
            f.write('\n')
    f.write('};\nstatic const char catalog_labels[]=\n')
    for n in range(0,len(packed),8):
        f.write(''.join(('"\\%03o' % k + json.dumps(l)[1:-1] + '\\000"' for (k, l) in packed[n:n + 8])) + '\n')
    f.write(';\nstatic char catalog_text[48];\nstatic const char* catalog_label(u32 id){if(id>=CATALOG_COUNT)return 0;const char*s=catalog_labels+catalog_blocks[id>>4];for(u32 n=0;n<=(id&15);n++){u32 k=(u8)*s++;while(*s&&k<sizeof(catalog_text)-1)catalog_text[k++]=*s++;catalog_text[k]=0;while(*s)s++;s++;}return catalog_text;}\n')
    f.write('static const char* catalog_alias(u32 id){switch(id){\n')
    for n,l in sorted(aliases.items()):
        f.write(f'case 0x{n:04x}: return {json.dumps(l)};\n')
    f.write('default:return 0;}}\n')
print(len(rows), counts, 'label bytes', o)
