<<<<<<< Updated upstream
/* HOME-menu replacement: native scheduler pause, per-open UI cache, native input and GX. */
#define LEFT 1u
#define RIGHT 2u
#define DOWN 4u
#define UP 8u
#define PLUS 16u
#define A_BTN 0x800u
#define B_BTN 0x400u
#define MINUS 0x1000u
#define HOME 0x8000u
#define NAVMASK (LEFT | RIGHT | UP | DOWN | PLUS | MINUS | A_BTN | B_BTN)
enum {
    MAIN,
    PLAYER,
    ROOMS,
    ITEMS,
    ACTORS,
    DETAIL,
    MEMORY,
    NOTICE,
    KEYBOARD,
    WEATHER,
    TIME,
    LOAD_PLAYER,
    EDIT_PLAYER,
    FLAGS,
    SKY,
    RAW_MEMORY,
    RAW_CONFIRM,
    PLAYER_PROFILE,
    RESET_CONFIRM,
    PLAYER_RESIDENTS,
    AUDIO,
    AUDIO_BROWSE,
    TOOLS,
    ABOUT,
    BOOKMARKS,
    BOOKMARK_DETAIL,
    PLAYER_ADV,
    EMOTES,
    CATALOG,
    CATALOG_SECTIONS,
    CATALOG_SECTION,
    CATALOG_ITEMS,
    SERVICE_HAIR,
    SERVICE_SHOE,
    SERVICE_FORTUNE,
    ANIMATIONS,
    FISH_LIST,
    FISH_EDIT,
    MOVEMENT,
    INSECT_LIST,
    INSECT_EDIT,
    PLAYER_INVENTORY,
    PLAYER_CLOSET,
    NATIVE_MENUS,
    TOWN,
    TOWN_GRID_START,
    TOWN_GRID,
    TOWN_TILE,
    TOWN_FLAGS,
    TOWN_VILLAGERS,
    TOWN_RESIDENT,
    TOWN_INFO,
    SHOPS,
    SHOP_STOCK,
    SHOP_SLOT,
    SHOP_TURNIPS,
    SHOP_SERVICES,
    MUSEUM,
    MUSEUM_SECTION,
    MUSEUM_ITEMS,
    SHOP_SEARCH,
    TOWN_ACRES,
    SHOP_AUCTION,
    GROUND_SEARCH,
    GROUND_ITEM,
    NOOK_MENU
};
static int gui_open, screen, cursor, notice_back, keyboard_mode, keyboard_back, keyboard_row,
    warp_confirm = -1;
static u32 prev_hold, release_block;
static int native_home_pending, native_home_authorized;
static u32 native_home_wait;
static int wait_release, pause_owned, pause_pending, load_back, load_edit, flag_bank, flag_page;
static int rover_seen, next_login = -1, next_new;
static u8 next_pid[0x2c];
/* The native USB callback can run asynchronously. Never mutate game or
 * GUI heap memory here. A bounded ring is drained on the frame thread. */
static volatile u32 usb_mode, usb_head, usb_tail;
static volatile u8 usb_keys[64];
static void usb_capture(u32 mode) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    usb_head = usb_tail = 0;
    usb_mode = mode;
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
}
/* Numeric fields use physical HID keys before translated character codes.
 * This avoids NumLock/layout-dependent keypad symbols being passed to floats. */
static u8 usb_decode(u8 hid, u16 code, int numeric) {
    if (hid == 0x28 || hid == 0x58) {
        return 13;
    }
    if (hid == 0x29) {
        return 27;
    }
    if (hid == 0x2a || hid == 0x4c) {
        return 8;
    }
    if (hid >= 0x59 && hid <= 0x61) {
        return (u8)('1' + hid - 0x59);
    }
    if (hid == 0x62) {
        return '0';
    }
    if (hid == 0x63) {
        return '.';
    }
    if (hid == 0x56) {
        return '-';
    }
    if (hid == 0x57) {
        return '+';
    }
    if (numeric) {
        if (hid >= 0x1e && hid <= 0x27) {
            return (u8)('0' + (hid - 0x1d) % 10);
        }
        if (hid == 0x2d) {
            return '-';
        }
        if (hid == 0x37) {
            return '.';
        }
        if (hid == 0x2e) {
            return '+';
        }
        if ((code >= '0' && code <= '9') || code == '-' || code == '+' || code == '.') {
            return (u8)code;
        }
        return 0;
    }
    if (code >= 32 && code <= 126) {
        return (u8)code;
    }
    if (hid >= 4 && hid <= 29) {
        return (u8)('a' + hid - 4);
    }
    if (hid >= 30 && hid <= 39) {
        return (u8)('0' + (hid - 29) % 10);
    }
    if (hid == 44) {
        return ' ';
    }
    if (hid == 0x2d) {
        return '-';
    }
    if (hid == 0x37) {
        return '.';
    }
    return 0;
}
void trainer_usb_event(const u8 *e) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    u32 mode = usb_mode;
    if (mode >= 2 && (W(e, 4) & 1)) {
        u8 ch = usb_decode(B(e, 1), H(e, 12), mode == 3);
        u32 next = (usb_head + 1) & 63;
        if (ch && next != usb_tail) {
            usb_keys[usb_head] = ch;
            usb_head = next;
        }
    }
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
    if (!mode) {
        FN(TR_fn_801F94FC, void (*)(const u8 *))(e);
    }
}
static int usb_pop(void) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    int ch = 0;
    if (usb_tail != usb_head) {
        ch = usb_keys[usb_tail];
        usb_tail = (usb_tail + 1) & 63;
    }
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
    return ch;
}

static Calendar time_draft;
static float pointer_x, pointer_y;
static int pointer_valid, pointer_focus = 1;
static u32 memoff;
static u32 raw_addr = 0x80004000, raw_pending_addr, raw_pending_value;
static int raw_type = 2, raw_pending_type; /* U8, U16, U32, F32 */
static const char *raw_types[] = {"U8", "U16", "U32", "F32"};
static int raw_size(int type) {
    return type == 0 ? 1 : type == 1 ? 2 : 4;
}
static int raw_range(u32 a, u32 n) {
    return n && ((a >= 0x80004000 && a < 0x81800000 && n <= 0x81800000 - a) ||
                 (a >= 0x90000000 && a < 0x94000000 && n <= 0x94000000 - a));
}
static u32 raw_read(u32 a, int type) {
    u32 v = 0;
    for (int i = 0; i < raw_size(type); i++) {
        v = (v << 8) | *(volatile u8 *)(a + i);
    }
    return v;
}

typedef struct {
    char display[NROWS][NCOLS + 1];
    char notice[NROWS][NCOLS + 1];
    char entry[34];
} HomeSession;
static HomeSession *session;
static void *session_heap;
extern char __trainer_base[], __trainer_reserved_end[];
static int raw_write_ok(u32 a, int type) {
    u32 n = raw_size(type);
    if (!raw_range(a, n) || (a & (n - 1))) {
        return 0;
    }
    if (a < (u32)__trainer_reserved_end && a + n > (u32)__trainer_base) {
        return 0;
    }
    if (session && a < (u32)session + sizeof(*session) && a + n > (u32)session) {
        return 0;
    }
    return 1;
}
static void raw_write(u32 a, int type, u32 v) {
    int n = raw_size(type);
    if (n == 1) {
        *(volatile u8 *)a = (u8)v;
    } else if (n == 2) {
        *(volatile u16 *)a = (u16)v;
    } else {
        *(volatile u32 *)a = v;
    }
    FN(TR_DCFlushRange, void (*)(void *, u32))((void *)a, n);
    FN(TR_ICInvalidateRange, void (*)(void *, u32))((void *)a, n);
}

static int open_session(void) {
    void *h = *(void **)TR_g_gameHeap__5mHeap; /* persistent game ExpHeap */
    if (!ptr(h, 0x40) || W(h, 0) != TR_lbl_80561470) {
        return 0;
    }
    void *m = (void *)W(h, 0x10);
    if (!ptr(m, 0x40) ||
        FN(TR_MEMGetAllocatableSizeForExpHeapEx, u32 (*)(void *, int))(m, 32) < sizeof(HomeSession)) {
        return 0;
    }
    session = FN(TR_MEMAllocFromExpHeapEx, HomeSession * (*)(void *, u32, int))(m, sizeof(HomeSession), 32);
    if (!session) {
        return 0;
    }
    session_heap = m;
    for (unsigned i = 0; i < sizeof(HomeSession); i++) {
        ((u8 *)session)[i] = 0;
    }
    return 1;
}
/* Same pause reason (1) and functions as original HOME menu. The normal
 * HBM-clear call is wrapped so it cannot clear our pause every frame. */
static void acquire_pause(void) {
    pause_owned = !FN(TR_fn_800CDD2C, int (*)(int))(1);
    if (pause_owned) {
        FN(TR_fn_800CDD44, void (*)(int))(1);
    }
}
void trainer_pause_clear(int reason) {
    if (gui_open && pause_owned && reason == 1) {
        return;
    }
    FN(TR_fn_800CDD68, void (*)(int))(reason);
}
static void close_session(void) {
    native_home_pending = 0;
    if (pause_owned) {
        pause_owned = 0;
        FN(TR_fn_800CDD68, void (*)(int))(1);
    }
    pause_pending = 0;
    usb_capture(0);
    gui_open = visible = keyboard_mode = 0;
    release_block = 1;
    pointer_valid = 0;
    actor_selected = 0;
    idcount = 0;
    result_count = 0;
    query[0] = 0;
    HomeSession *old = session;
    void *h = session_heap;
    session = 0;
    session_heap = 0;
    if (old && h) {
        FN(TR_MEMFreeToExpHeap, void (*)(void *, void *))(h, old);
    }
}
#define notice_lines (session->notice)
static u8 *active_player(void) {
    if (!ptr(*(void **)TR_sInstance__7dRoot_c, 4)) {
        return 0;
    }
    u32 r = scene();
    if (r > 0x37 || !local_session()) {
        return 0;
    }
    u8 *a = player();
    return ready(a) ? a : 0;
}

static const char *main_names[] = {
    "PLAYER", "ROOMS", "ITEMS",  "ACTORS", "WEATHER",       "TIME",       "SKY EFFECTS",   "MEMORY EDITOR",
    "TOWN",   "SHOPS", "MUSEUM", "AUDIO",  "TOOLS / ABOUT", "RESET GAME", "WII HOME MENU", "CLOSE"};
#define MAIN_COUNT ((int)(sizeof(main_names) / sizeof(main_names[0])))
static const char *fields[] = {"X POSITION",    "Y POSITION",     "Z POSITION",     "YAW",
                               "FORWARD SPEED", "VERTICAL ACCEL", "VERTICAL LIMIT", "X VELOCITY",
                               "Y VELOCITY",    "Z VELOCITY"};
static const u8 offsets[] = {0x64, 0x68, 0x6c, 0x7e, 0x88, 0x8c, 0x90, 0x94, 0x98, 0x9c};
#include "actor_names.h"
static int min(int a, int b) {
    return a < b ? a : b;
}
static int max(int a, int b) {
    return a > b ? a : b;
}
static void set_screen(int s) {
    screen = s;
    cursor = 0;
    warp_confirm = -1;
    usb_capture(gui_open ? (s == KEYBOARD ? ((keyboard_mode == 9 || keyboard_mode == 10 ||
                                              keyboard_mode == 13 || (keyboard_mode == 4 && raw_type == 3))
                                                 ? 3
                                                 : 2)
                                          : 1)
                         : 0);
}
static int choose_target(void) {
    int count = 0, last = -1;
    for (int i = 0; i < 4; i++) {
        if (saved_slot(i)) {
            count++;
            last = i;
        }
    }
    if (count == 1) {
        select_slot(last);
        return 1;
    }
    if (priv()) {
        return 1;
    }
    int current = FN(TR_fn_80100330, int (*)(int))(0);
    if (current >= 0 && current < 4 && select_slot(current)) {
        return 1;
    }
    target_slot = -1;
    return count == 0;
}

static void player_picker(int back) {
    load_edit = 0;
    load_back = back;
    set_screen(LOAD_PLAYER);
}
static void edit_picker(int back) {
    load_edit = 1;
    load_back = back;
    set_screen(LOAD_PLAYER);
}
/* Automatic login is once per visit to the Rover scene. Cancel or failure
 * leaves the original dialogue available. No save request is forced. */
static int launch_character(int slot, int create) {
    if (create ? !slot_available(slot) : !saved_slot(slot)) {
        return 0;
    }
    if (scene() == 0x3b) {
        rover_seen = 1;
        return create ? start_new_resident(slot) : start_resident(slot);
    }
    /* Destroy the current world before changing its player mapping. The native
     * selection scene is a staging scene only; no dialogue interaction needed. */
    if (scene() > 0x37 && scene() != 0x38) {
        return 0;
    }
    if (!create) {
        memcpy(next_pid, saved_slot(slot) + TR_PLAYER_ID, sizeof(next_pid));
    }
    if (!FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(0x3b, 0, 0)) {
        return 0;
    }
    next_login = slot;
    next_new = create;
    rover_seen = 0;
    return 1;
}
static void rover_tick(void) {
    if (scene() != 0x3b) {
        rover_seen = 0;
        return;
    }
    if (rover_seen || !rover_gate()) {
        return;
    }
    int count = 0, last = -1;
    for (int i = 0; i < 4; i++) {
        if (saved_slot(i)) {
            count++;
            last = i;
        }
    }
    if (next_login >= 0) {
        int slot = next_login, create = next_new;
        next_login = -1;
        next_new = 0;
        rover_seen = 1;
        u8 *p = saved_slot(slot);
        int same = p != 0;
        for (unsigned i = 0; same && i < sizeof(next_pid); i++) {
            if (next_pid[i] != B(p, TR_PLAYER_ID + i)) {
                same = 0;
            }
        }
        if (create ? start_new_resident(slot) : (same && start_resident(slot))) {
            return;
        }
        if (!gui_open && open_session()) {
            gui_open = visible = 1;
            pointer_focus = 1;
            pause_pending = 0;
            acquire_pause();
            release_block = 0;
            wait_release = 1;
            player_picker(MAIN);
        }
        return;
    }
    if (!count) {
        return;
    }
    if (gui_open) {
        if (screen == MAIN) {
            rover_seen = 1;
            player_picker(MAIN);
        }
        return;
    }
    rover_seen = 1;
    if (count == 1 && start_resident(last)) {
        return;
    }
    if (!open_session()) {
        return;
    }
    gui_open = visible = 1;
    pointer_focus = 1;
    pause_pending = 0;
    acquire_pause();
    release_block = 0;
    wait_release = 1;
    player_picker(MAIN);
}

