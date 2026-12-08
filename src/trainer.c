<<<<<<< Updated upstream
#include "native_addresses.h"
/* ACCF Trainer: regional build. USB keyboard and HOME-style GUI. */
#include "rooms.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;
typedef struct {
    float x, y, z;
} Vec;
typedef long long s64;
typedef struct {
    int sec, min, hour, mday, month, year, wday, yday, msec, usec;
} Calendar;
void *memcpy(void *dst, const void *src, unsigned n) {
    u8 *d = dst;
    const u8 *s = src;
    for (unsigned i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}
#define FN(a, t) ((t)(a))
#define W(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define H(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define B(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define F(p, o) (*(float *)((u8 *)(p) + (o)))
#define POS(p) (*(Vec *)((u8 *)(p) + 0x64))
#define NROWS 9
#define NCOLS 63
static char lines[NROWS][NCOLS + 1];
static u32 visible, oldroom = ~0u, oldplayer;
static u32 actor_id, actor_room, actor_pointer, actor_profile;
static int actor_selected;
static u32 ids[512], idcount, actor_page;
static char query[34];
static struct {
    u16 id;
    int score;
    char name[18];
} results[32];
static int result_count, item_page;
static int page_mode;
static int ptr(const void *p, u32 n) {
    u32 a = (u32)p;
    return !(a & 3) && n &&
           ((a >= 0x80004000 && a < 0x81800000 && n <= 0x81800000 - a) ||
            (a >= 0x90000000 && a < 0x94000000 && n <= 0x94000000 - a));
}
static u32 scene(void) {
    return FN(TR_getCurrentScene__Fv, u32 (*)(void))();
}
static int local_session(void) {
    return !FN(TR_getSessionActive__4dNetFv, int (*)(void))() &&
           !FN(TR_isSessionActive__4dNetFv, int (*)(void))();
}
static u8 *player(void) {
    int i = FN(TR_getMyNo__4dNetFv, int (*)(void))();
    return i >= 0 && i < 4 ? FN(TR_fn_80101A28, u8 * (*)(int))(i) : 0;
}
/* A trainer target is a saved resident, not a network member or actor. */
static int target_slot = -1;
static u8 target_pid[0x2c];
static int loading(void) {
    u8 *c = FN(TR_getSceneChange__Fv, u8 * (*)(void))();
    return scene() == 0x3a || (ptr(c, 0x20) && (B(c, 0) != 0x4b || B(c, 0x1f)));
}
static int saving(void) {
    return scene() == 0x39 || !FN(TR_isReady__5dNandFv, int (*)(void))();
}
static u8 *saved_slot(int i) {
    if (i < 0 || i >= 4 || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(b, 0x21b20) || H(b, 4) != 0x5a) {
        return 0;
    }
    u8 *p = b + 0x20 + i * TR_PLAYER_SIZE;
    return FN(TR_isValid__13dPersonalID_cCFv, int (*)(void *))(p + TR_PLAYER_ID) ? p : 0;
}
static int select_slot(int i) {
    u8 *p = saved_slot(i);
    if (!p) {
        return 0;
    }
    target_slot = i;
    memcpy(target_pid, p + TR_PLAYER_ID, sizeof(target_pid));
    return 1;
}
static u8 *priv(void) {
    u8 *p = saved_slot(target_slot);
    if (!p) {
        return 0;
    }
    for (unsigned i = 0; i < sizeof(target_pid); i++) {
        if (target_pid[i] != B(p, TR_PLAYER_ID + i)) {
            return 0;
        }
    }
    return p;
}
static int slot_available(int i) {
    if (i < 0 || i >= 4 || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    return ptr(b, 0x72cc0) && H(b, 4) == 0x5a && !saved_slot(i);
}
static int ready(u8 *a) {
    return ptr(a, 0xa0) && B(a, 0xa) == 1 && !B(a, 0xb) && B(a, 0xe) == 2;
}
/* Start the bypass only in the loaded Rover scene for an existing town. */
static int rover_gate(void) {
    if (scene() != 0x3b || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(b, 0x72cc0) || H(b, 4) != 0x5a) {
        return 0;
    }
    u8 *r = FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c, u8 * (*)(u16, const void *))(0x57, 0);
    if (!ready(r) || H(r, 8) != 0x57 || W(r, 4) != 0x8029) {
        return 0;
    }
    if (!ptr(FN(TR_getColBank__4dSTRFv, void *(*)(void))(), 4)) {
        return 0;
    }
    return FN(TR_isGood__11dSaveData_cFv, int (*)(void *))(b) != 0;
}
static int resident_home(void *c, u8 *b, u8 *p) {
    int home = FN(TR_findOwner__11dHomeList_cFP14dPrivateData_c, int (*)(void *, void *))(b + 0x6d5c0, p);
    if (home < 0 || home >= 4) {
        return -1;
    }
    u8 dest = 0xff;
    Vec pos = {0, 0, 0};
    u32 type = 0;
    s16 angle = 0;
    int bx = -1, bz = -1;
    int kind = FN(TR_getExit__14dSceneChange_cFUlPUcP7mVec3_cPUlPsPiPi,
                  int (*)(void *, u32, u8 *, Vec *, u32 *, s16 *, int *, int *))(c, home, &dest, &pos,
                                                                                 &type, &angle, &bx, &bz);
    /* Reject missing or destroyed houses instead of spawning at fallback coords. */
    return kind == 2 && dest == 0 && type == 0xb ? home : -1;
}

#include "resident_load.h"

static ResidentLoad resident_load;
static int resident_load_slot, resident_previous_slot;

static int start_resident(int slot) {
    if (resident_load.process || !rover_gate()) {
        return 0;
    }
    u8 *p = saved_slot(slot), *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!p || !ptr(b, 0x72cc0) || FN(TR_getPlayer__12dPlayerMgr_cFi, u8 * (*)(int))(slot) != p ||
        resident_home(FN(TR_getSceneChange__Fv, void *(*)(void))(), b, p) < 0) {
        return 0;
    }
    ResidentLoad load;
    if (!resolve_resident_load(&load)) {
        return 0;
    }
    int previous = FN(TR_fn_80100330, int (*)(int))(0);
    FN(TR_fn_80100238, void (*)(int, int))(0, slot);
    if (FN(TR_getCurrentPlayer__12dPlayerMgr_cFv, u8 * (*)(void))() != p) {
        FN(TR_fn_80100238, void (*)(int, int))(0, previous);
        return 0;
    }
    FN(TR_fn_8010DAC8, void (*)(void))();
    load.reset(load.context);
    resident_previous_slot = previous;
    resident_load_slot = slot;
    resident_load = load;
    return 1;
}

static void resident_load_tick(void) {
    if (scene() != 0x3b) {
        resident_load.process = 0;
        return;
    }
    /* The load worker applies elapsed days while Rover's scene keeps the
     * live day-change demo ineligible. Poll through finishLoad before leaving. */
    if (!resident_load.process(resident_load.context, RESIDENT_LOAD_MODE)) {
        return;
    }
    resident_load.process = 0;
    int slot = resident_load_slot;
    u8 *p = saved_slot(slot), *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
    int home = p && ptr(b, 0x72cc0) ? resident_home(c, b, p) : -1;
    if (home < 0 || !FN(TR_requestExit__14dSceneChange_cFUlii, int (*)(void *, u32, int, int))(c, home, 0, 2)) {
        FN(TR_fn_80100238, void (*)(int, int))(0, resident_previous_slot);
        return;
    }
    target_slot = slot;
    memcpy(target_pid, p + TR_PLAYER_ID, sizeof(target_pid));
}

/* The native Rover new-resident branch creates a temporary resident record
 * before entering the bus. Use the same four UTF-16 placeholder names and setup
 * routine, never overwrite an occupied slot, and let the bus finish creation. */
