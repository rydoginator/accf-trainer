"""Regional patch metadata shared by the package builder and discovery tools."""
import hashlib
import json
from pathlib import Path

from region import ROOT, REGIONS, resolve, require, rel_bytes, REL_ENTRIES, branch
from native_seeds import HOOKS, CODE_SEEDS, DATA_SEEDS, CONTINUATIONS
from signatures import u32

DIRECTORY = ROOT / "src" / "regions"


def discover(region, dol_path, rels, decomp):
    config = decomp / "config" / (region if "_" in region else region + "_00")
    hashes = {Path(path).name: digest for digest, path in
              (line.split() for line in (config / "build.sha1").read_text().splitlines() if line.strip())}
    dol = dol_path.read_bytes()
    digest = hashlib.sha1(dol).hexdigest()
    reference_dump = region == "RUUE01" and digest == "9f00ec6959f407799fe0f6702c8e0dce1307c024"
    require(reference_dump or digest == hashes["main.dol"], f"{region}: DOL hash mismatch")
    for name, _ in REL_ENTRIES.values():
        require(hashlib.sha1(rel_bytes(rels, name)).hexdigest() == hashes[name], f"{region}: {name} hash mismatch")
    addresses, stack = resolve(dol, rels, region, experimental=True)
    sections = [[i, u32(dol, i*4), u32(dol, 0x48+i*4), u32(dol, 0x90+i*4)]
                for i in range(18) if u32(dol, 0x90+i*4)]
    profile = dict(region=region, sha1=digest, size=len(dol), sections=sections,
                   bss_end=u32(dol, 0xd8)+u32(dol, 0xdc), stack=stack,
                   base=0x80800000, addresses=addresses)
    profile["original"] = {key: u32(dol, offset(profile, addresses[key]))
                           for key in (*HOOKS, "TR_HOOK_ARENA_INIT")}
    # dPrivateData_c::copy passes the native record size as memcpy's third argument.
    rows = symbol_rows(config / "symbols.txt")
    copies = [address for name, section, address, size in rows
              if name == "copy__14dPrivateData_cFPC14dPrivateData_c" and section == ".text" and size == 12]
    require(len(copies) == 1, "Player record copy routine missing")
    pos = offset(profile, copies[0])
    hi, lo = u32(dol, pos), u32(dol, pos+4)
    require(hi >> 16 == 0x3ca0 and lo >> 16 == 0x38a5, "Unknown player copy ABI")
    stride = ((hi & 65535) << 16) + ((lo & 65535) ^ 32768) - 32768
    require(stride == 0x86c0, "Player layout changed; audit fields before packaging")
    require(region in ("RUUE01", "RUUE01_01", "RUUP01"), "Save and menu ABI review outstanding")
    profile["layout"] = {"TR_PLAYER_SIZE": stride, "TR_PLAYER_BELLS": 0x1134,
                         "TR_PLAYER_ID": 0x7ec2, "TR_PLAYER_NAME": 0x7eda,
                         "TR_PLAYER_POCKETS": 0x7f22, "TR_TOWN_ID": 0x683fe,
                         "TR_TOWN_SIZE": 0x735e0}
    profile["rel_sha1"] = {name: hashes[name] for name, _ in REL_ENTRIES.values()}
    validate(profile, region)
    return profile


def offset(profile, address):
    matches = [pos+address-start for slot, pos, start, size in profile["sections"]
               if slot < 7 and start <= address <= start+size-4 and address % 4 == 0]
    require(len(matches) == 1, f"Unmapped code address {address:08x}")
    return matches[0]