static void player_name(int row, u8 *p) {
    char name[10];
    int i = 0;
    for (; i < 8 && H(p, TR_PLAYER_NAME + i * 2); i++) {
        u16 c = H(p, TR_PLAYER_NAME + i * 2);
        name[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    name[i] = 0;
    add(row, name[0] ? name : "UNNAMED");
}
static const u16 flag_offsets[] = {0x864b, 0x865f, 0x866f, 0x867f};
static const int flag_counts[] = {160, 128, 128, 128};
static const char *flag_name(int bank, int bit) {
    switch (bank * 256 + bit) {
    case 9:
        return "NOOK UPGRADE NOTICE (INFERRED)";
    case 10:
        return "NOOK OPENING NOTICE (INFERRED)";
    case 28:
        return "HRA RATED";
    case 29:
        return "HRA NO LETTER";
    case 30:
        return "HRA HAS RESULT";
    case 39:
        return "HRA JOINED";
    case 41:
        return "RESET FLAG";
    case 42:
        return "HRA HOUSE MODEL";
    case 43:
        return "HRA WIDE HOUSE MODEL";
    case 44:
        return "HRA TWO STORY MODEL";
    case 109:
        return "NOOK UPGRADE STATE (INFERRED)";
    case 110:
        return "BUG OFF ENTERED";
    case 114:
        return "BUG OFF LETTER HELD";
    case 309:
        return "BUG OFF TALK 0";
    case 310:
        return "BUG OFF TALK 1";
    case 311:
        return "BUG OFF TALK 2";
    case 312:
        return "BUG OFF TALK 3";
    default:
        return "UNNAMED BIT";
    }
}
static int get_flag(u8 *p, int bank, int bit) {
    return !!(B(p, flag_offsets[bank] + (bit >> 3)) & (1u << (bit & 7)));
}
static void toggle_flag(u8 *p, int bank, int bit) {
    if (!p || bank < 0 || bank >= 4 || bit < 0 || bit >= flag_counts[bank]) {
        return;
    }
    B(p, flag_offsets[bank] + (bit >> 3)) ^= (1u << (bit & 7));
}
static void notice(int back) {
    if (!session) {
        return;
    }
    notice_back = back;
    set_screen(NOTICE);
    for (int i = 0; i < NROWS; i++) {
        notice_lines[i][0] = 0;
        append(notice_lines[i], lines[i], NCOLS);
    }
}

#include "keyboard_layout.h"
static void keyboard(int mode) {
    keyboard_shift = 0;
    keyboard_mode = mode;
    keyboard_back = screen;
    keyboard_row = cursor;
    session->entry[0] = 0;
    set_screen(KEYBOARD);
}
static void key_cancel(void) {
    keyboard_mode = 0;
    set_screen(keyboard_back);
    cursor = keyboard_row;
}
static void open_town_name(void);
static void open_catalog(int back);
static void open_native_catalog(void);
static void open_emotes(int back);
static int storage_commit(int page, int row, u16 id);
#include "town.h"
#include "profile.h"
#include "audio.h"
static void rownum(int i, const char *label, float f);
#include "tools.h"
static u32 coord_actor_id, coord_actor_ptr, coord_room, coord_offset;
static void coordinate_entry(u8 *t) {
    if (!ready(t)) {
        status("NO LIVE ACTOR");
        notice(screen);
        return;
    }
    coord_actor_id = W(t, 0);
    coord_actor_ptr = (u32)t;
    coord_room = scene();
    coord_offset =
        screen == MEMORY ? memoff + cursor * 4 : 0x64 + 4 * (screen == PLAYER ? cursor - 1 : cursor);
    keyboard(9);
}
static const char *coordinate_label(void) {
    int k = (int)(coord_offset - 0x64) / 4;
    if (coord_offset >= 0x88) {
        return "MOTION VALUE (FLOAT)";
    }
    return k == 0 ? "X POSITION (FLOAT)" : k == 1 ? "Y POSITION (FLOAT)" : "Z POSITION (FLOAT)";
}
static void key_submit(u8 *a) {
    if (!session->entry[0] && keyboard_mode != 11) {
        return;
    }
    int mode = keyboard_mode, back = keyboard_back;
    keyboard_mode = 0;
    if (mode >= 9) {
        int row = keyboard_row;
        set_screen(back);
        cursor = row;
        if (loading() || saving() || !local_session()) {
            status("GAME STATE UNAVAILABLE");
            notice(back);
            return;
        }
        if (mode == 9) {
            u8 *t = back == PLAYER ? a : selected();
            float f;
            if (!parse_float(session->entry, &f)) {
                status("ENTER A VALID DECIMAL NUMBER");
                notice(back);
                return;
            }
            if (!ready(t) || scene() != coord_room || (u32)t != coord_actor_ptr ||
                W(t, 0) != coord_actor_id) {
                status("ACTOR CHANGED - SELECT AGAIN");
                notice(back);
                return;
            }
            if (coord_offset >= 0x88 && coord_offset <= 0x9c && !(coord_offset & 3)) {
                if (f >= -1000.f && f <= 1000.f) {
                    F(t, coord_offset) = f;
                } else {
                    status("MOTION OUT OF RANGE");
                    notice(back);
                }
                return;
            }
            Vec v = POS(t);
            if (coord_offset == 0x64) {
                v.x = f;
            } else if (coord_offset == 0x68) {
                v.y = f;
            } else if (coord_offset == 0x6c) {
                v.z = f;
            } else {
                return;
            }
            if (!teleport(t, v)) {
                status("COORDINATE REJECTED");
                notice(back);
            }
            return;
        }
        if (mode == 10) {
            u32 v;
            u8 *p = priv();
            if (!p || !parse_uint(session->entry, 10, &v) || v > 99999) {
                status("BELLS MUST BE 0-99999 / VALID PLAYER");
                notice(back);
            } else {
                W(p, TR_PLAYER_BELLS) = v;
            }
            return;
        }
        if (mode == 13) {
            extended_submit(session->entry);
            return;
        }
        if (mode == 11) {
            memcpy(audio_query, session->entry, sizeof(audio_query));
            audio_status = "";
            audio_scan(1, 0);
            if (!audio_count) {
                audio_status = "NO MATCHING AUDIO LABELS";
            } else {
                cursor = 2;
            }
            return;
        }
        if (mode == 12) {
            u32 v;
            if (parse_uint(session->entry, 16, &v) && v <= 0xffff) {
                audio_play(v);
            } else {
                audio_status = "INVALID HEX SOUND ID";
            }
            return;
        }
        return;
    }
    if (mode == 8) {
        if (!profile_submit(session->entry)) {
            status("INVALID PROFILE VALUE");
            notice(back);
        }
        return;
    }
    if (mode == 5) {
        if (!extra_submit(session->entry)) {
            status("VALUE REJECTED - CHECK RANGE OR SCENE");
            notice(back);
        }
        return;
    }
    if (mode == 6) {
        if (loading() || saving() || !local_session()) {
            status("GAME STATE UNAVAILABLE");
            notice(back);
            return;
        }
        edit_item_search(session->entry);
        return;
    }
    if (mode == 3) {
        u32 v;
        if (parse_uint(session->entry, 16, &v) && raw_range(v, raw_size(raw_type))) {
            raw_addr = v & ~(u32)(raw_size(raw_type) - 1);
            set_screen(RAW_MEMORY);
        } else {
            status("ADDRESS OUTSIDE RAM");
            notice(RAW_MEMORY);
        }
        return;
    }
    if (mode == 4) {
        u32 v;
        union {
            float f;
            u32 u;
        } bits = {0};
        int ok;
        if (raw_type == 3) {
            ok = parse_float(session->entry, &bits.f);
            v = bits.u;
        } else {
            ok = parse_uint(session->entry, 16, &v);
        }
        if (!ok || (raw_type == 0 && v > 255) || (raw_type == 1 && v > 65535)) {
            status("INVALID VALUE");
            notice(RAW_MEMORY);
            return;
        }
        if (!raw_write_ok(raw_pending_addr, raw_type)) {
            status("ADDRESS NOT WRITABLE OR UNALIGNED");
            notice(RAW_MEMORY);
            return;
        }
        raw_pending_value = v;
        raw_pending_type = raw_type;
        set_screen(RAW_CONFIRM);
        return;
    }
    if (mode == 1) {
        if (loading() || saving() || !local_session()) {
            status(loading() ? "GAME BUSY - LOADING" : "SAVE OR NETWORK UNAVAILABLE");
            notice(back);
            return;
        }
        search(session->entry);
        if (!result_count) {
            status("NO MATCHES - TRY ANOTHER NAME");
            notice(ITEMS);
        } else {
            set_screen(ITEMS);
        }
        return;
    }
    if (loading() || saving() || !local_session()) {
        status(loading() ? "GAME BUSY - LOADING" : "SAVE OR NETWORK UNAVAILABLE");
        notice(back);
        return;
    }
    char cmd[34];
    memcpy(cmd, session->entry, sizeof(cmd));
    char *t = cmd;
    if (t[0] == '/' && lower(t[1]) == 't' && lower(t[2]) == 'r' && (t[3] == ' ' || !t[3])) {
        t += 3;
    }
    t = skip(t);
    int warp =
        lower(t[0]) == 'w' && lower(t[1]) == 'a' && lower(t[2]) == 'r' && lower(t[3]) == 'p' && t[4] == ' ';
    command(t, a);
    if ((warp && equal(lines[0], "NATIVE ROOM CHANGE REQUESTED")) || clock_refresh_pending) {
        close_session();
        return;
    }
    notice(back);
}
static void key_event(u8 *a, int ch) {
    if (ch == KEY_SHIFT) {
        keyboard_shift ^= 1;
        return;
    }
    if (ch == KEY_APPLY) {
        key_submit(a);
        return;
    }
    if (ch == KEY_CANCEL) {
        key_cancel();
        return;
    }
    char *t = session->entry;
    int n = 0;
    while (n < 33 && t[n]) {
        n++;
    }
    if (ch == KEY_DELETE) {
        if (n) {
            t[n - 1] = 0;
        }
        return;
    }
    if (n < 33 && ch >= 32 && ch <= 126) {
        t[n] = (char)ch;
        t[n + 1] = 0;
    }
}
static void keyboard_input(u8 *a, u32 trig) {
    if (trig & B_BTN) {
        key_cancel();
        return;
    }
    if (trig & MINUS) {
        key_event(a, KEY_DELETE);
        return;
    }
    if (trig & PLUS) {
        key_submit(a);
        return;
    }
    keyboard_move(trig);
    if (trig & A_BTN) {
        key_event(a, keyboard_code(cursor));
    }
}
static void usb_drain(u8 *a) {
    for (int i = 0; i < 64 && gui_open && screen == KEYBOARD && session; i++) {
        int ch = usb_pop();
        if (!ch) {
            break;
        }
        key_event(a, ch);
    }
}
static void enter_time(void) {
    time_draft = *current_time();
    set_screen(TIME);
}
static void twodigit(int row, int value) {
    if (value >= 0 && value < 10) {
        add(row, "0");
    }
    dec(row, value);
}
static void date_row(int row) {
    dec(row, time_draft.year);
    add(row, "-");
    twodigit(row, time_draft.month + 1);
    add(row, "-");
    twodigit(row, time_draft.mday);
}

static int count(void) {
    switch (screen) {
    case MAIN:
        return MAIN_COUNT;
    case PLAYER_RESIDENTS:
        return 2;
    case AUDIO:
        return 7;
    case AUDIO_BROWSE:
        return 2 + audio_count;
    case RESET_CONFIRM:
        return 2;
    case PLAYER_PROFILE:
        return 6;
    case SKY:
        return 6;
    case RAW_MEMORY:
        return 7;
    case RAW_CONFIRM:
        return 2;
    case LOAD_PLAYER:
        return 4;
    case EDIT_PLAYER:
        return 5;
    case FLAGS:
        return min(7, flag_counts[flag_bank] - flag_page * 7);
    case KEYBOARD:
        return keyboard_total();
    case WEATHER:
        return 7;
    case TIME:
        return 7;
    case PLAYER:
        return 7;
    case ROOMS:
        return min(7, 68 - room_page * 7);
    case ITEMS:
        return 1 + min(6, result_count - item_page * 6);
    case ACTORS:
        return 1 + min(6, (int)idcount - actor_page * 6);
    case DETAIL:
        return 7;
    case MEMORY:
        return 6;
    default:
        return screen >= TOOLS && screen < TOWN ? extended_count() : extra_count();
    }
}
static void select_actor(u8 *t) {
    if (!t) {
        return;
    }
    actor_selected = 1;
    actor_id = W(t, 0);
    actor_room = scene();
    actor_pointer = (u32)t;
    actor_profile = H(t, 8);
    set_screen(DETAIL);
}
static void rownum(int i, const char *label, float f) {
    line(i, label);
    add(i, "  ");
    number(i, f);
}
static void actor_header(u8 *t) {
    line(0, "ACTOR ");
    hex(0, W(t, 0), 8);
    add(0, "  PROFILE ");
    hex(0, H(t, 8), 4);
    add(0, "  @");
    hex(0, (u32)t, 8);
}
static void render_gui(u8 *a) {
    clear();
    visible = 1;
    cursor = max(0, min(cursor, count() - 1));
    switch (screen) {
    case AUDIO:
    case AUDIO_BROWSE:
        audio_render();
        break;
    case PLAYER_RESIDENTS:
        line(0, "RESIDENTS / PLAY OR EDIT");
        line(1, "LOAD PLAYER / NEW PLAYER");
        line(2, "SELECT SAVED RESIDENT TO EDIT");
        line(8, "A SELECT   B BACK");
        break;
    case PLAYER_PROFILE:
        profile_render();
        break;
    case RESET_CONFIRM:
        line(0, "RESET GAME - UNSAVED CHANGES WILL BE LOST");
        line(1, "RESET TO TITLE");
        line(2, "CANCEL");
        break;
    case MAIN:
        if (native_home_pending) {
            line(0, "OPENING WII HOME MENU - RELEASE BUTTONS");
        } else if (loading()) {
            line(0, "GAME BUSY - LOADING");
        }
        break;
    case PLAYER: {
        u8 *p = priv();
        line(0, "PLAYER TARGET: ");
        if (p) {
            player_name(0, p);
        } else {
            add(0, "NONE");
        }
        line(1, "BELLS  ");
        if (p) {
            dec(1, W(p, TR_PLAYER_BELLS));
        } else {
            add(1, "NO SAVE TARGET");
        }
        line(2, "INVENTORY EDITOR");
        line(3, "CLOSET EDITOR");
        line(4, "MOVEMENT / SPEED / COLLISIONS / TELEPORTS");
        line(5, "APPEARANCE / PLAYER NAME");
        line(6, "FLAGS / CLEAR MAIL");
        line(7, "EMOTICONS / ANIMATION / RESIDENTS");
        line(8, "A SELECT   B BACK");
        break;
    }
    case LOAD_PLAYER:
        line(0, loading() ? "GAME BUSY - LOADING"
                          : (load_edit ? "SELECT SAVE RECORD TO EDIT" : "CHOOSE CHARACTER TO PLAY"));
        for (int i = 0; i < 4; i++) {
            line(i + 1, "SLOT ");
            dec(i + 1, i);
            add(i + 1, ": ");
            u8 *p = saved_slot(i);
            if (p) {
                player_name(i + 1, p);
                if (load_edit && p == priv()) {
                    add(i + 1, " [SELECTED]");
                } else if (!load_edit && i == FN(TR_fn_80100330, int (*)(int))(0)) {
                    add(i + 1, " [CURRENT]");
                }
            } else {
                add(i + 1, !load_edit && slot_available(i) ? "NEW PLAYER" : "EMPTY OR UNAVAILABLE");
            }
        }
        line(8, load_edit ? "A EDIT  B BACK" : "A PLAY / CREATE   B BACK");
        break;
    case EDIT_PLAYER: {
        u8 *p = priv();
        line(0, "FLAGS / MAIL: ");
        if (p) {
            player_name(0, p);
        } else {
            add(0, "NO TARGET");
        }
        for (int i = 0; i < 4; i++) {
            line(i + 1, "FLAG BANK ");
            dec(i + 1, i);
            add(i + 1, " / ");
            dec(i + 1, flag_counts[i]);
            add(i + 1, " BITS");
        }
        line(5, warp_confirm == 4 ? "CLEAR MAIL AND ATTACHMENTS? A AGAIN" : "CLEAR POCKET MAIL");
        line(8, "A SELECT   B BACK");
        break;
    }
    case FLAGS: {
        u8 *p = priv();
        line(0, "FLAGS ");
        dec(0, flag_bank);
        add(0, " / PAGE ");
        dec(0, flag_page + 1);
        add(0, "  ");
        if (p) {
            player_name(0, p);
        }
        for (int i = 0; i < count(); i++) {
            int bit = flag_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, bit, 2);
            add(i + 1, " ");
            add(i + 1, p ? (get_flag(p, flag_bank, bit) ? "ON  " : "OFF ") : "--  ");
            add(i + 1, flag_name(flag_bank, bit));
        }
        line(8, "A TOGGLE   LEFT/RIGHT PAGE   B BACK");
        break;
    }
    case ROOMS:
        line(0, "ROOMS / PAGE ");
        dec(0, room_page + 1);
        add(0, " OF 10");
        if (ready(a)) {
            add(0, "   CURRENT ");
            hex(0, scene(), 2);
        }
        for (int i = 0; i < count(); i++) {
            int r = room_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, r, 2);
            add(i + 1, "  ");
            add(i + 1, rooms[r]);
            if (r > 0x37 || r == 0x1d) {
                add(i + 1, " [RISKY]");
            }
        }
        line(8, warp_confirm >= 0
                    ? (room_risky(warp_confirm) ? "MAY CRASH OR SOFTLOCK - A CONFIRM / B CANCEL"
                                                : "A AGAIN TO CONFIRM WARP   B CANCEL")
                    : "LEFT/RIGHT OR +/- PAGE   A SELECT   B BACK");
        break;
    case ITEMS:
        line(0, "ITEMS / ");
        add(0, query[0] ? query : "NATIVE DATABASE");
        line(1, "SEARCH ITEM NAME OR HEX ID");
        for (int i = 0; i < count() - 1; i++) {
            int j = item_page * 6 + i;
            line(i + 2, "0x");
            hex(i + 2, results[j].id, 4);
            add(i + 2, "  ");
            add(i + 2, results[j].name);
        }
        line(8, "A GIVE / SEARCH   LEFT/RIGHT PAGE   B BACK");
        break;
    case ACTORS:
        line(0, "ACTORS / PAGE ");
        dec(0, actor_page + 1);
        add(0, "  COUNT ");
        dec(0, idcount);
        line(1, "REFRESH LIVE ACTOR LIST");
        for (int i = 0; i < count() - 1; i++) {
            u32 j = actor_page * 6 + i;
            u8 *t = lookup(ids[j]);
            if (!t) {
                line(i + 2, "ACTOR NO LONGER LIVE");
                continue;
            }
            line(i + 2, "ID ");
            hex(i + 2, ids[j], 8);
            add(i + 2, " P ");
            hex(i + 2, H(t, 8), 4);
            add(i + 2, " ");
            add(i + 2, actor_name(H(t, 8)));
        }
        line(8, "A INSPECT   LEFT/RIGHT PAGE   B BACK");
        break;
    case DETAIL: {
        u8 *t = selected();
        if (!t) {
            status("ACTOR EXPIRED");
            notice(ACTORS);
            return;
        }
        actor_header(t);
        rownum(1, "X", POS(t).x);
        rownum(2, "Y", POS(t).y);
        rownum(3, "Z", POS(t).z);
        line(4, "YAW 0x");
        hex(4, H(t, 0x7e), 4);
        line(5, "MOVE ACTOR TO PLAYER");
        line(6, "MOVE PLAYER TO ACTOR");
        line(7, "MEMORY / MOTION / ANIMATION");
        line(8, "LEFT/RIGHT: 1   +/-: 10   A SELECT   B BACK");
        break;
    }
    case MEMORY: {
        u8 *t = selected();
        if (!t) {
            status("ACTOR EXPIRED");
            notice(ACTORS);
            return;
        }
        actor_header(t);
        for (int i = 0; i < 6; i++) {
            u32 o = memoff + i * 4;
            if (o > 0x9c) {
                break;
            }
            line(i + 1, "+");
            hex(i + 1, o, 2);
            add(i + 1, "  ");
            hex(i + 1, W(t, o), 8);
            add(i + 1, "  F ");
            number(i + 1, F(t, o));
            for (int k = 0; k < 10; k++) {
                if (o == offsets[k]) {
                    add(i + 1, "  ");
                    add(i + 1, fields[k]);
                    break;
                }
            }
        }
        line(8, "LEFT/RIGHT PAGE   +/- EDIT KNOWN FLOATS   B BACK");
        break;
    }
    case NOTICE:
        for (int i = 0; i < NROWS; i++) {
            line(i, notice_lines[i]);
        }
        if (!lines[8][0]) {
            line(8, "A / B RETURN");
        }
        break;
    case KEYBOARD:
        break;
    case SKY:
        line(0, "SKY EFFECTS / OUTDOORS");
        line(1, "METEOR SHOWER: ");
        add(1, sky_shower ? "ON" : "NATIVE");
        line(2, "SPAWN SHOOTING STARS: ");
        dec(2, meteor_quantity);
        add(2, "  QUEUED ");
        dec(2, sky_meteor);
        line(3, "SPAWN THUNDER: ");
        dec(3, thunder_quantity);
        add(3, "  QUEUED ");
        dec(3, sky_thunder);
        line(4, "RAINBOW: ");
        add(4, sky_rainbow ? "FORCED" : "NATIVE");
        line(5, "AURORA: ");
        add(5, sky_aurora ? "FORCED" : "NATIVE");
        line(6, "RESET ALL SKY OVERRIDES");
        line(8, "LEFT/RIGHT COUNT   A QUEUE   RESUME TO SEE EFFECTS");
        break;
    case RAW_MEMORY:
        line(0, "LIVE RAM / HEX VALUES / BIG ENDIAN");
        line(1, "ADDRESS 0x");
        hex(1, raw_addr, 8);
        line(2, "TYPE ");
        add(2, raw_types[raw_type]);
        for (int i = 0; i < 5; i++) {
            u32 a = raw_addr + i * raw_size(raw_type);
            line(i + 3, "0x");
            hex(i + 3, a, 8);
            add(i + 3, "  ");
            if (raw_range(a, raw_size(raw_type))) {
                u32 v = raw_read(a, raw_type);
                hex(i + 3, v, raw_size(raw_type) * 2);
                if (raw_type == 3) {
                    union {
                        u32 u;
                        float f;
                    } bits;
                    bits.u = v;
                    add(i + 3, "  F ");
                    number(i + 3, bits.f);
                }
            } else {
                add(i + 3, "OUT OF RAM");
            }
        }
        line(8, "A EDIT   LEFT/RIGHT PAGE OR TYPE   B BACK");
        break;
    case RAW_CONFIRM:
        line(0, "CONFIRM RAW RAM WRITE - MAY CRASH GAME");
        line(1, "WRITE 0x");
        hex(1, raw_pending_value, raw_size(raw_pending_type) * 2);
        add(1, " AT 0x");
        hex(1, raw_pending_addr, 8);
        line(2, "CANCEL");
        line(8, "A CONFIRM   B CANCEL");
        break;
    case WEATHER:
        line(0, "WEATHER / CURRENT ");
        dec(0, weather_value());
        add(0, "   OVERRIDE ");
        add(0, weather_names[weather_override + 1]);
        for (int i = 0; i < 7; i++) {
            line(i + 1, i == 0   ? "AUTO - RETURN TO NATIVE WEATHER"
                        : i == 1 ? "CLEAR"
                        : i == 2 ? "SKY TYPE 1 / 2 (LEFT / RIGHT)"
                        : i == 3 ? "RAIN INTENSITY 1 (3)"
                        : i == 4 ? "RAIN INTENSITY 2 (4)"
                        : i == 5 ? "SNOW INTENSITY 1 (5)"
                                 : "SNOW INTENSITY 2 (6)");
        }
        line(8, "A SELECT   LEFT/RIGHT SKY TYPE   RESUME TO APPLY");
        break;
    case TIME:
        line(0, "GAME DATE / TIME (24H)  ");
        date_row(0);
        add(0, "  ");
        twodigit(0, time_draft.hour);
        add(0, ":");
        twodigit(0, time_draft.min);
        line(1, "YEAR  ");
        dec(1, time_draft.year);
        line(2, "MONTH  ");
        dec(2, time_draft.month + 1);
        line(3, "DAY  ");
        dec(3, time_draft.mday);
        line(4, "HOUR  ");
        twodigit(4, time_draft.hour);
        line(5, "MINUTE  ");
        twodigit(5, time_draft.min);
        line(6, "APPLY GAME TIME (NO RELOAD)");
        line(7, "RESET CLOCK OFFSET (NO RELOAD)");
        line(8, "LEFT/RIGHT EDIT   +/- FAST   A APPLY   B CANCEL");
        break;
    default:
        if (screen >= TOOLS && screen < TOWN) {
            extended_render();
        } else {
            extra_render();
        }
        break;
    }
}
static void back(void) {
    if (extended_back() || extra_back()) {
        return;
    }
    switch (screen) {
    case MAIN:
        close_session();
        break;
    case RAW_CONFIRM:
        set_screen(RAW_MEMORY);
        break;
    case LOAD_PLAYER:
        if (!load_edit && load_back == MAIN && scene() == 0x3b) {
            rover_seen = 1;
            close_session();
        } else {
            set_screen(load_back);
        }
        break;
    case PLAYER_PROFILE:
    case EDIT_PLAYER:
    case PLAYER_RESIDENTS:
        set_screen(PLAYER);
        break;
    case AUDIO_BROWSE:
        set_screen(AUDIO);
        break;
    case FLAGS:
        set_screen(EDIT_PLAYER);
        break;
    case DETAIL:
        set_screen(ACTORS);
        break;
    case MEMORY:
        set_screen(DETAIL);
        break;
    case KEYBOARD:
        key_cancel();
        break;
    case NOTICE:
        set_screen(notice_back);
        break;
    default:
        set_screen(MAIN);
        break;
    }
}
static int adjust(u8 *a, int d, int big) {
    if (screen == AUDIO_BROWSE) {
        audio_page(d);
        return 1;
    }
    if (screen >= TOWN) {
        return extra_adjust(d, big);
    }
    if (screen >= TOOLS && screen < TOWN) {
        return extended_adjust(d, big);
    }
    if (screen == SKY && (cursor == 1 || cursor == 2)) {
        int *q = cursor == 1 ? &meteor_quantity : &thunder_quantity;
        *q = max(1, min(cursor == 1 ? 256 : 16, *q + d * (big ? 16 : 1)));
        return 1;
    }
    if (screen == RAW_MEMORY) {
        if (cursor == 1) {
            raw_type = (raw_type + d + 4) % 4;
            raw_addr &= ~(u32)(raw_size(raw_type) - 1);
            return 1;
        }
        u32 step = (u32)(raw_size(raw_type) * (big ? 80 : 5));
        u32 next = d > 0 ? raw_addr + step : raw_addr - step;
        if (raw_range(next, raw_size(raw_type))) {
            raw_addr = next;
        }
        return 1;
    }
    if (screen == WEATHER && cursor == 2 && world_ready(a)) {
        set_weather(d > 0 ? 2 : 1);
        return 1;
    }
    if (screen == TIME && world_ready(a)) {
        int v = d * (big ? 10 : 1);
        switch (cursor) {
        case 0:
            time_draft.year = max(2000, min(2035, time_draft.year + v));
            break;
        case 1:
            time_draft.month = max(0, min(11, time_draft.month + v));
            break;
        case 2:
            time_draft.mday += v;
            break;
        case 3:
            time_draft.hour = (time_draft.hour + v + 24) % 24;
            break;
        case 4:
            time_draft.min = (time_draft.min + v + 60) % 60;
            break;
        default:
            return 0;
        }
        time_draft.mday = max(
            1, min(FN(TR_getDaysInMonth__7dTime_cFii, u8 (*)(int, int))(time_draft.year, time_draft.month),
                   time_draft.mday));
        return 1;
    }
    if (loading() || saving() || !local_session()) {
        return 0;
    }
    if (screen == PLAYER_PROFILE) {
        if (cursor < 4) {
            return profile_step(cursor, d);
        }
        if (cursor == 4) {
            return profile_gender(d > 0);
        }
        return 0;
    }
    float v = (float)(d * (big ? 10 : 1));
    if (screen == PLAYER && cursor == 0) {
        u8 *p = priv();
        if (!ptr(p, 0x864b)) {
            return 0;
        }
        int n = (int)W(p, TR_PLAYER_BELLS);
        W(p, TR_PLAYER_BELLS) = max(0, min(99999, n + d * (big ? 10000 : 100)));
        return 1;
    }
    if (scene() > 0x37) {
        return 0;
    }
    u8 *t = screen == PLAYER ? a : selected();
    int k = screen == PLAYER ? cursor - 1 : cursor;
    if (!ready(t)) {
        return 0;
    }
    if (screen == DETAIL && k >= 0 && k < 3) {
        Vec p = POS(t);
        if (k == 0) {
            p.x += v;
        } else if (k == 1) {
            p.y += v;
        } else {
            p.z += v;
        }
        return teleport(t, p);
    }
    if (screen == DETAIL && k == 3) {
        u16 y = H(t, 0x7e) + d * (big ? 0x1000 : 0x100);
        H(t, 0x7e) = H(t, 0x84) = y;
        return 1;
    }
    if (screen == MEMORY) {
        u32 o = memoff + cursor * 4;
        if (o >= 0x64 && o <= 0x6c) {
            Vec p = POS(t);
            if (o == 0x64) {
                p.x += v;
            } else if (o == 0x68) {
                p.y += v;
            } else {
                p.z += v;
            }
            return teleport(t, p);
        }
        if (o >= 0x88 && o <= 0x9c) {
            float f = F(t, o) + v;
            if (f >= -1000 && f <= 1000) {
                F(t, o) = f;
                return 1;
            }
        }
    }
    return 0;
}
static void activate(u8 *a) {
    if (screen == MAIN) {
        switch (cursor) {
        case 0:
            set_screen(PLAYER);
            break;
        case 1:
            room_page = 0;
            set_screen(ROOMS);
            break;
        case 2:
            item_page = result_count = 0;
            query[0] = 0;
            set_screen(ITEMS);
            break;
        case 3:
            if (ready(a)) {
                actors();
            } else {
                idcount = 0;
                actor_page = 0;
            }
            set_screen(ACTORS);
            break;
        case 4:
            set_screen(WEATHER);
            break;
        case 5:
            if (world_ready(a)) {
                enter_time();
            } else {
                status("LOAD A LOCAL CHARACTER");
                notice(MAIN);
            }
            break;
        case 6:
            set_screen(SKY);
            break;
        case 7:
            set_screen(RAW_MEMORY);
            break;
        case 8:
            set_screen(TOWN);
            break;
        case 9:
            set_screen(SHOPS);
            break;
        case 10:
            set_screen(MUSEUM);
            break;
        case 11:
            set_screen(AUDIO);
            break;
        case 12:
            set_screen(TOOLS);
            break;
        case 13:
            set_screen(RESET_CONFIRM);
            break;
        case 14:
            native_home_pending = 1;
            native_home_authorized = 0;
            native_home_wait = 0;
            break;
        case 15:
            close_session();
            break;
        }
        return;
    }
    if (screen == NOTICE) {
        back();
        return;
    }
    if (loading() || saving() || !local_session()) {
        status(loading()  ? "GAME BUSY - LOADING"
               : saving() ? "SAVE DATA TRANSFER - TRY AGAIN"
                          : "NETWORK SESSION ACTIVE");
        notice(screen);
        return;
    }
    if (screen == RESET_CONFIRM) {
        if (cursor == 0) {
            u8 *m = FN(TR_GetInstance__Q26dReset8Manage_cFv, u8 * (*)(void))();
            if (!ptr(m, 0x6c)) {
                status("RESET MANAGER UNAVAILABLE");
                notice(MAIN);
                return;
            }
            close_session();
            FN(TR_SetSoftReset__Q26dReset8Manage_cFv, void (*)(void *))(m);
        } else {
            set_screen(MAIN);
        }
        return;
    }
    if (screen == AUDIO || screen == AUDIO_BROWSE) {
        audio_activate();
        return;
    }
    if (screen == PLAYER_RESIDENTS) {
        if (cursor == 0) {
            player_picker(PLAYER_RESIDENTS);
        } else {
            edit_picker(PLAYER);
        }
        return;
    }
    if (screen == PLAYER) {
        if (cursor == 0) {
            if (priv()) {
                keyboard(10);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 1 || cursor == 2) {
            if (priv()) {
                storage_page = 0;
                set_screen(cursor == 1 ? PLAYER_INVENTORY : PLAYER_CLOSET);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 3) {
            movement_back = PLAYER;
            set_screen(MOVEMENT);
        } else if (cursor == 4) {
            if (priv()) {
                set_screen(PLAYER_PROFILE);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 5) {
            if (priv()) {
                set_screen(EDIT_PLAYER);
            } else {
                edit_picker(PLAYER);
            }
        } else {
            set_screen(PLAYER_ADV);
        }
        return;
    }
    if (screen == PLAYER_PROFILE) {
        profile_activate();
        return;
    }
    if (screen >= TOWN) {
        extra_activate();
        return;
    }
    if (screen >= TOOLS && screen < TOWN) {
        extended_activate(a);
        return;
    }
    if (screen == RAW_MEMORY) {
        if (cursor == 0) {
            keyboard(3);
        } else if (cursor == 1) {
            adjust(a, 1, 0);
        } else {
            raw_pending_addr = raw_addr + (cursor - 2) * raw_size(raw_type);
            keyboard(4);
        }
        return;
    }
    if (screen == RAW_CONFIRM) {
        if (cursor == 0 && raw_write_ok(raw_pending_addr, raw_pending_type)) {
            raw_write(raw_pending_addr, raw_pending_type, raw_pending_value);
            status("MEMORY UPDATED");
            notice(RAW_MEMORY);
        } else {
            set_screen(RAW_MEMORY);
        }
        return;
    }
    if (screen == SKY) {
        if (cursor == 5) {
            sky_shower = sky_rainbow = sky_aurora = sky_meteor = sky_thunder = 0;
            sky_requested = 0;
            return;
        }
        if (!world_ready(a) ||
            (cursor == 2 ? (scene() != 0 && scene() != 0x2d) : (scene() != 0 || !sky_base()))) {
            status("OPEN OUTDOORS FOR THIS EFFECT");
            notice(SKY);
            return;
        }
        switch (cursor) {
        case 0:
            sky_shower = !sky_shower;
            sky_wait = 0;
            break;
        case 1:
            sky_meteor = min(4096, sky_meteor + meteor_quantity);
            break;
        case 2:
            sky_thunder = min(64, sky_thunder + thunder_quantity);
            break;
        case 3:
            sky_rainbow = !sky_rainbow;
            break;
        case 4:
            sky_aurora = !sky_aurora;
            break;
        }
        return;
    }
    if (screen == LOAD_PLAYER) {
        u8 *p = saved_slot(cursor);
        if (load_edit) {
            if (p) {
                select_slot(cursor);
                set_screen(load_back);
            } else {
                status("EMPTY SLOT");
                notice(LOAD_PLAYER);
            }
            return;
        }
        if (launch_character(cursor, !p)) {
            close_session();
            return;
        }
        status("NATIVE CHARACTER LOAD UNAVAILABLE");
        notice(LOAD_PLAYER);
        return;
    }
    if (screen == EDIT_PLAYER) {
        if (!priv()) {
            edit_picker(EDIT_PLAYER);
            return;
        }
        if (cursor == 4) {
            if (warp_confirm != 4) {
                warp_confirm = 4;
                return;
            }
            clear_player_mail();
            warp_confirm = -1;
            status("POCKET MAIL CLEARED");
            notice(EDIT_PLAYER);
            return;
        }
        flag_bank = cursor;
        flag_page = 0;
        set_screen(FLAGS);
        return;
    }
    if (screen == FLAGS) {
        u8 *p = priv();
        if (!p) {
            edit_picker(EDIT_PLAYER);
            return;
        }
        toggle_flag(p, flag_bank, flag_page * 7 + cursor);
        return;
    }
    if (screen == WEATHER) {
        if (!world_ready(a)) {
            status("LOAD A LOCAL CHARACTER");
            notice(WEATHER);
            return;
        }
        int v = cursor == 0 ? -1 : cursor == 1 ? 0 : cursor == 2 ? (weather_override == 2 ? 2 : 1) : cursor;
        set_weather(v);
        return;
    }
    if (screen == TIME) {
        if (cursor < 5) {
            return;
        }
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD - CLOCK NOT CHANGED");
            notice(TIME);
            return;
        }
        time_draft.sec = 0;
        if (cursor == 6 ? reset_time() : apply_time(time_draft)) {
            close_session();
            return;
        }
        status("CLOCK CHANGE UNAVAILABLE");
        notice(TIME);
        return;
    }
    if (screen == ITEMS && cursor == 0) {
        keyboard(1);
        return;
    }
    if (screen == ROOMS && !warp_safe(a)) {
        status("WARP UNAVAILABLE IN THIS STATE");
        notice(screen);
        return;
    }
    if ((screen == DETAIL || screen == MEMORY || screen == ACTORS) && scene() > 0x37) {
        status("NO LIVE WORLD ACTORS");
        notice(screen);
        return;
    }
    if (screen == ROOMS) {
        int r = room_page * 7 + cursor;
        if (warp_confirm != r) {
            warp_confirm = r;
            return;
        }
        if (room_risky(r)) {
            if (risky_warp(a, r)) {
                close_session();
                return;
            }
            status("NATIVE SCENE CHANGE REFUSED");
            notice(ROOMS);
            return;
        }
        char s[8] = {'w', 'a', 'r', 'p', ' ', "0123456789ABCDEF"[r >> 4], "0123456789ABCDEF"[r & 15], 0};
        command(s, a);
        if (equal(lines[0], "NATIVE ROOM CHANGE REQUESTED")) {
            close_session();
            return;
        }
        notice(ROOMS);
        warp_confirm = -1;
        return;
    }
    if (screen == ITEMS && cursor > 0) {
        int j = item_page * 6 + cursor - 1;
        if (j < result_count) {
            give(results[j].id);
            notice(ITEMS);
        }
        return;
    }
    if (screen == ACTORS) {
        if (!cursor) {
            actors();
            cursor = 0;
        } else {
            u32 j = actor_page * 6 + cursor - 1;
            if (j < idcount) {
                select_actor(lookup(ids[j]));
            }
        }
        return;
    }
    if (screen == MEMORY) {
        u32 o = memoff + cursor * 4;
        if ((o >= 0x64 && o <= 0x6c) || (o >= 0x88 && o <= 0x9c)) {
            coordinate_entry(selected());
        }
        return;
    }
    if (screen == DETAIL) {
        u8 *t = selected();
        if (!t) {
            return;
        }
        if (cursor < 3) {
            coordinate_entry(t);
            return;
        }
        if (cursor == 4 && ready(a)) {
            teleport(t, POS(a));
        } else if (cursor == 5 && ready(a)) {
            teleport(a, POS(t));
        } else if (cursor == 6) {
            animation_target = 1;
            animation_id = 0;
            set_screen(ANIMATIONS);
        }
        return;
    }
}
static void gui_input(u8 *a, u32 trig) {
    if (screen == KEYBOARD) {
        keyboard_input(a, trig);
        return;
    }
    if (trig & B_BTN) {
        back();
        return;
    }
    if (screen == MAIN) {
        int n = cursor;
        if ((trig & LEFT) && (n & 1)) {
            n--;
        }
        if ((trig & RIGHT) && !(n & 1) && n + 1 < MAIN_COUNT) {
            n++;
        }
        if ((trig & UP) && n >= 2) {
            n -= 2;
        }
        if ((trig & DOWN) && n + 2 < MAIN_COUNT) {
            n += 2;
        }
        cursor = n;
        warp_confirm = -1;
        if (trig & A_BTN) {
            activate(a);
        }
        return;
    }
    if (trig & UP) {
        cursor = max(0, cursor - 1);
        warp_confirm = -1;
    }
    if (trig & DOWN) {
        if (screen == AUDIO_BROWSE && audio_count && cursor == count() - 1) {
            audio_page(1);
        } else {
            cursor = min(count() - 1, cursor + 1);
        }
        warp_confirm = -1;
    }
    int d = (trig & (RIGHT | PLUS)) ? 1 : (trig & (LEFT | MINUS)) ? -1 : 0;
    if (d) {
        int paging = (screen == ROOMS || screen == ITEMS || screen == ACTORS || screen == FLAGS ||
                      (screen == MEMORY && !(trig & (PLUS | MINUS))));
        if (paging) {
            if (screen == ROOMS) {
                room_page = max(0, min(9, room_page + d));
            }
            if (screen == ITEMS) {
                item_page = max(0, min(max(0, (result_count - 1) / 6), item_page + d));
            }
            if (screen == ACTORS) {
                actor_page = max(0, min(max(0, ((int)idcount - 1) / 6), actor_page + d));
            }
            if (screen == FLAGS) {
                flag_page = max(0, min((flag_counts[flag_bank] - 1) / 7, flag_page + d));
            }
            if (screen == MEMORY) {
                memoff = (u32)max(0, min(0x88, (int)memoff + d * 24));
            }
            cursor = 0;
            warp_confirm = -1;
        } else {
            adjust(a, d, screen == MEMORY ? 0 : !!(trig & (PLUS | MINUS)));
        }
    }
    if (trig & A_BTN) {
        activate(a);
    }
}
/* HOME normally opens the trainer; explicit handoff permits native HBM. */
static int inside(float x, float y, float l, float top, float w, float h) {
    return x >= l && x <= l + w && y <= top && y >= top - h;
}
static float main_x(int i) {
    return (i & 1) ? 14.f : -254.f;
}
static float main_y(int i) {
    return 153.f - (i / 2) * 38.f;
}
static int hit_row(void) {
    if (!pointer_valid) {
        return -1;
    }
    float x = pointer_x, y = pointer_y;
    if (inside(x, y, 164, 212, 120, 34)) {
        return -2;
    }
    if (screen == MAIN) {
        for (int i = 0; i < MAIN_COUNT; i++) {
            if (inside(x, y, main_x(i), main_y(i), 240, 32)) {
                return i;
            }
        }
    } else if (screen == KEYBOARD) {
        for (int i = 0; i < keyboard_total(); i++) {
            float l, t, w, h;
            keyboard_rect(i, &l, &t, &w, &h);
            if (inside(x, y, l, t, w, h)) {
                return i;
            }
        }
    } else if (screen != NOTICE) {
        for (int i = 0; i < count(); i++) {
            if (inside(x, y, -263, 142 - i * 36, 526, 31)) {
                return i;
            }
        }
    }
    if (inside(x, y, -304, -177, 608, 51)) {
        return -3;
    }
    return -1;
}
void trainer_pad(void) {
    FN(TR_beginPad__4mPadFv, void (*)(void))();
    audio_tick();
    native_menu_tick();
    if (!gui_open) {
        insect_tick();
    }
    if (!gui_open) {
        clock_resume_tick();
        thunder_tick();
    }
    int was_loading_resident = resident_load.process != 0;
    if (was_loading_resident) {
        resident_load_tick();
    } else if (!native_home_pending) {
        rover_tick();
    }
    if (!gui_open && (sky_shower || sky_meteor || sky_aurora || sky_rainbow)) {
        sky_tick();
    }
    u8 *a = active_player();
    u32 r = a ? scene() : ~0u, id = a ? W(a, 0) : 0;
    if (r != oldroom || id != oldplayer) {
        actor_selected = 0;
        idcount = 0;
        if (gui_open && oldplayer && (screen == DETAIL || screen == MEMORY || screen == ACTORS)) {
            set_screen(MAIN);
        }
        oldroom = r;
        oldplayer = id;
    }
    if (gui_open && pause_pending && !loading() && !saving()) {
        pause_pending = 0;
        acquire_pause();
        if (screen == MAIN && !choose_target()) {
            player_picker(MAIN);
        }
    }
    if (gui_open && screen == KEYBOARD) {
        usb_drain(a);
    }
    u8 *pad = *(u8 **)TR_g_currentCore__4mPad;
    if (!ptr(pad, 0x85c) || W(pad, 0x854) == 0 || W(pad, 0x854) > 16) {
        pad = *(u8 **)TR_g_core__4mPad;
    }
    if (!ptr(pad, 0x85c) || W(pad, 0x854) == 0 || W(pad, 0x854) > 16) {
        prev_hold = 0;
        pointer_valid = 0;
        return;
    }
    u32 hold = W(pad, 0x14), trig = W(pad, 0x18), pressed = (hold & ~prev_hold) | trig;
    prev_hold = hold;
    if (gui_open) {
        float ox = pointer_x, oy = pointer_y;
        int ov = pointer_valid;
        float x = F(pad, 0x34), y = F(pad, 0x38);
        pointer_valid = (signed char)B(pad, 0x72) > 0 && x >= -1.2f && x <= 1.2f && y >= -1.2f && y <= 1.2f;
        pointer_x = x * 304.f;
        pointer_y = -y * 228.f;
        if (native_home_pending) {
            if ((pressed & B_BTN) || ++native_home_wait > 120) {
                native_home_pending = 0;
                status("NATIVE HOME MENU NOT AVAILABLE");
                notice(MAIN);
            }
        } else if (wait_release) {
            if (!(hold & (NAVMASK | HOME))) {
                wait_release = 0;
            }
        } else {
            int h = hit_row();
            int moved = !ov || pointer_x - ox > 6.f || ox - pointer_x > 6.f || pointer_y - oy > 6.f ||
                        oy - pointer_y > 6.f;
            if (pressed & (UP | DOWN | LEFT | RIGHT | PLUS | MINUS)) {
                pointer_focus = 0;
            } else if (moved && pointer_valid && !(pressed & A_BTN)) {
                pointer_focus = 1;
            }
            if (h >= 0 && pointer_focus) {
                cursor = h;
            }
            if ((pressed & A_BTN) && pointer_focus && h == -2) {
                close_session();
            } else if ((pressed & A_BTN) && pointer_focus && h == -3) {
                if (screen == KEYBOARD) {
                    key_cancel();
                } else {
                    back();
                }
            } else {
                gui_input(a, pressed);
            }
        }
        if (gui_open) {
            render_gui(a);
            if (session) {
                memcpy(session->display, lines, sizeof(lines));
            }
        }
    }
    int block_resident_input = was_loading_resident || resident_load.process;
    if (gui_open || block_resident_input || release_block) {
        u32 mask = gui_open || block_resident_input ? (0xffffu & ~HOME) : NAVMASK;
        W(pad, 0x14) &= ~mask;
        W(pad, 0x18) &= ~mask;
        W(pad, 0x1c) &= ~mask;
        W(pad, 8) = W(pad, 12) = W(pad, 16) = 0;
        if (B(pad, 0x70) == 1) {
            F(pad, 0x74) = 0;
            F(pad, 0x78) = 0;
        }
        if (!(hold & NAVMASK) && !gui_open) {
            release_block = 0;
        }
    }
}
int trainer_home(u8 *hm) {
    int hit = FN(TR_fn_8017E250, int (*)(void))();
    if (resident_load.process) {
        return 0;
    }
    /* Rejoin the native predicate/activation path after the selecting A (or HOME)
     * has been released. The caller only reaches this predicate in HBM state 1. */
    if (native_home_pending) {
        if (!ptr(hm, 0x1b8)) {
            return 0;
        }
        if (W(hm, 0x1ac) != 0 || loading() || saving()) {
            return 0;
        }
        if (release_block || (prev_hold & (NAVMASK | HOME))) {
            return 0;
        }
        close_session();
        native_home_authorized = 1;
        return 1;
    }
    if (!hit) {
        return 0;
    }
    if (native_menu_active || trainer_dialogue_visible()) {
        return 0;
    }
    if (gui_open) {
        close_session();
        return 0;
    }
    if (!ptr(hm, 0x1b8) || (W(hm, 0x1ac) & 0x200u)) {
        return 0;
    }
    if (!open_session()) {
        return 0;
    }
    gui_open = visible = 1;
    pointer_focus = 1;
    pause_pending = loading() || saving();
    if (!pause_pending) {
        acquire_pause();
    }
    release_block = 0;
    wait_release = 1;
    set_screen(MAIN);
    if (!loading() && !saving() && !choose_target()) {
        player_picker(MAIN);
    }
    if (native_menu_feedback) {
        status(native_menu_feedback);
        native_menu_feedback = 0;
        notice(MAIN);
    }
    render_gui(active_player());
    memcpy(session->display, lines, sizeof(lines));
    return 0;
}
/* Only an explicit trainer handoff authorizes the original launch call. */
void trainer_block_native(void *hm) {
    if (native_home_authorized) {
        native_home_authorized = 0;
        FN(TR_fn_8017E26C, void (*)(void *))(hm);
    }
}
=======
/* HOME-menu replacement: native scheduler pause, per-open UI cache, native input and GX. */
#define LEFT 1u
#define RIGHT 2u
#define DOWN 4u
#define UP 8u
#define PLUS 16u
#define A_BTN 0x800u
#define B_BTN 0x400u
#define MINUS 0x1000u
#define HOME 0x8000u
#define NAVMASK (LEFT | RIGHT | UP | DOWN | PLUS | MINUS | A_BTN | B_BTN)
enum {
    MAIN,
    PLAYER,
    ROOMS,
    ITEMS,
    ACTORS,
    DETAIL,
    MEMORY,
    NOTICE,
    KEYBOARD,
    WEATHER,
    TIME,
    LOAD_PLAYER,
    EDIT_PLAYER,
    FLAGS,
    SKY,
    RAW_MEMORY,
    RAW_CONFIRM,
    PLAYER_PROFILE,
    RESET_CONFIRM,
    PLAYER_RESIDENTS,
    AUDIO,
    AUDIO_BROWSE,
    TOOLS,
    ABOUT,
    BOOKMARKS,
    BOOKMARK_DETAIL,
    PLAYER_ADV,
    EMOTES,
    CATALOG,
    CATALOG_SECTIONS,
    CATALOG_SECTION,
    CATALOG_ITEMS,
    SERVICE_HAIR,
    SERVICE_SHOE,
    SERVICE_FORTUNE,
    ANIMATIONS,
    FISH_LIST,
    FISH_EDIT,
    MOVEMENT,
    INSECT_LIST,
    INSECT_EDIT,
    PLAYER_INVENTORY,
    PLAYER_CLOSET,
    NATIVE_MENUS,
    SETTINGS,
    TOWN,
    TOWN_GRID_START,
    TOWN_GRID,
    TOWN_TILE,
    TOWN_FLAGS,
    TOWN_VILLAGERS,
    TOWN_RESIDENT,
    TOWN_INFO,
    SHOPS,
    SHOP_STOCK,
    SHOP_SLOT,
    SHOP_TURNIPS,
    SHOP_SERVICES,
    MUSEUM,
    MUSEUM_SECTION,
    MUSEUM_ITEMS,
    SHOP_SEARCH,
    TOWN_ACRES,
    SHOP_AUCTION,
    GROUND_SEARCH,
    GROUND_ITEM,
    NOOK_MENU
};
static int gui_open, screen, cursor, notice_back, keyboard_mode, keyboard_back, keyboard_row,
    warp_confirm = -1;
static u32 prev_hold, release_block;
static int native_home_pending, native_home_authorized;
static u32 native_home_wait;
static int wait_release, pause_owned, pause_pending, load_back, load_edit, flag_bank, flag_page;
static int rover_seen, next_login = -1, next_new, rover_picker_cover;
static u8 next_pid[0x2c];
/* The native USB callback can run asynchronously. Never mutate game or
 * GUI heap memory here. A bounded ring is drained on the frame thread. */
static volatile u32 usb_mode, usb_head, usb_tail;
static volatile u8 usb_keys[64];
static void usb_capture(u32 mode) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    usb_head = usb_tail = 0;
    usb_mode = mode;
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
}
/* Numeric fields use physical HID keys before translated character codes.
 * This avoids NumLock/layout-dependent keypad symbols being passed to floats. */
static u8 usb_decode(u8 hid, u16 code, int numeric) {
    if (hid == 0x28 || hid == 0x58) {
        return 13;
    }
    if (hid == 0x29) {
        return 27;
    }
    if (hid == 0x2a || hid == 0x4c) {
        return 8;
    }
    if (hid >= 0x59 && hid <= 0x61) {
        return (u8)('1' + hid - 0x59);
    }
    if (hid == 0x62) {
        return '0';
    }
    if (hid == 0x63) {
        return '.';
    }
    if (hid == 0x56) {
        return '-';
    }
    if (hid == 0x57) {
        return '+';
    }
    if (numeric) {
        if (hid >= 0x1e && hid <= 0x27) {
            return (u8)('0' + (hid - 0x1d) % 10);
        }
        if (hid == 0x2d) {
            return '-';
        }
        if (hid == 0x37) {
            return '.';
        }
        if (hid == 0x2e) {
            return '+';
        }
        if ((code >= '0' && code <= '9') || code == '-' || code == '+' || code == '.') {
            return (u8)code;
        }
        return 0;
    }
    if (code >= 32 && code <= 126) {
        return (u8)code;
    }
    if (hid >= 4 && hid <= 29) {
        return (u8)('a' + hid - 4);
    }
    if (hid >= 30 && hid <= 39) {
        return (u8)('0' + (hid - 29) % 10);
    }
    if (hid == 44) {
        return ' ';
    }
    if (hid == 0x2d) {
        return '-';
    }
    if (hid == 0x37) {
        return '.';
    }
    return 0;
}
void trainer_usb_event(const u8 *e) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    u32 mode = usb_mode;
    if (mode >= 2 && (W(e, 4) & 1)) {
        u8 ch = usb_decode(B(e, 1), H(e, 12), mode == 3);
        u32 next = (usb_head + 1) & 63;
        if (ch && next != usb_tail) {
            usb_keys[usb_head] = ch;
            usb_head = next;
        }
    }
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
    if (!mode) {
        FN(TR_fn_801F94FC, void (*)(const u8 *))(e);
    }
}
static int usb_pop(void) {
    u32 irq = FN(TR_OSDisableInterrupts, u32 (*)(void))();
    int ch = 0;
    if (usb_tail != usb_head) {
        ch = usb_keys[usb_tail];
        usb_tail = (usb_tail + 1) & 63;
    }
    FN(TR_OSRestoreInterrupts, void (*)(u32))(irq);
    return ch;
}

