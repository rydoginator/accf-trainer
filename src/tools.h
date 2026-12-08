<<<<<<< Updated upstream
/* Extra debugging pages. All changes use the current local world. */
static int animation_target, animation_id, player_action_id, cat_section, cat_page;
static int shoe_color, shoe_type = 1, hair_style, hair_color, fortune_kind;
static int bookmark_slot, bookmark_page;
static struct {
    u32 valid, room;
    Vec pos;
    s16 yaw;
    u8 town[0x15];
} bookmarks[8];
static int fish_slot, fish_type;
static u32 fish_ptr, fish_manager_id;
static Vec fish_draft;
static int ext_input_row;
static int emote_back = PLAYER_ADV;
static int catalog_back = SHOP_SERVICES;
static int movement_back = PLAYER;
static int bookmark_back = MOVEMENT;
/* OSLink updates the module queue and section table on scene changes. Resolve
 * the loaded section for each operation before following native callbacks. */
static u32 trainer_rel_section_info(u32 id, u32 section, u32 minimum_size, int executable, u32 *size_out) {
    u8 *module = *(u8 **)0x800030c8;
    for (int count = 0; count < 128 && ptr(module, 0x18); ++count, module = (u8 *)W(module, 4)) {
        if (W(module, 0) != id) {
            continue;
        }
        u32 *table = (u32 *)W(module, 0x10);
        if (W(module, 0xc) <= section || !ptr(table, (section + 1) * 8)) {
            return 0;
        }
        u32 address = table[section * 2], size = table[section * 2 + 1];
        if ((executable && !(address & 1)) || size < minimum_size) {
            return 0;
        }
        address &= ~3u;
        if (!ptr((void *)address, size)) {
            return 0;
        }
        *size_out = size;
        return address;
    }
    return 0;
}
static u32 trainer_rel_section(u32 id, u32 section, u32 minimum_size, int executable) {
    u32 size;
    u32 address = trainer_rel_section_info(id, section, minimum_size, executable, &size);
    return address && (!executable || size == minimum_size) ? address : 0;
}
#include "insects.h"
static const char *cat_labels[] = {
    "FURNITURE", "WALLPAPER", "FLOORING",  "CLOTHING", "HATS / ACCESSORIES", "STATIONERY",
    "GYROIDS",   "FOSSILS",   "PAINTINGS", "MUSIC",    "OTHER CATALOG ITEMS"};
/* Native BITM categories. Hats/accessories share the catalog tab. Other is
 * any remaining catalogable kind; the encyclopedia is deliberately separate. */
static const int cat_kinds[] = {3, 1, 2, 4, 5, 9, 12, 11, 13, 14, -1};
static int cat_match(u8 *q, int k) {
    if (!ptr(q, 0x18c) || W(q, 0) != 0x4249544d || H(q, 0x10) != 0x1701 || H(q, 8) >= 0x1000 ||
        !(B(q, 0x187) & 2)) {
        return 0;
    }
    int n = B(q, 0x166);
    if (n == 7 || n == 8) {
        return 0;
    }
    if (k == 4) {
        return n == 5 || n == 6;
    }
    if (k == 10) {
        for (int i = 0; i < 10; i++) {
            if (n == cat_kinds[i] || n == 6) {
                return 0;
            }
        }
        return 1;
    }
    return n == cat_kinds[k];
}
/* Build one compact index per catalog entry, not per rendered frame. */
static u16 cat_ids[0xb15];
static u8 cat_groups[0xb15];
static u16 cat_totals[11], cat_owned[11];
static int cat_total;
static int cat_registered(int id) {
    u8 *p = priv();
    if (!p || id < 0x9000 || id >= 0xd000) {
        return 0;
    }
    u16 base = (id - 0x9000) >> 2;
    return !!(B(p, 0x83fa + (base >> 3)) & (1 << (base & 7)));
}
static void cat_recount(void) {
    for (int k = 0; k < 11; k++) {
        cat_owned[k] = 0;
    }
    for (int i = 0; i < cat_total; i++) {
        if (cat_registered(cat_ids[i])) {
            cat_owned[cat_groups[i]]++;
        }
    }
}
static void cat_prepare(void) {
    u8 *b = bank();
    cat_total = 0;
    for (int k = 0; k < 11; k++) {
        cat_totals[k] = 0;
    }
    if (b) {
        for (int i = 0; i < 0xb15; i++) {
            u8 *q = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, i);
            for (int k = 0; k < 11; k++) {
                if (cat_match(q, k)) {
                    u16 id = 0x9000 + (H(q, 8) << 2);
                    if (FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id) ==
                        i) {
                        cat_ids[cat_total] = id;
                        cat_groups[cat_total++] = k;
                        cat_totals[k]++;
                    }
                    break;
                }
            }
        }
    }
    cat_recount();
}
static int cat_count(int k, int registered) {
    return registered ? cat_owned[k] : cat_totals[k];
}
static int cat_nth(int k, int n) {
    for (int i = 0; i < cat_total; i++) {
        if (cat_groups[i] == k && n-- == 0) {
            return cat_ids[i];
        }
    }
    return -1;
}
static void cat_change(int id, int on) {
    u8 *p = priv();
    if (!p || id < 0x9000 || id >= 0xd000) {
        return;
    }
    u16 base = (id - 0x9000) >> 2;
    if (on) {
        FN(TR_registerItem__10dCatalog_cFUsi, int (*)(void *, u16, int))(p + 0x83fa, id, 1);
    } else {
        B(p, 0x83fa + (base >> 3)) &= ~(1 << (base & 7));
    }
}
static void cat_bulk(int section, int on) {
    for (int i = 0; i < cat_total; i++) {
        if (cat_groups[i] == section) {
            cat_change(cat_ids[i], on);
        }
    }
    cat_recount();
}
static void open_town_name(void) {
    profile_row = 6;
    keyboard(8);
}
/* Menu ID 0x3a maps to profile 0xd3 in native menu table. The native
 * manager owns the REL and GUI lifecycle. Nook dialogue normally consumes
 * the selected item afterwards; this direct opener does not simulate a sale. */
static int current_saved(void);
#include "native_tools.h"
static void open_native_catalog(void) {
    open_native_menu(0x3a);
}
static void open_catalog(int back) {
    catalog_back = back;
    cat_prepare();
    set_screen(CATALOG);
}
static void open_emotes(int back) {
    emote_back = back;
    set_screen(EMOTES);
}
static int bookmark_spawn_ok(u32 r) {
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(r);
    if (!ptr(d, 8) || H(d, 0) > 128) {
        return 0;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 0;
    }
    for (int i = 0; i < H(d, 0); i++) {
        u8 *q = e + i * 8, *v = (u8 *)W(q, 4);
        if (H(q, 0) == 1 && H(q, 2) && ptr(v, 24) && W(v, 0x14) == 8) {
            return 1;
        }
    }
    return 0;
}
static int current_saved(void) {
    u8 *p = priv();
    return p && p == FN(TR_getCurrentPlayer__12dPlayerMgr_cFv, u8 * (*)(void))();
}
static u8 *fish_manager(void) {
    if (scene() != 0 || loading() || saving() || !local_session()) {
        return 0;
    }
    u8 *m = *(u8 **)TR_lbl_8074E840;
    return ptr(m, 0x218) && B(m, 0xa) == 1 && !B(m, 0xb) && H(m, 8) == 0xb2 ? m : 0;
}
static u8 *fish_at(int i) {
    u8 *m = fish_manager();
    if (!m || i < 0 || i >= 8) {
        return 0;
    }
    u8 *f = (u8 *)W(m, 0x138 + 4 * i);
    return ptr(f, 0x258) && W(f, 0x240) == (u32)i && !W(f, 0x244) && !B(f, 0x256) ? f : 0;
}
static u8 *fish_selected(void) {
    u8 *m = fish_manager(), *f = fish_at(fish_slot);
    return m && W(m, 0) == fish_manager_id && f && (u32)f == fish_ptr ? f : 0;
}
static u32 fish_text(void) {
    u8 *manager = fish_manager();
    if (!manager) {
        return 0;
    }
    u32 *vtable = (u32 *)W(manager, 0x60);
    u32 base = trainer_rel_section(REL_FISH_MODULE, 1, REL_FISH_TEXT_SIZE, 1);
    if (!base || !ptr(vtable, 0x50)) {
        return 0;
    }
    int create = 0, execute = 0;
    for (int i = 0; i < 20; ++i) {
        create |= vtable[i] == base + REL_FISH_CREATE;
        execute |= vtable[i] == base + REL_FISH_EXECUTE;
    }
    return create && execute ? base : 0;
}
static const char *fish_names[] = {"BITTERLING",
                                   "PALE CHUB",
                                   "CRUCIAN CARP",
                                   "DACE",
                                   "BARBEL STEED",
                                   "CARP",
                                   "KOI",
                                   "GOLDFISH",
                                   "POPEYED GOLDFISH",
                                   "KILLIFISH",
                                   "CRAWFISH",
                                   "FROG",
                                   "FRESHWATER GOBY",
                                   "LOACH",
                                   "CATFISH",
                                   "EEL",
                                   "GIANT SNAKEHEAD",
                                   "BLUEGILL",
                                   "YELLOW PERCH",
                                   "BLACK BASS",
                                   "PIKE",
                                   "POND SMELT",
                                   "SWEETFISH",
                                   "CHERRY SALMON",
                                   "CHAR",
                                   "RAINBOW TROUT",
                                   "STRINGFISH",
                                   "SALMON",
                                   "KING SALMON",
                                   "GUPPY",
                                   "ANGELFISH",
                                   "NEON TETRA",
                                   "PIRANHA",
                                   "AROWANA",
                                   "DORADO",
                                   "GAR",
                                   "ARAPAIMA",
                                   "SEA BUTTERFLY",
                                   "JELLYFISH",
                                   "SEAHORSE",
                                   "CLOWNFISH",
                                   "SURGEONFISH",
                                   "BUTTERFLY FISH",
                                   "NAPOLEONFISH",
                                   "ZEBRA TURKEYFISH",
                                   "PUFFER FISH",
                                   "HORSE MACKEREL",
                                   "BARRED KNIFEJAW",
                                   "SEA BASS",
                                   "RED SNAPPER",
                                   "DAB",
                                   "OLIVE FLOUNDER",
                                   "SQUID",
                                   "OCTOPUS",
                                   "LOBSTER",
                                   "MORAY EEL",
                                   "FOOTBALL FISH",
                                   "TUNA",
                                   "BLUE MARLIN",
                                   "RAY",
                                   "OCEAN SUNFISH",
                                   "HAMMERHEAD SHARK",
                                   "SHARK",
                                   "COELACANTH"};
