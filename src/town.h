#include "fg_names.h"
/* Save-backed editor. Offsets from RUUE01_00 dSaveTown_c and its members.
 * No retained save pointers across frames, no direct NAND writes. */
static int acre_x = 1, acre_z = 1, tile_x, tile_z, town_flag_page, villager_page, villager_slot, shop_kind,
           shop_page, shop_slot, auction_page, museum_kind, museum_page, turnip_page;
static int edit_page, edit_row;
static const int museum_sizes[] = {58, 64, 64, 23};
static const u32 museum_offsets[] = {0, 0x1e, 0x3f, 0x60};
static const int museum_first[] = {0x917, 0x1d2, 0x192, 0x951};
static const char *museum_names[] = {"FOSSILS", "FISH", "INSECTS", "PAINTINGS"};
static const char *shop_names[] = {"NOOK'S",      "ABLE SISTERS",         "CRAZY REDD",
                                   "GRACIEGRACE", "JOAN / TURNIP MARKET", "OTHER SHOPS / SERVICES"};
static const int shop_sizes[] = {36, 14, 3, 23};
static const u32 shop_offsets[] = {0x4448, 0x4400, 0x450c, 0x4520};
/* Native resetCreate() changes DONE (8) back to FIELD_DONE (5).
 * Existing towns can retain step 5 indefinitely. Require a valid loaded save
 * header, not a new-town creation step of exactly 8. */
