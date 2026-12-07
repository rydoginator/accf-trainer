from pathlib import Path
import sys, re
rooms = ['Town outdoors']
for i in range(1,5):
    rooms += [f'Player house {i} - main floor', f'Player house {i} - upstairs', f'Player house {i} - basement', f'Player house {i} - attic']
rooms += [f'Villager house slot {i}' for i in range(10)]
rooms += ['Town hall','Town gate','Town gate (online)','Museum lobby','Museum fish exhibit','Museum insect exhibit','Museum fossil room 1','Museum fossil room 2','Museum painting room 1','Museum painting room 2','The Roost','Observatory','Nooks Cranny','Nook n Go','Nookway','Nookingtons ground floor','Nookingtons upstairs','Able Sisters','City outdoors','Redds shop','Shampoodle','Katrinas fortune shop','GracieGrace','HRA lobby','HRA model room','Marquee lobby','Marquee stage','Auction house','Resetti surveillance center','Title demo','Save demo','Load demo','Player selection','Bus player creation','Bus to city','Bus to town','Gate connecting','Gate disconnecting','Gate connection failure','Debug check field','Sample room']
assert len(rooms) == 0x44
# Native scene identifiers copied from the scene enumeration; no ROM assets.
ids=['FIELD']+[f'RM_HS{i}_{f}' for i in range(4) for f in ('F1','F2','BM','LOFT')]+[f'RM_NPC{i}' for i in range(10)]+['RM_OFFICE','RM_CHKP','RM_CHKP_NET','RM_MM_ENT','RM_MM_FISH','RM_MM_INS','RM_MM_FOSSIL0','RM_MM_FOSSIL1','RM_MM_PIC0','RM_MM_PIC1','RM_MM_CAFE','RM_MM_ASTRO','RM_SHOP0','RM_SHOP1','RM_SHOP2','RM_SHOP3_F1','RM_SHOP3_F2','RM_TAILOR','TOWN','RM_BROKER','RM_BARBER','RM_FORTUNE','RM_GRACE','RM_HAPPY_ENT','RM_HAPPY_MDL','RM_THEATER_ENT','RM_THEATER_SHOW','RM_AUCTION','RM_RESET','DM_TITLE','DM_SAVE','DM_LOAD','DM_PL_SEL','DM_BUS_PL_CRT','DM_BUS_TO_TOWN','DM_BUS_TO_LAND','DM_CHKP_CNNCT','DM_CHKP_DCNNCT','DM_CHKP_MISS','CHECK_FIELD','RM_SAMPLE']
assert len(ids) == len(rooms)
if len(sys.argv)>1:
    s = Path(sys.argv[1]).read_text()
    found = {k: int(v, 16) for (k, v) in re.findall(r'SCENE_(\w+)\s*=\s*0x([\da-fA-F]+)', s)}
    assert all((found[k] == i for (i, k) in enumerate(ids)))
(Path(__file__).resolve().parent / 'src' / 'rooms.h').write_text('static const char *const rooms[68] = {\n' + ''.join(('    "' + r + '",\n' for r in rooms)) + '};\n')
with open('ROOM_IDS.md','w') as f:
    f.write('# ACCF scene reference (RUUE01 Rev 0)\n\nIDs are hexadecimal. House slots are zero-based for villagers, one-based in the friendly player-house labels. Names are descriptive; native identifiers are authoritative. Room IDs are not actor profile IDs.\n\n| ID | Location | Native enum | Trainer warp |\n|---|---|---|---|\n')
    for i,(r,n) in enumerate(zip(rooms,ids)):
        mode = 'Experimental' if i <= 0x37 and i != 0x1d else 'Blocked'
        f.write(f'| `0x{i:02X}` | {r} | `SCENE_{n}` | {mode} |\n')
    f.write('\n`0x44` through `0x4B` are not rooms: building exit, changed building exit, player houses 0–3 exit, gate exit, and no pending change/return exit, respectively. They are never accepted as warp targets.\n\nDirect warps use native default spawn data, but can bypass story/setup requirements. House floors may not exist yet; shop upgrades and model rooms may not have valid saved data. The Marquee stage and Resetti room may depend on event state. Save first and test with a backup. Debug and demo scenes are listed for inspection, not enabled as destinations.\n\nSource: cf-decomp `include/game/game/d_scene.hpp` and `src/dol/game/d_scene.cpp`.\n')