static int start_new_resident(int slot) {
    if (!rover_gate() || !slot_available(slot)) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    u8 *p = FN(TR_getPlayer__12dPlayerMgr_cFi, u8 * (*)(int))(slot);
    if (p != b + 0x20 + slot * TR_PLAYER_SIZE) {
        return 0;
    }
    u16 name[9] = {0x30d7, 0x30ec, 0x30a4, 0x30e4, 0x31, 0, 0, 0, 0};
    name[4] = (u16)(0x31 + slot);
    /* The transition is deferred; only initialize after the request is accepted. */
    if (!FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(0x3c, 0, 0)) {
        return 0;
    }
    FN(TR_fn_8010EA98, void (*)(const u16 *, int, int))(name, 0, slot);
    FN(TR_fn_80100238, void (*)(int, int))(0, slot);
    FN(TR_fn_8010DAC8, void (*)(void))();
    target_slot = -1;
    return 1;
}
static int safe(u8 *a) {
    return local_session() && !loading() && !saving() && scene() <= 0x37 && ready(a);
}
static int warp_safe(u8 *a) {
    return safe(a) && ptr(a, 0x2274) && !(W(a, 0x2270) & 0x2000001) && W(a, 0x222c) <= 2 &&
           FN(TR_fn_8019A76C, int (*)(void))();
}
static void clear(void) {
    for (int i = 0; i < NROWS; i++) {
        lines[i][0] = 0;
    }
}
static void append(char *d, const char *s, int max) {
    int i = 0;
    while (i < max && d[i]) {
        i++;
    }
    while (i < max && *s) {
        d[i++] = *s++;
    }
    d[i] = 0;
}
static void line(int i, const char *s) {
    if (i >= 0 && i < NROWS) {
        lines[i][0] = 0;
        append(lines[i], s, NCOLS);
    }
}
static void add(int i, const char *s) {
    append(lines[i], s, NCOLS);
}
static void hex(int i, u32 v, int n) {
    char b[9];
    for (int k = n - 1; k >= 0; k--) {
        b[k] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    b[n] = 0;
    add(i, b);
}
static void dec(int i, int x) {
    char t[12], b[12];
    int j = 0, k = 0;
    u32 u = x;
    if (x < 0) {
        add(i, "-");
        u = 0u - u;
    }
    do {
        t[j++] = '0' + u % 10;
        u /= 10;
    } while (u);
    while (j) {
        b[k++] = t[--j];
    }
    b[k] = 0;
    add(i, b);
}
static int finite(float f) {
    return f >= -100000.f && f <= 100000.f;
}
static void number(int i, float f) {
    if (!finite(f)) {
        add(i, "INVALID");
        return;
    }
    if (f < 0) {
        add(i, "-");
        f = -f;
    }
    int v = (int)f;
    dec(i, v);
    add(i, ".");
    dec(i, (int)((f - v) * 10.f));
}
static void status(const char *s) {
    clear();
    line(0, s);
    page_mode = 0;
    visible = 1;
}
static char lower(char c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int equal(const char *a, const char *b) {
    while (*a && lower(*a) == lower(*b)) {
        a++;
        b++;
    }
    return !*a && !*b;
}
static char *skip(char *s) {
    while (*s == ' ') {
        s++;
    }
    return s;
}
static char *word(char **p) {
    char *s = skip(*p), *q = s;
    while (*q && *q != ' ') {
        q++;
    }
    if (*q) {
        *q++ = 0;
    }
    *p = q;
    return s;
}
static int parse_uint(const char *s, int base, u32 *out) {
    u32 v = 0;
    if (base == 16 && s[0] == '0' && lower(s[1]) == 'x') {
        s += 2;
    }
    if (!*s) {
        return 0;
    }
    while (*s) {
        char c = lower(*s++);
        int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (x < 0 || x >= base || v > (0xffffffffu - (u32)x) / (u32)base) {
            return 0;
        }
        v = v * base + x;
    }
    *out = v;
    return 1;
}
static int parse_float(const char *s, float *out) {
    int neg = 0, digits = 0;
    float v = 0, scale = 1;
    if (*s == '-' || *s == '+') {
        neg = *s++ == '-';
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
        digits++;
        if (v > 100000) {
            return 0;
        }
    }
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') {
            scale *= 0.1f;
            v += (*s++ - '0') * scale;
            digits++;
        }
    }
    if (*s || !digits || v > 100000) {
        return 0;
    }
    *out = neg ? -v : v;
    return 1;
}
static void help(void) {
    status("ACCF TRAINER / USB KEYBOARD");
    line(1, "where | rooms [page] | warp HEX");
    line(2, "item NAME | give NUMBER | id HEX");
    line(3, "pos X Y Z | bells AMOUNT");
    line(4, "actors [page] | actor HEXID");
    line(5, "aset X Y Z | yaw HEX | peek HEXOFFSET");
    line(6, "time H M | weather AUTO OR 0-6");
    line(7, "poke OFFSET HEXWORD (motion fields only)");
    line(8, "Actor edits are temporary; save before warping.");
}
static void where(u8 *a) {
    status("LIVE ACTOR / SELECTED SAVE TARGET");
    u32 r = scene();
    line(1, "ROOM 0x");
    hex(1, r, 2);
    add(1, "  ");
    if (r < 68) {
        add(1, rooms[r]);
    }
    if (ready(a)) {
        line(2, "X ");
        number(2, POS(a).x);
        add(2, " Y ");
        number(2, POS(a).y);
        add(2, " Z ");
        number(2, POS(a).z);
    } else {
        line(2, "NO LIVE PLAYER ACTOR");
    }
    u8 *p = priv();
    if (ptr(p, 0x864b)) {
        line(3, "TARGET WALLET ");
        dec(3, W(p, TR_PLAYER_BELLS));
    }
    line(4, "PLAYER ACTOR 0x");
    hex(4, (u32)a, 8);
    if (ready(a)) {
        add(4, " ID ");
        hex(4, W(a, 0), 8);
    }
}
static int room_page;
static void roomlist(void) {
    clear();
    visible = 1;
    page_mode = 1;
    line(0, "ROOMS  PAGE ");
    dec(0, room_page + 1);
    add(0, " / 9  (WARP HEX)");
    for (int i = 0; i < 8; i++) {
        int r = room_page * 8 + i;
        if (r >= 68) {
            break;
        }
        line(i + 1, "0x");
        hex(i + 1, r, 2);
        add(i + 1, "  ");
        add(i + 1, rooms[r]);
    }
}
static int is_item(u8 *b) {
    return ptr(b, 0x18c) && W(b, 0) == 0x4249544d && H(b, 0x10) == 0x1701 && H(b, 8) < 0x1000 &&
           FN(TR_getKindFlag4__Q25dItem4BITMCFv, int (*)(void *))(b);
}
static u8 *bank(void) {
    u8 *b = FN(TR_get__Q25dItem10infoBank_cFv, u8 * (*)(void))();
    return ptr(b, 0xd4) && ptr((void *)W(b, 0x78), 0x18c) ? b : 0;
}
static void name_ascii(char *out, const u16 *s) {
    int i = 0;
    for (; i < 17 && s[i]; i++) {
        u16 c = s[i];
        out[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    out[i] = 0;
}
static int norm(char *out, const char *s) {
    int n = 0;
    for (; *s && n < 33; s++) {
        char c = lower(*s);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[n++] = c;
        }
    }
    out[n] = 0;
    return n;
}
/* Rank exact, prefix, substring, subsequence, then edit distance. */
static int rank(const char *q, const char *s) {
    char a[34], b[34];
    int m = norm(a, q), n = norm(b, s);
    if (!m || !n) {
        return -1;
    }
    if (equal(a, b)) {
        return 1000;
    }
    for (int i = 0; i <= n - m; i++) {
        int j = 0;
        while (j < m && a[j] == b[i + j]) {
            j++;
        }
        if (j == m) {
            return 850 - i * 4 - (n - m);
        }
    }
    int k = 0;
    for (int i = 0; i < n && k < m; i++) {
        if (a[k] == b[i]) {
            k++;
        }
    }
    if (k == m) {
        return 650 - (n - m) * 5;
    }
    int d[34];
    for (int i = 0; i <= n; i++) {
        d[i] = i;
    }
    for (int i = 1; i <= m; i++) {
        int old = d[0];
        d[0] = i;
        for (int j = 1; j <= n; j++) {
            int prev = d[j], v = old + (a[i - 1] != b[j - 1]);
            if (d[j] + 1 < v) {
                v = d[j] + 1;
            }
            if (d[j - 1] + 1 < v) {
                v = d[j - 1] + 1;
            }
            d[j] = v;
            old = prev;
        }
    }
    int limit = m <= 3 ? 0 : m <= 6 ? 1 : m <= 10 ? 2 : 3;
    return d[n] <= limit ? 450 - 40 * d[n] - (n > m ? n - m : m - n) : -1;
}
static void itemlist(void) {
    clear();
    page_mode = 2;
    visible = 1;
    line(0, "ITEMS: ");
    add(0, query);
    add(0, "  PAGE ");
    dec(0, item_page + 1);
    if (!result_count) {
        line(1, "NO MATCHES");
        return;
    }
    for (int i = 0; i < 7; i++) {
        int j = item_page * 7 + i;
        if (j >= result_count) {
            break;
        }
        dec(i + 1, j + 1);
        add(i + 1, ". 0x");
        hex(i + 1, results[j].id, 4);
        add(i + 1, "  ");
        add(i + 1, results[j].name);
    }
    line(8, "GIVE NUMBER  | NEXT | PREV");
}
/* Common ranked item picker. A category of zero accepts all canonical pocket items;
 * 256 is the five native fruits. The ground-only field IDs are appended by town.h. */
static int item_category_ok(int category, u16 id, u8 *bit) {
    if (category == 256) {
        return id >= 0x9000 && id <= 0x9010;
    }
    return !category || B(bit, 0x166) == category;
}
static void item_result(u16 id, const char *name, int score) {
    if (score < 0) {
        return;
    }
    for (int j = 0; j < result_count; j++) {
        if (results[j].id == id) {
            return;
        }
    }
    int at = 0;
    while (at < result_count && results[at].score >= score) {
        at++;
    }
    if (at >= 32) {
        return;
    }
    if (result_count < 32) {
        result_count++;
    }
    for (int j = result_count - 1; j > at; j--) {
        results[j] = results[j - 1];
    }
    results[at].id = id;
    results[at].score = score;
    results[at].name[0] = 0;
    append(results[at].name, name, 17);
}
static int item_hex_query(const char *s, u32 *id) {
    int n = 0;
    while (s[n]) {
        n++;
    }
    return (n == 4 || (n > 2 && s[0] == '0' && lower(s[1]) == 'x')) && parse_uint(s, 16, id) &&
           *id <= 0xffff;
}
static int explicit_hex(const char *s) {
    return s[0] == '0' && lower(s[1]) == 'x';
}
static void search_filtered(const char *s, int category, int allow_empty) {
    query[0] = 0;
    append(query, s, 33);
    result_count = item_page = 0;
    u32 exact = 0;
    int has_hex = item_hex_query(s, &exact);
    u8 *b = bank();
    if (b) {
        for (int idx = 0; idx < 0xb15; idx++) {
            u8 *bit = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx);
            if (!is_item(bit)) {
                continue;
            }
            u16 id = 0x9000 + (H(bit, 8) << 2);
            if (FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id) != idx ||
                !item_category_ok(category, id, bit)) {
                continue;
            }
            char nm[18];
            name_ascii(nm, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(bit));
            item_result(id, nm, has_hex && exact == id ? 2000 : explicit_hex(s) ? -1 : rank(s, nm));
        }
    }
    if (allow_empty) {
        item_result(0xfff1, "EMPTY",
                    has_hex && exact == 0xfff1 ? 2000
                    : explicit_hex(s)          ? -1
                                               : rank(s, "EMPTY"));
    }
    itemlist();
}
static void search(const char *s) {
    search_filtered(s, 0, 0);
}
static void give(u16 id) {
    u8 *b = bank(), *p = priv();
    if (!p) {
        status("SELECT A SAVED PLAYER FIRST");
        return;
    }
    if (!b || !ptr(p, 0x864b) || id < 0x9000 || id >= 0xd000 || (id & 3)) {
        status("INVALID CANONICAL POCKET ITEM ID");
        return;
    }
    u16 idx = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    u8 *bit = idx < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx) : 0;
    if (!is_item(bit) || id != 0x9000 + (H(bit, 8) << 2)) {
        status("ITEM DOES NOT EXIST OR CANNOT BE POCKETED");
        return;
    }
    int slot = FN(TR_findEmptyPocket__14dPrivateData_cFi, int (*)(void *, int))(p, 0);
    if (slot < 0 || slot >= 15 || H(p, TR_PLAYER_POCKETS + slot * 2) != 0xfff1) {
        status("POCKETS FULL - NOTHING CHANGED");
        return;
    }
    FN(TR_setPocket__14dPrivateData_cFPCQ25dItem4Itemii, void (*)(void *, const u16 *, int, int))(p, &id,
                                                                                                  slot, 0);
    if (H(p, TR_PLAYER_POCKETS + slot * 2) != id) {
        status("NATIVE INVENTORY SETTER REJECTED ITEM");
        return;
    }
    status("ITEM ADDED");
    char nm[18];
    name_ascii(nm, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(bit));
    line(1, nm);
    add(1, " 0x");
    hex(1, id, 4);
    line(2, "POCKET ");
    dec(2, slot + 1);
}
typedef struct Node {
    struct Node *prev, *next;
    u8 *actor;
} Node;
static u8 *lookup(u32 id) {
    u8 *a = FN(TR_searchBaseByID__10fManager_cF9fBaseID_e, u8 * (*)(u32))(id);
    return ready(a) && W(a, 0) == id ? a : 0;
}
static u8 *selected(void) {
    if (loading() || saving() || !local_session() || scene() > 0x37) {
        return 0;
    }
    u8 *a = actor_selected && actor_room == scene() ? lookup(actor_id) : 0;
    return a && (u32)a == actor_pointer && H(a, 8) == actor_profile ? a : 0;
}
static void actorlist(void) {
    clear();
    visible = 1;
    page_mode = 3;
    line(0, "LIVE ACTORS / PAGE ");
    dec(0, actor_page + 1);
    add(0, " COUNT ");
    dec(0, idcount);
    for (int i = 0; i < 7; i++) {
        u32 j = actor_page * 7 + i;
        if (j >= idcount) {
            break;
        }
        u8 *a = lookup(ids[j]);
        if (!a) {
            continue;
        }
        line(i + 1, "ID ");
        hex(i + 1, ids[j], 8);
        add(i + 1, " PROF ");
        hex(i + 1, H(a, 8), 4);
        add(i + 1, " PTR ");
        hex(i + 1, (u32)a, 8);
        add(i + 1, " XZ ");
        number(i + 1, POS(a).x);
        add(i + 1, ",");
        number(i + 1, POS(a).z);
    }
    line(8, "ACTOR HEXID | NEXT | PREV");
}
static void actors(void) {
    idcount = actor_page = 0;
    Node **lists = (Node **)TR_m_searchManage__10fManager_c;
    for (int i = 0; i < 8; i++) {
        Node *n = lists[2 * i];
        for (int j = 0; j < 1024 && ptr(n, 12) && idcount < 512; j++, n = n->next) {
            u8 *a = n->actor;
            if (!ready(a)) {
                continue;
            }
            u32 id = W(a, 0);
            int found = 0;
            for (u32 k = 0; k < idcount; k++) {
                if (ids[k] == id) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                ids[idcount++] = id;
            }
        }
    }
    actorlist();
}
static void inspect(u8 *a) {
    status("ACTOR SELECTED");
    line(1, "ID ");
    hex(1, W(a, 0), 8);
    add(1, " PROFILE ");
    hex(1, H(a, 8), 4);
    line(2, "ADDRESS ");
    hex(2, (u32)a, 8);
    add(2, " PARAM ");
    hex(2, W(a, 4), 8);
    line(3, "X ");
    number(3, POS(a).x);
    add(3, " Y ");
    number(3, POS(a).y);
    add(3, " Z ");
    number(3, POS(a).z);
    line(4, "YAW ");
    hex(4, H(a, 0x7e), 4);
    add(4, " SPEED ");
    number(4, F(a, 0x88));
    line(5, "aset X Y Z | yaw HEX | peek HEXOFFSET");
}
static int teleport(u8 *a, Vec v) {
    if (!ready(a) || !finite(v.x) || !finite(v.y) || !finite(v.z)) {
        return 0;
    }
    POS(a) = v;
    *(Vec *)(a + 0x70) = v;
    F(a, 0x88) = 0;
    *(Vec *)(a + 0x94) = (Vec){0, 0, 0};
    return 1;
}
/* Native calendar and weather schedule overrides; no console clock writes. */
static int weather_override = -1;
static int weather_value(void) {
    u8 *w = *(u8 **)TR_sInstance__10dWeather_c;
    return ptr(w, 0x5888) ? (int)W(w, 0x5884) : -1;
}
static int weather_forced(void) {
    return weather_override >= 0 && local_session() && scene() <= 0x37;
}
int trainer_weather_town(const Calendar *t) {
    return weather_forced() ? weather_override : FN(TR_fn_801C9D24, int (*)(const Calendar *))(t);
}
int trainer_weather_city(const Calendar *t) {
    return weather_forced() ? weather_override : FN(TR_fn_801C9D9C, int (*)(const Calendar *))(t);
}
int trainer_weather_get(void) {
    return weather_forced() ? weather_override : *(volatile int *)TR_lbl_8074EBFC;
}
static const char *weather_names[] = {"AUTO (NATIVE)", "CLEAR 0", "SKY TYPE 1", "SKY TYPE 2",
                                      "RAIN 3",        "RAIN 4",  "SNOW 5",     "SNOW 6"};
static int world_ready(u8 *a) {
    (void)a;
    return local_session() && !loading() && !saving() && scene() <= 0x37;
}

static int sky_aurora, sky_rainbow, sky_shower, sky_meteor, sky_thunder;
static int meteor_quantity = 1, thunder_quantity = 1;
static u32 thunder_wait;
static u8 *thunder_owner;
static void thunder_tick(void) {
    if (!local_session() || loading() || saving() || (scene() != 0 && scene() != 0x2d)) {
        thunder_owner = 0;
        thunder_wait = 0;
        return;
    }
    u8 *w = *(u8 **)TR_sInstance__10dWeather_c;
    if (!ptr(w, 0x5898) || !B(w, 0x5897) || B(w, 0xb)) {
        return;
    }
    if (thunder_owner != w) {
        thunder_owner = w;
        thunder_wait = 0;
    }
    if (thunder_wait) {
        thunder_wait--;
        return;
    }
    if (!sky_thunder || W(w, 0x298)) {
        return;
    }
    u8 *t = w + 0x28c;
    FN(TR_fn_8016CF10, void (*)(void *))(t);
    W(t, 0xc) = 1;
    W(t, 0x10) = 15; /* native lightning phase */
    sky_thunder--;
    thunder_wait = 180; /* 15-frame flash, 90-frame fade, then sound */
}
static u32 sky_id = ~0u, sky_wait, sky_seq, sky_requested;
extern int native_sky_a(float *);
extern int native_sky_b(float *);
__asm__(
    ".text\n.globl native_sky_a\nnative_sky_a:\nstwu 1,-128(1)\nlis 12," TR_STRING(TR_CONT_SKY_A_HI) "\nori 12,12," TR_STRING(TR_CONT_SKY_A_LO) "\nmtctr 12\nbctr\n.globl native_sky_b\nnative_sky_b:\nstwu 1,-128(1)\nlis 12," TR_STRING(
        TR_CONT_SKY_B_HI) "\nori 12,12," TR_STRING(TR_CONT_SKY_B_LO) "\nmtctr 12\nbctr\n");