static const char *fish_name(int n) {
    return n >= 0 && n < 64 ? fish_names[n] : "TRASH / SPECIAL";
}
static int fish_page;
static int extended_count(void) {
    switch (screen) {
    case TOOLS:
        return 7;
    case ABOUT:
        return 1;
    case BOOKMARKS:
        return bookmark_page ? 1 : 7;
    case BOOKMARK_DETAIL:
        return 3;
    case PLAYER_ADV:
        return 3;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        return storage_count();
    case NATIVE_MENUS:
        return min(7, 122 - native_menu_page * 7);
    case MOVEMENT:
        return 7;
    case INSECT_LIST:
        return max(1, min(7, insect_count() - insect_page * 7));
    case INSECT_EDIT:
        return 6;
    case EMOTES:
        return 4;
    case CATALOG:
        return 3;
    case CATALOG_SECTIONS:
        return cat_page ? 4 : 7;
    case CATALOG_SECTION:
        return 3;
    case CATALOG_ITEMS:
        return max(1, min(7, cat_count(cat_section, 0) - cat_page * 7));
    case SERVICE_HAIR:
        return 3;
    case SERVICE_SHOE:
        return 3;
    case SERVICE_FORTUNE:
        return 2;
    case ANIMATIONS:
        return animation_target ? 3 : 4;
    case FISH_LIST:
        return fish_page ? 1 : 7;
    case FISH_EDIT:
        return 6;
    default:
        return 1;
    }
}
static void extended_render(void) {
    u8 *p = priv(), *a = active_player();
    switch (screen) {
    case TOOLS:
        line(0, "TOOLS / ACCF TRAINER v" TRAINER_VERSION "");
        line(1, "COMMAND CONSOLE");
        line(2, "MOVEMENT / TELEPORTS");
        line(3, "FISH EDITOR");
        line(4, "INSECT EDITOR");
        line(5, "RELOAD WORLD / CURRENT SCENE");
        line(6, "NATIVE MENUS");
        line(7, "ABOUT / CONTROLS");
        break;
    case ABOUT:
        line(0, "ACCF TRAINER v" TRAINER_VERSION " - " TRAINER_REGION "");
        line(1, "BACK");
        line(2, "NINTENDO - ANIMAL CROSSING / ORIGINAL GAME");
        line(3, "CF-DECOMP CONTRIBUTORS - NATIVE REFERENCE");
        line(4, "RIIVOLUTION / DOLPHIN DEVELOPERS");
        line(5, "MOD AUTHOR - rydoginator");
        line(6, "HOME OPENS. D-PAD OR POINTER, A SELECT, B BACK.");
        line(7, "USB OR ON-SCREEN KEYBOARD.");
        line(8, "BACK UP SAVES BEFORE EDITING. VERSION " TRAINER_VERSION "");
        break;
    case BOOKMARKS:
        line(0, "TELEPORTS / SESSION SLOTS - LEFT/RIGHT PAGE");
        for (int i = 0; i < 7; i++) {
            int k = bookmark_page * 7 + i;
            if (k >= 8) {
                break;
            }
            line(i + 1, "SLOT ");
            dec(i + 1, k + 1);
            add(i + 1, ": ");
            if (bookmarks[k].valid) {
                add(i + 1, rooms[bookmarks[k].room]);
                add(i + 1, " XZ ");
                number(i + 1, bookmarks[k].pos.x);
                add(i + 1, ",");
                number(i + 1, bookmarks[k].pos.z);
            } else {
                add(i + 1, "EMPTY");
            }
        }
        line(8, "A OPEN SLOT / SAVE OR LOAD");
        break;
    case BOOKMARK_DETAIL:
        line(0, "TELEPORT SLOT ");
        dec(0, bookmark_slot + 1);
        line(1, "SAVE CURRENT POSITION");
        line(2, "LOAD SAVED POSITION");
        line(3, "CLEAR SLOT");
        line(8, "SLOTS LAST UNTIL GAME RESTART");
        break;
    case PLAYER_ADV:
        line(0, "PLAYER EMOTICONS / ANIMATION");
        line(1, "EMOTICON SLOTS (4)");
        line(2, "ANIMATION / NATIVE PLAYER ACTION");
        line(3, "RESIDENTS / LOAD PLAYER");
        break;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        storage_render();
        break;
    case NATIVE_MENUS:
        line(0, "NATIVE MENUS / PAGE ");
        dec(0, native_menu_page + 1);
        for (int i = 0; i < extended_count(); i++) {
            int n = native_menu_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, n, 2);
            add(i + 1, " ");
            add(i + 1, native_menu_title(n));
            if (!native_menu_allowed(n)) {
                add(i + 1, " [CONTEXT]");
            }
        }
        line(8, "A OPEN SUPPORTED MENU   LEFT/RIGHT PAGE");
        break;
    case MOVEMENT:
        line(0, "MOVEMENT / LOCAL PLAYER");
        if (a) {
            rownum(1, "X", POS(a).x);
            rownum(2, "Y", POS(a).y);
            rownum(3, "Z", POS(a).z);
        } else {
            line(1, "X: NO PLAYER");
            line(2, "Y: NO PLAYER");
            line(3, "Z: NO PLAYER");
        }
        line(4, "MOVEMENT SPEED MULTIPLIER < ");
        number(4, movement_scale);
        add(4, "X >");
        line(5, "NOCLIP < ");
        add(5, movement_noclip ? "ON >" : "OFF >");
        line(6, "TELEPORT BOOKMARKS");
        line(7, "TELEPORT TO ROOM");
        line(8, "A EDIT / SELECT   LEFT RIGHT STEP");
        break;
    case INSECT_LIST:
        line(0, "INSECTS / ACTIVE TOWN LIST");
        for (int i = 0; i < extended_count(); i++) {
            u8 *f = insect_at(insect_page * 7 + i);
            line(i + 1, f ? insect_names[W(f, 0x2f0)] : "NO LIVE INSECTS");
            if (f) {
                add(i + 1, " #");
                dec(i + 1, W(f, 0x2fc));
            }
        }
        line(8, insect_pending.mgr ? "NATIVE RESPAWN PENDING" : "A EDIT INSECT   LEFT/RIGHT PAGE");
        break;
    case INSECT_EDIT: {
        u8 *f = insect_selected();
        line(0, f ? insect_names[W(f, 0x2f0)] : "INSECT EXPIRED");
        line(1, "SPECIES < ");
        add(1, insect_names[insect_kind]);
        add(1, " >");
        rownum(2, "X", insect_draft.x);
        rownum(3, "Y", insect_draft.y);
        rownum(4, "Z", insect_draft.z);
        line(5, "APPLY / RESPAWN NATIVE INSECT");
        line(6, "TELEPORT PLAYER TO INSECT");
        line(8, "NATIVE HABITAT RULES STILL APPLY");
        break;
    }
    case EMOTES:
        line(0, "PLAYER EMOTICONS / FOUR SAVED SLOTS");
        for (int i = 0; i < 4; i++) {
            line(i + 1, "SLOT ");
            dec(i + 1, i + 1);
            add(i + 1, " < ");
            if (p && B(p, 0x8614 + i) < 30) {
                dec(i + 1, B(p, 0x8614 + i));
            } else {
                add(i + 1, "EMPTY");
            }
            add(i + 1, " >");
        }
        line(8, "LEFT/RIGHT CHANGE   A NEXT   RELOAD TO REFRESH");
        break;
    case CATALOG:
        line(0, "CATALOG / SELECTED RESIDENT");
        line(1, "EDIT / FILL OR CLEAR SECTIONS");
        line(2, "FILL ALL CATALOG SECTIONS");
        line(3, "CLEAR ALL CATALOG SECTIONS");
        line(8, warp_confirm >= 1 ? "A AGAIN TO CONFIRM" : "A SELECT   B BACK");
        break;
    case CATALOG_SECTIONS:
        line(0, "CATALOG SECTIONS / PAGE ");
        dec(0, cat_page + 1);
        for (int i = 0; i < extended_count(); i++) {
            int k = cat_page * 7 + i;
            line(i + 1, cat_labels[k]);
            add(i + 1, " ");
            dec(i + 1, cat_count(k, 1));
            add(i + 1, "/");
            dec(i + 1, cat_count(k, 0));
        }
        line(8, "A SELECT   LEFT/RIGHT PAGE");
        break;
    case CATALOG_SECTION:
        line(0, cat_labels[cat_section]);
        line(1, "EDIT INDIVIDUAL ITEMS");
        line(2, "FILL SECTION");
        line(3, "CLEAR SECTION");
        line(8, warp_confirm >= 0 ? "A AGAIN TO CONFIRM" : "A SELECT");
        break;
    case CATALOG_ITEMS:
        line(0, cat_labels[cat_section]);
        for (int i = 0; i < extended_count(); i++) {
            int id = cat_nth(cat_section, cat_page * 7 + i);
            if (id < 0) {
                line(i + 1, "NO ITEMS");
                break;
            }
            line(i + 1, cat_registered(id) ? "ON  " : "OFF ");
            item_label(i + 1, id);
        }
        line(8, "A TOGGLE CATALOG ENTRY   LEFT/RIGHT PAGE");
        break;
    case SERVICE_HAIR:
        line(0, "SHAMPOODLE / NATIVE HAIR CHANGE");
        line(1, "HAIR STYLE < ");
        dec(1, hair_style);
        add(1, " >");
        line(2, "HAIR COLOR < ");
        dec(2, hair_color);
        add(2, " >");
        line(3, "APPLY HAIR CHANGE TO LIVE PLAYER");
        line(8, "LEFT/RIGHT SELECT  A APPLY  NO SHOP FEE");
        break;
    case SERVICE_SHOE:
        line(0, "KICKS / NATIVE SHOE CHANGE");
        line(1, "SHOE COLOR < ");
        dec(1, shoe_color);
        add(1, " >");
        line(2, "SHOE TYPE < ");
        dec(2, shoe_type);
        add(2, " >");
        line(3, "APPLY DURING NATIVE KICKS SERVICE");
        line(8, "NATIVE KICKS SERVICE MUST BE ACTIVE");
        break;
    case SERVICE_FORTUNE:
        line(0, "KATRINA / DAILY FORTUNE");
        line(1, "FORTUNE < ");
        add(1, (const char *[]){"NONE", "LOVE", "FRIENDSHIP", "MONEY", "ITEM"}[fortune_kind]);
        add(1, " >");
        line(2, "APPLY SAVED FORTUNE");
        line(8, "DAILY EFFECT ONLY - NOT A SERVICE CUTSCENE");
        break;
    case ANIMATIONS: {
        u8 *t = animation_target ? selected() : a;
        line(0, t ? actor_name(H(t, 8)) : "NO LIVE ACTOR");
        line(1, animation_target ? "NPC ANIMATION ID < " : "PLAYER ANIMATION ID < ");
        hex(1, animation_id, 3);
        add(1, " >");
        if (!animation_target) {
            add(1, " ");
            add(1, player_animation_names[animation_id]);
        }
        line(2, "PLAY NATIVE ANIMATION");
        line(3, animation_target ? "MEMORY / MOTION EDIT" : "RETURN TO IDLE");
        if (!animation_target) {
            line(4, "NATIVE ACTION < ");
            hex(4, player_action_id, 2);
            add(4, player_action_id == 0 ? " IDLE >" : player_action_id == 1 ? " WALK >" : " RUN >");
        }
        line(8, "LEFT/RIGHT SELECT   A PLAY   B BACK");
        break;
    }
    case FISH_LIST:
        line(0, "FISH / TOWN SHADOWS");
        for (int i = 0; i < extended_count(); i++) {
            int k = fish_page * 7 + i;
            u8 *f = fish_at(k);
            line(i + 1, "SLOT ");
            dec(i + 1, k);
            add(i + 1, " ");
            add(i + 1, f ? fish_name(W(f, 0x248)) : "EMPTY");
        }
        line(8, "A EDIT FISH   LEFT/RIGHT PAGE");
        break;
    case FISH_EDIT: {
        u8 *f = fish_selected();
        line(0, f ? fish_name(W(f, 0x248)) : "FISH EXPIRED");
        line(1, "SPECIES < ");
        add(1, fish_name(fish_type));
        add(1, " >");
        line(2, "X ");
        number(2, fish_draft.x);
        line(3, "Y ");
        number(3, fish_draft.y);
        line(4, "Z ");
        number(4, fish_draft.z);
        line(5, "APPLY / RESPAWN NATIVE FISH");
        line(6, "TELEPORT PLAYER TO FISH (LIVE XYZ)");
        line(8, "A EDIT COORDINATE / APPLY; KEEP IN WATER");
        break;
    }
    }
}
static int extended_back(void) {
    switch (screen) {
    case TOOLS:
        set_screen(MAIN);
        return 1;
    case ABOUT:
    case FISH_LIST:
    case INSECT_LIST:
    case NATIVE_MENUS:
        set_screen(TOOLS);
        return 1;
    case BOOKMARKS:
        set_screen(bookmark_back);
        return 1;
    case MOVEMENT:
        set_screen(movement_back);
        return 1;
    case INSECT_EDIT:
        set_screen(INSECT_LIST);
        return 1;
    case BOOKMARK_DETAIL:
        set_screen(BOOKMARKS);
        return 1;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
    case PLAYER_ADV:
        set_screen(PLAYER);
        return 1;
    case EMOTES:
        set_screen(emote_back);
        return 1;
    case CATALOG:
        set_screen(catalog_back);
        return 1;
    case CATALOG_SECTIONS:
        set_screen(CATALOG);
        return 1;
    case CATALOG_SECTION:
        cat_page = cat_section / 7;
        set_screen(CATALOG_SECTIONS);
        cursor = cat_section % 7;
        return 1;
    case CATALOG_ITEMS:
        set_screen(CATALOG_SECTION);
        return 1;
    case SERVICE_HAIR:
    case SERVICE_SHOE:
    case SERVICE_FORTUNE:
        set_screen(SHOP_SERVICES);
        return 1;
    case ANIMATIONS:
        set_screen(animation_target ? DETAIL : PLAYER_ADV);
        return 1;
    case FISH_EDIT:
        set_screen(FISH_LIST);
        return 1;
    default:
        return 0;
    }
}
static int extended_adjust(int d, int big) {
    u8 *p = priv(), *a = active_player();
    switch (screen) {
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        storage_page = max(0, min((storage_limit() - 1) / 7, storage_page + d));
        cursor = 0;
        return 1;
    case NATIVE_MENUS:
        native_menu_page = max(0, min(17, native_menu_page + d));
        cursor = 0;
        return 1;
    case BOOKMARKS:
        bookmark_page = max(0, min(1, bookmark_page + d));
        cursor = 0;
        return 1;
    case MOVEMENT:
        if (cursor < 3 && safe(a)) {
            Vec v = POS(a);
            ((float *)&v)[cursor] += d * (big ? 10 : 1);
            teleport(a, v);
        } else if (cursor == 3) {
            float f = movement_scale + d * (big ? 1.f : .25f);
            movement_scale = f < .25f ? .25f : f > 4.f ? 4.f : f;
        } else if (cursor == 4) {
            movement_noclip = d > 0;
        }
        return 1;
    case INSECT_LIST:
        insect_page = max(0, min(max(0, (insect_count() - 1) / 7), insect_page + d));
        cursor = 0;
        return 1;
    case INSECT_EDIT:
        if (cursor == 0) {
            insect_kind = (insect_kind + d + 64) % 64;
        } else if (cursor <= 3) {
            ((float *)&insect_draft)[cursor - 1] += d * (big ? 10 : 1);
        }
        return 1;
    case EMOTES:
        if (p) {
            int v = B(p, 0x8614 + cursor);
            v = v < 30 ? v : 30;
            v = (v + d + 31) % 31;
            FN(TR_set__15dPrivateSlots_cFiUc, void (*)(void *, int, u8))(p + 0x8614, cursor,
                                                                         v == 30 ? 0xff : v);
        }
        return 1;
    case CATALOG_SECTIONS:
        cat_page = max(0, min(1, cat_page + d));
        cursor = 0;
        return 1;
    case CATALOG_ITEMS:
        cat_page = max(0, min(max(0, (cat_count(cat_section, 0) - 1) / 7), cat_page + d));
        cursor = 0;
        return 1;
    case SERVICE_HAIR:
        if (cursor == 0) {
            hair_style = (hair_style + d + 26) % 26;
        } else if (cursor == 1) {
            hair_color = (hair_color + d + 8) % 8;
        }
        return 1;
    case SERVICE_SHOE:
        if (cursor == 0) {
            shoe_color = (shoe_color + d + 12) % 12;
        } else if (cursor == 1) {
            shoe_type = (shoe_type + d + 4) % 4;
        }
        return 1;
    case SERVICE_FORTUNE:
        fortune_kind = (fortune_kind + d + 5) % 5;
        return 1;
    case ANIMATIONS:
        if (cursor == 0) {
            int n = 0x1bc;
            animation_id = (animation_id + d * (big ? 16 : 1) + n) % n;
        } else if (cursor == 3 && !animation_target) {
            player_action_id = (player_action_id + d + 3) % 3;
        }
        return 1;
    case FISH_LIST:
        fish_page = max(0, min(1, fish_page + d));
        cursor = 0;
        return 1;
    case FISH_EDIT:
        if (cursor == 0) {
            fish_type = (fish_type + d + 64) % 64;
        } else if (cursor <= 3) {
            float v = d * (big ? 10 : 1);
            if (cursor == 1) {
                fish_draft.x += v;
            } else if (cursor == 2) {
                fish_draft.y += v;
            } else {
                fish_draft.z += v;
            }
        }
        return 1;
    default:
        return 0;
    }
}
static void extended_error(const char *s) {
    status(s);
    notice(screen);
}
static void extended_submit(const char *s) {
    float f;
    if (!parse_float(s, &f)) {
        extended_error("INVALID NUMBER");
        return;
    }
    if (screen == FISH_EDIT) {
        if (!fish_selected()) {
            extended_error("FISH EXPIRED");
            return;
        }
        if (ext_input_row == 1) {
            fish_draft.x = f;
        } else if (ext_input_row == 2) {
            fish_draft.y = f;
        } else if (ext_input_row == 3) {
            fish_draft.z = f;
        }
    } else if (screen == MOVEMENT) {
        u8 *a = active_player();
        if (ext_input_row == 3) {
            if (f >= .25f && f <= 4.f) {
                movement_scale = f;
            } else {
                extended_error("SPEED RANGE 0.25 - 4.0");
            }
        } else if (ext_input_row < 3 && safe(a)) {
            Vec v = POS(a);
            ((float *)&v)[ext_input_row] = f;
            if (!teleport(a, v)) {
                extended_error("POSITION REJECTED");
            }
        } else {
            extended_error("NO LIVE PLAYER");
        }
    } else if (screen == INSECT_EDIT) {
        if (!insect_selected()) {
            extended_error("INSECT EXPIRED");
            return;
        }
        if (ext_input_row >= 1 && ext_input_row <= 3) {
            ((float *)&insect_draft)[ext_input_row - 1] = f;
        }
    }
}
static void extended_activate(u8 *a) {
    u8 *p = priv();
    switch (screen) {
    case TOOLS:
        switch (cursor) {
        case 0:
            keyboard(2);
            return;
        case 1:
            movement_back = TOOLS;
            set_screen(MOVEMENT);
            return;
        case 2:
            fish_page = 0;
            set_screen(FISH_LIST);
            return;
        case 3:
            insect_page = 0;
            set_screen(INSECT_LIST);
            return;
        case 4:
            if (request_clock_reload()) {
                close_session();
            } else {
                extended_error("SCENE RELOAD UNAVAILABLE");
            }
            return;
        case 5:
            native_menu_page = 0;
            set_screen(NATIVE_MENUS);
            return;
        case 6:
            set_screen(ABOUT);
            return;
        }
        break;
    case ABOUT:
        set_screen(TOOLS);
        break;
    case BOOKMARKS:
        bookmark_slot = bookmark_page * 7 + cursor;
        if (bookmark_slot < 8) {
            set_screen(BOOKMARK_DETAIL);
        }
        break;
    case BOOKMARK_DETAIL: {
        u8 *t = town_data();
        int i = bookmark_slot;
        if (i >= 8 || !t) {
            extended_error("NO ACTIVE TOWN");
            break;
        }
        if (cursor == 0) {
            if (!safe(a)) {
                extended_error("NO LIVE PLAYER");
                break;
            }
            bookmarks[i].valid = 1;
            bookmarks[i].room = scene();
            bookmarks[i].pos = POS(a);
            bookmarks[i].yaw = H(a, 0x7e);
            memcpy(bookmarks[i].town, t + TR_TOWN_ID, 0x15);
        } else if (cursor == 2) {
            bookmarks[i].valid = 0;
        } else {
            if (!bookmarks[i].valid || !bytes_eq(t + TR_TOWN_ID, bookmarks[i].town, 0x15) ||
                !warp_safe(a)) {
                extended_error("SLOT EMPTY / WRONG TOWN / WARP UNAVAILABLE");
                break;
            }
            u32 r = bookmarks[i].room;
            if (r == scene()) {
                teleport(a, bookmarks[i].pos);
                H(a, 0x7e) = H(a, 0x84) = bookmarks[i].yaw;
            } else {
                void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
                if (room_risky(r) || !bookmark_spawn_ok(r) ||
                    !FN(TR_request__14dSceneChange_cFUcPC7mVec3_cUlsii,
                        int (*)(void *, u8, const Vec *, u32, s16, int, int))(c, r, &bookmarks[i].pos, 8,
                                                                              bookmarks[i].yaw, 2, 2)) {
                    extended_error("BOOKMARK WARP REFUSED");
                    break;
                }
                close_session();
            }
        }
        break;
    }
    case PLAYER_ADV:
        if (cursor == 0) {
            emote_back = PLAYER_ADV;
            set_screen(EMOTES);
        } else if (cursor == 1) {
            animation_target = 0;
            animation_id = 0;
            set_screen(ANIMATIONS);
        } else {
            set_screen(PLAYER_RESIDENTS);
        }
        break;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        edit_item_keyboard(screen, cursor);
        break;
    case NATIVE_MENUS:
        open_native_menu(native_menu_page * 7 + cursor);
        break;
    case MOVEMENT:
        if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
        } else if (cursor == 4) {
            movement_noclip = !movement_noclip;
        } else if (cursor == 5) {
            bookmark_page = 0;
            bookmark_back = MOVEMENT;
            set_screen(BOOKMARKS);
        } else {
            room_page = 0;
            set_screen(ROOMS);
        }
        break;
    case INSECT_LIST: {
        u8 *m = insect_manager(), *f = insect_at(insect_page * 7 + cursor);
        if (!m || !f) {
            extended_error("NO LIVE INSECT");
            break;
        }
        insect_ptr = (u32)f;
        insect_serial = W(f, 0x2fc);
        insect_mgr_id = W(m, 0);
        insect_kind = W(f, 0x2f0);
        insect_draft = *(Vec *)(f + 0x1a0);
        set_screen(INSECT_EDIT);
        break;
    }
    case INSECT_EDIT:
        if (cursor == 0) {
            extended_adjust(1, 0);
        } else if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
        } else if (cursor == 4) {
            if (insect_apply()) {
                set_screen(INSECT_LIST);
                close_session();
            } else {
                extended_error("INSECT NOT AVAILABLE / INVALID LOCATION");
            }
        } else {
            u8 *f = insect_selected();
            if (f && safe(a) && teleport(a, *(Vec *)(f + 0x1a0))) {
                close_session();
            } else {
                extended_error("NO LIVE INSECT / PLAYER");
            }
        }
        break;
    case EMOTES:
        extended_adjust(1, 0);
        break;
    case CATALOG:
        if (!p || !bank()) {
            extended_error("SELECT SAVED PLAYER / ITEM BANK");
            break;
        }
        if (cursor == 0) {
            cat_page = 0;
            set_screen(CATALOG_SECTIONS);
        } else if (warp_confirm != cursor) {
            warp_confirm = cursor;
        } else {
            for (int k = 0; k < 11; k++) {
                cat_bulk(k, cursor == 1);
            }
            warp_confirm = -1;
        }
        break;
    case CATALOG_SECTIONS:
        cat_section = cat_page * 7 + cursor;
        set_screen(CATALOG_SECTION);
        break;
    case CATALOG_SECTION:
        if (cursor == 0) {
            cat_page = 0;
            set_screen(CATALOG_ITEMS);
        } else if (warp_confirm != cursor) {
            warp_confirm = cursor;
        } else {
            cat_bulk(cat_section, cursor == 1);
            warp_confirm = -1;
        }
        break;
    case CATALOG_ITEMS: {
        int id = cat_nth(cat_section, cat_page * 7 + cursor);
        if (id >= 0) {
            cat_change(id, !cat_registered(id));
            cat_recount();
        }
        break;
    }
    case SERVICE_HAIR:
        if (cursor < 2) {
            extended_adjust(1, 0);
            break;
        }
        if (!warp_safe(a) || !current_saved()) {
            extended_error("SELECT ACTIVE RESIDENT / LEAVE DIALOGUE");
            break;
        }
        close_session();
        FN(TR_fn_800FDD8C, int (*)(u32, u32))(hair_style, hair_color);
        break;
    case SERVICE_SHOE:
        if (cursor < 2) {
            extended_adjust(1, 0);
            break;
        }
        if (!safe(a) || !current_saved() || W(a, 0x222c) != 0xa7) {
            extended_error("KICKS SHOE SERVICE NOT ACTIVE");
            break;
        }
        if (FN(TR_fn_80100714, int (*)(u8, u8))(shoe_color, shoe_type)) {
            close_session();
            FN(TR_fn_801012FC, int (*)(void))();
        } else {
            extended_error("NATIVE SHOE CHANGE REFUSED");
        }
        break;
    case SERVICE_FORTUNE:
        if (cursor == 0) {
            extended_adjust(1, 0);
        } else if (p) {
            B(p, 0x83f9) = fortune_kind;
        }
        break;
    case ANIMATIONS:
        if (cursor == 0) {
            extended_adjust(1, 0);
            break;
        }
        if (cursor == 2 && animation_target) {
            memoff = 0;
            set_screen(MEMORY);
            break;
        }
        if (!safe(a)) {
            extended_error("NO ACTIVE WORLD");
            break;
        }
        if (animation_target) {
            u8 *t = selected();
            if (!t || H(t, 8) < 0x4c || H(t, 8) > 0xa1 || !ptr(t, 0x194ac)) {
                extended_error("NO SUPPORTED NPC ANIMATION TARGET");
                break;
            }
            if (FN(TR_requestAnm__Q28dAcNpc_c8action_cFiiffiUc,
                   int (*)(void *, int, int, float, float, int, u8))(t + 0x16c0, 2, animation_id, 0.f, 4.f,
                                                                     0, 0)) {
                close_session();
            } else {
                extended_error("NPC ACTION REQUEST REFUSED");
            }
        } else {
            if (!warp_safe(a)) {
                extended_error("LEAVE DIALOGUE FIRST");
                break;
            }
            if (cursor == 3) {
                u32 r = trainer_player_rel();
                if (!r || trainer_dialogue_visible()) {
                    extended_error("NATIVE ACTION UNAVAILABLE");
                    break;
                }
                preview_frames = 0;
                trainer_release_move_lock();
                FN(r + REL_PLAYER_SET_ACTION, void (*)(void *, int))(a, player_action_id);
                close_session();
                break;
            }
            if (!player_preview(a, cursor == 2 ? 0 : animation_id, cursor == 2)) {
                extended_error("NATIVE ANIMATION RESOURCE UNAVAILABLE");
                break;
            }
            close_session();
        }
        break;
    case FISH_LIST: {
        int i = fish_page * 7 + cursor;
        u8 *f = fish_at(i), *m = fish_manager();
        if (!f || !m) {
            extended_error("NO LIVE FISH IN SLOT");
            break;
        }
        fish_slot = i;
        fish_ptr = (u32)f;
        fish_manager_id = W(m, 0);
        fish_type = min(63, W(f, 0x248));
        fish_draft = *(Vec *)(f + 0x1ac);
        set_screen(FISH_EDIT);
        break;
    }
    case FISH_EDIT:
        if (cursor == 0) {
            extended_adjust(1, 0);
            break;
        }
        if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
            break;
        }
        /* Teleport to the current native fish shadow, not the uncommitted draft. */
        if (cursor == 5) {
            u8 *f = fish_selected();
            if (!f || !safe(a)) {
                extended_error("NO LIVE FISH / PLAYER");
                break;
            }
            Vec pos = *(Vec *)(f + 0x1ac);
            if (!teleport(a, pos)) {
                extended_error("INVALID FISH POSITION");
                break;
            }
            close_session();
            return;
        }
        {
            u8 *f = fish_selected(), *m = fish_manager();
            if (!f || !m || W(f, 0x19c) != 0 || W(f, 0x250)) {
                extended_error("FISH NOT SWIMMING / IN USE");
                break;
            } /* Species swap requires deleting and reconstructing the native shadow;
never overwrite mKind while the old model and parameters remain. */
            int old = W(f, 0x248), water = fish_slot >= 4;
            if (fish_type != old) {
                u32 b = fish_text();
                if (!b || (fish_type >= 37) != water) {
                    extended_error("SPECIES / WATER TYPE OR REL UNAVAILABLE");
                    break;
                }
                Vec pos = *(Vec *)(f + 0x1ac);
                if (pos.x != fish_draft.x || pos.z != fish_draft.z) {
                    extended_error("MOVE FISH SEPARATELY BEFORE CHANGING SPECIES");
                    break;
                }
                s16 ang[3] = {H(f, 0x200), H(f, 0x202), H(f, 0x204)};
                if (!FN(b + REL_FISH_DELETE, int (*)(void *, int))(m, fish_slot)) {
                    extended_error("NATIVE FISH DELETE REFUSED");
                    break;
                }
                if (!FN(b + REL_FISH_SPAWN, int (*)(void *, int, int, const Vec *, const s16 *))(
                        m, fish_type, water, &pos, ang)) {
                    FN(b + REL_FISH_SPAWN,
                       int (*)(void *, int, int, const Vec *, const s16 *))(m, old, water, &pos, ang);
                }
                set_screen(FISH_LIST);
            } else {
                u32 b = fish_text();
                if (!b || fish_draft.x < 32 || fish_draft.z < 32 || fish_draft.x >= 3552 ||
                    fish_draft.z >= 3552 ||
                    !FN(b + REL_FISH_WATER_CHECK, int (*)(const Vec *))(&fish_draft)) {
                    extended_error("CHOOSE VALID OPEN WATER");
                    break;
                }
                *(Vec *)(f + 0x1a0) = *(Vec *)(f + 0x1ac) = *(Vec *)(f + 0x1d0) = fish_draft;
            }
        }
        break;
    }
}
=======
/* Extra debugging pages. All changes use the current local world. */
static int animation_target, animation_id, player_action_id, cat_section, cat_page;
static int shoe_color, shoe_type = 1, hair_style, hair_color, fortune_kind;
static int bookmark_slot, bookmark_page;
static struct {
    u32 valid, room;
    Vec pos;
    s16 yaw;
    u8 town[0x15];
} bookmarks[8];
static int fish_slot, fish_type;
static u32 fish_ptr, fish_manager_id;
static Vec fish_draft;
static int ext_input_row;
static int emote_back = PLAYER_ADV;
static int catalog_back = SHOP_SERVICES;
static int movement_back = PLAYER;
static int bookmark_back = MOVEMENT;
/* OSLink updates the module queue and section table on scene changes. Resolve
 * the loaded section for each operation before following native callbacks. */
