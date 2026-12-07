"""Build guarded trainer profiles from cf-decomp function boundaries and linked sections."""
import argparse
import re
from pathlib import Path

from native_seeds import CODE_SEEDS, DATA_SEEDS, HOOKS
from profiles import from_maps, load, offset, save, symbol_rows
from region import BGM_FIELDS, REGIONS, REL_ENTRIES, ROOT, require
from signatures import norm, u32


def checksum(words):
    value = 2166136261
    for word in words:
        value = ((value ^ word) * 16777619) & 0xffffffff
    return value


def linked_layout(bounds):
    sections = []
    position = 256
    # Split maps omit the padding after .init and the exception-index sentinel.
    order = ".init .text extab extabindex .ctors .dtors .rodata .data .sdata .sdata2".split()
    for slot, name in zip((0, 1, 7, 8, 9, 10, 11, 12, 13, 14), order):
        start, end = bounds[name]
        if name == ".init":
            end = bounds["extab"][0]
        elif name == "extabindex":
            end = bounds[".text"][0]
        size = (end - start + 31) & ~31
        sections.append([slot, position, start, size])
        position += size
    bss_end = (bounds[".sbss2"][1] + 31) & ~31
    return dict(sections=sections, size=position, bss_end=bss_end,
                stack=bss_end + 0x10000, arena=bss_end + 0x12000)


def function_index(rows):
    result = {}
    for name, section, address, size in rows:
        if section in (".text", ".init"):
            result.setdefault(name, []).append((address, size))
    return result