static Calendar time_draft;
static float pointer_x, pointer_y;
static int pointer_valid, pointer_focus = 1;
static u32 memoff;
static u32 raw_addr = 0x80004000, raw_pending_addr, raw_pending_value;
static int raw_type = 2, raw_pending_type; /* U8, U16, U32, F32 */
static const char *raw_types[] = {"U8", "U16", "U32", "F32"};
static int raw_size(int type) {
    return type == 0 ? 1 : type == 1 ? 2 : 4;
}
static int raw_range(u32 a, u32 n) {
    return n && ((a >= 0x80004000 && a < 0x81800000 && n <= 0x81800000 - a) ||
                 (a >= 0x90000000 && a < 0x94000000 && n <= 0x94000000 - a));
}
static u32 raw_read(u32 a, int type) {
    u32 v = 0;
    for (int i = 0; i < raw_size(type); i++) {
        v = (v << 8) | *(volatile u8 *)(a + i);
    }
    return v;
}

typedef struct {
    char display[NROWS][NCOLS + 1];
    char notice[NROWS][NCOLS + 1];
    char entry[34];
} HomeSession;
static HomeSession *session;
static void *session_heap;
extern char __trainer_base[], __trainer_reserved_end[];
static int raw_write_ok(u32 a, int type) {
    u32 n = raw_size(type);
    if (!raw_range(a, n) || (a & (n - 1))) {
        return 0;
    }
    if (a < (u32)__trainer_reserved_end && a + n > (u32)__trainer_base) {
        return 0;
    }
    if (session && a < (u32)session + sizeof(*session) && a + n > (u32)session) {
        return 0;
    }
    return 1;
}
static void raw_write(u32 a, int type, u32 v) {
    int n = raw_size(type);
    if (n == 1) {
        *(volatile u8 *)a = (u8)v;
    } else if (n == 2) {
        *(volatile u16 *)a = (u16)v;
    } else {
        *(volatile u32 *)a = v;
    }
    FN(TR_DCFlushRange, void (*)(void *, u32))((void *)a, n);
    FN(TR_ICInvalidateRange, void (*)(void *, u32))((void *)a, n);
}