int trainer_sky_a(float *out) {
    if (sky_aurora && local_session() && scene() == 0) {
        *out = .5f;
        return 1;
    }
    return native_sky_a(out);
}
int trainer_sky_b(float *out) {
    if (sky_rainbow && local_session() && scene() == 0) {
        *out = .25f;
        return 1;
    }
    return native_sky_b(out);
}
static u8 *sky_base(void) {
    u8 *s = *(u8 **)TR_lbl_8074E830;
    return ptr(s, 0x590) && H(s, 8) == 0xaa && B(s, 0xa) == 1 && !B(s, 0xb) && B(s, 0x58c) ? s : 0;
}
static void sky_tick(void) {
    if (!local_session() || loading() || saving() || scene() != 0) {
        return;
    }
    u8 *s = sky_base();
    if (!s) {
        return;
    }
    if (sky_id != W(s, 0)) {
        sky_id = W(s, 0);
        sky_wait = 0;
        sky_requested = 0;
    }
    for (int i = 0; i < 2; i++) {
        int enabled = i ? sky_rainbow : sky_aurora;
        u16 profile = 0xab + i;
        u8 *b =
            FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c, u8 * (*)(u16, const void *))(profile, 0);
        if (enabled && !b && !(sky_requested & (1u << i))) {
            sky_requested |= 1u << i;
            FN(TR_createBase__7dBase_cFUsP7fBase_cUlUc, void *(*)(u16, void *, u32, u8))(profile, s, 0, 0);
        }
    }
    if (!B(s, 0x2ec)) {
        return;
    }
    if (sky_wait) {
        sky_wait--;
        return;
    }
    if (!sky_meteor && !sky_shower) {
        return;
    }
    for (int i = 0; i < 16; i++) {
        u8 *star = s + 0x1e8 + i * 16;
        if (B(star, 4)) {
            continue;
        }
        sky_seq++;
        F(star, 8) = 210.f + (float)((sky_seq * 173u) % 500u);
        F(star, 12) = 20.f + (float)((sky_seq * 37u) % 100u);
        FN(TR_start__7dStar_cFi, void (*)(void *, int))(star, 1);
        if (sky_meteor) {
            sky_meteor--;
        }
        sky_wait = 90;
        if (!sky_meteor) {
            break;
        }
    }
}

static Calendar *current_time(void) {
    return FN(TR_getCurrent__7dTime_cFv, Calendar * (*)(void))();
}
static int valid_time(const Calendar *t) {
    return t->year >= 2000 && t->year <= 2035 && t->month >= 0 && t->month < 12 && t->mday >= 1 &&
           t->mday <= FN(TR_getDaysInMonth__7dTime_cFii, u8 (*)(int, int))(t->year, t->month) &&
           t->hour >= 0 && t->hour < 24 && t->min >= 0 && t->min < 60 && t->sec >= 0 && t->sec < 60;
}
/* Apply a new clock only when the native scene reload was accepted. A full
 * scene teardown/recreate runs updateSaveSeason, field, weather and actor init.
 * The game's normal day-change scheduler remains enabled after resume. */
static int request_clock_reload(void) {
    u8 *a = player();
    u32 r = scene();
    if (!world_ready(a) || !ready(a) || r == 0x1d) {
        return 0;
    }
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(r);
    if (!ptr(d, 8) || !H(d, 0) || H(d, 0) > 128) {
        return 0;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 0;
    }
    int found = 0;
    u32 type = 0;
    for (int i = 0; i < H(d, 0); i++) {
        u8 *q = e + i * 8;
        u8 *v = (u8 *)W(q, 4);
        if (H(q, 0) == 1 && H(q, 2) && ptr(v, 24)) {
            type = W(v, 0x14);
            found = 1;
            break;
        }
    }
    Vec pos = POS(a);
    if (!found || !finite(pos.x) || !finite(pos.y) || !finite(pos.z)) {
        return 0;
    }
    /* Native ordinary spawn type 8 is the default in town, city and houses. For
     * special scenes keep the original spawn type and default position. */
    if (type != 8) {
        return FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(r, 2, 2);
    }
    void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
    /* Native indoor positioning applies a -4 unit member-0 X offset, rotated
     * by the requested yaw. Use the native ordinary spawn and let it settle. */
    return FN(TR_request__14dSceneChange_cFUcPC7mVec3_cUlsii,
              int (*)(void *, u8, const Vec *, u32, s16, int, int))(c, r, &pos, type, (s16)H(a, 0x7e), 2,
                                                                    2);
}
static int clock_refresh_pending;
static void commit_clock_offset(int reset, s64 ticks) {
    if (reset) { /* Native pending offset is signed 64-bit; zero both words exactly. */
        W((void *)TR_sPendingOffset__7dTime_c, 0) = 0;
        W((void *)TR_sPendingOffset__7dTime_c, 4) = 0;
        FN(TR_clearFlag__7dTime_cFUc, void (*)(u8))(1);
    } else {
        FN(TR_setPendingTicks__7dTime_cFx, void (*)(s64))(ticks);
    }
    FN(TR_applyPending__7dTime_cFv, void (*)(void))();
    FN(TR_saveOffset__7dTime_cFv, void (*)(void))();
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (ptr(b, 0x632f0)) {
        void *o = b + 0x632e0;
        if (reset) {
            FN(TR_clearFlags__17dSaveTimeOffset_cFv, void (*)(void *))(o);
        }
        FN(TR_setChanged__17dSaveTimeOffset_cFv, void (*)(void *))(o);
    }
    clock_refresh_pending = 1;
}
static void clock_resume_tick(void) {
    if (!clock_refresh_pending) {
        return;
    }
    clock_refresh_pending = 0;
    FN(TR_update__7dTime_cFv, void (*)(void))();
    FN(TR_fn_801C95CC, void (*)(void))();
}
static int apply_time(Calendar t) {
    if (!valid_time(&t) || !world_ready(player())) {
        return 0;
    }
    t.msec = t.usec = 0;
    s64 ticks = FN(TR_OSCalendarTimeToTicks, s64 (*)(const Calendar *))(&t);
    commit_clock_offset(0, ticks);
    return 1;
}
static int reset_time(void) {
    if (!world_ready(player())) {
        return 0;
    }
    commit_clock_offset(1, 0);
    return 1;
}
static int set_weather(int v) {
    if (v < -1 || v > 6) {
        return 0;
    }
    weather_override = v;
    return 1;
}
static void command(char *s, u8 *a) {
    char *cmd = word(&s);
    s = skip(s);
    u32 n = 0;
    visible = 1;
    if (equal(cmd, "help") || !*cmd) {
        help();
        return;
    }
    if (equal(cmd, "hide")) {
        visible = 0;
        return;
    }
    if (equal(cmd, "where")) {
        where(a);
        return;
    }
    if (equal(cmd, "rooms")) {
        if (*s && (!parse_uint(s, 10, &n) || n < 1 || n > 9)) {
            status("PAGE MUST BE 1-9");
            return;
        }
        room_page = n ? n - 1 : 0;
        roomlist();
        return;
    }
    if (equal(cmd, "next") || equal(cmd, "prev")) {
        int d = equal(cmd, "next") ? 1 : -1;
        if (page_mode == 1) {
            int p = room_page + d;
            if (p >= 0 && p < 9) {
                room_page = p;
            }
            roomlist();
        } else if (page_mode == 2) {
            int p = item_page + d;
            if (p >= 0 && p * 7 < result_count) {
                item_page = p;
            }
            itemlist();
        } else if (page_mode == 3) {
            int p = actor_page + d;
            if (p >= 0 && (u32)p * 7 < idcount) {
                actor_page = p;
            }
            actorlist();
        }
        return;
    }
    if (equal(cmd, "weather")) {
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD");
            return;
        }
        if (equal(s, "auto")) {
            set_weather(-1);
            status("NATIVE WEATHER RESTORED");
            return;
        }
        if (!parse_uint(s, 10, &n) || n > 6) {
            status("WEATHER: AUTO OR 0-6");
            return;
        }
        set_weather((int)n);
        status("WEATHER OVERRIDE SET - RESUME GAME");
        return;
    }
    if (equal(cmd, "time")) {
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD");
            return;
        }
        if (equal(s, "reset")) {
            status(reset_time() ? "CLOCK RESET - RESUME GAME" : "CLOCK RESET UNAVAILABLE");
            return;
        }
        u32 h, m;
        char *x = word(&s);
        char *y = word(&s);
        if (*skip(s) || !parse_uint(x, 10, &h) || !parse_uint(y, 10, &m) || h > 23 || m > 59) {
            status("TIME: HOUR MINUTE (24H)");
            return;
        }
        Calendar t = *current_time();
        t.hour = h;
        t.min = m;
        t.sec = 0;
        status(apply_time(t) ? "CLOCK SET - RESUME GAME" : "CLOCK CHANGE UNAVAILABLE");
        return;
    }
    if (equal(cmd, "warp")) {
        if (!warp_safe(a)) {
            status("WARP UNAVAILABLE IN THIS STATE");
            return;
        }
        if (!parse_uint(s, 16, &n) || n >= 68) {
            status("INVALID ROOM ID");
            return;
        }
        if (n > 0x37 || n == 0x1d) {
            status("RISKY ROOM - CONFIRM IN ROOMS MENU");
            return;
        }
        if (n == scene()) {
            status("ALREADY IN THAT ROOM");
            return;
        }
        u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(n);
        if (!ptr(d, 12) || H(d, 0) > 128) {
            status("NO VALID SCENE DATA");
            return;
        }
        u8 *e = (u8 *)W(d, 4);
        int spawn = 0;
        if (ptr(e, H(d, 0) * 8)) {
            for (int i = 0; i < H(d, 0); i++) {
                if (H(e, i * 8) == 1 && H(e, i * 8 + 2) && ptr((void *)W(e, i * 8 + 4), 24)) {
                    spawn = 1;
                }
            }
        }
        if (!spawn) {
            status("NO NATIVE PLAYER SPAWN");
            return;
        }
        if (FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(n, 2, 2)) {
            status("NATIVE ROOM CHANGE REQUESTED");
            line(1, rooms[n]);
            actor_selected = 0;
            idcount = 0;
        } else {
            status("SCENE CHANGE REFUSED");
        }
        return;
    }
    if (equal(cmd, "item")) {
        if (!*s) {
            status("ENTER AN ITEM NAME");
            return;
        }
        search(s);
        return;
    }
    if (equal(cmd, "give")) {
        if (!parse_uint(s, 10, &n) || n < 1 || n > (u32)result_count) {
            status("INVALID SEARCH RESULT NUMBER");
            return;
        }
        give(results[n - 1].id);
        return;
    }
    if (equal(cmd, "id")) {
        if (!parse_uint(s, 16, &n) || n > 0xffff) {
            status("INVALID ITEM ID");
            return;
        }
        give(n);
        return;
    }
    if (equal(cmd, "bells")) {
        u8 *p = priv();
        if (!parse_uint(s, 10, &n) || n > 99999 || !ptr(p, 0x864b)) {
            status("WALLET AMOUNT MUST BE 0-99999");
            return;
        }
        W(p, TR_PLAYER_BELLS) = n;
        status("WALLET SET TO ");
        dec(0, n);
        return;
    }
    if (equal(cmd, "actors")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        actors();
        if (*s && parse_uint(s, 10, &n) && n >= 1 && (n - 1) < (idcount + 6) / 7) {
            actor_page = n - 1;
            actorlist();
        }
        return;
    }
    if (equal(cmd, "actor")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        u8 *t = parse_uint(s, 16, &n) ? lookup(n) : 0;
        if (!t) {
            actor_selected = 0;
            status("ACTOR ID NOT LIVE");
            return;
        }
        actor_selected = 1;
        actor_room = scene();
        actor_id = n;
        actor_pointer = (u32)t;
        actor_profile = H(t, 8);
        inspect(t);
        return;
    }
    if (equal(cmd, "pos") || equal(cmd, "aset")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        Vec v;
        char *x = word(&s), *y = word(&s), *z = word(&s);
        if (*skip(s) || !parse_float(x, &v.x) || !parse_float(y, &v.y) || !parse_float(z, &v.z)) {
            status("ENTER THREE FINITE COORDINATES: X Y Z");
            return;
        }
        u8 *t = equal(cmd, "pos") ? a : selected();
        if (!teleport(t, v)) {
            status("ACTOR UNAVAILABLE OR COORDINATES INVALID");
            return;
        }
        if (t == a) {
            where(a);
        } else {
            inspect(t);
        }
        return;
    }
    if (equal(cmd, "yaw")) {
        u8 *t = selected();
        if (!t || !parse_uint(s, 16, &n) || n > 0xffff) {
            status("SELECT ACTOR AND ENTER HEX YAW 0000-FFFF");
            return;
        }
        H(t, 0x7e) = n;
        H(t, 0x84) = n;
        inspect(t);
        return;
    }
    if (equal(cmd, "peek")) {
        u8 *t = selected();
        if (!t || !parse_uint(s, 16, &n) || n > 0x9c || (n & 3)) {
            status("SELECT ACTOR; ALIGNED OFFSET 00-9C ONLY");
            return;
        }
        status("ACTOR MEMORY (READ ONLY)");
        line(1, "ADDRESS 0x");
        hex(1, (u32)t + n, 8);
        line(2, "U32 0x");
        hex(2, W(t, n), 8);
        line(3, "FLOAT ");
        number(3, F(t, n));
        return;
    }
    if (equal(cmd, "poke")) {
        u8 *t = selected();
        char *o = word(&s);
        u32 v;
        if (!t || !parse_uint(o, 16, &n) || !parse_uint(skip(s), 16, &v)) {
            status("SELECT ACTOR; POKE OFFSET HEXWORD");
            return;
        }
        union {
            u32 word;
            float value;
        } bits;
        bits.word = v;
        if (!finite(bits.value)) {
            status("NONFINITE OR OUT OF RANGE FLOAT");
            return;
        }
        if (n >= 0x64 && n <= 0x6c && !(n & 3)) {
            Vec p = POS(t);
            if (n == 0x64) {
                p.x = bits.value;
            } else if (n == 0x68) {
                p.y = bits.value;
            } else {
                p.z = bits.value;
            }
            if (!teleport(t, p)) {
                status("POSITION REJECTED");
                return;
            }
        } else if (n >= 0x88 && n <= 0x9c && !(n & 3)) {
            if (bits.value < -1000.f || bits.value > 1000.f) {
                status("MOTION VALUE OUT OF RANGE (+/-1000)");
                return;
            }
            F(t, n) = bits.value;
        } else {
            status("WRITABLE OFFSETS 64-6C AND 88-9C ONLY");
            return;
        }
        inspect(t);
        return;
    }
    status("UNKNOWN COMMAND - HELP");
}
/* USB events are collected separately from native chat. */
/* Some ordinary scene IDs also lack a native player spawn. Flag them as risky
 * instead of silently refusing the trainer's explicit confirmed request. */