def derive(region, reference_dol, decomp):
    reference = load("RUUE01")
    import hashlib
    require(hashlib.sha1(reference_dol).hexdigest() == reference["sha1"], "Wrong signature reference")
    config = decomp / "config"
    original = config / "RUUE01_00"
    target = config / (region if "_" in region else region + "_00")
    profile = from_maps(region, decomp)
    del profile["unresolved"]
    profile.update(linked_layout(profile.pop("linked_ranges")))
    profile["base"] = (profile["arena"] + 4095) & ~4095
    profile["layout"] = reference["layout"].copy()
    addrs = profile["addresses"]
    for key, member in BGM_FIELDS.items():
        addrs[key] = addrs["TR_l_mgr__4dBgm"] + member
    rows = symbol_rows(original / "symbols.txt")
    src = function_index(rows)
    dst = function_index(symbol_rows(target / "symbols.txt"))

    def symbol(table, name):
        values = table.get(name, [])
        require(len(values) == 1, f"{region}: ambiguous or missing {name}")
        return values[0]

    def words(address, size):
        pos = offset(reference, address)
        return [u32(reference_dol, pos + delta) for delta in range(0, size, 4)]

    def owner(address):
        hits = [(name, start, size) for name, sec, start, size in rows
                if sec in (".init", ".text") and start <= address < start + size]
        require(len(hits) == 1, f"Ambiguous owner at {address:#x}")
        return hits[0]

    def hook_pattern(key):
        address = reference["addresses"][key]
        name, start, size = owner(address)
        dest, target_size = symbol(dst, name)
        code = list(map(norm, words(start, size)))
        index = (address - start) // 4
        for count in (8, 12, 16, 24, 32, 48, len(code)):
            count = min(count, len(code))
            first = max(0, min(index-count//2, len(code)-count))
            window = code[first:first+count]
            if sum(code[i:i+count] == window for i in range(len(code)-count+1)) == 1:
                return [dest, target_size // 4, count, index-first, checksum(window)]
        raise ValueError(f"{key}: ambiguous hook context in {name}")

    profile["hooks"] = {key: hook_pattern(key) for key in (*HOOKS, "TR_HOOK_ARENA_INIT")}
    profile["entry"] = symbol(dst, "__start")[0]
    profile["init_registers"], init_size = symbol(dst, "__init_registers")
    profile["init_words"] = init_size//4
    # Save-data copies and member accessors retain layout-bearing immediates.
    # Other native entries are checked with relocation-tolerant instruction windows.
    checks = []
    for key, address in CODE_SEEDS.items():
        if key not in addrs or key in HOOKS or key == "TR_getLanguage__Fv":
            continue
        name, start, size = owner(address)
        if address != start:
            continue
        dest, target_size = symbol(dst, name)
        count = min(size, target_size, 24) // 4
        checks.append([dest, count, 0, checksum(map(norm, words(start, count*4)))])
    for name in ("copy__14dPrivateData_cFPC14dPrivateData_c", "getPocketFlag__14dPrivateData_cCFi",
                 "isValid__13dPersonalID_cCFv", "copy__9dLandID_cFPC9dLandID_c"):
        start, size = symbol(src, name)
        dest, target_size = symbol(dst, name)
        require(size == target_size, f"{region}: {name} needs an ABI audit")
        code = words(start, size)
        checks.append([dest, len(code), 1, checksum(w & 0xfc000003 if w >> 26 == 18 else w for w in code)])
    # These methods access layout-dependent inventory, actor and audio fields.
    # Fingerprint their D-form member accesses independently of branch relocation.
    for name in ("getPocketMoney__14dPrivateData_cCFv", "setPocket__14dPrivateData_cFPCQ25dItem4Itemii",
                 "isMovingOut__9dAnimal_cFv", "findId__Q24dBgm7Queue_cFUl",
                 "getMemoryIdx__9dAnimal_cFPC13dPersonalID_c"):
        start, size = symbol(src,name)
        dest, target_size = symbol(dst,name)
        accesses = [w for w in words(start,size) if 32 <= w >> 26 <= 55 and (w >> 16 & 31) not in (0,1,2,13)]
        require(accesses, f"{name}: no member access evidence")
        checks.append([dest, target_size//4, 2, checksum(accesses)])
    # getLanguage has a different switch in each market. Its neighboring
    # getRegion leaf returns the compile-time console region documented in d_region.cpp.
    region_fn, size = symbol(dst, "getRegion__Fv")
    require(size == 8, "Unexpected getRegion ABI")
    region_value = {"J": 0, "E": 1, "P": 2, "K": 3}[region[3]]
    checks.append([region_fn, 2, 1, checksum((0x38600000 + region_value, 0x4e800020))])
    profile["checks"] = checks
    modules = re.findall(r"^- object: files/rels/(\w+)\.rel", (target/"config.yml").read_text(), re.M)
    for group, (name, entries) in REL_ENTRIES.items():
        module = Path(name).stem
        splits = (target/module/"splits.txt").read_text()
        bounds = re.findall(r"^\s*\.text\s+start:0x\w+ end:0x(\w+)", splits, re.M)
        require(bounds and modules.count(module) == 1, f"{module}: missing map")
        addrs[f"REL_{group}_TEXT_SIZE"] = max(int(v,16) for v in bounds)
        addrs[f"REL_{group}_MODULE"] = modules.index(module)+1
        require(all(f"REL_{group}_{key}" in addrs for key in entries), f"{module}: missing entry")
        if group == "PLAYER":
            table = [(sec, addr) for label, sec, addr, size in symbol_rows(target/module/"symbols.txt")
                     if label == "sStateProcs__11dAcPlayer_c" and size >= 108]
            require(len(table) == 1, "Player action table ambiguous")
            sections = re.findall(r"^\s*(\S+)\s+type:\w+ align:", splits, re.M)
            addrs["REL_PLAYER_ACTION_SECTION"] = sections.index(table[0][0])+1
            addrs["REL_PLAYER_ACTION_TABLE"] = table[0][1]
    require(set(DATA_SEEDS) <= addrs.keys(), "Missing global bindings")
    return profile


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--region", required=True, choices=REGIONS)
    parser.add_argument("--reference-dol", required=True, type=Path)
    parser.add_argument("--cf-decomp", type=Path, default=ROOT/"cf-decomp")
    args = parser.parse_args()
    save(derive(args.region, args.reference_dol.read_bytes(), args.cf_decomp))