static const char *town_block_reason;
static int town_field_ready(u8 step) {
    return step == 5 || step == 8;
}
static u8 *town_data(void) {
    town_block_reason = 0;
    if (loading()) {
        town_block_reason = "SCENE LOADING";
        return 0;
    }
    if (saving()) {
        town_block_reason = "SAVE IN PROGRESS";
        return 0;
    }
    if (!local_session()) {
        town_block_reason = "NETWORK SESSION ACTIVE";
        return 0;
    }
    u8 *t = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(t, TR_TOWN_SIZE)) {
        town_block_reason = "SAVE BUFFER NOT AVAILABLE";
        return 0;
    }
    if (!FN(TR_isHeaderVersionOK__11dSaveTown_cFv, int (*)(void *))(t) ||
        !FN(TR_isHeaderState2__11dSaveTown_cFv, int (*)(void *))(t)) {
        town_block_reason = "TOWN SAVE NOT INITIALIZED";
        return 0;
    }
    if (!town_field_ready(B(t, 0x68414 + 0x51a2))) {
        town_block_reason = "TOWN FIELD INITIALIZING";
        return 0;
    }
    return t;
}
static u8 *town_animal(u8 *t) {
    u8 *v = t + 0x21b20 + villager_slot * 0x3040;
    return FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(v + 0x224c) ? v : 0;
}
static u8 *animal_at(u8 *t, int i) {
    u8 *v = t + 0x21b20 + i * 0x3040;
    return FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(v + 0x224c) ? v : 0;
}
static int vr_ascii_name(char *out, const u16 *name);
static void animal_name(int r, u8 *v) {
    if (!v) { add(r, "EMPTY"); return; }
    char name[9];
    const u16 *(*native_name)(void *,int) = FN(TR_getName__16dAnmPersonalID_cFi, const u16 *(*)(void *,int));
    int lang = FN(TR_getLanguage__Fv, int (*)(void))();
    if (!vr_ascii_name(name, native_name(v + 0x224c, lang)))
        vr_ascii_name(name, native_name(v + 0x224c, 1));
    add(r, name[0] ? name : "RESIDENT");
}
#include "villager_replace.h"
static u8 *friend_record(u8 *v) {
    u8 *p = priv();
    if (!p || !v) {
        return 0;
    }
    int i = FN(TR_getMemoryIdx__9dAnimal_cFPC13dPersonalID_c, int (*)(void *, void *))(v, p + TR_PLAYER_ID);
    return i >= 0 && i < 16 ? v + 0x2324 + i * 0x8c : 0;
}
static void item_label(int r, u16 id) {
    hex(r, id, 4);
    if (id < 0xe5 && fg_names[id]) {
        add(r, " ");
        add(r, fg_names[id]);
        return;
    }
    if (id == 0xfff1) {
        add(r, " EMPTY");
        return;
    }
    u8 *b = bank();
    if (!b || id < 0x9000 || id >= 0xd000) {
        return;
    }
    u16 idx = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    if (idx >= 0xb15) {
        return;
    }
    u8 *q = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx);
    if (!is_item(q)) {
        return;
    }
    char n[18];
    name_ascii(n, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(q));
    add(r, " ");
    add(r, n);
}
static int valid_item(u32 id) {
    if (id == 0xfff1) {
        return 1;
    }
    u8 *b = bank();
    if (!b || id < 0x9000 || id >= 0xd000 || (id & 3)) {
        return 0;
    }
    u16 i = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    u8 *q = i < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, i) : 0;
    return is_item(q) && id == 0x9000u + ((u32)H(q, 8) << 2);
}
static void ground_search(const char *q) {
    search_filtered(q, 0, 1);
    u32 exact = 0;
    int has_hex = item_hex_query(q, &exact);
    for (int i = 0; i < 0xe5; i++) {
        const char *n = fg_names[i];
        if (n) {
            item_result(i, n, has_hex && exact == (u32)i ? 2000 : explicit_hex(q) ? -1 : rank(q, n));
        }
    }
}
static int edit_item_category(void) {
    if (edit_page == TOWN_INFO) {
        return 256;
    }
    if (edit_page == TOWN_RESIDENT && edit_row >= 2 && edit_row <= 4) {
        return edit_row == 2 ? 4 : edit_row == 3 ? 1 : 2;
    }
    return 0;
}
static const char *edit_item_title(void) {
    if (edit_page == PLAYER_INVENTORY) {
        return "POCKET ITEM";
    }
    if (edit_page == PLAYER_CLOSET) {
        return "CLOSET ITEM";
    }
    if (edit_page == TOWN_TILE) {
        return "GROUND ITEM / FIELD OBJECT";
    }
    if (edit_page == TOWN_INFO) {
        return "NATIVE FRUIT";
    }
    if (edit_page == TOWN_RESIDENT) {
        return edit_row == 2   ? "VILLAGER CLOTHING"
               : edit_row == 3 ? "VILLAGER WALLPAPER"
               : edit_row == 4 ? "VILLAGER FLOORING"
                               : "VILLAGER HELD ITEM";
    }
    return "SHOP STOCK ITEM";
}
static void edit_item_keyboard(int page, int row) {
    edit_page = page;
    edit_row = row;
    keyboard(6);
}
static void edit_item_search(const char *s) {
    if (edit_page == TOWN_TILE) {
        ground_search(s);
        set_screen(GROUND_SEARCH);
    } else {
        int cat = edit_item_category();
        search_filtered(s, cat, !cat);
        set_screen(SHOP_SEARCH);
    }
}
static int extra_submit(const char *s);
static void edit_item_commit(void) {
    int j = item_page * 7 + cursor;
    int k = edit_page, r = edit_row;
    if (j < 0 || j >= result_count) {
        set_screen(k);
        cursor = r;
        return;
    }
    u16 v = results[j].id;
    if (k == PLAYER_INVENTORY || k == PLAYER_CLOSET) {
        if (storage_commit(k, r, v)) {
            set_screen(k);
            cursor = r;
        } else {
            status("ITEM REJECTED / PROTECTED SLOT");
            notice(k);
        }
        return;
    }
    char code[5];
    for (int i = 3; i >= 0; i--) {
        code[i] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    code[4] = 0;
    if (!extra_submit(code)) {
        status("ITEM REJECTED - CHECK TYPE OR SCENE");
        notice(k);
    }
}
static int jump_current_tile(void) {
    u8 *a = active_player();
    if (scene() != 0 || !ready(a)) {
        return 0;
    }
    Vec pos = POS(a);
    if (!finite(pos.x) || !finite(pos.z) || pos.x < 0 || pos.z < 0 || pos.x >= 3584 || pos.z >= 3584) {
        return 0;
    }
    int bx, bz, ux, uz;
    FN(TR_posToBlockUnit__9dFdBase_cFPiPiPiPiPCQ34nw4r4math4VEC3,
       void (*)(int *, int *, int *, int *, const Vec *))(&bx, &bz, &ux, &uz, &pos);
    if (bx < 1 || bx > 5 || bz < 1 || bz > 5) {
        return 0;
    }
    acre_x = bx;
    acre_z = bz;
    tile_x = ux;
    tile_z = uz;
    return 1;
}
static void museum_item_label(int r, int i) {
    u8 *b = bank();
    if (!b) {
        return;
    }
    u8 *q =
        FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, museum_first[museum_kind] + i);
    if (is_item(q)) {
        item_label(r, 0x9000 + (H(q, 8) << 2));
    }
}
static int donor(u8 *t, int k, int i) {
    return (B(t, 0x7352a + museum_offsets[k] + (i >> 1)) >> ((i & 1) * 4)) & 15;
}
static void set_donor(u8 *t, int k, int i, int d) {
    u8 *p = t + 0x7352a + museum_offsets[k] + (i >> 1);
    int sh = (i & 1) * 4;
    *p = (*p & ~(15 << sh)) | (d << sh);
}
static void museum_timestamp(u8 *t) {
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < museum_sizes[k]; i++) {
            if (!donor(t, k, i)) {
                FN(TR_reset__12dTimeStamp_cFv, void (*)(void *))(t + 0x7352a + 0x6c);
                return;
            }
        }
    }
    if (FN(TR_isNone__12dTimeStamp_cFv, int (*)(void *))(t + 0x7352a + 0x6c)) {
        FN(TR_setNow__12dTimeStamp_cFv, void (*)(void *))(t + 0x7352a + 0x6c);
    }
}
static int fill_donor(void) {
    return priv() ? target_slot + 1 : 5;
}
static u8 *stock(u8 *t, int i) {
    return t + 0x5ec80 + shop_offsets[shop_kind] + i * 4;
}
static u8 *field(u8 *t) {
    return t + 0x68414;
}
static int unit_idx(void) {
    return tile_z * 16 + tile_x;
}
static int block_idx(void) {
    return (acre_z - 1) * 5 + acre_x - 1;
}
static int interior_acre(void) {
    return acre_x >= 1 && acre_x <= 5 && acre_z >= 1 && acre_z <= 5;
}
static u16 *unit_item(u8 *t) {
    return (u16 *)(field(t) + 0x62 + block_idx() * 0x200 + unit_idx() * 2);
}
static u8 *unit_grass(u8 *t) {
    return field(t) + 0x38a2 + block_idx() * 0x100 + unit_idx();
}
static u8 *unit_flags(u8 *t, int water) {
    return field(t) + (water ? 0x3582 : 0x3262) + block_idx() * 0x20 + tile_z * 2;
}
static const char *town_flag_name(int i) {
    switch (i) {
    case 1:
        return "TURNIPS SPOILED";
    case 7:
        return "BUILD WINDMILL";
    case 8:
        return "BUILD LIGHTHOUSE";
    case 9:
        return "BUILD FOUNTAIN";
    case 10:
        return "PUBLIC WORKS FUNDED";
    case 11:
        return "PUBLIC WORKS VOTE";
    case 12:
        return "LIGHTHOUSE BUILT";
    case 13:
        return "WINDMILL BUILT";
    case 26:
        return "FLAG6 BACKUP";
    case 31:
        return "BUS NET EVENT DONE";
    default:
        return "UNNAMED";
    }
}
static int extra_count(void) {
    if (!town_data()) {
        return 1;
    }
    switch (screen) {
    case TOWN:
        return 7;
    case TOWN_GRID_START:
        return 2;
    case TOWN_ACRES:
        return 7;
    case TOWN_GRID:
        return 7;
    case TOWN_TILE:
        return 7;
    case GROUND_ITEM:
        return 2;
    case TOWN_FLAGS:
        return min(7, 64 - town_flag_page * 7);
    case TOWN_VILLAGERS:
        return min(7, 10 - villager_page * 7);
    case TOWN_RESIDENT:
        return 7;
    case TOWN_RESIDENT_ACTIONS:
        return 6;
    case TOWN_VILLAGER_PROPERTIES:
        return 5;
    case TOWN_RESTORE_LIST:
        return 1 + max(0, min(6, vr_file_count - vr_file_page * 6));
    case TOWN_VILLAGER_CONFIRM:
    case TOWN_REPLACE_CONFIRM:
        return 2;
    case TOWN_REPLACE_LIST:
        return 1 + max(0, min(6, replace_count - replace_page * 6));
    case TOWN_INFO:
        return 7;
    case SHOPS:
        return 7;
    case NOOK_MENU:
        return 4;
    case SHOP_AUCTION:
        return min(7, 9 - auction_page * 7);
    case SHOP_STOCK:
        return min(7, shop_sizes[shop_kind] - shop_page * 7);
    case SHOP_SLOT:
        return 2;
    case SHOP_TURNIPS:
        return min(7, 15 - turnip_page * 7);
    case SHOP_SERVICES:
        return 4;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        return max(1, min(7, result_count - item_page * 7));
    case MUSEUM:
        return 4;
    case MUSEUM_SECTION:
        return 7;
    case MUSEUM_ITEMS:
        return min(7, museum_sizes[museum_kind] - museum_page * 7);
    default:
        return 1;
    }
}
static void extra_render(void) {
    u8 *t = town_data();
    if (!t) {
        line(0, town_block_reason ? town_block_reason : "TOWN DATA UNAVAILABLE");
        line(1, "BACK");
        return;
    }
    int i, j;
    u8 *p;
    switch (screen) {
    case TOWN:
        line(0, "TOWN SAVE EDITOR");
        line(1, "TOWN GRID / ACRES / GROUND TILES");
        line(2, "VILLAGERS");
        line(3, "TOWN FLAGS (64)");
        line(4, "TOWN FUND / PUBLIC WORKS / SETTINGS");
        line(5, "SHOPS");
        line(6, "MUSEUM");
        line(7, "EDIT TOWN NAME");
        break;
    case TOWN_GRID_START:
        line(0, "TOWN GRID / SELECT START");
        line(1, "LOAD CURRENT POSITION");
        line(2, "CHOOSE GRID / ACRES");
        break;
    case TOWN_ACRES:
        line(0, "TOWN ACRE MAP / HEX TYPE");
        for (i = 0; i < 7; i++) {
            line(i + 1, "Z");
            dec(i + 1, i);
            add(i + 1, "  ");
            for (j = 0; j < 7; j++) {
                add(i + 1, j == acre_x ? "[" : " ");
                hex(i + 1, H(field(t), (i * 7 + j) * 2) >> 1, 2);
                add(i + 1, j == acre_x ? "]" : " ");
            }
        }
        line(8, "UP/DOWN ROW   LEFT/RIGHT COLUMN   A EDIT ACRE");
        break;
    case TOWN_GRID:
        line(0, "7 X 7 ACRE GRID - SELECT X/Z");
        line(1, "ACRE X ");
        dec(1, acre_x);
        line(2, "ACRE Z ");
        dec(2, acre_z);
        line(3, "ACRE TYPE 0x");
        hex(3, H(field(t), (acre_z * 7 + acre_x) * 2) >> 1, 2);
        line(4, "ACRE FLAG ");
        dec(4, H(field(t), (acre_z * 7 + acre_x) * 2) & 1);
        line(5, "EDIT 16 X 16 GROUND TILES");
        line(6, "RELOAD CURRENT SCENE");
        line(7, scene() == 0 && ready(active_player()) ? "LOAD CURRENT POSITION"
                                                       : "CURRENT POSITION UNAVAILABLE");
        line(8, "LEFT/RIGHT COORDINATE   A EDIT   OUTDOORS ONLY");
        break;
    case TOWN_TILE:
        line(0, "ACRE ");
        dec(0, acre_x);
        add(0, ",");
        dec(0, acre_z);
        line(1, "TILE X ");
        dec(1, tile_x);
        line(2, "TILE Z ");
        dec(2, tile_z);
        line(3, "GROUND ITEM 0x");
        item_label(3, *unit_item(t));
        line(4, "GRASS WEAR ");
        dec(4, *unit_grass(t));
        line(5, "BURIED ");
        dec(5, !!(H(unit_flags(t, 0), 0) & (1u << tile_x)));
        line(6, "WATERED ");
        dec(6, !!(H(unit_flags(t, 1), 0) & (1u << tile_x)));
        line(7, scene() == 0 && ready(active_player()) ? "LOAD CURRENT POSITION"
                                                       : "CURRENT POSITION UNAVAILABLE");
        line(8, "A EDIT / TOGGLE   LEFT/RIGHT COORDINATE");
        break;
    case GROUND_ITEM:
        line(0, "GROUND ITEM 0x");
        item_label(0, *unit_item(t));
        line(1, "SEARCH NAME OR HEX ID");
        line(2, "SEARCH FIELD OBJECTS");
        break;
    case TOWN_FLAGS:
        line(0, "TOWN FLAGS / PAGE ");
        dec(0, town_flag_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = town_flag_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, j, 2);
            add(i + 1, " ");
            add(i + 1, town_flag_name(j));
            add(i + 1, FN(TR_isFlag__11dSaveTown_cCFi, int (*)(void *, int))(t, j) ? " [ON]" : " [OFF]");
        }
        line(8, "A TOGGLE   LEFT/RIGHT PAGE");
        break;
    case TOWN_VILLAGERS:
        line(0, "VILLAGERS / PAGE ");
        dec(0, villager_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = villager_page * 7 + i;
            line(i + 1, "SLOT ");
            dec(i + 1, j);
            add(i + 1, " ");
            animal_name(i + 1, animal_at(t, j));
        }
        line(8, "A INSPECT   LEFT/RIGHT PAGE");
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        line(0, "VILLAGER ");
        animal_name(0, p);
        if (!p) {
            break;
        }
        line(1, "FRIENDSHIP WITH EDIT TARGET ");
        {
            u8 *m = friend_record(p);
            if (m) {
                number(1, (float)(signed char)B(m, 0x88));
            } else {
                add(1, "NO MEMORY");
            }
        }
        line(2, "MOVING OUT ");
        add(2, FN(TR_isMovingOut__9dAnimal_cFv, int (*)(void *))(p) ? "YES" : "NO");
        line(3, "CLOTHING 0x");
        item_label(3, H(p, 0x2ffa));
        line(4, "WALL 0x");
        item_label(4, H(p, 0x3004));
        line(5, "CARPET 0x");
        item_label(5, H(p, 0x3006));
        line(6, "HELD ITEM 0x");
        item_label(6, H(p, 0x3008));
        line(7, "VILLAGER ACTIONS / RAW MEMORY");
        line(8, "A EDIT   FRIENDSHIP LEFT/RIGHT   B BACK");
        break;
    case TOWN_RESIDENT_ACTIONS:
        line(0, "VILLAGER ACTIONS");
        line(1, "REPLACE VILLAGER");
        line(2, "VILLAGER RAW MEMORY");
        line(3, "DELETE VILLAGER");
        line(4, "BACKUP VILLAGER TO SD");
        line(5, "RESTORE VILLAGER FROM SD");
        line(6, "VILLAGER PROPERTIES");
        line(8, "A SELECT   B BACK");
        break;
    case TOWN_VILLAGER_CONFIRM:
        line(0, vr_action == 2 ? "DELETE VILLAGER" : vr_action == 3 ? "BACKUP VILLAGER" : "RESTORE VILLAGER");
        add(0, " ");
        if (vr_action == 4 && vr_file_selected >= 0 && vr_file_selected < vr_file_count) add(0, vr_files[vr_file_selected]);
        else animal_name(0, town_animal(t));
        line(1, vr_action == 2 ? "CONFIRM - REMOVE RESIDENT AND HOUSE" : vr_action == 3 ? "CONFIRM - CREATE NEW NAMED BACKUP" : "CONFIRM - RESTORE INTO SELECTED SLOT");
        line(2, "CANCEL");
        line(8, vr_action == 3 ? "SD CARD REQUIRED" : "RELOAD AREA AFTER CHANGES");
        break;
    case TOWN_RESTORE_LIST:
        line(0, "SD BACKUPS / PAGE "); dec(0,vr_file_page+1); add(0," OF "); dec(0,max(1,(vr_file_count+5)/6));
        line(1,"REFRESH SD FILES ("); dec(1,vr_file_count); add(1,")");
        for(i=1;i<extra_count();i++) line(i+1,vr_files[vr_file_page*6+i-1]);
        line(8,vr_file_count?"A SELECT   LEFT/RIGHT PAGE   B BACK":"NO BACKUPS FOUND - A REFRESH");
        break;
    case TOWN_VILLAGER_PROPERTIES:
        p=town_animal(t);
        line(0,"PROPERTIES: "); animal_name(0,p);
        if (!p) { line(1,"EMPTY SLOT"); break; }
        line(1,"PLACE: "); add(1,vr_place_name(B(p,0x3034)));
        line(2,"DAYTIME PLAN: "); add(2,vr_place_name(B(p,0x3033)));
        line(3,"SLEEPING: "); add(3,B(p,0x3034)==4?"YES":"NO");
        line(4,"SICK: "); j=vr_is_sick(t); add(4,j<0?"UNAVAILABLE":j?"YES":"NO");
        line(5,"MOVING OUT: "); add(5,FN(TR_isMovingOut__9dAnimal_cFv,int (*)(void *))(p)?"YES":"NO");
        line(6,"MOVING IN: "); add(6,H(p,0x3030)&0x4000?"YES":"NO");
        line(7,"NATIVE HOME STAY: "); add(7,B(p,0x3034)==3?"YES":"NO");
        line(8,"A CHANGE   RELOAD AREA / SCHEDULE MAY UPDATE");
        break;
    case TOWN_REPLACE_LIST:
        line(0, "REPLACE / PAGE ");
        dec(0, replace_page + 1);
        add(0, " OF ");
        dec(0, max(1, (replace_count + 5) / 6));
        line(1, "SEARCH: ");
        add(1, replace_query[0] ? replace_query : "ALL VILLAGERS");
        if (!replace_query[0]) { add(1, " ("); dec(1, replace_roster_count); add(1, ")"); }
        for (i = 1; i < extra_count(); i++) {
            j = replace_ids[replace_page * 6 + i - 1];
            line(i + 1, "0x");
            hex(i + 1, j, 4);
            add(i + 1, " ");
            add(i + 1, replace_names[j]);
            if (vr_resident_present(t, j)) add(i + 1, " [IN TOWN]");
        }
        line(8, replace_count ? "A SELECT   LEFT/RIGHT PAGE   B BACK" : "NO MATCHES - SEARCH AGAIN");
        break;
    case TOWN_REPLACE_CONFIRM:
        line(0, "REPLACE ");
        animal_name(0, town_animal(t));
        add(0, " WITH ");
        if (replace_id >= 0 && replace_id < VR_NPC_COUNT) add(0, replace_names[replace_id]);
        line(1, "CONFIRM - RESET VILLAGER DATA");
        line(2, "CANCEL");
        line(8, "HOUSE LOCATION KEPT / RELOAD AREA");
        break;
    case TOWN_INFO:
        line(0, "TOWN FUND AND SETTINGS");
        line(1, "PUBLIC WORKS BELLS ");
        dec(1, W(t, 0x5ec7c));
        line(2, "PERFECT DAYS ");
        number(2, (float)(signed char)B(t, 0x683c6));
        line(3, "NATIVE FRUIT 0x");
        item_label(3, H(t, 0x683c2));
        line(4, "GRASS SHAPE ");
        dec(4, B(field(t), 0x51a3));
        line(5, "GATE STYLE ");
        dec(5, B(t, 0x5eae0));
        line(6, "VILLAGER HOUSE STYLE ");
        dec(6, B(t, 0x5eb00));
        line(7, "PUBLIC WORKS VOTE DAYS ");
        dec(7, B(t, 0x735cb));
        line(8, "A EDIT VIA USB KEYBOARD");
        break;
    case SHOPS:
        line(0, "SHOPS / STOCK AND SERVICES");
        for (i = 0; i < 5; i++) {
            line(i + 1, shop_names[i]);
        }
        line(6, "AUCTION HOUSE");
        line(7, shop_names[5]);
        break;
    case NOOK_MENU:
        line(0, "NOOK'S / STORE AND CATALOG");
        line(1, "RETAIL STOCK");
        line(2, "STORE STAGE < ");
        add(2, (const char *[]){"CRANNY", "NOOK N GO", "NOOKWAY", "NOOKINGTONS"}[min(3, W(t, 0x630c0))]);
        add(2, " >");
        line(3, "CATALOG EDITOR");
        line(4, "OPEN NATIVE CATALOG");
        line(8, "A SELECT / LEFT RIGHT CHANGE STAGE OUTDOORS");
        break;
    case SHOP_STOCK:
        line(0, shop_names[shop_kind]);
        add(0, " / PAGE ");
        dec(0, shop_page + 1);
        if (shop_kind == 0) {
            add(0, " STAGE ");
            dec(0, W(t, 0x630c0));
        }
        for (i = 0; i < extra_count(); i++) {
            j = shop_page * 7 + i;
            p = stock(t, j);
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " 0x");
            item_label(i + 1, H(p, 0));
            add(i + 1, B(p, 2) ? " [SOLD]" : " [IN STOCK]");
        }
        line(8, "A SLOT   LEFT/RIGHT PAGE");
        break;
    case SHOP_SLOT:
        p = stock(t, shop_slot);
        line(0, shop_names[shop_kind]);
        add(0, " SLOT ");
        dec(0, shop_slot);
        line(1, "ITEM 0x");
        item_label(1, H(p, 0));
        line(2, "SOLD OUT ");
        add(2, B(p, 2) ? "YES" : "NO");
        line(8, "A ITEM SEARCH / TOGGLE - REENTER TO REFRESH");
        break;
    case SHOP_TURNIPS:
        line(0, "TURNIP PRICES / PAGE ");
        dec(0, turnip_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = turnip_page * 7 + i;
            line(i + 1, j == 0 ? "JOAN BUY PRICE " : "NOOK PRICE SLOT ");
            if (j) {
                dec(i + 1, j - 1);
                add(i + 1, " ");
            }
            dec(i + 1, W(t, 0x63200 + j * 4));
        }
        line(8, "A EDIT BELLS   LEFT/RIGHT PAGE");
        break;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        line(0, edit_item_title());
        add(0, " / PAGE ");
        dec(0, item_page + 1);
        if (!result_count) {
            line(1, "NO MATCHES - BACK");
            break;
        }
        for (i = 0; i < extra_count(); i++) {
            j = item_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, results[j].id, 4);
            add(i + 1, " ");
            add(i + 1, screen == GROUND_SEARCH && results[j].id < 0xe5 ? fg_names[results[j].id]
                                                                       : results[j].name);
        }
        line(8, "A APPLY ITEM   LEFT/RIGHT PAGE   B BACK");
        break;
    case SHOP_AUCTION:
        line(0, "AUCTION LISTINGS (READ ONLY) / PAGE ");
        dec(0, auction_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = auction_page * 7 + i;
            p = t + 0x63c40 + j * 0x78;
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " ");
            if (!FN(TR_isValid__12dSvAucItem_cCFv, int (*)(void *))(p)) {
                add(i + 1, "EMPTY");
                continue;
            }
            item_label(i + 1, H(p, 0));
            add(i + 1, B(p, 2) ? " SOLD " : " MIN ");
            dec(i + 1, W(p, 0x30));
        }
        line(8, "LEFT/RIGHT PAGE   B BACK   NO SETTLEMENT EDIT");
        break;
    case SHOP_SERVICES:
        line(0, "SHOPS / SERVICES");
        line(1, "SHAMPOODLE / HAIR");
        line(2, "KICKS / SHOES");
        line(3, "THEATER / EMOTICONS");
        line(4, "KATRINA / FORTUNE");
        break;
    case MUSEUM:
        line(0, "MUSEUM DONATIONS");
        for (i = 0; i < 4; i++) {
            int n = 0;
            for (j = 0; j < museum_sizes[i]; j++) {
                n += !!donor(t, i, j);
            }
            line(i + 1, museum_names[i]);
            add(i + 1, " ");
            dec(i + 1, n);
            add(i + 1, " / ");
            dec(i + 1, museum_sizes[i]);
        }
        break;
    case MUSEUM_SECTION:
        line(0, museum_names[museum_kind]);
        line(1, "EDIT INDIVIDUAL DONATIONS");
        line(2, "FILL SECTION (KEEP EXISTING DONORS)");
        line(3, "CLEAR SECTION");
        line(4, "FILL ALL MUSEUM SECTIONS");
        line(5, "CLEAR ALL MUSEUM SECTIONS");
        line(6, "FILL DONOR ");
        dec(6, fill_donor());
        line(7, "RETURN TO MUSEUM");
        line(8, warp_confirm >= 1 && warp_confirm <= 4 ? "PRESS A AGAIN TO CONFIRM"
                                                       : "A TWICE TO CONFIRM BULK EDITS");
        break;
    case MUSEUM_ITEMS:
        line(0, museum_names[museum_kind]);
        add(0, " / PAGE ");
        dec(0, museum_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = museum_page * 7 + i;
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " ");
            museum_item_label(i + 1, j);
            add(i + 1, " DONOR ");
            dec(i + 1, donor(t, museum_kind, j));
        }
        line(8, "A TOGGLE   +/- DONOR   LEFT/RIGHT PAGE");
        break;
    }
}
static int shop_edit_safe(void) {
    u32 r = scene();
    return !(r >= 0x27 && r <= 0x2c) && !(r >= 0x2e && r <= 0x37);
}
static int extra_allowed(int s) {
    if (s == TOWN_GRID || s == TOWN_TILE || s == GROUND_ITEM || s == GROUND_SEARCH) {
        return scene() == 0;
    }
    if (s == SHOP_SLOT || s == SHOP_STOCK) {
        return shop_edit_safe();
    }
    if (s == MUSEUM_SECTION || s == MUSEUM_ITEMS) {
        return !(scene() >= 0x1e && scene() <= 0x26);
    }
    return 1;
}
static void extra_error(const char *s) {
    status(s);
    notice(screen);
}
static int extra_back(void) {
    switch (screen) {
    case TOWN_GRID_START:
    case TOWN_FLAGS:
    case TOWN_VILLAGERS:
    case TOWN_INFO:
        set_screen(TOWN);
        return 1;
    case TOWN_ACRES:
        set_screen(TOWN_GRID_START);
        return 1;
    case TOWN_GRID:
        set_screen(TOWN_ACRES);
        cursor = acre_z;
        return 1;
    case TOWN_TILE:
        set_screen(TOWN_GRID);
        return 1;
    case GROUND_ITEM:
        set_screen(TOWN_TILE);
        return 1;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        set_screen(edit_page);
        cursor = edit_row;
        return 1;
    case TOWN_VILLAGER_CONFIRM:
        set_screen(vr_action == 4 ? TOWN_RESTORE_LIST : TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_RESTORE_LIST:
    case TOWN_VILLAGER_PROPERTIES:
        set_screen(TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_REPLACE_CONFIRM:
        set_screen(TOWN_REPLACE_LIST);
        return 1;
    case TOWN_REPLACE_LIST:
        set_screen(TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_RESIDENT_ACTIONS:
        { u8 *current = town_data();
        if (current && town_animal(current)) { set_screen(TOWN_RESIDENT); cursor = 6; }
        else set_screen(TOWN_VILLAGERS); }
        return 1;
    case TOWN_RESIDENT:
        set_screen(TOWN_VILLAGERS);
        return 1;
    case SHOP_SLOT:
        set_screen(SHOP_STOCK);
        return 1;
    case NOOK_MENU:
        set_screen(SHOPS);
        return 1;
    case SHOP_STOCK:
        if (shop_kind == 0) {
            set_screen(NOOK_MENU);
            return 1;
        }
        set_screen(SHOPS);
        return 1;
    case SHOP_TURNIPS:
    case SHOP_SERVICES:
    case SHOP_AUCTION:
        set_screen(SHOPS);
        return 1;
    case MUSEUM_ITEMS:
        set_screen(MUSEUM_SECTION);
        return 1;
    case MUSEUM_SECTION:
        set_screen(MUSEUM);
        return 1;
    default:
        return 0;
    }
}
static int extra_adjust(int d, int big) {
    u8 *t = town_data();
    if (!t) {
        return 1;
    }
    switch (screen) {
    case NOOK_MENU:
        if (cursor == 1 && scene() == 0 && ready(active_player())) {
            int n = (int)W(t, 0x630c0);
            if (n >= 0 && n <= 3) {
                FN(TR_setStage__11dSaveShop_cFi, void (*)(void *, int))(t + 0x630c0, (n + d + 4) % 4);
            }
        }
        return 1;
    case TOWN_ACRES:
        acre_x = max(0, min(6, acre_x + d));
        return 1;
    case SHOP_AUCTION:
        auction_page = max(0, min(1, auction_page + d));
        cursor = 0;
        return 1;
    case TOWN_GRID:
        if (cursor == 0) {
            acre_x = max(0, min(6, acre_x + d));
        } else if (cursor == 1) {
            acre_z = max(0, min(6, acre_z + d));
        }
        return 1;
    case TOWN_TILE:
        if (cursor == 0) {
            tile_x = max(0, min(15, tile_x + d));
        } else if (cursor == 1) {
            tile_z = max(0, min(15, tile_z + d));
        }
        return 1;
    case TOWN_FLAGS:
        town_flag_page = max(0, min(9, town_flag_page + d));
        cursor = 0;
        return 1;
    case TOWN_VILLAGERS:
        villager_page = max(0, min(1, villager_page + d));
        cursor = 0;
        return 1;
    case TOWN_RESTORE_LIST:
        vr_file_page=max(0,min(max(0,(vr_file_count-1)/6),vr_file_page+d)); cursor=0; return 1;
    case TOWN_REPLACE_LIST:
        replace_page = max(0, min(max(0, (replace_count - 1) / 6), replace_page + d));
        cursor = 0;
        return 1;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        item_page = max(0, min(max(0, (result_count - 1) / 7), item_page + d));
        cursor = 0;
        return 1;
    case SHOP_STOCK:
        shop_page = max(0, min((shop_sizes[shop_kind] - 1) / 7, shop_page + d));
        cursor = 0;
        return 1;
    case SHOP_TURNIPS:
        turnip_page = max(0, min(2, turnip_page + d));
        cursor = 0;
        return 1;
    case MUSEUM_ITEMS:
        if (big && extra_allowed(screen)) {
            int j = museum_page * 7 + cursor;
            int n = donor(t, museum_kind, j);
            n = max(0, min(5, n + d));
            while (n > 0 && n < 5 && !saved_slot(n - 1)) {
                n += d;
            }
            set_donor(t, museum_kind, j, max(0, min(5, n)));
            museum_timestamp(t);
        } else {
            museum_page = max(0, min((museum_sizes[museum_kind] - 1) / 7, museum_page + d));
            cursor = 0;
        }
        return 1;
    case TOWN_RESIDENT:
        if (cursor == 0 && extra_allowed(screen)) {
            u8 *m = friend_record(town_animal(t));
            if (m) {
                int n = (signed char)B(m, 0x88);
                B(m, 0x88) = (u8)max(-128, min(127, n + d * (big ? 10 : 1)));
                FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
            }
        }
        return 1;
    default:
        return 1;
    }
}
static void extra_edit(void) {
    edit_page = screen;
    edit_row = cursor;
    keyboard(5);
}
static void extra_activate(void) {
    u8 *t = town_data();
    if (!t) {
        if (!extra_back()) {
            set_screen(MAIN);
        }
        return;
    }
    int i = cursor, j;
    u8 *p;
    switch (screen) {
    case TOWN:
        if (i == 6) {
            open_town_name();
        } else {
            set_screen((int[]){TOWN_GRID_START, TOWN_VILLAGERS, TOWN_FLAGS, TOWN_INFO, SHOPS, MUSEUM}[i]);
        }
        break;
    case TOWN_GRID_START:
        if (i == 0) {
            if (jump_current_tile()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
        } else {
            set_screen(TOWN_ACRES);
            cursor = acre_z;
        }
        break;
    case TOWN_ACRES:
        acre_z = i;
        set_screen(TOWN_GRID);
        break;
    case TOWN_GRID:
        if (i == 6) {
            if (jump_current_tile()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
        } else if (i == 4) {
            if (!extra_allowed(screen)) {
                extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
                break;
            }
            if (interior_acre()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("BORDER ACRE HAS NO SAVED TILES");
            }
        } else if (i == 5) {
            if (request_clock_reload()) {
                close_session();
            } else {
                extra_error("SCENE RELOAD UNAVAILABLE");
            }
        } else if (i >= 2) {
            if (!extra_allowed(screen)) {
                extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            } else if (i == 3) {
                H(field(t), (acre_z * 7 + acre_x) * 2) ^= 1;
            } else {
                extra_edit();
            }
        }
        break;
    case TOWN_TILE:
        if (i == 6) {
            if (!jump_current_tile()) {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
            break;
        }
        if (i < 2) {
            break;
        }
        if (!extra_allowed(screen)) {
            extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            break;
        }
        if (i >= 4) {
            H(unit_flags(t, i == 5), 0) ^= 1u << tile_x;
        } else if (i == 2) {
            edit_item_keyboard(TOWN_TILE, 2);
        } else {
            extra_edit();
        }
        break;
    case GROUND_ITEM:
        if (!extra_allowed(screen)) {
            extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            break;
        }
        edit_item_keyboard(TOWN_TILE, 2);
        break;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        edit_item_commit();
        break;
    case TOWN_FLAGS:
        j = town_flag_page * 7 + i;
        FN(FN(TR_isFlag__11dSaveTown_cCFi, int (*)(void *, int))(t, j) ? TR_clearFlag__11dSaveTown_cFi
                                                                       : TR_setFlag__11dSaveTown_cFi,
           void (*)(void *, int))(t, j);
        break;
    case TOWN_VILLAGERS:
        villager_slot = villager_page * 7 + i;
        if (town_animal(t)) {
            set_screen(TOWN_RESIDENT);
        } else {
            set_screen(TOWN_RESIDENT_ACTIONS); cursor = 4;
        }
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        if (!p) {
            break;
        }
        if (i == 1) {
            FN(FN(TR_isMovingOut__9dAnimal_cFv, int (*)(void *))(p) ? TR_clearMoving__9dAnimal_cFv
                                                                    : TR_setMovingOut__9dAnimal_cFv,
               void (*)(void *))(p);
            FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        } else if (i == 6) {
            set_screen(TOWN_RESIDENT_ACTIONS);
        } else if (i >= 2 && i <= 5) {
            edit_item_keyboard(TOWN_RESIDENT, i);
        } else {
            extra_edit();
        }
        break;
    case TOWN_RESIDENT_ACTIONS:
        p = town_animal(t);
        if (!p && i != 4) { extra_error("EMPTY VILLAGER SLOT - RESTORE AVAILABLE"); break; }
        if (i == 0) vr_open();
        else if (i == 1) {
            raw_addr = (u32)p;
            raw_type = 2;
            set_screen(RAW_MEMORY);
        } else if (i == 4) vr_open_restore(t);
        else if (i == 5) set_screen(TOWN_VILLAGER_PROPERTIES);
        else {
            vr_capture_slot(t); vr_action = i;
            set_screen(TOWN_VILLAGER_CONFIRM); cursor = 1;
        }
        break;
    case TOWN_RESTORE_LIST:
        if (i == 0) vr_open_restore(t);
        else if (vr_file_page*6+i-1 < vr_file_count) {
            vr_file_selected=vr_file_page*6+i-1; vr_action=4;
            set_screen(TOWN_VILLAGER_CONFIRM); cursor=1;
        }
        break;
    case TOWN_VILLAGER_PROPERTIES:
        p=town_animal(t);
        if (!p) break;
        { const char *error=0;
        if (i==0) error=vr_set_place(t,p,B(p,0x3034)==0?1:0);
        else if (i==1) error=vr_set_place(t,p,B(p,0x3033)==0?1:0);
        else if (i==2) error=vr_set_place(t,p,B(p,0x3034)==4?1:4);
        else if (i==3) error=vr_toggle_sick(t,p);
        else if (i==4) {
            FN(FN(TR_isMovingOut__9dAnimal_cFv,int (*)(void *))(p)?TR_clearMoving__9dAnimal_cFv:TR_setMovingOut__9dAnimal_cFv,void (*)(void *))(p);
            FN(TR_updateChecksum__13dAnimalSave_cFv,void (*)(void *))(t+VR_TOWN_ANIMALS);
        }
        if (error) extra_error(error); }
        break;
    case TOWN_VILLAGER_CONFIRM:
        if (i == 1) set_screen(vr_action == 4 ? TOWN_RESTORE_LIST : TOWN_RESIDENT_ACTIONS);
        else {
            p = town_animal(t);
            const char *error = vr_action == 2 ? vr_delete(t, p) : vr_action == 3 ? vr_backup(t, p) : vr_restore(t, p);
            if (error) extra_error(error);
            else {
                set_screen(vr_action == 2 ? TOWN_VILLAGERS : TOWN_RESIDENT_ACTIONS);
                extra_error(vr_action == 2 ? "VILLAGER DELETED - RELOAD AREA" : vr_action == 3 ? "SD BACKUP VERIFIED" : "VILLAGER RESTORED - RELOAD AREA");
            }
        }
        break;
    case TOWN_REPLACE_LIST:
        if (i == 0) keyboard(14);
        else if (replace_page * 6 + i - 1 < replace_count) {
            replace_id = replace_ids[replace_page * 6 + i - 1];
            if (vr_resident_present(t, replace_id)) extra_error("VILLAGER ALREADY LIVES HERE");
            else { set_screen(TOWN_REPLACE_CONFIRM); cursor = 1; }
        }
        break;
    case TOWN_REPLACE_CONFIRM:
        if (i == 1) set_screen(TOWN_REPLACE_LIST);
        else {
            const char *error = vr_replace(t, replace_id);
            if (error) extra_error(error);
            else {
                set_screen(TOWN_RESIDENT);
                extra_error("VILLAGER REPLACED - RELOAD AREA");
            }
        }
        break;
    case TOWN_INFO:
        if (i == 2) {
            edit_item_keyboard(TOWN_INFO, 2);
        } else {
            extra_edit();
        }
        break;
    case SHOPS:
        if (i == 0) {
            set_screen(NOOK_MENU);
        } else if (i < 4) {
            shop_kind = i;
            shop_page = 0;
            set_screen(SHOP_STOCK);
        } else if (i == 4) {
            turnip_page = 0;
            set_screen(SHOP_TURNIPS);
        } else if (i == 5) {
            auction_page = 0;
            set_screen(SHOP_AUCTION);
        } else {
            set_screen(SHOP_SERVICES);
        }
        break;
    case NOOK_MENU:
        if (i == 0) {
            shop_kind = 0;
            shop_page = 0;
            set_screen(SHOP_STOCK);
        } else if (i == 1) {
            if (scene() == 0 && ready(active_player())) {
                extra_adjust(1, 0);
            } else {
                extra_error("CHANGE NOOK STAGE OUTDOORS");
            }
        } else if (i == 2) {
            open_catalog(NOOK_MENU);
        } else {
            open_native_catalog();
        }
        break;
    case SHOP_STOCK:
        shop_slot = shop_page * 7 + i;
        set_screen(SHOP_SLOT);
        break;
    case SHOP_SLOT:
        if (!extra_allowed(screen)) {
            extra_error("LEAVE SHOP BEFORE EDITING STOCK");
            break;
        }
        if (i == 1) {
            B(stock(t, shop_slot), 2) = !B(stock(t, shop_slot), 2);
        } else {
            edit_item_keyboard(SHOP_SLOT, 0);
        }
        break;
    case SHOP_TURNIPS:
        extra_edit();
        break;
    case SHOP_AUCTION:
        break;
    case SHOP_SERVICES:
        if (i == 2) {
            open_emotes(SHOP_SERVICES);
        } else {
            set_screen((int[]){SERVICE_HAIR, SERVICE_SHOE, EMOTES, SERVICE_FORTUNE}[i]);
        }
        break;
    case MUSEUM:
        museum_kind = i;
        set_screen(MUSEUM_SECTION);
        break;
    case MUSEUM_SECTION:
        if (i == 0) {
            museum_page = 0;
            set_screen(MUSEUM_ITEMS);
            break;
        }
        if (i == 6) {
            extra_back();
            break;
        }
        if (i == 5) {
            break;
        }
        if (!extra_allowed(screen)) {
            extra_error("LEAVE MUSEUM BEFORE EDITING");
            break;
        }
        if (warp_confirm != i) {
            warp_confirm = i;
            line(8, "PRESS A AGAIN TO CONFIRM");
            break;
        }
        for (int k = 0; k < 4; k++) {
            if (i >= 3 || k == museum_kind) {
                for (j = 0; j < museum_sizes[k]; j++) {
                    if (i == 2 || i == 4) {
                        set_donor(t, k, j, 0);
                    } else if (!donor(t, k, j)) {
                        set_donor(t, k, j, fill_donor());
                    }
                }
            }
        }
        museum_timestamp(t);
        warp_confirm = -1;
        break;
    case MUSEUM_ITEMS:
        if (!extra_allowed(screen)) {
            extra_error("LEAVE MUSEUM BEFORE EDITING");
            break;
        }
        j = museum_page * 7 + i;
        set_donor(t, museum_kind, j, donor(t, museum_kind, j) ? 0 : fill_donor());
        museum_timestamp(t);
        break;
    }
}
static int extra_submit(const char *s) {
    u8 *t = town_data();
    u32 v;
    int r = edit_row, k = edit_page;
    u8 *p;
    int base = 10;
    if (k == TOWN_GRID || k == SHOP_SLOT || (k == TOWN_TILE && r == 2) || (k == TOWN_INFO && r == 2) ||
        (k == TOWN_RESIDENT && r >= 2)) {
        base = 16;
    }
    set_screen(k);
    cursor = r;
    if (!t || !extra_allowed(k)) {
        return 0;
    }
    if (k == TOWN_RESIDENT && r == 0) {
        float f;
        u8 *m = friend_record(town_animal(t));
        if (!m || !parse_float(s, &f) || f < -128 || f > 127) {
            return 0;
        }
        B(m, 0x88) = (u8)(signed char)f;
        FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        return 1;
    }
    if (!parse_uint(s, base, &v)) {
        return 0;
    }
    switch (k) {
    case TOWN_GRID:
        if (v >= 0xb8) {
            return 0;
        }
        {
            u16 *a = (u16 *)(field(t) +
                             (acre_z * 7 + acre_x) * 2); /* Keep topology and facility kind consistent. */
            if (FN(TR_fn_800812C8, int (*)(int))(*a >> 1) != FN(TR_fn_800812C8, int (*)(int))(v)) {
                return 0;
            }
            *a = (v << 1) | (*a & 1);
        }
        break;
    case TOWN_TILE:
        if (r == 2) { /* Accept only actual field object IDs or validated pocket IDs. */
            if (!interior_acre() || !(v < 0xe5 || valid_item(v))) {
                return 0;
            }
            *unit_item(t) = (u16)v;
        } else {
            if (v > 255) {
                return 0;
            }
            void *g = FN(TR_getEditor__9dFootmarkFv, void *(*)(void))();
            if (!ptr(g, 0x50a0)) {
                return 0;
            }
            FN(TR_setUnit__Q29dFootmark8Editor_cFiiii,
               void (*)(void *, int, int, int, int))(g, acre_x * 16 + tile_x, acre_z * 16 + tile_z, v, 1);
        }
        break;
    case TOWN_INFO:
        switch (r) {
        case 0:
            if (v > 999999999) {
                return 0;
            }
            W(t, 0x5ec7c) = v;
            break;
        case 1:
            if (v > 127) {
                return 0;
            }
            B(t, 0x683c6) = v;
            break;
        case 2:
            if (v < 0x9000 || v > 0x9010 || (v & 3)) {
                return 0;
            }
            H(t, 0x683c2) = v;
            break;
        case 3:
            if (v > 2 || scene() != 0) {
                return 0;
            }
            B(field(t), 0x51a3) = v;
            break;
        case 4:
            if (v > 2 || scene() != 0) {
                return 0;
            }
            B(t, 0x5eae0) = v;
            break;
        case 5:
            if (v > 4 || scene() != 0) {
                return 0;
            }
            B(t, 0x5eb00) = v;
            break;
        case 6:
            if (v > 255) {
                return 0;
            }
            B(t, 0x735cb) = v;
            break;
        }
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        if (!p || !valid_item(v) || r < 2 || r > 5) {
            return 0;
        }
        if (r >= 2 && r <= 4) {
            u8 *b = bank();
            if (!b || v == 0xfff1) {
                return 0;
            }
            u16 ix = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, v);
            u8 *q = ix < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, ix) : 0;
            if (!is_item(q) || B(q, 0x166) != (r == 2 ? 4 : r == 3 ? 1 : 2)) {
                return 0;
            }
        }
        H(p, ((u16[]){0, 0, 0x2ffa, 0x3004, 0x3006, 0x3008})[r]) = v;
        FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        break;
    case SHOP_SLOT:
        if (!valid_item(v)) {
            return 0;
        }
        H(stock(t, shop_slot), 0) = v;
        break;
    case SHOP_TURNIPS:
        if (v > 999999999) {
            return 0;
        }
        FN(TR_set__12dSaveMoney_cFi, void (*)(void *, int))(t + 0x63200 + (turnip_page * 7 + r) * 4, v);
        break;
    default:
        return 0;
    }
    return 1;
}