static u32 trainer_rel_section_info(u32 id, u32 section, u32 minimum_size, int executable, u32 *size_out) {
    u8 *module = *(u8 **)0x800030c8;
    for (int count = 0; count < 128 && ptr(module, 0x18); ++count, module = (u8 *)W(module, 4)) {
        if (W(module, 0) != id) {
            continue;
        }
        u32 *table = (u32 *)W(module, 0x10);
        if (W(module, 0xc) <= section || !ptr(table, (section + 1) * 8)) {
            return 0;
        }
        u32 address = table[section * 2], size = table[section * 2 + 1];
        if ((executable && !(address & 1)) || size < minimum_size) {
            return 0;
        }
        address &= ~3u;
        if (!ptr((void *)address, size)) {
            return 0;
        }
        *size_out = size;
        return address;
    }
    return 0;
}
static u32 trainer_rel_section(u32 id, u32 section, u32 minimum_size, int executable) {
    u32 size;
    u32 address = trainer_rel_section_info(id, section, minimum_size, executable, &size);
    return address && (!executable || size == minimum_size) ? address : 0;
}
#include "insects.h"
static const char *cat_labels[] = {
    "FURNITURE", "WALLPAPER", "FLOORING",  "CLOTHING", "HATS / ACCESSORIES", "STATIONERY",
    "GYROIDS",   "FOSSILS",   "PAINTINGS", "MUSIC",    "OTHER CATALOG ITEMS"};