static int room_risky(int n) {
    if (n < 0 || n >= 68 || n > 0x37 || n == 0x1d) {
        return 1;
    }
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))((u8)n);
    if (!ptr(d, 12) || !H(d, 0) || H(d, 0) > 128) {
        return 1;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 1;
    }
    for (int i = 0; i < H(d, 0); i++) {
        if (H(e, i * 8) == 1 && H(e, i * 8 + 2) && ptr((void *)W(e, i * 8 + 4), 24)) {
            return 0;
        }
    }
    return 1;
}
static int risky_warp(u8 *a, int n) {
    if (!warp_safe(a) || n < 0 || n >= 68 || n == (int)scene()) {
        return 0;
    }
    return FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))((u8)n, 2, 2);
}
/* Scoped native movement correction. Only the active player's own two
 * collision records are eligible; all other callers use the unmodified routine. */
static int movement_noclip;
static float movement_scale = 1.f;
extern void native_player_bg(void *, float, Vec *, const Vec *, const void *, int, u32, int);
__asm__(".text\n.globl native_player_bg\nnative_player_bg:\nstwu 1,-320(1)\nlis 12," TR_STRING(
    TR_CONT_PLAYER_BG_HI) "\nori 12,12," TR_STRING(TR_CONT_PLAYER_BG_LO) "\nmtctr 12\nbctr\n");
void trainer_player_bg(void *c, float radius, Vec *pos, const Vec *prev, const void *angle, int kind,
                       u32 flags, int mode) {
    u8 *a = 0;
    int enabled = movement_noclip || movement_scale != 1.f;
    if (enabled && local_session() && scene() <= 0x37 && ptr(*(void **)TR_sInstance__7dRoot_c, 4)) {
        a = player();
    }
    int local = ready(a) && ptr(a, 0x2274) && (c == a + 0x754 || c == a + 0x79c) && W(a, 0x222c) <= 2;
    if (!local) {
        native_player_bg(c, radius, pos, prev, angle, kind, flags, mode);
        return;
    }
    if (c == a + 0x754 && pos == (Vec *)(a + 0x64) && prev == (Vec *)(a + 0x70) && flags == 0x97 &&
        movement_scale != 1.f) {
        float x = prev->x + (pos->x - prev->x) * movement_scale,
              z = prev->z + (pos->z - prev->z) * movement_scale;
        if (finite(x) && finite(z)) {
            pos->x = x;
            pos->z = z;
        }
    }
    Vec wanted = *pos;
    native_player_bg(c, radius, pos, prev, angle, kind, flags, mode);
    if (movement_noclip) {
        pos->x = wanted.x;
        pos->z = wanted.z;
        F(c, 0x2c) = 0.f;
        F(c, 0x34) = 0.f;
    }
}

#include "gui.h"
/* Draw after the original 2D list flush. Uses the same GX state setup as
 * the game, then restores the native default 2D state. */
static const u8 letters[26][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 14}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
    {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31}};