static int open_session(void) {
    void *h = *(void **)TR_g_gameHeap__5mHeap; /* persistent game ExpHeap */
    if (!ptr(h, 0x40) || W(h, 0) != TR_lbl_80561470) {
        return 0;
    }
    void *m = (void *)W(h, 0x10);
    if (!ptr(m, 0x40) ||
        FN(TR_MEMGetAllocatableSizeForExpHeapEx, u32 (*)(void *, int))(m, 32) < sizeof(HomeSession)) {
        return 0;
    }
    session = FN(TR_MEMAllocFromExpHeapEx, HomeSession * (*)(void *, u32, int))(m, sizeof(HomeSession), 32);
    if (!session) {
        return 0;
    }
    session_heap = m;
    for (unsigned i = 0; i < sizeof(HomeSession); i++) {
        ((u8 *)session)[i] = 0;
    }
    return 1;
}
/* Same pause reason (1) and functions as original HOME menu. The normal
 * HBM-clear call is wrapped so it cannot clear our pause every frame. */
static void acquire_pause(void) {
    pause_owned = !FN(TR_fn_800CDD2C, int (*)(int))(1);
    if (pause_owned) {
        FN(TR_fn_800CDD44, void (*)(int))(1);
    }
}
void trainer_pause_clear(int reason) {
    if (gui_open && pause_owned && reason == 1) {
        return;
    }
    FN(TR_fn_800CDD68, void (*)(int))(reason);
}
static void close_session(void) {
    native_home_pending = 0;
    if (pause_owned) {
        pause_owned = 0;
        FN(TR_fn_800CDD68, void (*)(int))(1);
    }
    pause_pending = 0;
    usb_capture(0);
    gui_open = visible = keyboard_mode = 0;
    rover_picker_cover = 0;
    release_block = 1;
    pointer_valid = 0;
    actor_selected = 0;
    idcount = 0;
    result_count = 0;
    query[0] = 0;
    HomeSession *old = session;
    void *h = session_heap;
    session = 0;
    session_heap = 0;
    if (old && h) {
        FN(TR_MEMFreeToExpHeap, void (*)(void *, void *))(h, old);
    }
}
#define notice_lines (session->notice)
static u8 *active_player(void) {
    if (!ptr(*(void **)TR_sInstance__7dRoot_c, 4)) {
        return 0;
    }
    u32 r = scene();
    if (r > 0x37 || !local_session()) {
        return 0;
    }
    u8 *a = player();
    return ready(a) ? a : 0;
}