/* Native BITM categories. Hats/accessories share the catalog tab. Other is
 * any remaining catalogable kind; the encyclopedia is deliberately separate. */
static const int cat_kinds[] = {3, 1, 2, 4, 5, 9, 12, 11, 13, 14, -1};
static int cat_match(u8 *q, int k) {
    if (!ptr(q, 0x18c) || W(q, 0) != 0x4249544d || H(q, 0x10) != 0x1701 || H(q, 8) >= 0x1000 ||
        !(B(q, 0x187) & 2)) {
        return 0;
    }
    int n = B(q, 0x166);
    if (n == 7 || n == 8) {
        return 0;
    }
    if (k == 4) {
        return n == 5 || n == 6;
    }
    if (k == 10) {
        for (int i = 0; i < 10; i++) {
            if (n == cat_kinds[i] || n == 6) {
                return 0;
            }
        }
        return 1;
    }
    return n == cat_kinds[k];
}
/* Build one compact index per catalog entry, not per rendered frame. */
static u16 cat_ids[0xb15];
static u8 cat_groups[0xb15];
static u16 cat_totals[11], cat_owned[11];
static int cat_total;
static int cat_registered(int id) {
    u8 *p = priv();
    if (!p || id < 0x9000 || id >= 0xd000) {
        return 0;
    }
    u16 base = (id - 0x9000) >> 2;
    return !!(B(p, 0x83fa + (base >> 3)) & (1 << (base & 7)));
}
static void cat_recount(void) {
    for (int k = 0; k < 11; k++) {
        cat_owned[k] = 0;
    }
    for (int i = 0; i < cat_total; i++) {
        if (cat_registered(cat_ids[i])) {
            cat_owned[cat_groups[i]]++;
        }
    }
}
static void cat_prepare(void) {
    u8 *b = bank();
    cat_total = 0;
    for (int k = 0; k < 11; k++) {
        cat_totals[k] = 0;
    }
    if (b) {
        for (int i = 0; i < 0xb15; i++) {
            u8 *q = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, i);
            for (int k = 0; k < 11; k++) {
                if (cat_match(q, k)) {
                    u16 id = 0x9000 + (H(q, 8) << 2);
                    if (FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id) ==
                        i) {
                        cat_ids[cat_total] = id;
                        cat_groups[cat_total++] = k;
                        cat_totals[k]++;
                    }
                    break;
                }
            }
        }
    }
    cat_recount();
}
static int cat_count(int k, int registered) {
    return registered ? cat_owned[k] : cat_totals[k];
}
static int cat_nth(int k, int n) {
    for (int i = 0; i < cat_total; i++) {
        if (cat_groups[i] == k && n-- == 0) {
            return cat_ids[i];
        }
    }
    return -1;
}
static void cat_change(int id, int on) {
    u8 *p = priv();
    if (!p || id < 0x9000 || id >= 0xd000) {
        return;
    }
    u16 base = (id - 0x9000) >> 2;
    if (on) {
        FN(TR_registerItem__10dCatalog_cFUsi, int (*)(void *, u16, int))(p + 0x83fa, id, 1);
    } else {
        B(p, 0x83fa + (base >> 3)) &= ~(1 << (base & 7));
    }
}
static void cat_bulk(int section, int on) {
    for (int i = 0; i < cat_total; i++) {
        if (cat_groups[i] == section) {
            cat_change(cat_ids[i], on);
        }
    }
    cat_recount();
}
static void open_town_name(void) {
    profile_row = 6;
    keyboard(8);
}
/* Menu ID 0x3a maps to profile 0xd3 in native menu table. The native
 * manager owns the REL and GUI lifecycle. Nook dialogue normally consumes
 * the selected item afterwards; this direct opener does not simulate a sale. */
