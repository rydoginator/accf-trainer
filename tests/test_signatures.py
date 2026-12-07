import json, os, re, struct, subprocess, shutil, tempfile, unittest
from pathlib import Path
from signatures import Image, norm
from region import ROOT, REGIONS, resolve, pattern_set, find_signature, branch, action_table
from native_seeds import CODE_SEEDS, DATA_SEEDS

class Signatures(unittest.TestCase):
    def image(self,words):
        b = struct.pack('>' + str(len(words)) + 'I', *words)
        return Image(b, [(0, 0, len(b), True)])
    def test_branch_mask(self):
        self.assertEqual(norm(0x48000005), norm(0x4bfff001))
        self.assertNotEqual(norm(0x48000004), norm(0x48000005))
        self.assertEqual(branch(0x80001000, 0x80002000, 1), 0x48001001)
        with self.assertRaises(ValueError):
            branch(0x80000000, 0x84000000)
    def test_unique_relocated_pattern(self):
        code = [0x9421fff0, 0x7c0802a6, 0x90010014, 0x38600001, 0x48000101, 0x806dff20, 0x7c632214, 0x80010014, 0x7c0803a6, 0x38210010, 0x4e800020, 0x60000000]
        r = self.image(code)
        sig = pattern_set(r, 0)
        t = self.image([0] * 20 + [w if i != 4 else 0x48002001 for (i, w) in enumerate(code)])
        self.assertEqual(find_signature(t, sig), 80)
        with self.assertRaises(ValueError):
            find_signature(self.image(code + code), sig)
        with self.assertRaises(ValueError):
            find_signature(self.image([0] * 60), sig)
    def test_catalog_complete(self):
        d = json.loads((ROOT / 'src/native_signatures.json').read_text())
        self.assertEqual(set(d['code']), set(CODE_SEEDS))
        self.assertEqual(len(d['data']), len(DATA_SEEDS) - 3)
        self.assertEqual(len(d['rels']), 3)
    def test_no_absolute_game_addresses_in_runtime(self):
        allowed = {0x80004000, 0x800030c8, 0x80800000, 0x81800000}
        for f in [*ROOT.glob('src/*.c'),*ROOT.glob('src/*.h')]:
            s = re.sub(r'/\*.*?\*/|//[^\n]*', '', f.read_text(), flags=re.S)
            hits = {int(x, 16) for x in re.findall(r'0x80[0-9a-fA-F]{6}\b', s)} - allowed
            self.assertEqual(hits, set(), f.name)
    def test_original_inputs_if_present(self):
        from profiles import load
        base = Path(os.environ.get('ACCF_GAME_DIR', ROOT/'game'))
        for region in ('RUUE01', 'RUUE01_01', 'RUUP01'):
            with self.subTest(region=region):
                directory = base / region
                dol = next((p for p in (directory/'main.dol', directory/'sys/main.dol') if p.is_file()), None)
                rels = next((p for p in (directory/'rels.zip', directory/'rels', directory/'files/rels')
                             if p.exists()), None)
                if not dol or not rels:
                    self.skipTest(f'{region}: original inputs unavailable')
                addresses, stack = resolve(dol.read_bytes(), rels, region)
                profile = load(region)
                self.assertEqual(addresses, profile['addresses'])
                self.assertEqual(stack, profile['stack'])
                if region == 'RUUE01':
                    self.assertEqual({k:addresses[k] for k in CODE_SEEDS}, CODE_SEEDS)
                    self.assertEqual({k:addresses[k] for k in DATA_SEEDS}, DATA_SEEDS)

    def test_keyboard_geometry(self):
        cc = shutil.which(os.environ.get('CC', 'cc'))
        if not cc:
            self.skipTest('Host C compiler not installed')
        with tempfile.TemporaryDirectory() as t:
            exe = Path(t) / ('keyboard.exe' if os.name == 'nt' else 'keyboard')
            subprocess.run([cc, str(ROOT / 'tests/keyboard_layout.c'), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
if __name__=='__main__':
    unittest.main()
