"""Optional execution of the packaged PowerPC startup guard on a reference DOL."""
import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from xml.etree import ElementTree

from build import build, dol_sections
from map_profiles import derive
from profiles import load, validate
from region import ROOT
from native_seeds import HOOKS
from signatures import u32

try:
    import unicorn
except ImportError:
    unicorn = None


def replay_boot(profile, original, package, corrupt=None):
    from unicorn import ppc_const
    memory = unicorn.Uc(unicorn.UC_ARCH_PPC, unicorn.UC_MODE_PPC32 | unicorn.UC_MODE_BIG_ENDIAN)
    memory.mem_map(0x80000000, 0x1800000)
    patched = bytearray(original)
    riiv = package / "riivolution"
    xml = ElementTree.parse(next(riiv.glob("*.xml")))
    for element in xml.findall("./patch/file"):
        pos = int(element.get("offset"), 0)
        data = (riiv / element.get("external")).read_bytes()
        patched[pos:pos+len(data)] = data
    for _, pos, address, size in dol_sections(patched):
        memory.mem_write(address, bytes(patched[pos:pos+size]))
    if corrupt:
        memory.mem_write(corrupt, bytes(4))
    before = [bytes(memory.mem_read(address, size)) for slot,_,address,size in profile["sections"] if slot<7]
    memory.emu_start(u32(patched,0xe0), profile["entry"], count=2000000)
    if memory.reg_read(ppc_const.UC_PPC_REG_PC) != profile["entry"]:
        raise AssertionError("Bootstrap did not transfer control to native entry")
    changed = set()
    for data, (_, _, address, size) in zip(before, [s for s in profile["sections"] if s[0]<7]):
        after = bytes(memory.mem_read(address, size))
        changed.update(address+i for i in range(0,size,4) if data[i:i+4] != after[i:i+4])
    return changed


class Bootstrap(unittest.TestCase):
    @unittest.skipUnless(unicorn and os.environ.get("ACCF_REFERENCE_DOL"), "Needs Unicorn and a reference DOL")
    def test_packaged_guard(self):
        from build import find_tool
        baseline = Path(os.environ["ACCF_REFERENCE_DOL"]).read_bytes()
        region = os.environ.get("ACCF_BOOT_REGION", "RUUE01")
        original = Path(os.environ.get("ACCF_BOOT_DOL", os.environ["ACCF_REFERENCE_DOL"])).read_bytes()
        profile = validate(derive(region, baseline, ROOT/"cf-decomp"), region)
        verified = load(region)
        with tempfile.TemporaryDirectory() as folder:
            args = SimpleNamespace(output=Path(folder), public=True, build_id="testboot",
                                   clang=find_tool("clang"), ld=find_tool("ld.lld"),
                                   objcopy=find_tool("llvm-objcopy"), readelf=find_tool("llvm-readelf"))
            package, _ = build(region, profile, args, original)
            sites = {verified["addresses"][k] for k in (*HOOKS, "TR_HOOK_ARENA_INIT")}
            self.assertEqual(replay_boot(profile, original, package), sites)
            self.assertEqual(replay_boot(profile, original, package, verified["addresses"]["TR_HOOK_HOME_0"]), set())