static const u8 digits[10][7] = {{14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
                                 {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
                                 {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},
                                 {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
                                 {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}};
static u8 glyph(char c, int r) {
    if (c >= 'a' && c <= 'z') {
        c -= 32;
    }
    if (c >= 'A' && c <= 'Z') {
        return letters[c - 'A'][r];
    }
    if (c >= '0' && c <= '9') {
        return digits[c - '0'][r];
    }
    switch (c) {
    case ' ':
        return 0;
    case '.':
        return r == 6 ? 4 : 0;
    case ',':
        return r == 5 ? 4 : r == 6 ? 8 : 0;
    case ':':
        return r == 2 || r == 5 ? 4 : 0;
    case '-':
        return r == 3 ? 14 : 0;
    case '+':
        return r == 3 ? 14 : r >= 1 && r <= 5 ? 4 : 0;
    case '_':
        return r == 6 ? 31 : 0;
    case '\'':
        return r == 0 || r == 1 ? 4 : 0;
    case '!':
        return r < 5 || r == 6 ? 4 : 0;
    case '/':
        return 1u << (r * 4 / 6);
    case '|':
        return 4;
    case '[':
        return r == 0 || r == 6 ? 14 : 8;
    case ']':
        return r == 0 || r == 6 ? 14 : 2;
    case '(':
        return r == 0 || r == 6 ? 2 : 4;
    case ')':
        return r == 0 || r == 6 ? 8 : 4;
    case '?':
        return (const u8[]){14, 17, 1, 2, 4, 0, 4}[r];
    default:
        return r == 3 ? 31 : 0;
    }
}
static void vertices(float x, float y, float w, float h, u32 rgba) {
    volatile float *f = (volatile float *)0xcc008000;
    volatile u32 *c = (volatile u32 *)0xcc008000;
    *f = x;
    *f = y;
    *f = -10.f;
    *c = rgba;
    *f = x;
    *f = y - h;
    *f = -10.f;
    *c = rgba;
    *f = x + w;
    *f = y - h;
    *f = -10.f;
    *c = rgba;
    *f = x + w;
    *f = y;
    *f = -10.f;
    *c = rgba;
}
static void quad(float x, float y, float w, float h, u32 rgba) {
    FN(TR_GXBegin, void (*)(int, int, u16))(0x80, 0, 4);
    vertices(x, y, w, h, rgba);
}
static void text_scaled(const char *s, float x, float y, u32 rgba, float scale) {
    unsigned n = 0;
    for (int i = 0; s[i] && i < NCOLS; i++) {
        for (int r = 0; r < 7; r++) {
            u8 bits = glyph(s[i], r);
            for (int c = 0; c < 5; c++) {
                if ((bits & (16 >> c)) && (!c || !(bits & (32 >> c)))) {
                    n += 4;
                }
            }
        }
    }
    if (!n) {
        return;
    }
    FN(TR_GXBegin, void (*)(int, int, u16))(0x80, 0, n);
    for (int i = 0; s[i] && i < NCOLS; i++) {
        for (int r = 0; r < 7; r++) {
            u8 bits = glyph(s[i], r);
            for (int c = 0; c < 5;) {
                if (!(bits & (16 >> c))) {
                    c++;
                    continue;
                }
                int start = c;
                while (c < 5 && (bits & (16 >> c))) {
                    c++;
                }
                vertices(x + (i * 6 + start) * scale, y - r * scale, (c - start) * scale, scale, rgba);
            }
        }
    }
}
static void text(const char *s, float x, float y, u32 c) {
    text_scaled(s, x, y, c, 1.35f);
}
static void center(const char *s, float x, float y, float w, float scale, u32 c) {
    unsigned n = 0;
    while (s[n] && n < NCOLS) {
        n++;
    }
    text_scaled(s, x + (w - n * 6 * scale) * 0.5f, y, c, scale);
}
/* Rounded HBM-style button: stepped corners and a white-to-blue highlight. */
static void button(float x, float y, float w, float h, int selected) {
    u32 edge = selected ? 0x5bb5eaff : 0x93aecbff, base = selected ? 0x8cddffff : 0xd3e7f8ff;
    quad(x + 8, y, w - 16, h, edge);
    quad(x, y - 8, w, h - 16, edge);
    quad(x + 4, y - 4, w - 8, h - 8, base);
    quad(x + 9, y - 2, w - 18, h - 4, base);
    quad(x + 2, y - 9, w - 4, h - 18, base);
    quad(x + 10, y - 4, w - 20, 5, 0xffffffff);
    quad(x + 6, y - 9, w - 12, h * 0.26f, selected ? 0xc2f2ffff : 0xf5fbffff);
    quad(x + 10, y - h + 8, w - 20, 5, selected ? 0x60bdeaff : 0xbcd5eaff);
}
static void draw_pointer(void) {
    if (!pointer_valid) {
        return;
    }
    float x = pointer_x, y = pointer_y;
    for (int i = 0; i < 6; i++) {
        quad(x - 2 + i, y - i * 3, 6 + i * 2, 4, 0x25344cff);
    }
    for (int i = 0; i < 5; i++) {
        quad(x + i, y - 2 - i * 3, 4 + i * 2, 3, 0xffffffff);
    }
    quad(x + 6, y - 15, 6, 8, 0xffffffff);
}
void trainer_draw(void) {
    if (!visible) {
        return;
    }
    if (gui_open && !session) {
        return;
    }
    if (!gui_open && !active_player()) {
        return;
    }
    FN(TR_setupProjection__3m2dFv, void (*)(void))();
    FN(TR_setupGX__3m2dFv, void (*)(void))();
    FN(TR_GXSetChanCtrl, void (*)(int, int, int, int, u32, int, int))(4, 0, 0, 1, 0, 0, 0);
    FN(TR_GXSetVtxDesc, void (*)(int, int))(11, 1);
    FN(TR_GXSetVtxAttrFmt, void (*)(int, int, int, int, u8))(0, 9, 1, 4, 0);
    FN(TR_GXSetVtxAttrFmt, void (*)(int, int, int, int, u8))(0, 11, 1, 5, 0);
    FN(TR_GXSetAlphaCompare, void (*)(int, int, int, int, int))(7, 0, 0, 7, 0);
    FN(TR_GXSetBlendMode, void (*)(int, int, int, int))(1, 4, 5, 15);
    FN(TR_GXSetZMode, void (*)(int, int, int))(0, 7, 0);
    FN(TR_GXSetColorUpdate, void (*)(int))(1);
    FN(TR_GXSetAlphaUpdate, void (*)(int))(0);
    if (gui_open) {
        quad(-1000, 228, 2000, 456, 0x000000a8);
        quad(-1000, 228, 2000, 56, 0x000000ef);
        quad(-1000, 172, 2000, 1, 0xa0a0a0ff);
        text_scaled("ACCF Trainer 1.0.1", -278, 210, 0xffffffff, 2.2f);
        button(164, 212, 120, 34, hit_row() == -2);
        center("CLOSE", 164, 201, 120, 1.75f, 0x20334fff);
        if (screen == MAIN) {
            for (int i = 0; i < MAIN_COUNT; i++) {
                button(main_x(i), main_y(i), 240, 32, cursor == i);
                center(main_names[i], main_x(i), main_y(i) - 10, 240, 1.85f, 0x183251ff);
            }
            text(lines[0], -260, -151, 0xffffffff);
        } else if (screen == KEYBOARD) {
            text(keyboard_mode == 1    ? "ITEM NAME OR HEX ID"
                 : keyboard_mode == 3  ? "MEMORY ADDRESS (HEX)"
                 : keyboard_mode == 4  ? "MEMORY VALUE"
                 : keyboard_mode == 5  ? "EDIT VALUE (HEX FOR IDS)"
                 : keyboard_mode == 6  ? edit_item_title()
                 : keyboard_mode == 8  ? "EDIT PLAYER / TOWN VALUE"
                 : keyboard_mode == 9  ? coordinate_label()
                 : keyboard_mode == 10 ? "WALLET (BELLS)"
                 : keyboard_mode == 11 ? "AUDIO LABEL SEARCH"
                 : keyboard_mode == 12 ? "SOUND ID (HEX)"
                 : keyboard_mode == 13 ? "EDIT FLOAT"
                                       : "TRAINER COMMAND",
                 -260, 160, 0xffffffff);
            quad(-263, 143, 526, 36, 0xd3e7f8ff);
            text_scaled(session->entry, -250, 130, 0x183251ff, 2.f);
            for (int i = 0; i < keyboard_total(); i++) {
                float x, y, w, h;
                char label[2];
                keyboard_rect(i, &x, &y, &w, &h);
                button(x, y, w, h, cursor == i);
                center(keyboard_key_label(i, label), x, y - h / 2 + 6, w, 1.65f, 0x183251ff);
            }
            text("USB KEYBOARD ALSO SUPPORTED   + APPLY   - DELETE", -250, -151, 0xffffffff);
        }

        else {
            const char (*d)[NCOLS + 1] = session->display;
            text(d[0], -260, 163, 0xffffffff);
            if (screen == NOTICE || screen == ABOUT) {
                for (int i = 1; i < 8; i++) {
                    text(d[i], -250, 139 - (i - 1) * 36, 0xffffffff);
                }
            } else {
                for (int i = 0; i < count() && i < 7; i++) {
                    if (!d[i + 1][0]) {
                        continue;
                    }
                    button(-263, 142 - i * 36, 526, 31, cursor == i);
                    text(d[i + 1], -250, 132 - i * 36, 0x183251ff);
                }
                if (d[7][0] && count() < 7) {
                    text(d[7], -250, -112, 0xffffffff);
                }
            }
            if (d[8][0]) {
                text(d[8], -260, -153, 0xffffffff);
            }
        }
        quad(-1000, -177, 2000, 51, 0x154c77ff);
        quad(-1000, -177, 2000, 2, 0xb2e5ffff);
        quad(-1000, -179, 2000, 12, 0x3097c5ff);
        center(screen == MAIN       ? "GAME PAUSED   HOME / B: CLOSE"
               : screen == KEYBOARD ? "GAME PAUSED   HOME: CLOSE"
                                    : "GAME PAUSED   B: BACK    HOME: CLOSE",
               -304, -197, 608, 1.6f, 0xffffffff);
        draw_pointer();
    } else {
        int rows = NROWS;
        while (rows > 1 && !lines[rows - 1][0]) {
            rows--;
        }
        quad(-270, 208, 540, rows * 14 + 14, 0x142020e8);
        for (int i = 0; i < rows; i++) {
            text(lines[i], -260, 199 - i * 14, 0xffffffff);
        }
    }
    FN(TR_defaultSet__3m2dFv, void (*)(void))();
}
/* Replaces the native HBM draw call itself, after the game's normal draws. */
void trainer_hbm_draw(void *hm) {
    if (gui_open || visible) {
        trainer_draw();
    } else {
        FN(TR_fn_8017DC8C, void (*)(void *))(hm);
    }
}
=======
#include "native_addresses.h"
/* ACCF Trainer: regional build. USB keyboard and HOME-style GUI. */
#include "rooms.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;
typedef struct {
    float x, y, z;
} Vec;
typedef long long s64;
typedef struct {
    int sec, min, hour, mday, month, year, wday, yday, msec, usec;
} Calendar;
void *memcpy(void *dst, const void *src, unsigned n) {
    u8 *d = dst;
    const u8 *s = src;
    for (unsigned i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}
#define FN(a, t) ((t)(a))
#define W(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define H(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define B(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define F(p, o) (*(float *)((u8 *)(p) + (o)))
#define POS(p) (*(Vec *)((u8 *)(p) + 0x64))
#define NROWS 9
#define NCOLS 63
static char lines[NROWS][NCOLS + 1];
static u32 visible, oldroom = ~0u, oldplayer;
static u32 actor_id, actor_room, actor_pointer, actor_profile;
static int actor_selected;
static u32 ids[512], idcount, actor_page;
static char query[34];
static struct {
    u16 id;
    int score;
    char name[18];
} results[32];
static int result_count, item_page;
static int page_mode;
static int ptr(const void *p, u32 n) {
    u32 a = (u32)p;
    return !(a & 3) && n &&
           ((a >= 0x80004000 && a < 0x81800000 && n <= 0x81800000 - a) ||
            (a >= 0x90000000 && a < 0x94000000 && n <= 0x94000000 - a));
}
static u32 scene(void) {
    return FN(TR_getCurrentScene__Fv, u32 (*)(void))();
}
static int local_session(void) {
    return !FN(TR_getSessionActive__4dNetFv, int (*)(void))() &&
           !FN(TR_isSessionActive__4dNetFv, int (*)(void))();
}
static u8 *player(void) {
    int i = FN(TR_getMyNo__4dNetFv, int (*)(void))();
    return i >= 0 && i < 4 ? FN(TR_fn_80101A28, u8 * (*)(int))(i) : 0;
}
/* A trainer target is a saved resident, not a network member or actor. */
static int target_slot = -1;
static u8 target_pid[0x2c];
static int loading(void) {
    u8 *c = FN(TR_getSceneChange__Fv, u8 * (*)(void))();
    return scene() == 0x3a || (ptr(c, 0x20) && (B(c, 0) != 0x4b || B(c, 0x1f)));
}
static int saving(void) {
    return scene() == 0x39 || !FN(TR_isReady__5dNandFv, int (*)(void))();
}
static u8 *saved_slot(int i) {
    if (i < 0 || i >= 4 || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(b, 0x21b20) || H(b, 4) != 0x5a) {
        return 0;
    }
    u8 *p = b + 0x20 + i * TR_PLAYER_SIZE;
    return FN(TR_isValid__13dPersonalID_cCFv, int (*)(void *))(p + TR_PLAYER_ID) ? p : 0;
}
static int select_slot(int i) {
    u8 *p = saved_slot(i);
    if (!p) {
        return 0;
    }
    target_slot = i;
    memcpy(target_pid, p + TR_PLAYER_ID, sizeof(target_pid));
    return 1;
}
static u8 *priv(void) {
    u8 *p = saved_slot(target_slot);
    if (!p) {
        return 0;
    }
    for (unsigned i = 0; i < sizeof(target_pid); i++) {
        if (target_pid[i] != B(p, TR_PLAYER_ID + i)) {
            return 0;
        }
    }
    return p;
}
static int slot_available(int i) {
    if (i < 0 || i >= 4 || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    return ptr(b, 0x72cc0) && H(b, 4) == 0x5a && !saved_slot(i);
}
static int ready(u8 *a) {
    return ptr(a, 0xa0) && B(a, 0xa) == 1 && !B(a, 0xb) && B(a, 0xe) == 2;
}
static u8 *rover_actor(void) {
    if (scene() != 0x3b) {
        return 0;
    }
    u8 *r = FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c, u8 * (*)(u16, const void *))(0x57, 0);
    return ready(r) && H(r, 8) == 0x57 && W(r, 4) == 0x8029 ? r : 0;
}
/* Start the bypass only in the loaded Rover scene for an existing town. */
static int rover_gate(void) {
    if (scene() != 0x3b || !local_session() || loading() || saving()) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(b, 0x72cc0) || H(b, 4) != 0x5a) {
        return 0;
    }
    if (!rover_actor()) {
        return 0;
    }
    if (!ptr(FN(TR_getColBank__4dSTRFv, void *(*)(void))(), 4)) {
        return 0;
    }
    return FN(TR_isGood__11dSaveData_cFv, int (*)(void *))(b) != 0;
}
static int resident_home(void *c, u8 *b, u8 *p) {
    int home = FN(TR_findOwner__11dHomeList_cFP14dPrivateData_c, int (*)(void *, void *))(b + 0x6d5c0, p);
    if (home < 0 || home >= 4) {
        return -1;
    }
    u8 dest = 0xff;
    Vec pos = {0, 0, 0};
    u32 type = 0;
    s16 angle = 0;
    int bx = -1, bz = -1;
    int kind = FN(TR_getExit__14dSceneChange_cFUlPUcP7mVec3_cPUlPsPiPi,
                  int (*)(void *, u32, u8 *, Vec *, u32 *, s16 *, int *, int *))(c, home, &dest, &pos,
                                                                                 &type, &angle, &bx, &bz);
    /* Reject missing or destroyed houses instead of spawning at fallback coords. */
    return kind == 2 && dest == 0 && type == 0xb ? home : -1;
}

#include "resident_load.h"
#include "day_transition.h"

static int bypass_rover = 1;
static int resident_handoff;

static ResidentLoad resident_load;
static int resident_load_slot, resident_previous_slot;

static int start_resident(int slot) {
    if (resident_load.process || resident_handoff || !rover_gate()) {
        return 0;
    }
    u8 *p = saved_slot(slot), *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!p || !ptr(b, 0x72cc0) || FN(TR_getPlayer__12dPlayerMgr_cFi, u8 * (*)(int))(slot) != p ||
        resident_home(FN(TR_getSceneChange__Fv, void *(*)(void))(), b, p) < 0) {
        return 0;
    }
    ResidentLoad load;
    if (!resolve_resident_load(&load) || !hold_rover(rover_actor())) {
        return 0;
    }
    int previous = FN(TR_fn_80100330, int (*)(int))(0);
    FN(TR_fn_80100238, void (*)(int, int))(0, slot);
    if (FN(TR_getCurrentPlayer__12dPlayerMgr_cFv, u8 * (*)(void))() != p) {
        FN(TR_fn_80100238, void (*)(int, int))(0, previous);
        release_rover(rover_actor());
        return 0;
    }
    FN(TR_fn_8010DAC8, void (*)(void))();
    load.reset(load.context);
    resident_previous_slot = previous;
    resident_load_slot = slot;
    resident_load = load;
    return 1;
}

static void resident_load_tick(void) {
    if (scene() != 0x3b) {
        resident_load.process = 0;
        resident_handoff = 0;
        release_rover(0);
        return;
    }
    /* The load worker applies elapsed days while Rover's scene keeps the
     * live day-change demo ineligible. Poll through finishLoad before leaving. */
    if (!resident_load.process(resident_load.context, RESIDENT_LOAD_MODE)) {
        return;
    }
    resident_load.process = 0;
    int slot = resident_load_slot;
    u8 *p = saved_slot(slot), *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
    int home = p && ptr(b, 0x72cc0) ? resident_home(c, b, p) : -1;
    if (home < 0 || !FN(TR_requestExit__14dSceneChange_cFUlii, int (*)(void *, u32, int, int))(c, home, 0, 2)) {
        FN(TR_fn_80100238, void (*)(int, int))(0, resident_previous_slot);
        release_rover(rover_actor());
        return;
    }
    resident_handoff = 1; /* Keep the cover/input lock through native fade-out. */
    target_slot = slot;
    memcpy(target_pid, p + TR_PLAYER_ID, sizeof(target_pid));
}

/* The native Rover new-resident branch creates a temporary resident record
 * before entering the bus. Use the same four UTF-16 placeholder names and setup
 * routine, never overwrite an occupied slot, and let the bus finish creation. */
static int start_new_resident(int slot) {
    if (!rover_gate() || !slot_available(slot)) {
        return 0;
    }
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    u8 *p = FN(TR_getPlayer__12dPlayerMgr_cFi, u8 * (*)(int))(slot);
    if (p != b + 0x20 + slot * TR_PLAYER_SIZE) {
        return 0;
    }
    u16 name[9] = {0x30d7, 0x30ec, 0x30a4, 0x30e4, 0x31, 0, 0, 0, 0};
    name[4] = (u16)(0x31 + slot);
    /* The transition is deferred; only initialize after the request is accepted. */
    if (!FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(0x3c, 0, 0)) {
        return 0;
    }
    FN(TR_fn_8010EA98, void (*)(const u16 *, int, int))(name, 0, slot);
    FN(TR_fn_80100238, void (*)(int, int))(0, slot);
    FN(TR_fn_8010DAC8, void (*)(void))();
    target_slot = -1;
    return 1;
}
static int safe(u8 *a) {
    return local_session() && !loading() && !saving() && scene() <= 0x37 && ready(a);
}
static int warp_safe(u8 *a) {
    return safe(a) && ptr(a, 0x2274) && !(W(a, 0x2270) & 0x2000001) && W(a, 0x222c) <= 2 &&
           FN(TR_fn_8019A76C, int (*)(void))();
}
static void clear(void) {
    for (int i = 0; i < NROWS; i++) {
        lines[i][0] = 0;
    }
}
static void append(char *d, const char *s, int max) {
    int i = 0;
    while (i < max && d[i]) {
        i++;
    }
    while (i < max && *s) {
        d[i++] = *s++;
    }
    d[i] = 0;
}
static void line(int i, const char *s) {
    if (i >= 0 && i < NROWS) {
        lines[i][0] = 0;
        append(lines[i], s, NCOLS);
    }
}
static void add(int i, const char *s) {
    append(lines[i], s, NCOLS);
}
static void hex(int i, u32 v, int n) {
    char b[9];
    for (int k = n - 1; k >= 0; k--) {
        b[k] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    b[n] = 0;
    add(i, b);
}
static void dec(int i, int x) {
    char t[12], b[12];
    int j = 0, k = 0;
    u32 u = x;
    if (x < 0) {
        add(i, "-");
        u = 0u - u;
    }
    do {
        t[j++] = '0' + u % 10;
        u /= 10;
    } while (u);
    while (j) {
        b[k++] = t[--j];
    }
    b[k] = 0;
    add(i, b);
}
static int finite(float f) {
    return f >= -100000.f && f <= 100000.f;
}
static void number(int i, float f) {
    if (!finite(f)) {
        add(i, "INVALID");
        return;
    }
    if (f < 0) {
        add(i, "-");
        f = -f;
    }
    int v = (int)f;
    dec(i, v);
    add(i, ".");
    dec(i, (int)((f - v) * 10.f));
}
static void status(const char *s) {
    clear();
    line(0, s);
    page_mode = 0;
    visible = 1;
}
static char lower(char c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int equal(const char *a, const char *b) {
    while (*a && lower(*a) == lower(*b)) {
        a++;
        b++;
    }
    return !*a && !*b;
}
static char *skip(char *s) {
    while (*s == ' ') {
        s++;
    }
    return s;
}
static char *word(char **p) {
    char *s = skip(*p), *q = s;
    while (*q && *q != ' ') {
        q++;
    }
    if (*q) {
        *q++ = 0;
    }
    *p = q;
    return s;
}
static int parse_uint(const char *s, int base, u32 *out) {
    u32 v = 0;
    if (base == 16 && s[0] == '0' && lower(s[1]) == 'x') {
        s += 2;
    }
    if (!*s) {
        return 0;
    }
    while (*s) {
        char c = lower(*s++);
        int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (x < 0 || x >= base || v > (0xffffffffu - (u32)x) / (u32)base) {
            return 0;
        }
        v = v * base + x;
    }
    *out = v;
    return 1;
}
static int parse_float(const char *s, float *out) {
    int neg = 0, digits = 0;
    float v = 0, scale = 1;
    if (*s == '-' || *s == '+') {
        neg = *s++ == '-';
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
        digits++;
        if (v > 100000) {
            return 0;
        }
    }
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') {
            scale *= 0.1f;
            v += (*s++ - '0') * scale;
            digits++;
        }
    }
    if (*s || !digits || v > 100000) {
        return 0;
    }
    *out = neg ? -v : v;
    return 1;
}
static void help(void) {
    status("ACCF TRAINER / USB KEYBOARD");
    line(1, "where | rooms [page] | warp HEX");
    line(2, "item NAME | give NUMBER | id HEX");
    line(3, "pos X Y Z | bells AMOUNT");
    line(4, "actors [page] | actor HEXID");
    line(5, "aset X Y Z | yaw HEX | peek HEXOFFSET");
    line(6, "time H M | weather AUTO OR 0-6");
    line(7, "poke OFFSET HEXWORD (motion fields only)");
    line(8, "Actor edits are temporary; save before warping.");
}
static void where(u8 *a) {
    status("LIVE ACTOR / SELECTED SAVE TARGET");
    u32 r = scene();
    line(1, "ROOM 0x");
    hex(1, r, 2);
    add(1, "  ");
    if (r < 68) {
        add(1, rooms[r]);
    }
    if (ready(a)) {
        line(2, "X ");
        number(2, POS(a).x);
        add(2, " Y ");
        number(2, POS(a).y);
        add(2, " Z ");
        number(2, POS(a).z);
    } else {
        line(2, "NO LIVE PLAYER ACTOR");
    }
    u8 *p = priv();
    if (ptr(p, 0x864b)) {
        line(3, "TARGET WALLET ");
        dec(3, W(p, TR_PLAYER_BELLS));
    }
    line(4, "PLAYER ACTOR 0x");
    hex(4, (u32)a, 8);
    if (ready(a)) {
        add(4, " ID ");
        hex(4, W(a, 0), 8);
    }
}
static int room_page;
static void roomlist(void) {
    clear();
    visible = 1;
    page_mode = 1;
    line(0, "ROOMS  PAGE ");
    dec(0, room_page + 1);
    add(0, " / 9  (WARP HEX)");
    for (int i = 0; i < 8; i++) {
        int r = room_page * 8 + i;
        if (r >= 68) {
            break;
        }
        line(i + 1, "0x");
        hex(i + 1, r, 2);
        add(i + 1, "  ");
        add(i + 1, rooms[r]);
    }
}
static int is_item(u8 *b) {
    return ptr(b, 0x18c) && W(b, 0) == 0x4249544d && H(b, 0x10) == 0x1701 && H(b, 8) < 0x1000 &&
           FN(TR_getKindFlag4__Q25dItem4BITMCFv, int (*)(void *))(b);
}
static u8 *bank(void) {
    u8 *b = FN(TR_get__Q25dItem10infoBank_cFv, u8 * (*)(void))();
    return ptr(b, 0xd4) && ptr((void *)W(b, 0x78), 0x18c) ? b : 0;
}
static void name_ascii(char *out, const u16 *s) {
    int i = 0;
    for (; i < 17 && s[i]; i++) {
        u16 c = s[i];
        out[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    out[i] = 0;
}
static int norm(char *out, const char *s) {
    int n = 0;
    for (; *s && n < 33; s++) {
        char c = lower(*s);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[n++] = c;
        }
    }
    out[n] = 0;
    return n;
}
/* Rank exact, prefix, substring, subsequence, then edit distance. */
static int rank(const char *q, const char *s) {
    char a[34], b[34];
    int m = norm(a, q), n = norm(b, s);
    if (!m || !n) {
        return -1;
    }
    if (equal(a, b)) {
        return 1000;
    }
    for (int i = 0; i <= n - m; i++) {
        int j = 0;
        while (j < m && a[j] == b[i + j]) {
            j++;
        }
        if (j == m) {
            return 850 - i * 4 - (n - m);
        }
    }
    int k = 0;
    for (int i = 0; i < n && k < m; i++) {
        if (a[k] == b[i]) {
            k++;
        }
    }
    if (k == m) {
        return 650 - (n - m) * 5;
    }
    int d[34];
    for (int i = 0; i <= n; i++) {
        d[i] = i;
    }
    for (int i = 1; i <= m; i++) {
        int old = d[0];
        d[0] = i;
        for (int j = 1; j <= n; j++) {
            int prev = d[j], v = old + (a[i - 1] != b[j - 1]);
            if (d[j] + 1 < v) {
                v = d[j] + 1;
            }
            if (d[j - 1] + 1 < v) {
                v = d[j - 1] + 1;
            }
            d[j] = v;
            old = prev;
        }
    }
    int limit = m <= 3 ? 0 : m <= 6 ? 1 : m <= 10 ? 2 : 3;
    return d[n] <= limit ? 450 - 40 * d[n] - (n > m ? n - m : m - n) : -1;
}
static void itemlist(void) {
    clear();
    page_mode = 2;
    visible = 1;
    line(0, "ITEMS: ");
    add(0, query);
    add(0, "  PAGE ");
    dec(0, item_page + 1);
    if (!result_count) {
        line(1, "NO MATCHES");
        return;
    }
    for (int i = 0; i < 7; i++) {
        int j = item_page * 7 + i;
        if (j >= result_count) {
            break;
        }
        dec(i + 1, j + 1);
        add(i + 1, ". 0x");
        hex(i + 1, results[j].id, 4);
        add(i + 1, "  ");
        add(i + 1, results[j].name);
    }
    line(8, "GIVE NUMBER  | NEXT | PREV");
}
/* Common ranked item picker. A category of zero accepts all canonical pocket items;
 * 256 is the five native fruits. The ground-only field IDs are appended by town.h. */
static int item_category_ok(int category, u16 id, u8 *bit) {
    if (category == 256) {
        return id >= 0x9000 && id <= 0x9010;
    }
    return !category || B(bit, 0x166) == category;
}
static void item_result(u16 id, const char *name, int score) {
    if (score < 0) {
        return;
    }
    for (int j = 0; j < result_count; j++) {
        if (results[j].id == id) {
            return;
        }
    }
    int at = 0;
    while (at < result_count && results[at].score >= score) {
        at++;
    }
    if (at >= 32) {
        return;
    }
    if (result_count < 32) {
        result_count++;
    }
    for (int j = result_count - 1; j > at; j--) {
        results[j] = results[j - 1];
    }
    results[at].id = id;
    results[at].score = score;
    results[at].name[0] = 0;
    append(results[at].name, name, 17);
}
static int item_hex_query(const char *s, u32 *id) {
    int n = 0;
    while (s[n]) {
        n++;
    }
    return (n == 4 || (n > 2 && s[0] == '0' && lower(s[1]) == 'x')) && parse_uint(s, 16, id) &&
           *id <= 0xffff;
}
static int explicit_hex(const char *s) {
    return s[0] == '0' && lower(s[1]) == 'x';
}
static void search_filtered(const char *s, int category, int allow_empty) {
    query[0] = 0;
    append(query, s, 33);
    result_count = item_page = 0;
    u32 exact = 0;
    int has_hex = item_hex_query(s, &exact);
    u8 *b = bank();
    if (b) {
        for (int idx = 0; idx < 0xb15; idx++) {
            u8 *bit = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx);
            if (!is_item(bit)) {
                continue;
            }
            u16 id = 0x9000 + (H(bit, 8) << 2);
            if (FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id) != idx ||
                !item_category_ok(category, id, bit)) {
                continue;
            }
            char nm[18];
            name_ascii(nm, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(bit));
            item_result(id, nm, has_hex && exact == id ? 2000 : explicit_hex(s) ? -1 : rank(s, nm));
        }
    }
    if (allow_empty) {
        item_result(0xfff1, "EMPTY",
                    has_hex && exact == 0xfff1 ? 2000
                    : explicit_hex(s)          ? -1
                                               : rank(s, "EMPTY"));
    }
    itemlist();
}
static void search(const char *s) {
    search_filtered(s, 0, 0);
}
static void give(u16 id) {
    u8 *b = bank(), *p = priv();
    if (!p) {
        status("SELECT A SAVED PLAYER FIRST");
        return;
    }
    if (!b || !ptr(p, 0x864b) || id < 0x9000 || id >= 0xd000 || (id & 3)) {
        status("INVALID CANONICAL POCKET ITEM ID");
        return;
    }
    u16 idx = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    u8 *bit = idx < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx) : 0;
    if (!is_item(bit) || id != 0x9000 + (H(bit, 8) << 2)) {
        status("ITEM DOES NOT EXIST OR CANNOT BE POCKETED");
        return;
    }
    int slot = FN(TR_findEmptyPocket__14dPrivateData_cFi, int (*)(void *, int))(p, 0);
    if (slot < 0 || slot >= 15 || H(p, TR_PLAYER_POCKETS + slot * 2) != 0xfff1) {
        status("POCKETS FULL - NOTHING CHANGED");
        return;
    }
    FN(TR_setPocket__14dPrivateData_cFPCQ25dItem4Itemii, void (*)(void *, const u16 *, int, int))(p, &id,
                                                                                                  slot, 0);
    if (H(p, TR_PLAYER_POCKETS + slot * 2) != id) {
        status("NATIVE INVENTORY SETTER REJECTED ITEM");
        return;
    }
    status("ITEM ADDED");
    char nm[18];
    name_ascii(nm, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(bit));
    line(1, nm);
    add(1, " 0x");
    hex(1, id, 4);
    line(2, "POCKET ");
    dec(2, slot + 1);
}
typedef struct Node {
    struct Node *prev, *next;
    u8 *actor;
} Node;
static u8 *lookup(u32 id) {
    u8 *a = FN(TR_searchBaseByID__10fManager_cF9fBaseID_e, u8 * (*)(u32))(id);
    return ready(a) && W(a, 0) == id ? a : 0;
}
static u8 *selected(void) {
    if (loading() || saving() || !local_session() || scene() > 0x37) {
        return 0;
    }
    u8 *a = actor_selected && actor_room == scene() ? lookup(actor_id) : 0;
    return a && (u32)a == actor_pointer && H(a, 8) == actor_profile ? a : 0;
}
static void actorlist(void) {
    clear();
    visible = 1;
    page_mode = 3;
    line(0, "LIVE ACTORS / PAGE ");
    dec(0, actor_page + 1);
    add(0, " COUNT ");
    dec(0, idcount);
    for (int i = 0; i < 7; i++) {
        u32 j = actor_page * 7 + i;
        if (j >= idcount) {
            break;
        }
        u8 *a = lookup(ids[j]);
        if (!a) {
            continue;
        }
        line(i + 1, "ID ");
        hex(i + 1, ids[j], 8);
        add(i + 1, " PROF ");
        hex(i + 1, H(a, 8), 4);
        add(i + 1, " PTR ");
        hex(i + 1, (u32)a, 8);
        add(i + 1, " XZ ");
        number(i + 1, POS(a).x);
        add(i + 1, ",");
        number(i + 1, POS(a).z);
    }
    line(8, "ACTOR HEXID | NEXT | PREV");
}
static void actors(void) {
    idcount = actor_page = 0;
    Node **lists = (Node **)TR_m_searchManage__10fManager_c;
    for (int i = 0; i < 8; i++) {
        Node *n = lists[2 * i];
        for (int j = 0; j < 1024 && ptr(n, 12) && idcount < 512; j++, n = n->next) {
            u8 *a = n->actor;
            if (!ready(a)) {
                continue;
            }
            u32 id = W(a, 0);
            int found = 0;
            for (u32 k = 0; k < idcount; k++) {
                if (ids[k] == id) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                ids[idcount++] = id;
            }
        }
    }
    actorlist();
}
static void inspect(u8 *a) {
    status("ACTOR SELECTED");
    line(1, "ID ");
    hex(1, W(a, 0), 8);
    add(1, " PROFILE ");
    hex(1, H(a, 8), 4);
    line(2, "ADDRESS ");
    hex(2, (u32)a, 8);
    add(2, " PARAM ");
    hex(2, W(a, 4), 8);
    line(3, "X ");
    number(3, POS(a).x);
    add(3, " Y ");
    number(3, POS(a).y);
    add(3, " Z ");
    number(3, POS(a).z);
    line(4, "YAW ");
    hex(4, H(a, 0x7e), 4);
    add(4, " SPEED ");
    number(4, F(a, 0x88));
    line(5, "aset X Y Z | yaw HEX | peek HEXOFFSET");
}
static int teleport(u8 *a, Vec v) {
    if (!ready(a) || !finite(v.x) || !finite(v.y) || !finite(v.z)) {
        return 0;
    }
    POS(a) = v;
    *(Vec *)(a + 0x70) = v;
    F(a, 0x88) = 0;
    *(Vec *)(a + 0x94) = (Vec){0, 0, 0};
    return 1;
}
/* Native calendar and weather schedule overrides; no console clock writes. */
static int weather_override = -1;
static int weather_value(void) {
    u8 *w = *(u8 **)TR_sInstance__10dWeather_c;
    return ptr(w, 0x5888) ? (int)W(w, 0x5884) : -1;
}
static int weather_forced(void) {
    return weather_override >= 0 && local_session() && scene() <= 0x37;
}
int trainer_weather_town(const Calendar *t) {
    return weather_forced() ? weather_override : FN(TR_fn_801C9D24, int (*)(const Calendar *))(t);
}
int trainer_weather_city(const Calendar *t) {
    return weather_forced() ? weather_override : FN(TR_fn_801C9D9C, int (*)(const Calendar *))(t);
}
int trainer_weather_get(void) {
    return weather_forced() ? weather_override : *(volatile int *)TR_lbl_8074EBFC;
}
static const char *weather_names[] = {"AUTO (NATIVE)", "CLEAR 0", "SKY TYPE 1", "SKY TYPE 2",
                                      "RAIN 3",        "RAIN 4",  "SNOW 5",     "SNOW 6"};