static const char *main_names[] = {
    "PLAYER", "ROOMS", "ITEMS",  "ACTORS", "WEATHER",       "TIME",       "SKY EFFECTS",   "MEMORY EDITOR",
    "TOWN",   "SHOPS", "MUSEUM", "AUDIO",  "TOOLS / ABOUT", "RESET GAME", "WII HOME MENU", "CLOSE"};
#define MAIN_COUNT ((int)(sizeof(main_names) / sizeof(main_names[0])))
static const char *fields[] = {"X POSITION",    "Y POSITION",     "Z POSITION",     "YAW",
                               "FORWARD SPEED", "VERTICAL ACCEL", "VERTICAL LIMIT", "X VELOCITY",
                               "Y VELOCITY",    "Z VELOCITY"};
static const u8 offsets[] = {0x64, 0x68, 0x6c, 0x7e, 0x88, 0x8c, 0x90, 0x94, 0x98, 0x9c};
#include "actor_names.h"
static int min(int a, int b) {
    return a < b ? a : b;
}
static int max(int a, int b) {
    return a > b ? a : b;
}
static void set_screen(int s) {
    screen = s;
    cursor = 0;
    warp_confirm = -1;
    usb_capture(gui_open ? (s == KEYBOARD ? ((keyboard_mode == 9 || keyboard_mode == 10 ||
                                              keyboard_mode == 13 || (keyboard_mode == 4 && raw_type == 3))
                                                 ? 3
                                                 : 2)
                                          : 1)
                         : 0);
}
static int choose_target(void) {
    int count = 0, last = -1;
    for (int i = 0; i < 4; i++) {
        if (saved_slot(i)) {
            count++;
            last = i;
        }
    }
    if (count == 1) {
        select_slot(last);
        return 1;
    }
    if (priv()) {
        return 1;
    }
    int current = FN(TR_fn_80100330, int (*)(int))(0);
    if (current >= 0 && current < 4 && select_slot(current)) {
        return 1;
    }
    target_slot = -1;
    return count == 0;
}

static void player_picker(int back) {
    load_edit = 0;
    load_back = back;
    set_screen(LOAD_PLAYER);
}
static void edit_picker(int back) {
    load_edit = 1;
    load_back = back;
    set_screen(LOAD_PLAYER);
}
/* Automatic login is once per visit to the Rover scene. Cancel or failure
 * leaves the original dialogue available. No save request is forced. */
static int launch_character(int slot, int create) {
    if (create ? !slot_available(slot) : !saved_slot(slot)) {
        return 0;
    }
    if (scene() == 0x3b) {
        rover_seen = 1;
        return create ? start_new_resident(slot) : start_resident(slot);
    }
    /* Destroy the current world before changing its player mapping. The native
     * selection scene is a staging scene only; no dialogue interaction needed. */
    if (scene() > 0x37 && scene() != 0x38) {
        return 0;
    }
    if (!create) {
        memcpy(next_pid, saved_slot(slot) + TR_PLAYER_ID, sizeof(next_pid));
    }
    if (!FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(0x3b, 0, 0)) {
        return 0;
    }
    next_login = slot;
    next_new = create;
    rover_seen = 0;
    return 1;
}
static void rover_tick(void) {
    if (scene() != 0x3b) {
        rover_seen = rover_picker_cover = 0;
        resident_handoff = 0;
        release_rover(0);
        return;
    }
    if (resident_handoff || rover_seen || !rover_gate()) {
        return;
    }
    int count = 0, last = -1;
    for (int i = 0; i < 4; i++) {
        if (saved_slot(i)) {
            count++;
            last = i;
        }
    }
    if (next_login >= 0) {
        int slot = next_login, create = next_new;
        next_login = -1;
        next_new = 0;
        rover_seen = 1;
        u8 *p = saved_slot(slot);
        int same = p != 0;
        for (unsigned i = 0; same && i < sizeof(next_pid); i++) {
            if (next_pid[i] != B(p, TR_PLAYER_ID + i)) {
                same = 0;
            }
        }
        if (create ? start_new_resident(slot) : (same && start_resident(slot))) {
            return;
        }
        if (!gui_open && open_session()) {
            gui_open = visible = 1;
            pointer_focus = 1;
            pause_pending = 0;
            acquire_pause();
            release_block = 0;
            wait_release = 1;
            player_picker(MAIN);
        }
        return;
    }
    if (!bypass_rover || !count) {
        return;
    }
    if (gui_open) {
        if (screen == MAIN) {
            rover_seen = 1;
            rover_picker_cover = 1;
            player_picker(MAIN);
        }
        return;
    }
    rover_seen = 1;
    if (count == 1 && start_resident(last)) {
        return;
    }
    if (!open_session()) {
        return;
    }
    gui_open = visible = 1;
    pointer_focus = 1;
    pause_pending = 0;
    acquire_pause();
    release_block = 0;
    wait_release = 1;
    rover_picker_cover = 1;
    player_picker(MAIN);
}