static int current_saved(void);
#include "native_tools.h"
static void open_native_catalog(void) {
    open_native_menu(0x3a);
}
static void open_catalog(int back) {
    catalog_back = back;
    cat_prepare();
    set_screen(CATALOG);
}
static void open_emotes(int back) {
    emote_back = back;
    set_screen(EMOTES);
}
static int bookmark_spawn_ok(u32 r) {
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(r);
    if (!ptr(d, 8) || H(d, 0) > 128) {
        return 0;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 0;
    }
    for (int i = 0; i < H(d, 0); i++) {
        u8 *q = e + i * 8, *v = (u8 *)W(q, 4);
        if (H(q, 0) == 1 && H(q, 2) && ptr(v, 24) && W(v, 0x14) == 8) {
            return 1;
        }
    }
    return 0;
}
static int current_saved(void) {
    u8 *p = priv();
    return p && p == FN(TR_getCurrentPlayer__12dPlayerMgr_cFv, u8 * (*)(void))();
}
static u8 *fish_manager(void) {
    if (scene() != 0 || loading() || saving() || !local_session()) {
        return 0;
    }
    u8 *m = *(u8 **)TR_lbl_8074E840;
    return ptr(m, 0x218) && B(m, 0xa) == 1 && !B(m, 0xb) && H(m, 8) == 0xb2 ? m : 0;
}
static u8 *fish_at(int i) {
    u8 *m = fish_manager();
    if (!m || i < 0 || i >= 8) {
        return 0;
    }
    u8 *f = (u8 *)W(m, 0x138 + 4 * i);
    return ptr(f, 0x258) && W(f, 0x240) == (u32)i && !W(f, 0x244) && !B(f, 0x256) ? f : 0;
}
static u8 *fish_selected(void) {
    u8 *m = fish_manager(), *f = fish_at(fish_slot);
    return m && W(m, 0) == fish_manager_id && f && (u32)f == fish_ptr ? f : 0;
}
static u32 fish_text(void) {
    u8 *manager = fish_manager();
    if (!manager) {
        return 0;
    }
    u32 *vtable = (u32 *)W(manager, 0x60);
    u32 base = trainer_rel_section(REL_FISH_MODULE, 1, REL_FISH_TEXT_SIZE, 1);
    if (!base || !ptr(vtable, 0x50)) {
        return 0;
    }
    int create = 0, execute = 0;
    for (int i = 0; i < 20; ++i) {
        create |= vtable[i] == base + REL_FISH_CREATE;
        execute |= vtable[i] == base + REL_FISH_EXECUTE;
    }
    return create && execute ? base : 0;
}
static const char *fish_names[] = {"BITTERLING",
                                   "PALE CHUB",
                                   "CRUCIAN CARP",
                                   "DACE",
                                   "BARBEL STEED",
                                   "CARP",
                                   "KOI",
                                   "GOLDFISH",
                                   "POPEYED GOLDFISH",
                                   "KILLIFISH",
                                   "CRAWFISH",
                                   "FROG",
                                   "FRESHWATER GOBY",
                                   "LOACH",
                                   "CATFISH",
                                   "EEL",
                                   "GIANT SNAKEHEAD",
                                   "BLUEGILL",
                                   "YELLOW PERCH",
                                   "BLACK BASS",
                                   "PIKE",
                                   "POND SMELT",
                                   "SWEETFISH",
                                   "CHERRY SALMON",
                                   "CHAR",
                                   "RAINBOW TROUT",
                                   "STRINGFISH",
                                   "SALMON",
                                   "KING SALMON",
                                   "GUPPY",
                                   "ANGELFISH",
                                   "NEON TETRA",
                                   "PIRANHA",
                                   "AROWANA",
                                   "DORADO",
                                   "GAR",
                                   "ARAPAIMA",
                                   "SEA BUTTERFLY",
                                   "JELLYFISH",
                                   "SEAHORSE",
                                   "CLOWNFISH",
                                   "SURGEONFISH",
                                   "BUTTERFLY FISH",
                                   "NAPOLEONFISH",
                                   "ZEBRA TURKEYFISH",
                                   "PUFFER FISH",
                                   "HORSE MACKEREL",
                                   "BARRED KNIFEJAW",
                                   "SEA BASS",
                                   "RED SNAPPER",
                                   "DAB",
                                   "OLIVE FLOUNDER",
                                   "SQUID",
                                   "OCTOPUS",
                                   "LOBSTER",
                                   "MORAY EEL",
                                   "FOOTBALL FISH",
                                   "TUNA",
                                   "BLUE MARLIN",
                                   "RAY",
                                   "OCEAN SUNFISH",
                                   "HAMMERHEAD SHARK",
                                   "SHARK",
                                   "COELACANTH"};