static int world_ready(u8 *a) {
    (void)a;
    return local_session() && !loading() && !saving() && scene() <= 0x37;
}

static int sky_aurora, sky_rainbow, sky_shower, sky_meteor, sky_thunder;
static int meteor_quantity = 1, thunder_quantity = 1;
static u32 thunder_wait;
static u8 *thunder_owner;
static void thunder_tick(void) {
    if (!local_session() || loading() || saving() || (scene() != 0 && scene() != 0x2d)) {
        thunder_owner = 0;
        thunder_wait = 0;
        return;
    }
    u8 *w = *(u8 **)TR_sInstance__10dWeather_c;
    if (!ptr(w, 0x5898) || !B(w, 0x5897) || B(w, 0xb)) {
        return;
    }
    if (thunder_owner != w) {
        thunder_owner = w;
        thunder_wait = 0;
    }
    if (thunder_wait) {
        thunder_wait--;
        return;
    }
    if (!sky_thunder || W(w, 0x298)) {
        return;
    }
    u8 *t = w + 0x28c;
    FN(TR_fn_8016CF10, void (*)(void *))(t);
    W(t, 0xc) = 1;
    W(t, 0x10) = 15; /* native lightning phase */
    sky_thunder--;
    thunder_wait = 180; /* 15-frame flash, 90-frame fade, then sound */
}
static u32 sky_id = ~0u, sky_wait, sky_seq, sky_requested;
extern int native_sky_a(float *);
extern int native_sky_b(float *);
__asm__(
    ".text\n.globl native_sky_a\nnative_sky_a:\nstwu 1,-128(1)\nlis 12," TR_STRING(TR_CONT_SKY_A_HI) "\nori 12,12," TR_STRING(TR_CONT_SKY_A_LO) "\nmtctr 12\nbctr\n.globl native_sky_b\nnative_sky_b:\nstwu 1,-128(1)\nlis 12," TR_STRING(
        TR_CONT_SKY_B_HI) "\nori 12,12," TR_STRING(TR_CONT_SKY_B_LO) "\nmtctr 12\nbctr\n");
int trainer_sky_a(float *out) {
    if (sky_aurora && local_session() && scene() == 0) {
        *out = .5f;
        return 1;
    }
    return native_sky_a(out);
}
int trainer_sky_b(float *out) {
    if (sky_rainbow && local_session() && scene() == 0) {
        *out = .25f;
        return 1;
    }
    return native_sky_b(out);
}
static u8 *sky_base(void) {
    u8 *s = *(u8 **)TR_lbl_8074E830;
    return ptr(s, 0x590) && H(s, 8) == 0xaa && B(s, 0xa) == 1 && !B(s, 0xb) && B(s, 0x58c) ? s : 0;
}
static void sky_tick(void) {
    if (!local_session() || loading() || saving() || scene() != 0) {
        return;
    }
    u8 *s = sky_base();
    if (!s) {
        return;
    }
    if (sky_id != W(s, 0)) {
        sky_id = W(s, 0);
        sky_wait = 0;
        sky_requested = 0;
    }
    for (int i = 0; i < 2; i++) {
        int enabled = i ? sky_rainbow : sky_aurora;
        u16 profile = 0xab + i;
        u8 *b =
            FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c, u8 * (*)(u16, const void *))(profile, 0);
        if (enabled && !b && !(sky_requested & (1u << i))) {
            sky_requested |= 1u << i;
            FN(TR_createBase__7dBase_cFUsP7fBase_cUlUc, void *(*)(u16, void *, u32, u8))(profile, s, 0, 0);
        }
    }
    if (!B(s, 0x2ec)) {
        return;
    }
    if (sky_wait) {
        sky_wait--;
        return;
    }
    if (!sky_meteor && !sky_shower) {
        return;
    }
    for (int i = 0; i < 16; i++) {
        u8 *star = s + 0x1e8 + i * 16;
        if (B(star, 4)) {
            continue;
        }
        sky_seq++;
        F(star, 8) = 210.f + (float)((sky_seq * 173u) % 500u);
        F(star, 12) = 20.f + (float)((sky_seq * 37u) % 100u);
        FN(TR_start__7dStar_cFi, void (*)(void *, int))(star, 1);
        if (sky_meteor) {
            sky_meteor--;
        }
        sky_wait = 90;
        if (!sky_meteor) {
            break;
        }
    }
}