def validate(profile, region):
    require(profile["region"] == region and region in REGIONS, "Profile selector mismatch")
    if "unresolved" in profile:
        raise ValueError(", ".join(profile["unresolved"]))
    addresses = profile["addresses"]
    required = set(CODE_SEEDS) | set(DATA_SEEDS)
    for group, (_, entries) in REL_ENTRIES.items():
        required.update(f"REL_{group}_{key}" for key in (*entries, "MODULE", "TEXT_SIZE"))
    required.update(("REL_PLAYER_ACTION_SECTION", "REL_PLAYER_ACTION_TABLE"))
    if "hooks" in profile:
        # Interior sites are located in the loaded executable at boot.
        required -= set(profile["hooks"]) - set(CONTINUATIONS.values())
        required -= {"TR_SDK_STACK_SETUP", "TR_SDK_ARENA_SETUP"}
        require(set(profile["hooks"]) == set(HOOKS) | {"TR_HOOK_ARENA_INIT"}, "Missing hook search")
        require(len(profile["checks"]) > 0, "Missing bootstrap checks")
        for start, total, count, index, digest in profile["hooks"].values():
            require(0 < count <= total and 0 <= index < count, "Invalid hook search range")
            offset(profile,start)
            offset(profile,start + 4*(total-1))
        for start, count, mode, digest in profile["checks"]:
            require(count > 0 and mode in (0,1,2), "Invalid native entry check")
            offset(profile,start)
            offset(profile,start + 4*(count-1))
        offset(profile,profile["entry"])
        offset(profile,profile["init_registers"] + 4*(profile["init_words"]-1))
    require(required <= addresses.keys(), "Incomplete native address table")
    for group, (_, entries) in REL_ENTRIES.items():
        size = addresses[f"REL_{group}_TEXT_SIZE"]
        require(size > 0 and addresses[f"REL_{group}_MODULE"] > 0, f"{group}: invalid module")
        for key in entries:
            pos = addresses[f"REL_{group}_{key}"]
            require(pos % 4 == 0 and 0 <= pos <= size-4, f"{group}: invalid REL offset")
    require(0 < addresses["REL_PLAYER_ACTION_SECTION"] < 32 and
            addresses["REL_PLAYER_ACTION_TABLE"] % 4 == 0, "Invalid player action table")
    layout = profile["layout"]
    require(0 <= layout["TR_PLAYER_ID"] <= layout["TR_PLAYER_SIZE"]-44 and
            layout["TR_PLAYER_NAME"] == layout["TR_PLAYER_ID"]+0x18 and
            0 <= layout["TR_PLAYER_BELLS"] <= layout["TR_PLAYER_SIZE"]-4 and
            0 <= layout["TR_PLAYER_POCKETS"] <= layout["TR_PLAYER_SIZE"]-30 and
            0 <= layout["TR_TOWN_ID"] <= layout["TR_TOWN_SIZE"]-22, "Invalid save layout")
    for key in CODE_SEEDS.keys() & addresses.keys():
        offset(profile, addresses[key])
    if "hooks" not in profile:
        for key, (original, _, link, target) in HOOKS.items():
            expected = branch(addresses[key], addresses[target], link) if target else original
            require(profile["original"][key] == expected, f"{key}: displaced instruction mismatch")
        require(profile["original"]["TR_HOOK_ARENA_INIT"] == branch(addresses["TR_HOOK_ARENA_INIT"], addresses["TR_OSSetMEM1ArenaLo"], 1), "Arena hook mismatch")
    sections = profile["sections"]
    require(len({s[0] for s in sections}) == len(sections), "Duplicate section")
    for i, pos, va, size in sections:
        require(0 <= i < 18 and 0x100 <= pos and size > 0 and pos+size <= profile["size"] and
                0x80004000 <= va < va+size <= 0x81800000, "Invalid DOL section")
        for j, other, start, length in sections:
            if j < i:
                require((other+length <= pos or pos+size <= other) and
                        (start+length <= va or va+size <= start), "Overlapping DOL sections")
    require(profile["size"] % 32 == 0 and profile["base"] % 4096 == 0 and
            profile["base"] > profile["stack"] and profile["base"] >= profile["bss_end"], "Invalid payload placement")
    return profile


def load(region):
    return validate(json.loads((DIRECTORY / (region + ".json")).read_text()), region)


def save(profile):
    DIRECTORY.mkdir(exist_ok=True)
    (DIRECTORY / (profile["region"] + ".json")).write_text(json.dumps(profile, indent=2, sort_keys=True) + "\n")


def symbol_rows(path):
    import re
    return [(name, section, int(address, 16), int(size, 16)) for name, section, address, size in
            re.findall(r"^(\S+) = (\S+):0x(\w+); // .*?\bsize:0x(\w+)\b", path.read_text(encoding="utf8"), re.M)]


def mapped_entries(source, target, keys):
    # Only symbol starts transfer directly. Interior hook instructions need their own evidence.
    from collections import defaultdict
    original = defaultdict(set)
    regional = defaultdict(set)
    for name, section, address, size in symbol_rows(source):
        if size:
            original[address].add((section, name))
    for name, section, address, size in symbol_rows(target):
        if size:
            regional[section, name].add(address)
    resolved = {}
    for key, address in keys.items():
        hits = set().union(*(regional[symbol] for symbol in original[address]))
        if len(hits) == 1:
            resolved[key] = hits.pop()
    return resolved


def from_maps(region, decomp):
    import re
    config = decomp / "config"
    reference = config / "RUUE01_00"
    target = config / (region if "_" in region else region + "_00")
    hashes = dict((Path(path).name, digest) for digest, path in
                  (line.split() for line in (target / "build.sha1").read_text().splitlines() if line.strip()))
    digest = re.search(r"^hash: (\w+)$", (target / "config.yml").read_text(), re.M).group(1)
    require(digest == hashes["main.dol"], "Inconsistent cf-decomp hashes")
    bindings = mapped_entries(reference / "symbols.txt", target / "symbols.txt", CODE_SEEDS | DATA_SEEDS)
    for group, (filename, entries) in REL_ENTRIES.items():
        module = Path(filename).stem
        names = mapped_entries(reference / module / "symbols.txt", target / module / "symbols.txt", entries)
        bindings.update({f"REL_{group}_{name}": value for name, value in names.items()})
    bounds = {}
    for section, lo, hi in re.findall(r"^\s*(\S+)\s+start:0x(\w+) end:0x(\w+)", (target/"splits.txt").read_text(), re.M):
        lo, hi = int(lo, 16), int(hi, 16)
        a, b = bounds.get(section, (lo, hi))
        bounds[section] = [min(a, lo), max(b, hi)]
    return dict(region=region, sha1=digest, addresses=bindings, linked_ranges=bounds,
                rel_sha1={name:hashes[name] for name,_ in REL_ENTRIES.values()},
                unresolved=["Internal hook instructions and arena setup require binary matching",
                            "Player action table needs native REL relocations",
                            "Native save and menu ABI requires revision-specific confirmation"])


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Discover a trainer profile from original binaries")
    parser.add_argument("--region", choices=REGIONS, required=True)
    parser.add_argument("--cf-decomp", type=Path, default=ROOT / "cf-decomp")
    parser.add_argument("--dol", type=Path, required=True)
    parser.add_argument("--rels", type=Path, required=True)
    args = parser.parse_args()
    save(discover(args.region, args.dol, args.rels, args.cf_decomp))