static void player_name(int row, u8 *p) {
    char name[10];
    int i = 0;
    for (; i < 8 && H(p, TR_PLAYER_NAME + i * 2); i++) {
        u16 c = H(p, TR_PLAYER_NAME + i * 2);
        name[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    name[i] = 0;
    add(row, name[0] ? name : "UNNAMED");
}
static const u16 flag_offsets[] = {0x864b, 0x865f, 0x866f, 0x867f};
static const int flag_counts[] = {160, 128, 128, 128};
static const char *flag_name(int bank, int bit) {
    switch (bank * 256 + bit) {
    case 9:
        return "NOOK UPGRADE NOTICE (INFERRED)";
    case 10:
        return "NOOK OPENING NOTICE (INFERRED)";
    case 28:
        return "HRA RATED";
    case 29:
        return "HRA NO LETTER";
    case 30:
        return "HRA HAS RESULT";
    case 39:
        return "HRA JOINED";
    case 41:
        return "RESET FLAG";
    case 42:
        return "HRA HOUSE MODEL";
    case 43:
        return "HRA WIDE HOUSE MODEL";
    case 44:
        return "HRA TWO STORY MODEL";
    case 109:
        return "NOOK UPGRADE STATE (INFERRED)";
    case 110:
        return "BUG OFF ENTERED";
    case 114:
        return "BUG OFF LETTER HELD";
    case 309:
        return "BUG OFF TALK 0";
    case 310:
        return "BUG OFF TALK 1";
    case 311:
        return "BUG OFF TALK 2";
    case 312:
        return "BUG OFF TALK 3";
    default:
        return "UNNAMED BIT";
    }
}
static int get_flag(u8 *p, int bank, int bit) {
    return !!(B(p, flag_offsets[bank] + (bit >> 3)) & (1u << (bit & 7)));
}
static void toggle_flag(u8 *p, int bank, int bit) {
    if (!p || bank < 0 || bank >= 4 || bit < 0 || bit >= flag_counts[bank]) {
        return;
    }
    B(p, flag_offsets[bank] + (bit >> 3)) ^= (1u << (bit & 7));
}
static void notice(int back) {
    if (!session) {
        return;
    }
    notice_back = back;
    set_screen(NOTICE);
    for (int i = 0; i < NROWS; i++) {
        notice_lines[i][0] = 0;
        append(notice_lines[i], lines[i], NCOLS);
    }
}

#include "keyboard_layout.h"
static void keyboard(int mode) {
    keyboard_shift = 0;
    keyboard_mode = mode;
    keyboard_back = screen;
    keyboard_row = cursor;
    session->entry[0] = 0;
    set_screen(KEYBOARD);
}
static void key_cancel(void) {
    keyboard_mode = 0;
    set_screen(keyboard_back);
    cursor = keyboard_row;
}
static void open_town_name(void);
static void open_catalog(int back);
static void open_native_catalog(void);
static void open_emotes(int back);
static int storage_commit(int page, int row, u16 id);
#include "town.h"
#include "profile.h"
#include "audio.h"
static void rownum(int i, const char *label, float f);
#include "tools.h"
static u32 coord_actor_id, coord_actor_ptr, coord_room, coord_offset;
static void coordinate_entry(u8 *t) {
    if (!ready(t)) {
        status("NO LIVE ACTOR");
        notice(screen);
        return;
    }
    coord_actor_id = W(t, 0);
    coord_actor_ptr = (u32)t;
    coord_room = scene();
    coord_offset =
        screen == MEMORY ? memoff + cursor * 4 : 0x64 + 4 * (screen == PLAYER ? cursor - 1 : cursor);
    keyboard(9);
}
static const char *coordinate_label(void) {
    int k = (int)(coord_offset - 0x64) / 4;
    if (coord_offset >= 0x88) {
        return "MOTION VALUE (FLOAT)";
    }
    return k == 0 ? "X POSITION (FLOAT)" : k == 1 ? "Y POSITION (FLOAT)" : "Z POSITION (FLOAT)";
}
static void key_submit(u8 *a) {
    if (!session->entry[0] && keyboard_mode != 11) {
        return;
    }
    int mode = keyboard_mode, back = keyboard_back;
    keyboard_mode = 0;
    if (mode >= 9) {
        int row = keyboard_row;
        set_screen(back);
        cursor = row;
        if (loading() || saving() || !local_session()) {
            status("GAME STATE UNAVAILABLE");
            notice(back);
            return;
        }
        if (mode == 9) {
            u8 *t = back == PLAYER ? a : selected();
            float f;
            if (!parse_float(session->entry, &f)) {
                status("ENTER A VALID DECIMAL NUMBER");
                notice(back);
                return;
            }
            if (!ready(t) || scene() != coord_room || (u32)t != coord_actor_ptr ||
                W(t, 0) != coord_actor_id) {
                status("ACTOR CHANGED - SELECT AGAIN");
                notice(back);
                return;
            }
            if (coord_offset >= 0x88 && coord_offset <= 0x9c && !(coord_offset & 3)) {
                if (f >= -1000.f && f <= 1000.f) {
                    F(t, coord_offset) = f;
                } else {
                    status("MOTION OUT OF RANGE");
                    notice(back);
                }
                return;
            }
            Vec v = POS(t);
            if (coord_offset == 0x64) {
                v.x = f;
            } else if (coord_offset == 0x68) {
                v.y = f;
            } else if (coord_offset == 0x6c) {
                v.z = f;
            } else {
                return;
            }
            if (!teleport(t, v)) {
                status("COORDINATE REJECTED");
                notice(back);
            }
            return;
        }
        if (mode == 10) {
            u32 v;
            u8 *p = priv();
            if (!p || !parse_uint(session->entry, 10, &v) || v > 99999) {
                status("BELLS MUST BE 0-99999 / VALID PLAYER");
                notice(back);
            } else {
                W(p, TR_PLAYER_BELLS) = v;
            }
            return;
        }
        if (mode == 13) {
            extended_submit(session->entry);
            return;
        }
        if (mode == 11) {
            memcpy(audio_query, session->entry, sizeof(audio_query));
            audio_status = "";
            audio_scan(1, 0);
            if (!audio_count) {
                audio_status = "NO MATCHING AUDIO LABELS";
            } else {
                cursor = 2;
            }
            return;
        }
        if (mode == 12) {
            u32 v;
            if (parse_uint(session->entry, 16, &v) && v <= 0xffff) {
                audio_play(v);
            } else {
                audio_status = "INVALID HEX SOUND ID";
            }
            return;
        }
        return;
    }
    if (mode == 8) {
        if (!profile_submit(session->entry)) {
            status("INVALID PROFILE VALUE");
            notice(back);
        }
        return;
    }
    if (mode == 5) {
        if (!extra_submit(session->entry)) {
            status("VALUE REJECTED - CHECK RANGE OR SCENE");
            notice(back);
        }
        return;
    }
    if (mode == 6) {
        if (loading() || saving() || !local_session()) {
            status("GAME STATE UNAVAILABLE");
            notice(back);
            return;
        }
        edit_item_search(session->entry);
        return;
    }
    if (mode == 3) {
        u32 v;
        if (parse_uint(session->entry, 16, &v) && raw_range(v, raw_size(raw_type))) {
            raw_addr = v & ~(u32)(raw_size(raw_type) - 1);
            set_screen(RAW_MEMORY);
        } else {
            status("ADDRESS OUTSIDE RAM");
            notice(RAW_MEMORY);
        }
        return;
    }
    if (mode == 4) {
        u32 v;
        union {
            float f;
            u32 u;
        } bits = {0};
        int ok;
        if (raw_type == 3) {
            ok = parse_float(session->entry, &bits.f);
            v = bits.u;
        } else {
            ok = parse_uint(session->entry, 16, &v);
        }
        if (!ok || (raw_type == 0 && v > 255) || (raw_type == 1 && v > 65535)) {
            status("INVALID VALUE");
            notice(RAW_MEMORY);
            return;
        }
        if (!raw_write_ok(raw_pending_addr, raw_type)) {
            status("ADDRESS NOT WRITABLE OR UNALIGNED");
            notice(RAW_MEMORY);
            return;
        }
        raw_pending_value = v;
        raw_pending_type = raw_type;
        set_screen(RAW_CONFIRM);
        return;
    }
    if (mode == 1) {
        if (loading() || saving() || !local_session()) {
            status(loading() ? "GAME BUSY - LOADING" : "SAVE OR NETWORK UNAVAILABLE");
            notice(back);
            return;
        }
        search(session->entry);
        if (!result_count) {
            status("NO MATCHES - TRY ANOTHER NAME");
            notice(ITEMS);
        } else {
            set_screen(ITEMS);
        }
        return;
    }
    if (loading() || saving() || !local_session()) {
        status(loading() ? "GAME BUSY - LOADING" : "SAVE OR NETWORK UNAVAILABLE");
        notice(back);
        return;
    }
    char cmd[34];
    memcpy(cmd, session->entry, sizeof(cmd));
    char *t = cmd;
    if (t[0] == '/' && lower(t[1]) == 't' && lower(t[2]) == 'r' && (t[3] == ' ' || !t[3])) {
        t += 3;
    }
    t = skip(t);
    int warp =
        lower(t[0]) == 'w' && lower(t[1]) == 'a' && lower(t[2]) == 'r' && lower(t[3]) == 'p' && t[4] == ' ';
    command(t, a);
    if ((warp && equal(lines[0], "NATIVE ROOM CHANGE REQUESTED")) || clock_refresh_pending) {
        close_session();
        return;
    }
    notice(back);
}
static void key_event(u8 *a, int ch) {
    if (ch == KEY_SHIFT) {
        keyboard_shift ^= 1;
        return;
    }
    if (ch == KEY_APPLY) {
        key_submit(a);
        return;
    }
    if (ch == KEY_CANCEL) {
        key_cancel();
        return;
    }
    char *t = session->entry;
    int n = 0;
    while (n < 33 && t[n]) {
        n++;
    }
    if (ch == KEY_DELETE) {
        if (n) {
            t[n - 1] = 0;
        }
        return;
    }
    if (n < 33 && ch >= 32 && ch <= 126) {
        t[n] = (char)ch;
        t[n + 1] = 0;
    }
}
static void keyboard_input(u8 *a, u32 trig) {
    if (trig & B_BTN) {
        key_cancel();
        return;
    }
    if (trig & MINUS) {
        key_event(a, KEY_DELETE);
        return;
    }
    if (trig & PLUS) {
        key_submit(a);
        return;
    }
    keyboard_move(trig);
    if (trig & A_BTN) {
        key_event(a, keyboard_code(cursor));
    }
}
static void usb_drain(u8 *a) {
    for (int i = 0; i < 64 && gui_open && screen == KEYBOARD && session; i++) {
        int ch = usb_pop();
        if (!ch) {
            break;
        }
        key_event(a, ch);
    }
}
static void enter_time(void) {
    time_draft = *current_time();
    set_screen(TIME);
}
static void twodigit(int row, int value) {
    if (value >= 0 && value < 10) {
        add(row, "0");
    }
    dec(row, value);
}
static void date_row(int row) {
    dec(row, time_draft.year);
    add(row, "-");
    twodigit(row, time_draft.month + 1);
    add(row, "-");
    twodigit(row, time_draft.mday);
}

static int count(void) {
    switch (screen) {
    case MAIN:
        return MAIN_COUNT;
    case PLAYER_RESIDENTS:
        return 2;
    case AUDIO:
        return 7;
    case AUDIO_BROWSE:
        return 2 + audio_count;
    case RESET_CONFIRM:
        return 2;
    case PLAYER_PROFILE:
        return 6;
    case SKY:
        return 6;
    case RAW_MEMORY:
        return 7;
    case RAW_CONFIRM:
        return 2;
    case LOAD_PLAYER:
        return 4;
    case EDIT_PLAYER:
        return 5;
    case FLAGS:
        return min(7, flag_counts[flag_bank] - flag_page * 7);
    case KEYBOARD:
        return keyboard_total();
    case WEATHER:
        return 7;
    case TIME:
        return 7;
    case PLAYER:
        return 7;
    case ROOMS:
        return min(7, 68 - room_page * 7);
    case ITEMS:
        return 1 + min(6, result_count - item_page * 6);
    case ACTORS:
        return 1 + min(6, (int)idcount - actor_page * 6);
    case DETAIL:
        return 7;
    case MEMORY:
        return 6;
    default:
        return screen >= TOOLS && screen < TOWN ? extended_count() : extra_count();
    }
}
static void select_actor(u8 *t) {
    if (!t) {
        return;
    }
    actor_selected = 1;
    actor_id = W(t, 0);
    actor_room = scene();
    actor_pointer = (u32)t;
    actor_profile = H(t, 8);
    set_screen(DETAIL);
}
static void rownum(int i, const char *label, float f) {
    line(i, label);
    add(i, "  ");
    number(i, f);
}
static void actor_header(u8 *t) {
    line(0, "ACTOR ");
    hex(0, W(t, 0), 8);
    add(0, "  PROFILE ");
    hex(0, H(t, 8), 4);
    add(0, "  @");
    hex(0, (u32)t, 8);
}
static void render_gui(u8 *a) {
    clear();
    visible = 1;
    cursor = max(0, min(cursor, count() - 1));
    switch (screen) {
    case AUDIO:
    case AUDIO_BROWSE:
        audio_render();
        break;
    case PLAYER_RESIDENTS:
        line(0, "RESIDENTS / PLAY OR EDIT");
        line(1, "LOAD PLAYER / NEW PLAYER");
        line(2, "SELECT SAVED RESIDENT TO EDIT");
        line(8, "A SELECT   B BACK");
        break;
    case PLAYER_PROFILE:
        profile_render();
        break;
    case RESET_CONFIRM:
        line(0, "RESET GAME - UNSAVED CHANGES WILL BE LOST");
        line(1, "RESET TO TITLE");
        line(2, "CANCEL");
        break;
    case MAIN:
        if (native_home_pending) {
            line(0, "OPENING WII HOME MENU - RELEASE BUTTONS");
        } else if (loading()) {
            line(0, "GAME BUSY - LOADING");
        }
        break;
    case PLAYER: {
        u8 *p = priv();
        line(0, "PLAYER TARGET: ");
        if (p) {
            player_name(0, p);
        } else {
            add(0, "NONE");
        }
        line(1, "BELLS  ");
        if (p) {
            dec(1, W(p, TR_PLAYER_BELLS));
        } else {
            add(1, "NO SAVE TARGET");
        }
        line(2, "INVENTORY EDITOR");
        line(3, "CLOSET EDITOR");
        line(4, "MOVEMENT / SPEED / COLLISIONS / TELEPORTS");
        line(5, "APPEARANCE / PLAYER NAME");
        line(6, "FLAGS / CLEAR MAIL");
        line(7, "EMOTICONS / ANIMATION / RESIDENTS");
        line(8, "A SELECT   B BACK");
        break;
    }
    case LOAD_PLAYER:
        line(0, loading() ? "GAME BUSY - LOADING"
                          : (load_edit ? "SELECT SAVE RECORD TO EDIT" : "CHOOSE CHARACTER TO PLAY"));
        for (int i = 0; i < 4; i++) {
            line(i + 1, "SLOT ");
            dec(i + 1, i);
            add(i + 1, ": ");
            u8 *p = saved_slot(i);
            if (p) {
                player_name(i + 1, p);
                if (load_edit && p == priv()) {
                    add(i + 1, " [SELECTED]");
                } else if (!load_edit && i == FN(TR_fn_80100330, int (*)(int))(0)) {
                    add(i + 1, " [CURRENT]");
                }
            } else {
                add(i + 1, !load_edit && slot_available(i) ? "NEW PLAYER" : "EMPTY OR UNAVAILABLE");
            }
        }
        line(8, load_edit ? "A EDIT  B BACK" : "A PLAY / CREATE   B BACK");
        break;
    case EDIT_PLAYER: {
        u8 *p = priv();
        line(0, "FLAGS / MAIL: ");
        if (p) {
            player_name(0, p);
        } else {
            add(0, "NO TARGET");
        }
        for (int i = 0; i < 4; i++) {
            line(i + 1, "FLAG BANK ");
            dec(i + 1, i);
            add(i + 1, " / ");
            dec(i + 1, flag_counts[i]);
            add(i + 1, " BITS");
        }
        line(5, warp_confirm == 4 ? "CLEAR MAIL AND ATTACHMENTS? A AGAIN" : "CLEAR POCKET MAIL");
        line(8, "A SELECT   B BACK");
        break;
    }
    case FLAGS: {
        u8 *p = priv();
        line(0, "FLAGS ");
        dec(0, flag_bank);
        add(0, " / PAGE ");
        dec(0, flag_page + 1);
        add(0, "  ");
        if (p) {
            player_name(0, p);
        }
        for (int i = 0; i < count(); i++) {
            int bit = flag_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, bit, 2);
            add(i + 1, " ");
            add(i + 1, p ? (get_flag(p, flag_bank, bit) ? "ON  " : "OFF ") : "--  ");
            add(i + 1, flag_name(flag_bank, bit));
        }
        line(8, "A TOGGLE   LEFT/RIGHT PAGE   B BACK");
        break;
    }
    case ROOMS:
        line(0, "ROOMS / PAGE ");
        dec(0, room_page + 1);
        add(0, " OF 10");
        if (ready(a)) {
            add(0, "   CURRENT ");
            hex(0, scene(), 2);
        }
        for (int i = 0; i < count(); i++) {
            int r = room_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, r, 2);
            add(i + 1, "  ");
            add(i + 1, rooms[r]);
            if (r > 0x37 || r == 0x1d) {
                add(i + 1, " [RISKY]");
            }
        }
        line(8, warp_confirm >= 0
                    ? (room_risky(warp_confirm) ? "MAY CRASH OR SOFTLOCK - A CONFIRM / B CANCEL"
                                                : "A AGAIN TO CONFIRM WARP   B CANCEL")
                    : "LEFT/RIGHT OR +/- PAGE   A SELECT   B BACK");
        break;
    case ITEMS:
        line(0, "ITEMS / ");
        add(0, query[0] ? query : "NATIVE DATABASE");
        line(1, "SEARCH ITEM NAME OR HEX ID");
        for (int i = 0; i < count() - 1; i++) {
            int j = item_page * 6 + i;
            line(i + 2, "0x");
            hex(i + 2, results[j].id, 4);
            add(i + 2, "  ");
            add(i + 2, results[j].name);
        }
        line(8, "A GIVE / SEARCH   LEFT/RIGHT PAGE   B BACK");
        break;
    case ACTORS:
        line(0, "ACTORS / PAGE ");
        dec(0, actor_page + 1);
        add(0, "  COUNT ");
        dec(0, idcount);
        line(1, "REFRESH LIVE ACTOR LIST");
        for (int i = 0; i < count() - 1; i++) {
            u32 j = actor_page * 6 + i;
            u8 *t = lookup(ids[j]);
            if (!t) {
                line(i + 2, "ACTOR NO LONGER LIVE");
                continue;
            }
            line(i + 2, "ID ");
            hex(i + 2, ids[j], 8);
            add(i + 2, " P ");
            hex(i + 2, H(t, 8), 4);
            add(i + 2, " ");
            add(i + 2, actor_name(H(t, 8)));
        }
        line(8, "A INSPECT   LEFT/RIGHT PAGE   B BACK");
        break;
    case DETAIL: {
        u8 *t = selected();
        if (!t) {
            status("ACTOR EXPIRED");
            notice(ACTORS);
            return;
        }
        actor_header(t);
        rownum(1, "X", POS(t).x);
        rownum(2, "Y", POS(t).y);
        rownum(3, "Z", POS(t).z);
        line(4, "YAW 0x");
        hex(4, H(t, 0x7e), 4);
        line(5, "MOVE ACTOR TO PLAYER");
        line(6, "MOVE PLAYER TO ACTOR");
        line(7, "MEMORY / MOTION / ANIMATION");
        line(8, "LEFT/RIGHT: 1   +/-: 10   A SELECT   B BACK");
        break;
    }
    case MEMORY: {
        u8 *t = selected();
        if (!t) {
            status("ACTOR EXPIRED");
            notice(ACTORS);
            return;
        }
        actor_header(t);
        for (int i = 0; i < 6; i++) {
            u32 o = memoff + i * 4;
            if (o > 0x9c) {
                break;
            }
            line(i + 1, "+");
            hex(i + 1, o, 2);
            add(i + 1, "  ");
            hex(i + 1, W(t, o), 8);
            add(i + 1, "  F ");
            number(i + 1, F(t, o));
            for (int k = 0; k < 10; k++) {
                if (o == offsets[k]) {
                    add(i + 1, "  ");
                    add(i + 1, fields[k]);
                    break;
                }
            }
        }
        line(8, "LEFT/RIGHT PAGE   +/- EDIT KNOWN FLOATS   B BACK");
        break;
    }
    case NOTICE:
        for (int i = 0; i < NROWS; i++) {
            line(i, notice_lines[i]);
        }
        if (!lines[8][0]) {
            line(8, "A / B RETURN");
        }
        break;
    case KEYBOARD:
        break;
    case SKY:
        line(0, "SKY EFFECTS / OUTDOORS");
        line(1, "METEOR SHOWER: ");
        add(1, sky_shower ? "ON" : "NATIVE");
        line(2, "SPAWN SHOOTING STARS: ");
        dec(2, meteor_quantity);
        add(2, "  QUEUED ");
        dec(2, sky_meteor);
        line(3, "SPAWN THUNDER: ");
        dec(3, thunder_quantity);
        add(3, "  QUEUED ");
        dec(3, sky_thunder);
        line(4, "RAINBOW: ");
        add(4, sky_rainbow ? "FORCED" : "NATIVE");
        line(5, "AURORA: ");
        add(5, sky_aurora ? "FORCED" : "NATIVE");
        line(6, "RESET ALL SKY OVERRIDES");
        line(8, "LEFT/RIGHT COUNT   A QUEUE   RESUME TO SEE EFFECTS");
        break;
    case RAW_MEMORY:
        line(0, "LIVE RAM / HEX VALUES / BIG ENDIAN");
        line(1, "ADDRESS 0x");
        hex(1, raw_addr, 8);
        line(2, "TYPE ");
        add(2, raw_types[raw_type]);
        for (int i = 0; i < 5; i++) {
            u32 a = raw_addr + i * raw_size(raw_type);
            line(i + 3, "0x");
            hex(i + 3, a, 8);
            add(i + 3, "  ");
            if (raw_range(a, raw_size(raw_type))) {
                u32 v = raw_read(a, raw_type);
                hex(i + 3, v, raw_size(raw_type) * 2);
                if (raw_type == 3) {
                    union {
                        u32 u;
                        float f;
                    } bits;
                    bits.u = v;
                    add(i + 3, "  F ");
                    number(i + 3, bits.f);
                }
            } else {
                add(i + 3, "OUT OF RAM");
            }
        }
        line(8, "A EDIT   LEFT/RIGHT PAGE OR TYPE   B BACK");
        break;
    case RAW_CONFIRM:
        line(0, "CONFIRM RAW RAM WRITE - MAY CRASH GAME");
        line(1, "WRITE 0x");
        hex(1, raw_pending_value, raw_size(raw_pending_type) * 2);
        add(1, " AT 0x");
        hex(1, raw_pending_addr, 8);
        line(2, "CANCEL");
        line(8, "A CONFIRM   B CANCEL");
        break;
    case WEATHER:
        line(0, "WEATHER / CURRENT ");
        dec(0, weather_value());
        add(0, "   OVERRIDE ");
        add(0, weather_names[weather_override + 1]);
        for (int i = 0; i < 7; i++) {
            line(i + 1, i == 0   ? "AUTO - RETURN TO NATIVE WEATHER"
                        : i == 1 ? "CLEAR"
                        : i == 2 ? "SKY TYPE 1 / 2 (LEFT / RIGHT)"
                        : i == 3 ? "RAIN INTENSITY 1 (3)"
                        : i == 4 ? "RAIN INTENSITY 2 (4)"
                        : i == 5 ? "SNOW INTENSITY 1 (5)"
                                 : "SNOW INTENSITY 2 (6)");
        }
        line(8, "A SELECT   LEFT/RIGHT SKY TYPE   RESUME TO APPLY");
        break;
    case TIME:
        line(0, "GAME DATE / TIME (24H)  ");
        date_row(0);
        add(0, "  ");
        twodigit(0, time_draft.hour);
        add(0, ":");
        twodigit(0, time_draft.min);
        line(1, "YEAR  ");
        dec(1, time_draft.year);
        line(2, "MONTH  ");
        dec(2, time_draft.month + 1);
        line(3, "DAY  ");
        dec(3, time_draft.mday);
        line(4, "HOUR  ");
        twodigit(4, time_draft.hour);
        line(5, "MINUTE  ");
        twodigit(5, time_draft.min);
        line(6, "APPLY GAME TIME (NO RELOAD)");
        line(7, "RESET CLOCK OFFSET (NO RELOAD)");
        line(8, "LEFT/RIGHT EDIT   +/- FAST   A APPLY   B CANCEL");
        break;
    default:
        if (screen >= TOOLS && screen < TOWN) {
            extended_render();
        } else {
            extra_render();
        }
        break;
    }
}
static void back(void) {
    if (extended_back() || extra_back()) {
        return;
    }
    switch (screen) {
    case MAIN:
        close_session();
        break;
    case RAW_CONFIRM:
        set_screen(RAW_MEMORY);
        break;
    case LOAD_PLAYER:
        if (!load_edit && load_back == MAIN && scene() == 0x3b) {
            rover_seen = 1;
            close_session();
        } else {
            set_screen(load_back);
        }
        break;
    case PLAYER_PROFILE:
    case EDIT_PLAYER:
    case PLAYER_RESIDENTS:
        set_screen(PLAYER);
        break;
    case AUDIO_BROWSE:
        set_screen(AUDIO);
        break;
    case FLAGS:
        set_screen(EDIT_PLAYER);
        break;
    case DETAIL:
        set_screen(ACTORS);
        break;
    case MEMORY:
        set_screen(DETAIL);
        break;
    case KEYBOARD:
        key_cancel();
        break;
    case NOTICE:
        set_screen(notice_back);
        break;
    default:
        set_screen(MAIN);
        break;
    }
}
static int adjust(u8 *a, int d, int big) {
    if (screen == AUDIO_BROWSE) {
        audio_page(d);
        return 1;
    }
    if (screen >= TOWN) {
        return extra_adjust(d, big);
    }
    if (screen >= TOOLS && screen < TOWN) {
        return extended_adjust(d, big);
    }
    if (screen == SKY && (cursor == 1 || cursor == 2)) {
        int *q = cursor == 1 ? &meteor_quantity : &thunder_quantity;
        *q = max(1, min(cursor == 1 ? 256 : 16, *q + d * (big ? 16 : 1)));
        return 1;
    }
    if (screen == RAW_MEMORY) {
        if (cursor == 1) {
            raw_type = (raw_type + d + 4) % 4;
            raw_addr &= ~(u32)(raw_size(raw_type) - 1);
            return 1;
        }
        u32 step = (u32)(raw_size(raw_type) * (big ? 80 : 5));
        u32 next = d > 0 ? raw_addr + step : raw_addr - step;
        if (raw_range(next, raw_size(raw_type))) {
            raw_addr = next;
        }
        return 1;
    }
    if (screen == WEATHER && cursor == 2 && world_ready(a)) {
        set_weather(d > 0 ? 2 : 1);
        return 1;
    }
    if (screen == TIME && world_ready(a)) {
        int v = d * (big ? 10 : 1);
        switch (cursor) {
        case 0:
            time_draft.year = max(2000, min(2035, time_draft.year + v));
            break;
        case 1:
            time_draft.month = max(0, min(11, time_draft.month + v));
            break;
        case 2:
            time_draft.mday += v;
            break;
        case 3:
            time_draft.hour = (time_draft.hour + v + 24) % 24;
            break;
        case 4:
            time_draft.min = (time_draft.min + v + 60) % 60;
            break;
        default:
            return 0;
        }
        time_draft.mday = max(
            1, min(FN(TR_getDaysInMonth__7dTime_cFii, u8 (*)(int, int))(time_draft.year, time_draft.month),
                   time_draft.mday));
        return 1;
    }
    if (loading() || saving() || !local_session()) {
        return 0;
    }
    if (screen == PLAYER_PROFILE) {
        if (cursor < 4) {
            return profile_step(cursor, d);
        }
        if (cursor == 4) {
            return profile_gender(d > 0);
        }
        return 0;
    }
    float v = (float)(d * (big ? 10 : 1));
    if (screen == PLAYER && cursor == 0) {
        u8 *p = priv();
        if (!ptr(p, 0x864b)) {
            return 0;
        }
        int n = (int)W(p, TR_PLAYER_BELLS);
        W(p, TR_PLAYER_BELLS) = max(0, min(99999, n + d * (big ? 10000 : 100)));
        return 1;
    }
    if (scene() > 0x37) {
        return 0;
    }
    u8 *t = screen == PLAYER ? a : selected();
    int k = screen == PLAYER ? cursor - 1 : cursor;
    if (!ready(t)) {
        return 0;
    }
    if (screen == DETAIL && k >= 0 && k < 3) {
        Vec p = POS(t);
        if (k == 0) {
            p.x += v;
        } else if (k == 1) {
            p.y += v;
        } else {
            p.z += v;
        }
        return teleport(t, p);
    }
    if (screen == DETAIL && k == 3) {
        u16 y = H(t, 0x7e) + d * (big ? 0x1000 : 0x100);
        H(t, 0x7e) = H(t, 0x84) = y;
        return 1;
    }
    if (screen == MEMORY) {
        u32 o = memoff + cursor * 4;
        if (o >= 0x64 && o <= 0x6c) {
            Vec p = POS(t);
            if (o == 0x64) {
                p.x += v;
            } else if (o == 0x68) {
                p.y += v;
            } else {
                p.z += v;
            }
            return teleport(t, p);
        }
        if (o >= 0x88 && o <= 0x9c) {
            float f = F(t, o) + v;
            if (f >= -1000 && f <= 1000) {
                F(t, o) = f;
                return 1;
            }
        }
    }
    return 0;
}
static void activate(u8 *a) {
    if (screen == MAIN) {
        switch (cursor) {
        case 0:
            set_screen(PLAYER);
            break;
        case 1:
            room_page = 0;
            set_screen(ROOMS);
            break;
        case 2:
            item_page = result_count = 0;
            query[0] = 0;
            set_screen(ITEMS);
            break;
        case 3:
            if (ready(a)) {
                actors();
            } else {
                idcount = 0;
                actor_page = 0;
            }
            set_screen(ACTORS);
            break;
        case 4:
            set_screen(WEATHER);
            break;
        case 5:
            if (world_ready(a)) {
                enter_time();
            } else {
                status("LOAD A LOCAL CHARACTER");
                notice(MAIN);
            }
            break;
        case 6:
            set_screen(SKY);
            break;
        case 7:
            set_screen(RAW_MEMORY);
            break;
        case 8:
            set_screen(TOWN);
            break;
        case 9:
            set_screen(SHOPS);
            break;
        case 10:
            set_screen(MUSEUM);
            break;
        case 11:
            set_screen(AUDIO);
            break;
        case 12:
            set_screen(TOOLS);
            break;
        case 13:
            set_screen(RESET_CONFIRM);
            break;
        case 14:
            native_home_pending = 1;
            native_home_authorized = 0;
            native_home_wait = 0;
            break;
        case 15:
            close_session();
            break;
        }
        return;
    }
    if (screen == NOTICE) {
        back();
        return;
    }
    if (loading() || saving() || !local_session()) {
        status(loading()  ? "GAME BUSY - LOADING"
               : saving() ? "SAVE DATA TRANSFER - TRY AGAIN"
                          : "NETWORK SESSION ACTIVE");
        notice(screen);
        return;
    }
    if (screen == RESET_CONFIRM) {
        if (cursor == 0) {
            u8 *m = FN(TR_GetInstance__Q26dReset8Manage_cFv, u8 * (*)(void))();
            if (!ptr(m, 0x6c)) {
                status("RESET MANAGER UNAVAILABLE");
                notice(MAIN);
                return;
            }
            close_session();
            FN(TR_SetSoftReset__Q26dReset8Manage_cFv, void (*)(void *))(m);
        } else {
            set_screen(MAIN);
        }
        return;
    }
    if (screen == AUDIO || screen == AUDIO_BROWSE) {
        audio_activate();
        return;
    }
    if (screen == PLAYER_RESIDENTS) {
        if (cursor == 0) {
            player_picker(PLAYER_RESIDENTS);
        } else {
            edit_picker(PLAYER);
        }
        return;
    }
    if (screen == PLAYER) {
        if (cursor == 0) {
            if (priv()) {
                keyboard(10);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 1 || cursor == 2) {
            if (priv()) {
                storage_page = 0;
                set_screen(cursor == 1 ? PLAYER_INVENTORY : PLAYER_CLOSET);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 3) {
            movement_back = PLAYER;
            set_screen(MOVEMENT);
        } else if (cursor == 4) {
            if (priv()) {
                set_screen(PLAYER_PROFILE);
            } else {
                edit_picker(PLAYER);
            }
        } else if (cursor == 5) {
            if (priv()) {
                set_screen(EDIT_PLAYER);
            } else {
                edit_picker(PLAYER);
            }
        } else {
            set_screen(PLAYER_ADV);
        }
        return;
    }
    if (screen == PLAYER_PROFILE) {
        profile_activate();
        return;
    }
    if (screen >= TOWN) {
        extra_activate();
        return;
    }
    if (screen >= TOOLS && screen < TOWN) {
        extended_activate(a);
        return;
    }
    if (screen == RAW_MEMORY) {
        if (cursor == 0) {
            keyboard(3);
        } else if (cursor == 1) {
            adjust(a, 1, 0);
        } else {
            raw_pending_addr = raw_addr + (cursor - 2) * raw_size(raw_type);
            keyboard(4);
        }
        return;
    }
    if (screen == RAW_CONFIRM) {
        if (cursor == 0 && raw_write_ok(raw_pending_addr, raw_pending_type)) {
            raw_write(raw_pending_addr, raw_pending_type, raw_pending_value);
            status("MEMORY UPDATED");
            notice(RAW_MEMORY);
        } else {
            set_screen(RAW_MEMORY);
        }
        return;
    }
    if (screen == SKY) {
        if (cursor == 5) {
            sky_shower = sky_rainbow = sky_aurora = sky_meteor = sky_thunder = 0;
            sky_requested = 0;
            return;
        }
        if (!world_ready(a) ||
            (cursor == 2 ? (scene() != 0 && scene() != 0x2d) : (scene() != 0 || !sky_base()))) {
            status("OPEN OUTDOORS FOR THIS EFFECT");
            notice(SKY);
            return;
        }
        switch (cursor) {
        case 0:
            sky_shower = !sky_shower;
            sky_wait = 0;
            break;
        case 1:
            sky_meteor = min(4096, sky_meteor + meteor_quantity);
            break;
        case 2:
            sky_thunder = min(64, sky_thunder + thunder_quantity);
            break;
        case 3:
            sky_rainbow = !sky_rainbow;
            break;
        case 4:
            sky_aurora = !sky_aurora;
            break;
        }
        return;
    }
    if (screen == LOAD_PLAYER) {
        u8 *p = saved_slot(cursor);
        if (load_edit) {
            if (p) {
                select_slot(cursor);
                set_screen(load_back);
            } else {
                status("EMPTY SLOT");
                notice(LOAD_PLAYER);
            }
            return;
        }
        if (launch_character(cursor, !p)) {
            close_session();
            return;
        }
        status("NATIVE CHARACTER LOAD UNAVAILABLE");
        notice(LOAD_PLAYER);
        return;
    }
    if (screen == EDIT_PLAYER) {
        if (!priv()) {
            edit_picker(EDIT_PLAYER);
            return;
        }
        if (cursor == 4) {
            if (warp_confirm != 4) {
                warp_confirm = 4;
                return;
            }
            clear_player_mail();
            warp_confirm = -1;
            status("POCKET MAIL CLEARED");
            notice(EDIT_PLAYER);
            return;
        }
        flag_bank = cursor;
        flag_page = 0;
        set_screen(FLAGS);
        return;
    }
    if (screen == FLAGS) {
        u8 *p = priv();
        if (!p) {
            edit_picker(EDIT_PLAYER);
            return;
        }
        toggle_flag(p, flag_bank, flag_page * 7 + cursor);
        return;
    }
    if (screen == WEATHER) {
        if (!world_ready(a)) {
            status("LOAD A LOCAL CHARACTER");
            notice(WEATHER);
            return;
        }
        int v = cursor == 0 ? -1 : cursor == 1 ? 0 : cursor == 2 ? (weather_override == 2 ? 2 : 1) : cursor;
        set_weather(v);
        return;
    }
    if (screen == TIME) {
        if (cursor < 5) {
            return;
        }
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD - CLOCK NOT CHANGED");
            notice(TIME);
            return;
        }
        time_draft.sec = 0;
        if (cursor == 6 ? reset_time() : apply_time(time_draft)) {
            close_session();
            return;
        }
        status("CLOCK CHANGE UNAVAILABLE");
        notice(TIME);
        return;
    }
    if (screen == ITEMS && cursor == 0) {
        keyboard(1);
        return;
    }
    if (screen == ROOMS && !warp_safe(a)) {
        status("WARP UNAVAILABLE IN THIS STATE");
        notice(screen);
        return;
    }
    if ((screen == DETAIL || screen == MEMORY || screen == ACTORS) && scene() > 0x37) {
        status("NO LIVE WORLD ACTORS");
        notice(screen);
        return;
    }
    if (screen == ROOMS) {
        int r = room_page * 7 + cursor;
        if (warp_confirm != r) {
            warp_confirm = r;
            return;
        }
        if (room_risky(r)) {
            if (risky_warp(a, r)) {
                close_session();
                return;
            }
            status("NATIVE SCENE CHANGE REFUSED");
            notice(ROOMS);
            return;
        }
        char s[8] = {'w', 'a', 'r', 'p', ' ', "0123456789ABCDEF"[r >> 4], "0123456789ABCDEF"[r & 15], 0};
        command(s, a);
        if (equal(lines[0], "NATIVE ROOM CHANGE REQUESTED")) {
            close_session();
            return;
        }
        notice(ROOMS);
        warp_confirm = -1;
        return;
    }
    if (screen == ITEMS && cursor > 0) {
        int j = item_page * 6 + cursor - 1;
        if (j < result_count) {
            give(results[j].id);
            notice(ITEMS);
        }
        return;
    }
    if (screen == ACTORS) {
        if (!cursor) {
            actors();
            cursor = 0;
        } else {
            u32 j = actor_page * 6 + cursor - 1;
            if (j < idcount) {
                select_actor(lookup(ids[j]));
            }
        }
        return;
    }
    if (screen == MEMORY) {
        u32 o = memoff + cursor * 4;
        if ((o >= 0x64 && o <= 0x6c) || (o >= 0x88 && o <= 0x9c)) {
            coordinate_entry(selected());
        }
        return;
    }
    if (screen == DETAIL) {
        u8 *t = selected();
        if (!t) {
            return;
        }
        if (cursor < 3) {
            coordinate_entry(t);
            return;
        }
        if (cursor == 4 && ready(a)) {
            teleport(t, POS(a));
        } else if (cursor == 5 && ready(a)) {
            teleport(a, POS(t));
        } else if (cursor == 6) {
            animation_target = 1;
            animation_id = 0;
            set_screen(ANIMATIONS);
        }
        return;
    }
}
static void gui_input(u8 *a, u32 trig) {
    if (screen == KEYBOARD) {
        keyboard_input(a, trig);
        return;
    }
    if (trig & B_BTN) {
        back();
        return;
    }
    if (screen == MAIN) {
        int n = cursor;
        if ((trig & LEFT) && (n & 1)) {
            n--;
        }
        if ((trig & RIGHT) && !(n & 1) && n + 1 < MAIN_COUNT) {
            n++;
        }
        if ((trig & UP) && n >= 2) {
            n -= 2;
        }
        if ((trig & DOWN) && n + 2 < MAIN_COUNT) {
            n += 2;
        }
        cursor = n;
        warp_confirm = -1;
        if (trig & A_BTN) {
            activate(a);
        }
        return;
    }
    if (trig & UP) {
        cursor = max(0, cursor - 1);
        warp_confirm = -1;
    }
    if (trig & DOWN) {
        if (screen == AUDIO_BROWSE && audio_count && cursor == count() - 1) {
            audio_page(1);
        } else {
            cursor = min(count() - 1, cursor + 1);
        }
        warp_confirm = -1;
    }
    int d = (trig & (RIGHT | PLUS)) ? 1 : (trig & (LEFT | MINUS)) ? -1 : 0;
    if (d) {
        int paging = (screen == ROOMS || screen == ITEMS || screen == ACTORS || screen == FLAGS ||
                      (screen == MEMORY && !(trig & (PLUS | MINUS))));
        if (paging) {
            if (screen == ROOMS) {
                room_page = max(0, min(9, room_page + d));
            }
            if (screen == ITEMS) {
                item_page = max(0, min(max(0, (result_count - 1) / 6), item_page + d));
            }
            if (screen == ACTORS) {
                actor_page = max(0, min(max(0, ((int)idcount - 1) / 6), actor_page + d));
            }
            if (screen == FLAGS) {
                flag_page = max(0, min((flag_counts[flag_bank] - 1) / 7, flag_page + d));
            }
            if (screen == MEMORY) {
                memoff = (u32)max(0, min(0x88, (int)memoff + d * 24));
            }
            cursor = 0;
            warp_confirm = -1;
        } else {
            adjust(a, d, screen == MEMORY ? 0 : !!(trig & (PLUS | MINUS)));
        }
    }
    if (trig & A_BTN) {
        activate(a);
    }
}
/* HOME normally opens the trainer; explicit handoff permits native HBM. */
static int inside(float x, float y, float l, float top, float w, float h) {
    return x >= l && x <= l + w && y <= top && y >= top - h;
}
static float main_x(int i) {
    return (i & 1) ? 14.f : -254.f;
}
static float main_y(int i) {
    return 153.f - (i / 2) * 38.f;
}
static int hit_row(void) {
    if (!pointer_valid) {
        return -1;
    }
    float x = pointer_x, y = pointer_y;
    if (inside(x, y, 164, 212, 120, 34)) {
        return -2;
    }
    if (screen == MAIN) {
        for (int i = 0; i < MAIN_COUNT; i++) {
            if (inside(x, y, main_x(i), main_y(i), 240, 32)) {
                return i;
            }
        }
    } else if (screen == KEYBOARD) {
        for (int i = 0; i < keyboard_total(); i++) {
            float l, t, w, h;
            keyboard_rect(i, &l, &t, &w, &h);
            if (inside(x, y, l, t, w, h)) {
                return i;
            }
        }
    } else if (screen != NOTICE) {
        for (int i = 0; i < count(); i++) {
            if (inside(x, y, -263, 142 - i * 36, 526, 31)) {
                return i;
            }
        }
    }
    if (inside(x, y, -304, -177, 608, 51)) {
        return -3;
    }
    return -1;
}
void trainer_pad(void) {
    FN(TR_beginPad__4mPadFv, void (*)(void))();
    audio_tick();
    native_menu_tick();
    if (!gui_open) {
        insect_tick();
    }
    if (!gui_open) {
        clock_resume_tick();
        thunder_tick();
    }
    day_transition_tick();
    int was_loading_resident = resident_load.process != 0 || resident_handoff;
    if (resident_load.process) {
        resident_load_tick();
    } else if (!native_home_pending) {
        rover_tick();
    }
    if (!gui_open && (sky_shower || sky_meteor || sky_aurora || sky_rainbow)) {
        sky_tick();
    }
    u8 *a = active_player();
    u32 r = a ? scene() : ~0u, id = a ? W(a, 0) : 0;
    if (r != oldroom || id != oldplayer) {
        actor_selected = 0;
        idcount = 0;
        if (gui_open && oldplayer && (screen == DETAIL || screen == MEMORY || screen == ACTORS)) {
            set_screen(MAIN);
        }
        oldroom = r;
        oldplayer = id;
    }
    if (gui_open && pause_pending && !loading() && !saving()) {
        pause_pending = 0;
        acquire_pause();
        if (screen == MAIN && !choose_target()) {
            player_picker(MAIN);
        }
    }
    if (gui_open && screen == KEYBOARD) {
        usb_drain(a);
    }
    u8 *pad = *(u8 **)TR_g_currentCore__4mPad;
    if (!ptr(pad, 0x85c) || W(pad, 0x854) == 0 || W(pad, 0x854) > 16) {
        pad = *(u8 **)TR_g_core__4mPad;
    }
    if (!ptr(pad, 0x85c) || W(pad, 0x854) == 0 || W(pad, 0x854) > 16) {
        prev_hold = 0;
        pointer_valid = 0;
        return;
    }
    u32 hold = W(pad, 0x14), trig = W(pad, 0x18), pressed = (hold & ~prev_hold) | trig;
    prev_hold = hold;
    if (gui_open) {
        float ox = pointer_x, oy = pointer_y;
        int ov = pointer_valid;
        float x = F(pad, 0x34), y = F(pad, 0x38);
        pointer_valid = (signed char)B(pad, 0x72) > 0 && x >= -1.2f && x <= 1.2f && y >= -1.2f && y <= 1.2f;
        pointer_x = x * 304.f;
        pointer_y = -y * 228.f;
        if (native_home_pending) {
            if ((pressed & B_BTN) || ++native_home_wait > 120) {
                native_home_pending = 0;
                status("NATIVE HOME MENU NOT AVAILABLE");
                notice(MAIN);
            }
        } else if (wait_release) {
            if (!(hold & (NAVMASK | HOME))) {
                wait_release = 0;
            }
        } else {
            int h = hit_row();
            int moved = !ov || pointer_x - ox > 6.f || ox - pointer_x > 6.f || pointer_y - oy > 6.f ||
                        oy - pointer_y > 6.f;
            if (pressed & (UP | DOWN | LEFT | RIGHT | PLUS | MINUS)) {
                pointer_focus = 0;
            } else if (moved && pointer_valid && !(pressed & A_BTN)) {
                pointer_focus = 1;
            }
            if (h >= 0 && pointer_focus) {
                cursor = h;
            }
            if ((pressed & A_BTN) && pointer_focus && h == -2) {
                close_session();
            } else if ((pressed & A_BTN) && pointer_focus && h == -3) {
                if (screen == KEYBOARD) {
                    key_cancel();
                } else {
                    back();
                }
            } else {
                gui_input(a, pressed);
            }
        }
        if (gui_open) {
            render_gui(a);
            if (session) {
                memcpy(session->display, lines, sizeof(lines));
            }
        }
    }
    int block_resident_input = was_loading_resident || resident_load.process || resident_handoff;
    if (gui_open || block_resident_input || release_block) {
        u32 mask = gui_open || block_resident_input ? (0xffffu & ~HOME) : NAVMASK;
        W(pad, 0x14) &= ~mask;
        W(pad, 0x18) &= ~mask;
        W(pad, 0x1c) &= ~mask;
        W(pad, 8) = W(pad, 12) = W(pad, 16) = 0;
        if (B(pad, 0x70) == 1) {
            F(pad, 0x74) = 0;
            F(pad, 0x78) = 0;
        }
        if (!(hold & NAVMASK) && !gui_open) {
            release_block = 0;
        }
    }
}
int trainer_home(u8 *hm) {
    int hit = FN(TR_fn_8017E250, int (*)(void))();
    if (resident_load.process || resident_handoff) {
        return 0;
    }
    /* Rejoin the native predicate/activation path after the selecting A (or HOME)
     * has been released. The caller only reaches this predicate in HBM state 1. */
    if (native_home_pending) {
        if (!ptr(hm, 0x1b8)) {
            return 0;
        }
        if (W(hm, 0x1ac) != 0 || loading() || saving()) {
            return 0;
        }
        if (release_block || (prev_hold & (NAVMASK | HOME))) {
            return 0;
        }
        close_session();
        native_home_authorized = 1;
        return 1;
    }
    if (!hit) {
        return 0;
    }
    if (native_menu_active || trainer_dialogue_visible()) {
        return 0;
    }
    if (gui_open) {
        close_session();
        return 0;
    }
    if (!ptr(hm, 0x1b8) || (W(hm, 0x1ac) & 0x200u)) {
        return 0;
    }
    if (!open_session()) {
        return 0;
    }
    gui_open = visible = 1;
    pointer_focus = 1;
    pause_pending = loading() || saving();
    if (!pause_pending) {
        acquire_pause();
    }
    release_block = 0;
    wait_release = 1;
    set_screen(MAIN);
    if (!loading() && !saving() && !choose_target()) {
        player_picker(MAIN);
    }
    if (native_menu_feedback) {
        status(native_menu_feedback);
        native_menu_feedback = 0;
        notice(MAIN);
    }
    render_gui(active_player());
    memcpy(session->display, lines, sizeof(lines));
    return 0;
}
/* Only an explicit trainer handoff authorizes the original launch call. */
void trainer_block_native(void *hm) {
    if (native_home_authorized) {
        native_home_authorized = 0;
        FN(TR_fn_8017E26C, void (*)(void *))(hm);
    }
}
>>>>>>> Stashed changes