static const char *fish_name(int n) {
    return n >= 0 && n < 64 ? fish_names[n] : "TRASH / SPECIAL";
}
static int fish_page;
static int extended_count(void) {
    switch (screen) {
    case TOOLS:
        return 7;
    case SETTINGS:
        return 3;
    case ABOUT:
        return 1;
    case BOOKMARKS:
        return bookmark_page ? 1 : 7;
    case BOOKMARK_DETAIL:
        return 3;
    case PLAYER_ADV:
        return 3;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        return storage_count();
    case NATIVE_MENUS:
        return min(7, 122 - native_menu_page * 7);
    case MOVEMENT:
        return 7;
    case INSECT_LIST:
        return max(1, min(7, insect_count() - insect_page * 7));
    case INSECT_EDIT:
        return 6;
    case EMOTES:
        return 4;
    case CATALOG:
        return 3;
    case CATALOG_SECTIONS:
        return cat_page ? 4 : 7;
    case CATALOG_SECTION:
        return 3;
    case CATALOG_ITEMS:
        return max(1, min(7, cat_count(cat_section, 0) - cat_page * 7));
    case SERVICE_HAIR:
        return 3;
    case SERVICE_SHOE:
        return 3;
    case SERVICE_FORTUNE:
        return 2;
    case ANIMATIONS:
        return animation_target ? 3 : 4;
    case FISH_LIST:
        return fish_page ? 1 : 7;
    case FISH_EDIT:
        return 6;
    default:
        return 1;
    }
}
static void extended_render(void) {
    u8 *p = priv(), *a = active_player();
    switch (screen) {
    case TOOLS:
        line(0, "TOOLS / ACCF TRAINER v" TRAINER_VERSION "");
        line(1, "COMMAND CONSOLE");
        line(2, "MOVEMENT / TELEPORTS");
        line(3, "FISH EDITOR");
        line(4, "INSECT EDITOR");
        line(5, "RELOAD WORLD / CURRENT SCENE");
        line(6, "NATIVE MENUS");
        line(7, "SETTINGS / ABOUT");
        break;
    case SETTINGS:
        line(0, "TRAINER SETTINGS");
        line(1, "BYPASS ROVER: ");
        add(1, bypass_rover ? "ON" : "OFF");
        line(2, "SKIP 6 AM SEQUENCE: ");
        add(2, skip_6am_sequence ? "ON" : "OFF");
        line(3, "ABOUT / CONTROLS");
        line(7, "Daily town updates still run normally.");
        line(8, "A TOGGLE / SELECT   B BACK");
        break;
    case ABOUT:
        line(0, "ACCF TRAINER v" TRAINER_VERSION " - " TRAINER_REGION "");
        line(1, "BACK");
        line(2, "NINTENDO - ANIMAL CROSSING / ORIGINAL GAME");
        line(3, "CF-DECOMP CONTRIBUTORS - NATIVE REFERENCE");
        line(4, "RIIVOLUTION / DOLPHIN DEVELOPERS");
        line(5, "MOD AUTHOR - rydoginator");
        line(6, "HOME OPENS. D-PAD OR POINTER, A SELECT, B BACK.");
        line(7, "USB OR ON-SCREEN KEYBOARD.");
        line(8, "BACK UP SAVES BEFORE EDITING. VERSION " TRAINER_VERSION "");
        break;
    case BOOKMARKS:
        line(0, "TELEPORTS / SESSION SLOTS - LEFT/RIGHT PAGE");
        for (int i = 0; i < 7; i++) {
            int k = bookmark_page * 7 + i;
            if (k >= 8) {
                break;
            }
            line(i + 1, "SLOT ");
            dec(i + 1, k + 1);
            add(i + 1, ": ");
            if (bookmarks[k].valid) {
                add(i + 1, rooms[bookmarks[k].room]);
                add(i + 1, " XZ ");
                number(i + 1, bookmarks[k].pos.x);
                add(i + 1, ",");
                number(i + 1, bookmarks[k].pos.z);
            } else {
                add(i + 1, "EMPTY");
            }
        }
        line(8, "A OPEN SLOT / SAVE OR LOAD");
        break;
    case BOOKMARK_DETAIL:
        line(0, "TELEPORT SLOT ");
        dec(0, bookmark_slot + 1);
        line(1, "SAVE CURRENT POSITION");
        line(2, "LOAD SAVED POSITION");
        line(3, "CLEAR SLOT");
        line(8, "SLOTS LAST UNTIL GAME RESTART");
        break;
    case PLAYER_ADV:
        line(0, "PLAYER EMOTICONS / ANIMATION");
        line(1, "EMOTICON SLOTS (4)");
        line(2, "ANIMATION / NATIVE PLAYER ACTION");
        line(3, "RESIDENTS / LOAD PLAYER");
        break;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        storage_render();
        break;
    case NATIVE_MENUS:
        line(0, "NATIVE MENUS / PAGE ");
        dec(0, native_menu_page + 1);
        for (int i = 0; i < extended_count(); i++) {
            int n = native_menu_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, n, 2);
            add(i + 1, " ");
            add(i + 1, native_menu_title(n));
            if (!native_menu_allowed(n)) {
                add(i + 1, " [CONTEXT]");
            }
        }
        line(8, "A OPEN SUPPORTED MENU   LEFT/RIGHT PAGE");
        break;
    case MOVEMENT:
        line(0, "MOVEMENT / LOCAL PLAYER");
        if (a) {
            rownum(1, "X", POS(a).x);
            rownum(2, "Y", POS(a).y);
            rownum(3, "Z", POS(a).z);
        } else {
            line(1, "X: NO PLAYER");
            line(2, "Y: NO PLAYER");
            line(3, "Z: NO PLAYER");
        }
        line(4, "MOVEMENT SPEED MULTIPLIER < ");
        number(4, movement_scale);
        add(4, "X >");
        line(5, "NOCLIP < ");
        add(5, movement_noclip ? "ON >" : "OFF >");
        line(6, "TELEPORT BOOKMARKS");
        line(7, "TELEPORT TO ROOM");
        line(8, "A EDIT / SELECT   LEFT RIGHT STEP");
        break;
    case INSECT_LIST:
        line(0, "INSECTS / ACTIVE TOWN LIST");
        for (int i = 0; i < extended_count(); i++) {
            u8 *f = insect_at(insect_page * 7 + i);
            line(i + 1, f ? insect_names[W(f, 0x2f0)] : "NO LIVE INSECTS");
            if (f) {
                add(i + 1, " #");
                dec(i + 1, W(f, 0x2fc));
            }
        }
        line(8, insect_pending.mgr ? "NATIVE RESPAWN PENDING" : "A EDIT INSECT   LEFT/RIGHT PAGE");
        break;
    case INSECT_EDIT: {
        u8 *f = insect_selected();
        line(0, f ? insect_names[W(f, 0x2f0)] : "INSECT EXPIRED");
        line(1, "SPECIES < ");
        add(1, insect_names[insect_kind]);
        add(1, " >");
        rownum(2, "X", insect_draft.x);
        rownum(3, "Y", insect_draft.y);
        rownum(4, "Z", insect_draft.z);
        line(5, "APPLY / RESPAWN NATIVE INSECT");
        line(6, "TELEPORT PLAYER TO INSECT");
        line(8, "NATIVE HABITAT RULES STILL APPLY");
        break;
    }
    case EMOTES:
        line(0, "PLAYER EMOTICONS / FOUR SAVED SLOTS");
        for (int i = 0; i < 4; i++) {
            line(i + 1, "SLOT ");
            dec(i + 1, i + 1);
            add(i + 1, " < ");
            if (p && B(p, 0x8614 + i) < 30) {
                dec(i + 1, B(p, 0x8614 + i));
            } else {
                add(i + 1, "EMPTY");
            }
            add(i + 1, " >");
        }
        line(8, "LEFT/RIGHT CHANGE   A NEXT   RELOAD TO REFRESH");
        break;
    case CATALOG:
        line(0, "CATALOG / SELECTED RESIDENT");
        line(1, "EDIT / FILL OR CLEAR SECTIONS");
        line(2, "FILL ALL CATALOG SECTIONS");
        line(3, "CLEAR ALL CATALOG SECTIONS");
        line(8, warp_confirm >= 1 ? "A AGAIN TO CONFIRM" : "A SELECT   B BACK");
        break;
    case CATALOG_SECTIONS:
        line(0, "CATALOG SECTIONS / PAGE ");
        dec(0, cat_page + 1);
        for (int i = 0; i < extended_count(); i++) {
            int k = cat_page * 7 + i;
            line(i + 1, cat_labels[k]);
            add(i + 1, " ");
            dec(i + 1, cat_count(k, 1));
            add(i + 1, "/");
            dec(i + 1, cat_count(k, 0));
        }
        line(8, "A SELECT   LEFT/RIGHT PAGE");
        break;
    case CATALOG_SECTION:
        line(0, cat_labels[cat_section]);
        line(1, "EDIT INDIVIDUAL ITEMS");
        line(2, "FILL SECTION");
        line(3, "CLEAR SECTION");
        line(8, warp_confirm >= 0 ? "A AGAIN TO CONFIRM" : "A SELECT");
        break;
    case CATALOG_ITEMS:
        line(0, cat_labels[cat_section]);
        for (int i = 0; i < extended_count(); i++) {
            int id = cat_nth(cat_section, cat_page * 7 + i);
            if (id < 0) {
                line(i + 1, "NO ITEMS");
                break;
            }
            line(i + 1, cat_registered(id) ? "ON  " : "OFF ");
            item_label(i + 1, id);
        }
        line(8, "A TOGGLE CATALOG ENTRY   LEFT/RIGHT PAGE");
        break;
    case SERVICE_HAIR:
        line(0, "SHAMPOODLE / NATIVE HAIR CHANGE");
        line(1, "HAIR STYLE < ");
        dec(1, hair_style);
        add(1, " >");
        line(2, "HAIR COLOR < ");
        dec(2, hair_color);
        add(2, " >");
        line(3, "APPLY HAIR CHANGE TO LIVE PLAYER");
        line(8, "LEFT/RIGHT SELECT  A APPLY  NO SHOP FEE");
        break;
    case SERVICE_SHOE:
        line(0, "KICKS / NATIVE SHOE CHANGE");
        line(1, "SHOE COLOR < ");
        dec(1, shoe_color);
        add(1, " >");
        line(2, "SHOE TYPE < ");
        dec(2, shoe_type);
        add(2, " >");
        line(3, "APPLY DURING NATIVE KICKS SERVICE");
        line(8, "NATIVE KICKS SERVICE MUST BE ACTIVE");
        break;
    case SERVICE_FORTUNE:
        line(0, "KATRINA / DAILY FORTUNE");
        line(1, "FORTUNE < ");
        add(1, (const char *[]){"NONE", "LOVE", "FRIENDSHIP", "MONEY", "ITEM"}[fortune_kind]);
        add(1, " >");
        line(2, "APPLY SAVED FORTUNE");
        line(8, "DAILY EFFECT ONLY - NOT A SERVICE CUTSCENE");
        break;
    case ANIMATIONS: {
        u8 *t = animation_target ? selected() : a;
        line(0, t ? actor_name(H(t, 8)) : "NO LIVE ACTOR");
        line(1, animation_target ? "NPC ANIMATION ID < " : "PLAYER ANIMATION ID < ");
        hex(1, animation_id, 3);
        add(1, " >");
        if (!animation_target) {
            add(1, " ");
            add(1, player_animation_names[animation_id]);
        }
        line(2, "PLAY NATIVE ANIMATION");
        line(3, animation_target ? "MEMORY / MOTION EDIT" : "RETURN TO IDLE");
        if (!animation_target) {
            line(4, "NATIVE ACTION < ");
            hex(4, player_action_id, 2);
            add(4, player_action_id == 0 ? " IDLE >" : player_action_id == 1 ? " WALK >" : " RUN >");
        }
        line(8, "LEFT/RIGHT SELECT   A PLAY   B BACK");
        break;
    }
    case FISH_LIST:
        line(0, "FISH / TOWN SHADOWS");
        for (int i = 0; i < extended_count(); i++) {
            int k = fish_page * 7 + i;
            u8 *f = fish_at(k);
            line(i + 1, "SLOT ");
            dec(i + 1, k);
            add(i + 1, " ");
            add(i + 1, f ? fish_name(W(f, 0x248)) : "EMPTY");
        }
        line(8, "A EDIT FISH   LEFT/RIGHT PAGE");
        break;
    case FISH_EDIT: {
        u8 *f = fish_selected();
        line(0, f ? fish_name(W(f, 0x248)) : "FISH EXPIRED");
        line(1, "SPECIES < ");
        add(1, fish_name(fish_type));
        add(1, " >");
        line(2, "X ");
        number(2, fish_draft.x);
        line(3, "Y ");
        number(3, fish_draft.y);
        line(4, "Z ");
        number(4, fish_draft.z);
        line(5, "APPLY / RESPAWN NATIVE FISH");
        line(6, "TELEPORT PLAYER TO FISH (LIVE XYZ)");
        line(8, "A EDIT COORDINATE / APPLY; KEEP IN WATER");
        break;
    }
    }
}
static int extended_back(void) {
    switch (screen) {
    case TOOLS:
        set_screen(MAIN);
        return 1;
    case ABOUT:
        set_screen(SETTINGS);
        return 1;
    case SETTINGS:
    case FISH_LIST:
    case INSECT_LIST:
    case NATIVE_MENUS:
        set_screen(TOOLS);
        return 1;
    case BOOKMARKS:
        set_screen(bookmark_back);
        return 1;
    case MOVEMENT:
        set_screen(movement_back);
        return 1;
    case INSECT_EDIT:
        set_screen(INSECT_LIST);
        return 1;
    case BOOKMARK_DETAIL:
        set_screen(BOOKMARKS);
        return 1;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
    case PLAYER_ADV:
        set_screen(PLAYER);
        return 1;
    case EMOTES:
        set_screen(emote_back);
        return 1;
    case CATALOG:
        set_screen(catalog_back);
        return 1;
    case CATALOG_SECTIONS:
        set_screen(CATALOG);
        return 1;
    case CATALOG_SECTION:
        cat_page = cat_section / 7;
        set_screen(CATALOG_SECTIONS);
        cursor = cat_section % 7;
        return 1;
    case CATALOG_ITEMS:
        set_screen(CATALOG_SECTION);
        return 1;
    case SERVICE_HAIR:
    case SERVICE_SHOE:
    case SERVICE_FORTUNE:
        set_screen(SHOP_SERVICES);
        return 1;
    case ANIMATIONS:
        set_screen(animation_target ? DETAIL : PLAYER_ADV);
        return 1;
    case FISH_EDIT:
        set_screen(FISH_LIST);
        return 1;
    default:
        return 0;
    }
}
static int extended_adjust(int d, int big) {
    u8 *p = priv(), *a = active_player();
    switch (screen) {
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        storage_page = max(0, min((storage_limit() - 1) / 7, storage_page + d));
        cursor = 0;
        return 1;
    case NATIVE_MENUS:
        native_menu_page = max(0, min(17, native_menu_page + d));
        cursor = 0;
        return 1;
    case BOOKMARKS:
        bookmark_page = max(0, min(1, bookmark_page + d));
        cursor = 0;
        return 1;
    case MOVEMENT:
        if (cursor < 3 && safe(a)) {
            Vec v = POS(a);
            ((float *)&v)[cursor] += d * (big ? 10 : 1);
            teleport(a, v);
        } else if (cursor == 3) {
            float f = movement_scale + d * (big ? 1.f : .25f);
            movement_scale = f < .25f ? .25f : f > 4.f ? 4.f : f;
        } else if (cursor == 4) {
            movement_noclip = d > 0;
        }
        return 1;
    case INSECT_LIST:
        insect_page = max(0, min(max(0, (insect_count() - 1) / 7), insect_page + d));
        cursor = 0;
        return 1;
    case INSECT_EDIT:
        if (cursor == 0) {
            insect_kind = (insect_kind + d + 64) % 64;
        } else if (cursor <= 3) {
            ((float *)&insect_draft)[cursor - 1] += d * (big ? 10 : 1);
        }
        return 1;
    case EMOTES:
        if (p) {
            int v = B(p, 0x8614 + cursor);
            v = v < 30 ? v : 30;
            v = (v + d + 31) % 31;
            FN(TR_set__15dPrivateSlots_cFiUc, void (*)(void *, int, u8))(p + 0x8614, cursor,
                                                                         v == 30 ? 0xff : v);
        }
        return 1;
    case CATALOG_SECTIONS:
        cat_page = max(0, min(1, cat_page + d));
        cursor = 0;
        return 1;
    case CATALOG_ITEMS:
        cat_page = max(0, min(max(0, (cat_count(cat_section, 0) - 1) / 7), cat_page + d));
        cursor = 0;
        return 1;
    case SERVICE_HAIR:
        if (cursor == 0) {
            hair_style = (hair_style + d + 26) % 26;
        } else if (cursor == 1) {
            hair_color = (hair_color + d + 8) % 8;
        }
        return 1;
    case SERVICE_SHOE:
        if (cursor == 0) {
            shoe_color = (shoe_color + d + 12) % 12;
        } else if (cursor == 1) {
            shoe_type = (shoe_type + d + 4) % 4;
        }
        return 1;
    case SERVICE_FORTUNE:
        fortune_kind = (fortune_kind + d + 5) % 5;
        return 1;
    case ANIMATIONS:
        if (cursor == 0) {
            int n = 0x1bc;
            animation_id = (animation_id + d * (big ? 16 : 1) + n) % n;
        } else if (cursor == 3 && !animation_target) {
            player_action_id = (player_action_id + d + 3) % 3;
        }
        return 1;
    case FISH_LIST:
        fish_page = max(0, min(1, fish_page + d));
        cursor = 0;
        return 1;
    case FISH_EDIT:
        if (cursor == 0) {
            fish_type = (fish_type + d + 64) % 64;
        } else if (cursor <= 3) {
            float v = d * (big ? 10 : 1);
            if (cursor == 1) {
                fish_draft.x += v;
            } else if (cursor == 2) {
                fish_draft.y += v;
            } else {
                fish_draft.z += v;
            }
        }
        return 1;
    default:
        return 0;
    }
}
static void extended_error(const char *s) {
    status(s);
    notice(screen);
}
static void extended_submit(const char *s) {
    float f;
    if (!parse_float(s, &f)) {
        extended_error("INVALID NUMBER");
        return;
    }
    if (screen == FISH_EDIT) {
        if (!fish_selected()) {
            extended_error("FISH EXPIRED");
            return;
        }
        if (ext_input_row == 1) {
            fish_draft.x = f;
        } else if (ext_input_row == 2) {
            fish_draft.y = f;
        } else if (ext_input_row == 3) {
            fish_draft.z = f;
        }
    } else if (screen == MOVEMENT) {
        u8 *a = active_player();
        if (ext_input_row == 3) {
            if (f >= .25f && f <= 4.f) {
                movement_scale = f;
            } else {
                extended_error("SPEED RANGE 0.25 - 4.0");
            }
        } else if (ext_input_row < 3 && safe(a)) {
            Vec v = POS(a);
            ((float *)&v)[ext_input_row] = f;
            if (!teleport(a, v)) {
                extended_error("POSITION REJECTED");
            }
        } else {
            extended_error("NO LIVE PLAYER");
        }
    } else if (screen == INSECT_EDIT) {
        if (!insect_selected()) {
            extended_error("INSECT EXPIRED");
            return;
        }
        if (ext_input_row >= 1 && ext_input_row <= 3) {
            ((float *)&insect_draft)[ext_input_row - 1] = f;
        }
    }
}
static void extended_activate(u8 *a) {
    u8 *p = priv();
    switch (screen) {
    case TOOLS:
        switch (cursor) {
        case 0:
            keyboard(2);
            return;
        case 1:
            movement_back = TOOLS;
            set_screen(MOVEMENT);
            return;
        case 2:
            fish_page = 0;
            set_screen(FISH_LIST);
            return;
        case 3:
            insect_page = 0;
            set_screen(INSECT_LIST);
            return;
        case 4:
            if (request_clock_reload()) {
                close_session();
            } else {
                extended_error("SCENE RELOAD UNAVAILABLE");
            }
            return;
        case 5:
            native_menu_page = 0;
            set_screen(NATIVE_MENUS);
            return;
        case 6:
            set_screen(SETTINGS);
            return;
        }
        break;
    case SETTINGS:
        if (cursor == 0) {
            bypass_rover = !bypass_rover;
        } else if (cursor == 1) {
            skip_6am_sequence = !skip_6am_sequence;
        } else if (cursor == 2) {
            set_screen(ABOUT);
        }
        break;
    case ABOUT:
        set_screen(SETTINGS);
        break;
    case BOOKMARKS:
        bookmark_slot = bookmark_page * 7 + cursor;
        if (bookmark_slot < 8) {
            set_screen(BOOKMARK_DETAIL);
        }
        break;
    case BOOKMARK_DETAIL: {
        u8 *t = town_data();
        int i = bookmark_slot;
        if (i >= 8 || !t) {
            extended_error("NO ACTIVE TOWN");
            break;
        }
        if (cursor == 0) {
            if (!safe(a)) {
                extended_error("NO LIVE PLAYER");
                break;
            }
            bookmarks[i].valid = 1;
            bookmarks[i].room = scene();
            bookmarks[i].pos = POS(a);
            bookmarks[i].yaw = H(a, 0x7e);
            memcpy(bookmarks[i].town, t + TR_TOWN_ID, 0x15);
        } else if (cursor == 2) {
            bookmarks[i].valid = 0;
        } else {
            if (!bookmarks[i].valid || !bytes_eq(t + TR_TOWN_ID, bookmarks[i].town, 0x15) ||
                !warp_safe(a)) {
                extended_error("SLOT EMPTY / WRONG TOWN / WARP UNAVAILABLE");
                break;
            }
            u32 r = bookmarks[i].room;
            if (r == scene()) {
                teleport(a, bookmarks[i].pos);
                H(a, 0x7e) = H(a, 0x84) = bookmarks[i].yaw;
            } else {
                void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
                if (room_risky(r) || !bookmark_spawn_ok(r) ||
                    !FN(TR_request__14dSceneChange_cFUcPC7mVec3_cUlsii,
                        int (*)(void *, u8, const Vec *, u32, s16, int, int))(c, r, &bookmarks[i].pos, 8,
                                                                              bookmarks[i].yaw, 2, 2)) {
                    extended_error("BOOKMARK WARP REFUSED");
                    break;
                }
                close_session();
            }
        }
        break;
    }
    case PLAYER_ADV:
        if (cursor == 0) {
            emote_back = PLAYER_ADV;
            set_screen(EMOTES);
        } else if (cursor == 1) {
            animation_target = 0;
            animation_id = 0;
            set_screen(ANIMATIONS);
        } else {
            set_screen(PLAYER_RESIDENTS);
        }
        break;
    case PLAYER_INVENTORY:
    case PLAYER_CLOSET:
        edit_item_keyboard(screen, cursor);
        break;
    case NATIVE_MENUS:
        open_native_menu(native_menu_page * 7 + cursor);
        break;
    case MOVEMENT:
        if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
        } else if (cursor == 4) {
            movement_noclip = !movement_noclip;
        } else if (cursor == 5) {
            bookmark_page = 0;
            bookmark_back = MOVEMENT;
            set_screen(BOOKMARKS);
        } else {
            room_page = 0;
            set_screen(ROOMS);
        }
        break;
    case INSECT_LIST: {
        u8 *m = insect_manager(), *f = insect_at(insect_page * 7 + cursor);
        if (!m || !f) {
            extended_error("NO LIVE INSECT");
            break;
        }
        insect_ptr = (u32)f;
        insect_serial = W(f, 0x2fc);
        insect_mgr_id = W(m, 0);
        insect_kind = W(f, 0x2f0);
        insect_draft = *(Vec *)(f + 0x1a0);
        set_screen(INSECT_EDIT);
        break;
    }
    case INSECT_EDIT:
        if (cursor == 0) {
            extended_adjust(1, 0);
        } else if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
        } else if (cursor == 4) {
            if (insect_apply()) {
                set_screen(INSECT_LIST);
                close_session();
            } else {
                extended_error("INSECT NOT AVAILABLE / INVALID LOCATION");
            }
        } else {
            u8 *f = insect_selected();
            if (f && safe(a) && teleport(a, *(Vec *)(f + 0x1a0))) {
                close_session();
            } else {
                extended_error("NO LIVE INSECT / PLAYER");
            }
        }
        break;
    case EMOTES:
        extended_adjust(1, 0);
        break;
    case CATALOG:
        if (!p || !bank()) {
            extended_error("SELECT SAVED PLAYER / ITEM BANK");
            break;
        }
        if (cursor == 0) {
            cat_page = 0;
            set_screen(CATALOG_SECTIONS);
        } else if (warp_confirm != cursor) {
            warp_confirm = cursor;
        } else {
            for (int k = 0; k < 11; k++) {
                cat_bulk(k, cursor == 1);
            }
            warp_confirm = -1;
        }
        break;
    case CATALOG_SECTIONS:
        cat_section = cat_page * 7 + cursor;
        set_screen(CATALOG_SECTION);
        break;
    case CATALOG_SECTION:
        if (cursor == 0) {
            cat_page = 0;
            set_screen(CATALOG_ITEMS);
        } else if (warp_confirm != cursor) {
            warp_confirm = cursor;
        } else {
            cat_bulk(cat_section, cursor == 1);
            warp_confirm = -1;
        }
        break;
    case CATALOG_ITEMS: {
        int id = cat_nth(cat_section, cat_page * 7 + cursor);
        if (id >= 0) {
            cat_change(id, !cat_registered(id));
            cat_recount();
        }
        break;
    }
    case SERVICE_HAIR:
        if (cursor < 2) {
            extended_adjust(1, 0);
            break;
        }
        if (!warp_safe(a) || !current_saved()) {
            extended_error("SELECT ACTIVE RESIDENT / LEAVE DIALOGUE");
            break;
        }
        close_session();
        FN(TR_fn_800FDD8C, int (*)(u32, u32))(hair_style, hair_color);
        break;
    case SERVICE_SHOE:
        if (cursor < 2) {
            extended_adjust(1, 0);
            break;
        }
        if (!safe(a) || !current_saved() || W(a, 0x222c) != 0xa7) {
            extended_error("KICKS SHOE SERVICE NOT ACTIVE");
            break;
        }
        if (FN(TR_fn_80100714, int (*)(u8, u8))(shoe_color, shoe_type)) {
            close_session();
            FN(TR_fn_801012FC, int (*)(void))();
        } else {
            extended_error("NATIVE SHOE CHANGE REFUSED");
        }
        break;
    case SERVICE_FORTUNE:
        if (cursor == 0) {
            extended_adjust(1, 0);
        } else if (p) {
            B(p, 0x83f9) = fortune_kind;
        }
        break;
    case ANIMATIONS:
        if (cursor == 0) {
            extended_adjust(1, 0);
            break;
        }
        if (cursor == 2 && animation_target) {
            memoff = 0;
            set_screen(MEMORY);
            break;
        }
        if (!safe(a)) {
            extended_error("NO ACTIVE WORLD");
            break;
        }
        if (animation_target) {
            u8 *t = selected();
            if (!t || H(t, 8) < 0x4c || H(t, 8) > 0xa1 || !ptr(t, 0x194ac)) {
                extended_error("NO SUPPORTED NPC ANIMATION TARGET");
                break;
            }
            if (FN(TR_requestAnm__Q28dAcNpc_c8action_cFiiffiUc,
                   int (*)(void *, int, int, float, float, int, u8))(t + 0x16c0, 2, animation_id, 0.f, 4.f,
                                                                     0, 0)) {
                close_session();
            } else {
                extended_error("NPC ACTION REQUEST REFUSED");
            }
        } else {
            if (!warp_safe(a)) {
                extended_error("LEAVE DIALOGUE FIRST");
                break;
            }
            if (cursor == 3) {
                u32 r = trainer_player_rel();
                if (!r || trainer_dialogue_visible()) {
                    extended_error("NATIVE ACTION UNAVAILABLE");
                    break;
                }
                preview_frames = 0;
                trainer_release_move_lock();
                FN(r + REL_PLAYER_SET_ACTION, void (*)(void *, int))(a, player_action_id);
                close_session();
                break;
            }
            if (!player_preview(a, cursor == 2 ? 0 : animation_id, cursor == 2)) {
                extended_error("NATIVE ANIMATION RESOURCE UNAVAILABLE");
                break;
            }
            close_session();
        }
        break;
    case FISH_LIST: {
        int i = fish_page * 7 + cursor;
        u8 *f = fish_at(i), *m = fish_manager();
        if (!f || !m) {
            extended_error("NO LIVE FISH IN SLOT");
            break;
        }
        fish_slot = i;
        fish_ptr = (u32)f;
        fish_manager_id = W(m, 0);
        fish_type = min(63, W(f, 0x248));
        fish_draft = *(Vec *)(f + 0x1ac);
        set_screen(FISH_EDIT);
        break;
    }
    case FISH_EDIT:
        if (cursor == 0) {
            extended_adjust(1, 0);
            break;
        }
        if (cursor <= 3) {
            ext_input_row = cursor;
            keyboard(13);
            break;
        }
        /* Teleport to the current native fish shadow, not the uncommitted draft. */
        if (cursor == 5) {
            u8 *f = fish_selected();
            if (!f || !safe(a)) {
                extended_error("NO LIVE FISH / PLAYER");
                break;
            }
            Vec pos = *(Vec *)(f + 0x1ac);
            if (!teleport(a, pos)) {
                extended_error("INVALID FISH POSITION");
                break;
            }
            close_session();
            return;
        }
        {
            u8 *f = fish_selected(), *m = fish_manager();
            if (!f || !m || W(f, 0x19c) != 0 || W(f, 0x250)) {
                extended_error("FISH NOT SWIMMING / IN USE");
                break;
            } /* Species swap requires deleting and reconstructing the native shadow;
never overwrite mKind while the old model and parameters remain. */
            int old = W(f, 0x248), water = fish_slot >= 4;
            if (fish_type != old) {
                u32 b = fish_text();
                if (!b || (fish_type >= 37) != water) {
                    extended_error("SPECIES / WATER TYPE OR REL UNAVAILABLE");
                    break;
                }
                Vec pos = *(Vec *)(f + 0x1ac);
                if (pos.x != fish_draft.x || pos.z != fish_draft.z) {
                    extended_error("MOVE FISH SEPARATELY BEFORE CHANGING SPECIES");
                    break;
                }
                s16 ang[3] = {H(f, 0x200), H(f, 0x202), H(f, 0x204)};
                if (!FN(b + REL_FISH_DELETE, int (*)(void *, int))(m, fish_slot)) {
                    extended_error("NATIVE FISH DELETE REFUSED");
                    break;
                }
                if (!FN(b + REL_FISH_SPAWN, int (*)(void *, int, int, const Vec *, const s16 *))(
                        m, fish_type, water, &pos, ang)) {
                    FN(b + REL_FISH_SPAWN,
                       int (*)(void *, int, int, const Vec *, const s16 *))(m, old, water, &pos, ang);
                }
                set_screen(FISH_LIST);
            } else {
                u32 b = fish_text();
                if (!b || fish_draft.x < 32 || fish_draft.z < 32 || fish_draft.x >= 3552 ||
                    fish_draft.z >= 3552 ||
                    !FN(b + REL_FISH_WATER_CHECK, int (*)(const Vec *))(&fish_draft)) {
                    extended_error("CHOOSE VALID OPEN WATER");
                    break;
                }
                *(Vec *)(f + 0x1a0) = *(Vec *)(f + 0x1ac) = *(Vec *)(f + 0x1d0) = fish_draft;
            }
        }
        break;
    }
}
>>>>>>> Stashed changes
