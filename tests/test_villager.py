import json
import pathlib
import shutil
import subprocess
import tempfile
import unittest
from build import villager_bindings
from profiles import load
ROOT = pathlib.Path(__file__).resolve().parent.parent

class VillagerTests(unittest.TestCase):
    def test_regional_bindings(self):
        config = json.loads((ROOT / 'src/villager_native.json').read_text())
        self.assertEqual(set(config), {p.stem for p in (ROOT / 'src/regions').glob('*.json')})
        for r, v in config.items():
            with self.subTest(region=r):
                self.assertEqual(len(v['functions']), 17)
                self.assertTrue(0x80004000 <= v['pack'] < 0x81800000)
                self.assertTrue(all(row[1] > 0 and row[2] and row[3] for row in v['functions'].values()))
                h = villager_bindings(r, load(r))
                self.assertIn('VR_NATIVE_PACK', h)
                self.assertIn('VR_NATIVE_INIT', h)
                self.assertEqual(len(v['extra_functions']),38)
                self.assertEqual(len(v['extra_branches']),6)
                self.assertIn('VR_NATIVE_SD_FIRST',h)
                self.assertIn('VR_NATIVE_SD_NEXT',h)
                self.assertIn('vr_extra_branch_checks',h)
                for label in ('MOOD_START', 'MOOD_SET', 'MOOD_ENTRY', 'GATHER_FREE', 'GATHER_CENTER', 'GATHER_GROUND', 'GATHER_CONSTRUCT', 'EDIT_HOUSE', 'EDIT_MOVING_IN', 'EDIT_BOX_FTR', 'EDIT_NEW_MEMORY', 'EDIT_INIT_MEMORY', 'EDIT_SITE', 'LOCK_IDX', 'LOCK_KEY', 'LOCK_SET', 'LOCK_TIME'):
                    self.assertIn('VR_NATIVE_'+label,h)
                    self.assertTrue(v['extra_functions'][label][2])
                self.assertIn('vr_mood_checks',h)
                self.assertIn('vr_gather_checks',h)
                self.assertIn('vr_edit_checks',h)
                self.assertIn('vr_lock_checks',h)
                self.assertIn('vr_quest_checks',h)
                self.assertNotEqual(v['extra_branches']['SD_FIRST'][1],v['extra_branches']['SD_NEXT'][1])
    @unittest.skipUnless(shutil.which('cc'), 'Requires host C compiler')
    def test_policy(self):
        with tempfile.TemporaryDirectory() as d:
            executable = pathlib.Path(d) / 'policy'
            subprocess.run(['cc','-Wall','-Wextra','-Werror','-std=c99', str(ROOT/'tests/villager_policy.c'), '-o', str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