static Calendar *current_time(void) {
    return FN(TR_getCurrent__7dTime_cFv, Calendar * (*)(void))();
}
static int valid_time(const Calendar *t) {
    return t->year >= 2000 && t->year <= 2035 && t->month >= 0 && t->month < 12 && t->mday >= 1 &&
           t->mday <= FN(TR_getDaysInMonth__7dTime_cFii, u8 (*)(int, int))(t->year, t->month) &&
           t->hour >= 0 && t->hour < 24 && t->min >= 0 && t->min < 60 && t->sec >= 0 && t->sec < 60;
}
/* Apply a new clock only when the native scene reload was accepted. A full
 * scene teardown/recreate runs updateSaveSeason, field, weather and actor init.
 * The game's normal day-change scheduler remains enabled after resume. */
static int request_clock_reload(void) {
    u8 *a = player();
    u32 r = scene();
    if (!world_ready(a) || !ready(a) || r == 0x1d) {
        return 0;
    }
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(r);
    if (!ptr(d, 8) || !H(d, 0) || H(d, 0) > 128) {
        return 0;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 0;
    }
    int found = 0;
    u32 type = 0;
    for (int i = 0; i < H(d, 0); i++) {
        u8 *q = e + i * 8;
        u8 *v = (u8 *)W(q, 4);
        if (H(q, 0) == 1 && H(q, 2) && ptr(v, 24)) {
            type = W(v, 0x14);
            found = 1;
            break;
        }
    }
    Vec pos = POS(a);
    if (!found || !finite(pos.x) || !finite(pos.y) || !finite(pos.z)) {
        return 0;
    }
    /* Native ordinary spawn type 8 is the default in town, city and houses. For
     * special scenes keep the original spawn type and default position. */
    if (type != 8) {
        return FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(r, 2, 2);
    }
    void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
    /* Native indoor positioning applies a -4 unit member-0 X offset, rotated
     * by the requested yaw. Use the native ordinary spawn and let it settle. */
    return FN(TR_request__14dSceneChange_cFUcPC7mVec3_cUlsii,
              int (*)(void *, u8, const Vec *, u32, s16, int, int))(c, r, &pos, type, (s16)H(a, 0x7e), 2,
                                                                    2);
}
static int clock_refresh_pending;
static void commit_clock_offset(int reset, s64 ticks) {
    if (reset) { /* Native pending offset is signed 64-bit; zero both words exactly. */
        W((void *)TR_sPendingOffset__7dTime_c, 0) = 0;
        W((void *)TR_sPendingOffset__7dTime_c, 4) = 0;
        FN(TR_clearFlag__7dTime_cFUc, void (*)(u8))(1);
    } else {
        FN(TR_setPendingTicks__7dTime_cFx, void (*)(s64))(ticks);
    }
    FN(TR_applyPending__7dTime_cFv, void (*)(void))();
    FN(TR_saveOffset__7dTime_cFv, void (*)(void))();
    u8 *b = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (ptr(b, 0x632f0)) {
        void *o = b + 0x632e0;
        if (reset) {
            FN(TR_clearFlags__17dSaveTimeOffset_cFv, void (*)(void *))(o);
        }
        FN(TR_setChanged__17dSaveTimeOffset_cFv, void (*)(void *))(o);
    }
    clock_refresh_pending = 1;
}
static void clock_resume_tick(void) {
    if (!clock_refresh_pending) {
        return;
    }
    clock_refresh_pending = 0;
    FN(TR_update__7dTime_cFv, void (*)(void))();
    FN(TR_fn_801C95CC, void (*)(void))();
}
static int apply_time(Calendar t) {
    if (!valid_time(&t) || !world_ready(player())) {
        return 0;
    }
    t.msec = t.usec = 0;
    s64 ticks = FN(TR_OSCalendarTimeToTicks, s64 (*)(const Calendar *))(&t);
    commit_clock_offset(0, ticks);
    return 1;
}
static int reset_time(void) {
    if (!world_ready(player())) {
        return 0;
    }
    commit_clock_offset(1, 0);
    return 1;
}
static int set_weather(int v) {
    if (v < -1 || v > 6) {
        return 0;
    }
    weather_override = v;
    return 1;
}
static void command(char *s, u8 *a) {
    char *cmd = word(&s);
    s = skip(s);
    u32 n = 0;
    visible = 1;
    if (equal(cmd, "help") || !*cmd) {
        help();
        return;
    }
    if (equal(cmd, "hide")) {
        visible = 0;
        return;
    }
    if (equal(cmd, "where")) {
        where(a);
        return;
    }
    if (equal(cmd, "rooms")) {
        if (*s && (!parse_uint(s, 10, &n) || n < 1 || n > 9)) {
            status("PAGE MUST BE 1-9");
            return;
        }
        room_page = n ? n - 1 : 0;
        roomlist();
        return;
    }
    if (equal(cmd, "next") || equal(cmd, "prev")) {
        int d = equal(cmd, "next") ? 1 : -1;
        if (page_mode == 1) {
            int p = room_page + d;
            if (p >= 0 && p < 9) {
                room_page = p;
            }
            roomlist();
        } else if (page_mode == 2) {
            int p = item_page + d;
            if (p >= 0 && p * 7 < result_count) {
                item_page = p;
            }
            itemlist();
        } else if (page_mode == 3) {
            int p = actor_page + d;
            if (p >= 0 && (u32)p * 7 < idcount) {
                actor_page = p;
            }
            actorlist();
        }
        return;
    }
    if (equal(cmd, "weather")) {
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD");
            return;
        }
        if (equal(s, "auto")) {
            set_weather(-1);
            status("NATIVE WEATHER RESTORED");
            return;
        }
        if (!parse_uint(s, 10, &n) || n > 6) {
            status("WEATHER: AUTO OR 0-6");
            return;
        }
        set_weather((int)n);
        status("WEATHER OVERRIDE SET - RESUME GAME");
        return;
    }
    if (equal(cmd, "time")) {
        if (!world_ready(a)) {
            status("NO ACTIVE WORLD");
            return;
        }
        if (equal(s, "reset")) {
            status(reset_time() ? "CLOCK RESET - RESUME GAME" : "CLOCK RESET UNAVAILABLE");
            return;
        }
        u32 h, m;
        char *x = word(&s);
        char *y = word(&s);
        if (*skip(s) || !parse_uint(x, 10, &h) || !parse_uint(y, 10, &m) || h > 23 || m > 59) {
            status("TIME: HOUR MINUTE (24H)");
            return;
        }
        Calendar t = *current_time();
        t.hour = h;
        t.min = m;
        t.sec = 0;
        status(apply_time(t) ? "CLOCK SET - RESUME GAME" : "CLOCK CHANGE UNAVAILABLE");
        return;
    }
    if (equal(cmd, "warp")) {
        if (!warp_safe(a)) {
            status("WARP UNAVAILABLE IN THIS STATE");
            return;
        }
        if (!parse_uint(s, 16, &n) || n >= 68) {
            status("INVALID ROOM ID");
            return;
        }
        if (n > 0x37 || n == 0x1d) {
            status("RISKY ROOM - CONFIRM IN ROOMS MENU");
            return;
        }
        if (n == scene()) {
            status("ALREADY IN THAT ROOM");
            return;
        }
        u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))(n);
        if (!ptr(d, 12) || H(d, 0) > 128) {
            status("NO VALID SCENE DATA");
            return;
        }
        u8 *e = (u8 *)W(d, 4);
        int spawn = 0;
        if (ptr(e, H(d, 0) * 8)) {
            for (int i = 0; i < H(d, 0); i++) {
                if (H(e, i * 8) == 1 && H(e, i * 8 + 2) && ptr((void *)W(e, i * 8 + 4), 24)) {
                    spawn = 1;
                }
            }
        }
        if (!spawn) {
            status("NO NATIVE PLAYER SPAWN");
            return;
        }
        if (FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))(n, 2, 2)) {
            status("NATIVE ROOM CHANGE REQUESTED");
            line(1, rooms[n]);
            actor_selected = 0;
            idcount = 0;
        } else {
            status("SCENE CHANGE REFUSED");
        }
        return;
    }
    if (equal(cmd, "item")) {
        if (!*s) {
            status("ENTER AN ITEM NAME");
            return;
        }
        search(s);
        return;
    }
    if (equal(cmd, "give")) {
        if (!parse_uint(s, 10, &n) || n < 1 || n > (u32)result_count) {
            status("INVALID SEARCH RESULT NUMBER");
            return;
        }
        give(results[n - 1].id);
        return;
    }
    if (equal(cmd, "id")) {
        if (!parse_uint(s, 16, &n) || n > 0xffff) {
            status("INVALID ITEM ID");
            return;
        }
        give(n);
        return;
    }
    if (equal(cmd, "bells")) {
        u8 *p = priv();
        if (!parse_uint(s, 10, &n) || n > 99999 || !ptr(p, 0x864b)) {
            status("WALLET AMOUNT MUST BE 0-99999");
            return;
        }
        W(p, TR_PLAYER_BELLS) = n;
        status("WALLET SET TO ");
        dec(0, n);
        return;
    }
    if (equal(cmd, "actors")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        actors();
        if (*s && parse_uint(s, 10, &n) && n >= 1 && (n - 1) < (idcount + 6) / 7) {
            actor_page = n - 1;
            actorlist();
        }
        return;
    }
    if (equal(cmd, "actor")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        u8 *t = parse_uint(s, 16, &n) ? lookup(n) : 0;
        if (!t) {
            actor_selected = 0;
            status("ACTOR ID NOT LIVE");
            return;
        }
        actor_selected = 1;
        actor_room = scene();
        actor_id = n;
        actor_pointer = (u32)t;
        actor_profile = H(t, 8);
        inspect(t);
        return;
    }
    if (equal(cmd, "pos") || equal(cmd, "aset")) {
        if (scene() > 0x37) {
            status("NO LIVE WORLD ACTORS");
            return;
        }
        Vec v;
        char *x = word(&s), *y = word(&s), *z = word(&s);
        if (*skip(s) || !parse_float(x, &v.x) || !parse_float(y, &v.y) || !parse_float(z, &v.z)) {
            status("ENTER THREE FINITE COORDINATES: X Y Z");
            return;
        }
        u8 *t = equal(cmd, "pos") ? a : selected();
        if (!teleport(t, v)) {
            status("ACTOR UNAVAILABLE OR COORDINATES INVALID");
            return;
        }
        if (t == a) {
            where(a);
        } else {
            inspect(t);
        }
        return;
    }
    if (equal(cmd, "yaw")) {
        u8 *t = selected();
        if (!t || !parse_uint(s, 16, &n) || n > 0xffff) {
            status("SELECT ACTOR AND ENTER HEX YAW 0000-FFFF");
            return;
        }
        H(t, 0x7e) = n;
        H(t, 0x84) = n;
        inspect(t);
        return;
    }
    if (equal(cmd, "peek")) {
        u8 *t = selected();
        if (!t || !parse_uint(s, 16, &n) || n > 0x9c || (n & 3)) {
            status("SELECT ACTOR; ALIGNED OFFSET 00-9C ONLY");
            return;
        }
        status("ACTOR MEMORY (READ ONLY)");
        line(1, "ADDRESS 0x");
        hex(1, (u32)t + n, 8);
        line(2, "U32 0x");
        hex(2, W(t, n), 8);
        line(3, "FLOAT ");
        number(3, F(t, n));
        return;
    }
    if (equal(cmd, "poke")) {
        u8 *t = selected();
        char *o = word(&s);
        u32 v;
        if (!t || !parse_uint(o, 16, &n) || !parse_uint(skip(s), 16, &v)) {
            status("SELECT ACTOR; POKE OFFSET HEXWORD");
            return;
        }
        union {
            u32 word;
            float value;
        } bits;
        bits.word = v;
        if (!finite(bits.value)) {
            status("NONFINITE OR OUT OF RANGE FLOAT");
            return;
        }
        if (n >= 0x64 && n <= 0x6c && !(n & 3)) {
            Vec p = POS(t);
            if (n == 0x64) {
                p.x = bits.value;
            } else if (n == 0x68) {
                p.y = bits.value;
            } else {
                p.z = bits.value;
            }
            if (!teleport(t, p)) {
                status("POSITION REJECTED");
                return;
            }
        } else if (n >= 0x88 && n <= 0x9c && !(n & 3)) {
            if (bits.value < -1000.f || bits.value > 1000.f) {
                status("MOTION VALUE OUT OF RANGE (+/-1000)");
                return;
            }
            F(t, n) = bits.value;
        } else {
            status("WRITABLE OFFSETS 64-6C AND 88-9C ONLY");
            return;
        }
        inspect(t);
        return;
    }
    status("UNKNOWN COMMAND - HELP");
}
/* USB events are collected separately from native chat. */
/* Some ordinary scene IDs also lack a native player spawn. Flag them as risky
 * instead of silently refusing the trainer's explicit confirmed request. */
