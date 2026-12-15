"""Binary-free regional build, packaging, and installation tests."""
import tempfile
import unittest
import zipfile
from pathlib import Path
from types import SimpleNamespace
from xml.etree import ElementTree as ET

from build import build, bundle, find_tool, selector
from install import install
from native_seeds import HOOKS
from profiles import REGIONS, load, validate
from package_paths import xml_name, asset_root


class RegionalProfiles(unittest.TestCase):
    def test_all_selectors_and_layouts(self):
        selectors = set()
        for region in REGIONS:
            p = load(region)
            selectors.add(selector(region))
            self.assertGreaterEqual(p["base"], p["stack"])
            self.assertEqual(p["layout"]["TR_PLAYER_SIZE"], 0x86c0)
            if "hooks" in p:
                self.assertEqual(set(p["hooks"]), {*HOOKS, "TR_HOOK_ARENA_INIT"})
                self.assertGreaterEqual(p["base"], p["arena"])
        self.assertEqual(len(selectors), 7)

    def test_fail_closed(self):
        p = load("RUUE01")
        p["original"]["TR_HOOK_HOME_0"] ^= 4
        with self.assertRaisesRegex(ValueError,"displaced instruction"):
            validate(p,"RUUE01")
        for key in ("REL_FISH_SPAWN","REL_INSECT_DELETE"):
            p = load("RUUK01_01")
            p["addresses"][key] = 0x100000
            with self.assertRaisesRegex(ValueError,"REL offset"):
                validate(p,"RUUK01_01")
        p = load("RUUJ01_01")
        p["base"] = p["stack"] & ~4095
        with self.assertRaisesRegex(ValueError,"placement"):
            validate(p,"RUUJ01_01")
        p = load("RUUP01_01")
        del p["hooks"]["TR_HOOK_HOME_0"]
        with self.assertRaises(ValueError):
            validate(p,"RUUP01_01")

    def test_xml_bundle_installation(self):
        import shutil
        tools = dict(clang=find_tool("clang"), ld=find_tool("ld.lld"),
                     objcopy=find_tool("llvm-objcopy"), readelf=shutil.which("llvm-readelf") or find_tool("readelf"))
        if not all(shutil.which(tool) for tool in tools.values()):
            self.skipTest("PowerPC LLVM tools unavailable")
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            args = SimpleNamespace(output=root/"packages", public=True, build_id="a0b1c2d3", **tools)
            outputs = []
            for region in ("RUUE01","RUUJ01_02"):
                profile = load(region)
                out, archive = build(region, profile, args)
                outputs.append((out,archive))
                with zipfile.ZipFile(archive) as package:
                    self.assertTrue({"REGION_SUPPORT.md", "BUILD_ID", "VERSION"}.isdisjoint(package.namelist()))
                riiv = out/"riivolution"
                xml = ET.parse(next(riiv.glob("*.xml")))
                game, revision = selector(region)
                self.assertEqual(xml.find("id").attrib,dict(game=game,developer="01",version=str(revision)))
                option = xml.find("./options/section/option")
                self.assertEqual(option.get("default"), "1")
                self.assertEqual([choice.get("name") for choice in option.findall("choice")], ["Enabled"])
                self.assertEqual(option.find("./choice/patch").get("id"), xml.find("patch").get("id"))
                patches = xml.findall("./patch/file")
                self.assertEqual(len(patches),5 if "hooks" in profile else len(HOOKS)+5)
                self.assertTrue(all((riiv/p.get("external")).is_file() for p in patches))
                self.assertTrue(all(p.get("external").startswith(asset_root(region)+"/") for p in patches))
                self.assertLessEqual(max(len("/riivolution/"+p.get("external")) for p in patches), 40)
                self.assertEqual(next(riiv.glob("*.xml")).name, xml_name(region))
                self.assertNotIn(args.build_id, xml.find("./options/section/option").get("name"))
            archive = bundle(outputs,args)
            with zipfile.ZipFile(archive) as package:
                self.assertEqual(sum(n.endswith(".xml") for n in package.namelist()),2)
                self.assertTrue({"REGION_SUPPORT.md", "BUILD_ID", "VERSION"}.isdisjoint(package.namelist()))
                self.assertIsNone(package.testzip())
            dest = root/"sd"/"riivolution"
            dest.mkdir(parents=True)
            (dest/"other.xml").write_text("unrelated")
            install(archive,dest.parent,True)
            self.assertEqual(list(dest.iterdir()),[dest/"other.xml"])
            install(archive,dest.parent)
            old = dest/xml_name("RUUE01")
            old_contents = old.read_bytes()
            legacy = dest/"ACCF_Trainer_RUUE01.xml"
            old.rename(legacy)
            install(outputs[0][0],dest)
            backups = list((dest/"trainer_backup").rglob("*.bak"))
            self.assertEqual([p.read_bytes() for p in backups],[old_contents])
            self.assertEqual((dest/"other.xml").read_text(),"unrelated")
            self.assertTrue((dest/xml_name("RUUJ01_02")).is_file())
            self.assertTrue(old.is_file())
            self.assertFalse(legacy.exists())