static int room_risky(int n) {
    if (n < 0 || n >= 68 || n > 0x37 || n == 0x1d) {
        return 1;
    }
    u8 *d = FN(TR_getSceneData__FUc, u8 * (*)(u8))((u8)n);
    if (!ptr(d, 12) || !H(d, 0) || H(d, 0) > 128) {
        return 1;
    }
    u8 *e = (u8 *)W(d, 4);
    if (!ptr(e, H(d, 0) * 8)) {
        return 1;
    }
    for (int i = 0; i < H(d, 0); i++) {
        if (H(e, i * 8) == 1 && H(e, i * 8 + 2) && ptr((void *)W(e, i * 8 + 4), 24)) {
            return 0;
        }
    }
    return 1;
}
static int risky_warp(u8 *a, int n) {
    if (!warp_safe(a) || n < 0 || n >= 68 || n == (int)scene()) {
        return 0;
    }
    return FN(TR_requestSceneChange__FUcii, int (*)(u8, int, int))((u8)n, 2, 2);
}
/* Scoped native movement correction. Only the active player's own two
 * collision records are eligible; all other callers use the unmodified routine. */
static int movement_noclip;
static float movement_scale = 1.f;
extern void native_player_bg(void *, float, Vec *, const Vec *, const void *, int, u32, int);
__asm__(".text\n.globl native_player_bg\nnative_player_bg:\nstwu 1,-320(1)\nlis 12," TR_STRING(
    TR_CONT_PLAYER_BG_HI) "\nori 12,12," TR_STRING(TR_CONT_PLAYER_BG_LO) "\nmtctr 12\nbctr\n");
void trainer_player_bg(void *c, float radius, Vec *pos, const Vec *prev, const void *angle, int kind,
                       u32 flags, int mode) {
    u8 *a = 0;
    int enabled = movement_noclip || movement_scale != 1.f;
    if (enabled && local_session() && scene() <= 0x37 && ptr(*(void **)TR_sInstance__7dRoot_c, 4)) {
        a = player();
    }
    int local = ready(a) && ptr(a, 0x2274) && (c == a + 0x754 || c == a + 0x79c) && W(a, 0x222c) <= 2;
    if (!local) {
        native_player_bg(c, radius, pos, prev, angle, kind, flags, mode);
        return;
    }
    if (c == a + 0x754 && pos == (Vec *)(a + 0x64) && prev == (Vec *)(a + 0x70) && flags == 0x97 &&
        movement_scale != 1.f) {
        float x = prev->x + (pos->x - prev->x) * movement_scale,
              z = prev->z + (pos->z - prev->z) * movement_scale;
        if (finite(x) && finite(z)) {
            pos->x = x;
            pos->z = z;
        }
    }
    Vec wanted = *pos;
    native_player_bg(c, radius, pos, prev, angle, kind, flags, mode);
    if (movement_noclip) {
        pos->x = wanted.x;
        pos->z = wanted.z;
        F(c, 0x2c) = 0.f;
        F(c, 0x34) = 0.f;
    }
}

#include "gui.h"
/* Draw after the original 2D list flush. Uses the same GX state setup as
 * the game, then restores the native default 2D state. */
static const u8 letters[26][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 14}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
    {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31}};
static const u8 digits[10][7] = {{14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
                                 {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
                                 {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},
                                 {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
                                 {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}};
static u8 glyph(char c, int r) {
    if (c >= 'a' && c <= 'z') {
        c -= 32;
    }
    if (c >= 'A' && c <= 'Z') {
        return letters[c - 'A'][r];
    }
    if (c >= '0' && c <= '9') {
        return digits[c - '0'][r];
    }
    switch (c) {
    case ' ':
        return 0;
    case '.':
        return r == 6 ? 4 : 0;
    case ',':
        return r == 5 ? 4 : r == 6 ? 8 : 0;
    case ':':
        return r == 2 || r == 5 ? 4 : 0;
    case '-':
        return r == 3 ? 14 : 0;
    case '+':
        return r == 3 ? 14 : r >= 1 && r <= 5 ? 4 : 0;
    case '_':
        return r == 6 ? 31 : 0;
    case '\'':
        return r == 0 || r == 1 ? 4 : 0;
    case '!':
        return r < 5 || r == 6 ? 4 : 0;
    case '/':
        return 1u << (r * 4 / 6);
    case '|':
        return 4;
    case '[':
        return r == 0 || r == 6 ? 14 : 8;
    case ']':
        return r == 0 || r == 6 ? 14 : 2;
    case '(':
        return r == 0 || r == 6 ? 2 : 4;
    case ')':
        return r == 0 || r == 6 ? 8 : 4;
    case '?':
        return (const u8[]){14, 17, 1, 2, 4, 0, 4}[r];
    default:
        return r == 3 ? 31 : 0;
    }
}
static void vertices(float x, float y, float w, float h, u32 rgba) {
    volatile float *f = (volatile float *)0xcc008000;
    volatile u32 *c = (volatile u32 *)0xcc008000;
    *f = x;
    *f = y;
    *f = -10.f;
    *c = rgba;
    *f = x;
    *f = y - h;
    *f = -10.f;
    *c = rgba;
    *f = x + w;
    *f = y - h;
    *f = -10.f;
    *c = rgba;
    *f = x + w;
    *f = y;
    *f = -10.f;
    *c = rgba;
}
static void quad(float x, float y, float w, float h, u32 rgba) {
    FN(TR_GXBegin, void (*)(int, int, u16))(0x80, 0, 4);
    vertices(x, y, w, h, rgba);
}
static void text_scaled(const char *s, float x, float y, u32 rgba, float scale) {
    unsigned n = 0;
    for (int i = 0; s[i] && i < NCOLS; i++) {
        for (int r = 0; r < 7; r++) {
            u8 bits = glyph(s[i], r);
            for (int c = 0; c < 5; c++) {
                if ((bits & (16 >> c)) && (!c || !(bits & (32 >> c)))) {
                    n += 4;
                }
            }
        }
    }
    if (!n) {
        return;
    }
    FN(TR_GXBegin, void (*)(int, int, u16))(0x80, 0, n);
    for (int i = 0; s[i] && i < NCOLS; i++) {
        for (int r = 0; r < 7; r++) {
            u8 bits = glyph(s[i], r);
            for (int c = 0; c < 5;) {
                if (!(bits & (16 >> c))) {
                    c++;
                    continue;
                }
                int start = c;
                while (c < 5 && (bits & (16 >> c))) {
                    c++;
                }
                vertices(x + (i * 6 + start) * scale, y - r * scale, (c - start) * scale, scale, rgba);
            }
        }
    }
}
static void text(const char *s, float x, float y, u32 c) {
    text_scaled(s, x, y, c, 1.35f);
}
static void center(const char *s, float x, float y, float w, float scale, u32 c) {
    unsigned n = 0;
    while (s[n] && n < NCOLS) {
        n++;
    }
    text_scaled(s, x + (w - n * 6 * scale) * 0.5f, y, c, scale);
}
/* Rounded HBM-style button: stepped corners and a white-to-blue highlight. */
static void button(float x, float y, float w, float h, int selected) {
    u32 edge = selected ? 0x5bb5eaff : 0x93aecbff, base = selected ? 0x8cddffff : 0xd3e7f8ff;
    quad(x + 8, y, w - 16, h, edge);
    quad(x, y - 8, w, h - 16, edge);
    quad(x + 4, y - 4, w - 8, h - 8, base);
    quad(x + 9, y - 2, w - 18, h - 4, base);
    quad(x + 2, y - 9, w - 4, h - 18, base);
    quad(x + 10, y - 4, w - 20, 5, 0xffffffff);
    quad(x + 6, y - 9, w - 12, h * 0.26f, selected ? 0xc2f2ffff : 0xf5fbffff);
    quad(x + 10, y - h + 8, w - 20, 5, selected ? 0x60bdeaff : 0xbcd5eaff);
}
static void draw_pointer(void) {
    if (!pointer_valid) {
        return;
    }
    float x = pointer_x, y = pointer_y;
    for (int i = 0; i < 6; i++) {
        quad(x - 2 + i, y - i * 3, 6 + i * 2, 4, 0x25344cff);
    }
    for (int i = 0; i < 5; i++) {
        quad(x + i, y - 2 - i * 3, 4 + i * 2, 3, 0xffffffff);
    }
    quad(x + 6, y - 15, 6, 8, 0xffffffff);
}
void trainer_draw(void) {
    int load_cover = resident_load.process || resident_handoff;
    if (!visible && !load_cover) {
        return;
    }
    if (gui_open && !session) {
        return;
    }
    if (!gui_open && !load_cover && !active_player()) {
        return;
    }
    FN(TR_setupProjection__3m2dFv, void (*)(void))();
    FN(TR_setupGX__3m2dFv, void (*)(void))();
    FN(TR_GXSetChanCtrl, void (*)(int, int, int, int, u32, int, int))(4, 0, 0, 1, 0, 0, 0);
    FN(TR_GXSetVtxDesc, void (*)(int, int))(11, 1);
    FN(TR_GXSetVtxAttrFmt, void (*)(int, int, int, int, u8))(0, 9, 1, 4, 0);
    FN(TR_GXSetVtxAttrFmt, void (*)(int, int, int, int, u8))(0, 11, 1, 5, 0);
    FN(TR_GXSetAlphaCompare, void (*)(int, int, int, int, int))(7, 0, 0, 7, 0);
    FN(TR_GXSetBlendMode, void (*)(int, int, int, int))(1, 4, 5, 15);
    FN(TR_GXSetZMode, void (*)(int, int, int))(0, 7, 0);
    FN(TR_GXSetColorUpdate, void (*)(int))(1);
    FN(TR_GXSetAlphaUpdate, void (*)(int))(0);
    if (load_cover && !gui_open) {
        quad(-1000, 300, 2000, 600, 0x000000ff);
        center("Loading...", -304, -155, 608, 2.0f, 0xffffffff);
        FN(TR_defaultSet__3m2dFv, void (*)(void))();
        return;
    }
    if (gui_open) {
        if (rover_picker_cover) {
            quad(-1000, 300, 2000, 600, 0x000000ff);
        } else {
            quad(-1000, 228, 2000, 456, 0x000000a8);
        }
        quad(-1000, 228, 2000, 56, 0x000000ef);
        quad(-1000, 172, 2000, 1, 0xa0a0a0ff);
        text_scaled("ACCF Trainer 1.0.0", -278, 210, 0xffffffff, 2.2f);
        button(164, 212, 120, 34, hit_row() == -2);
        center("CLOSE", 164, 201, 120, 1.75f, 0x20334fff);
        if (screen == MAIN) {
            for (int i = 0; i < MAIN_COUNT; i++) {
                button(main_x(i), main_y(i), 240, 32, cursor == i);
                center(main_names[i], main_x(i), main_y(i) - 10, 240, 1.85f, 0x183251ff);
            }
            text(lines[0], -260, -151, 0xffffffff);
        } else if (screen == KEYBOARD) {
            text(keyboard_mode == 1    ? "ITEM NAME OR HEX ID"
                 : keyboard_mode == 3  ? "MEMORY ADDRESS (HEX)"
                 : keyboard_mode == 4  ? "MEMORY VALUE"
                 : keyboard_mode == 5  ? "EDIT VALUE (HEX FOR IDS)"
                 : keyboard_mode == 6  ? edit_item_title()
                 : keyboard_mode == 8  ? "EDIT PLAYER / TOWN VALUE"
                 : keyboard_mode == 9  ? coordinate_label()
                 : keyboard_mode == 10 ? "WALLET (BELLS)"
                 : keyboard_mode == 11 ? "AUDIO LABEL SEARCH"
                 : keyboard_mode == 12 ? "SOUND ID (HEX)"
                 : keyboard_mode == 13 ? "EDIT FLOAT"
                                       : "TRAINER COMMAND",
                 -260, 160, 0xffffffff);
            quad(-263, 143, 526, 36, 0xd3e7f8ff);
            text_scaled(session->entry, -250, 130, 0x183251ff, 2.f);
            for (int i = 0; i < keyboard_total(); i++) {
                float x, y, w, h;
                char label[2];
                keyboard_rect(i, &x, &y, &w, &h);
                button(x, y, w, h, cursor == i);
                center(keyboard_key_label(i, label), x, y - h / 2 + 6, w, 1.65f, 0x183251ff);
            }
            text("USB KEYBOARD ALSO SUPPORTED   + APPLY   - DELETE", -250, -151, 0xffffffff);
        }

        else {
            const char (*d)[NCOLS + 1] = session->display;
            text(d[0], -260, 163, 0xffffffff);
            if (screen == NOTICE || screen == ABOUT) {
                for (int i = 1; i < 8; i++) {
                    text(d[i], -250, 139 - (i - 1) * 36, 0xffffffff);
                }
            } else {
                for (int i = 0; i < count() && i < 7; i++) {
                    if (!d[i + 1][0]) {
                        continue;
                    }
                    button(-263, 142 - i * 36, 526, 31, cursor == i);
                    text(d[i + 1], -250, 132 - i * 36, 0x183251ff);
                }
                if (d[7][0] && count() < 7) {
                    text(d[7], -250, -112, 0xffffffff);
                }
            }
            if (d[8][0]) {
                text(d[8], -260, -153, 0xffffffff);
            }
        }
        quad(-1000, -177, 2000, 51, 0x154c77ff);
        quad(-1000, -177, 2000, 2, 0xb2e5ffff);
        quad(-1000, -179, 2000, 12, 0x3097c5ff);
        center(screen == MAIN       ? "GAME PAUSED   HOME / B: CLOSE"
               : screen == KEYBOARD ? "GAME PAUSED   HOME: CLOSE"
                                    : "GAME PAUSED   B: BACK    HOME: CLOSE",
               -304, -197, 608, 1.6f, 0xffffffff);
        draw_pointer();
    } else {
        int rows = NROWS;
        while (rows > 1 && !lines[rows - 1][0]) {
            rows--;
        }
        quad(-270, 208, 540, rows * 14 + 14, 0x142020e8);
        for (int i = 0; i < rows; i++) {
            text(lines[i], -260, 199 - i * 14, 0xffffffff);
        }
    }
    FN(TR_defaultSet__3m2dFv, void (*)(void))();
}
/* Replaces the native HBM draw call itself, after the game's normal draws. */
void trainer_hbm_draw(void *hm) {
    if (gui_open || visible || resident_load.process || resident_handoff) {
        trainer_draw();
    } else {
        FN(TR_fn_8017DC8C, void (*)(void *))(hm);
    }
}
>>>>>>> Stashed changes
#ifdef TRAINER_GUARDED_BOOT
#include "bootstrap.h"
#endif
