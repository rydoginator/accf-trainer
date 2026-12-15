/* Audio debugging uses the native NW4R sound archive and scene sound heap.
 * Resolve dependencies from INFO, load missing groups asynchronously using the
 * game's existing worker, and verify resources before requesting playback.
 * The boss uses priority zero and retains precedence over our music. */
#include "audio_catalog.h"
#define AUDIO_MGR ((u8 *)TR__LOCAL_getInstance__12SoundManagerFv_instance)
#define AUDIO_ARCH (AUDIO_MGR + 0x2c)
#define AUDIO_QUEUE ((u8 *)TR_BGM_REQUEST_QUEUE)
#define AUDIO_PRIO 5
#define AUDIO_TITLE_PRIO 1
#define AUDIO_TITLE_SCENE 0x38u
/* Keep the selected priority until native removal finishes, even on scene change. */
static int audio_music_prio = AUDIO_PRIO;
static int audio_music, audio_count;
static u16 audio_ids[5];
static char audio_query[34];
static u32 audio_effect_handle, audio_effect_room = ~0u;
static u32 audio_music_id = ~0u, audio_music_room = ~0u, audio_requested = ~0u;
static u8 *audio_request;
static u32 audio_pending_room = ~0u, audio_pending_ticks, audio_pending_music;
static u32 audio_attempted[4], audio_attempt_count, audio_group_wait;
static u32 audio_music_watch, audio_music_retries;
#define AUDIO_NO_ID (~0u)
#define AUDIO_GROUP_LIMIT 4u
#define AUDIO_HEAP_RESERVE 0x80000u
#define AUDIO_GROUP_OVERHEAD 0x10000u
#define AUDIO_BANK_TIMEOUT 900u
static const char *audio_status = "";
/* A reversible native SoundHeap section belongs to trainer previews only.
 * Other mods share this heap, so refuse rollback after a foreign allocation
 * or scene change unless the native heap has already been rebuilt. */
static int audio_checkpoint = -1;
static u32 audio_checkpoint_heap, audio_checkpoint_level, audio_checkpoint_tail;
static u32 audio_checkpoint_room, audio_checkpoint_group;
static u32 audio_expected_free;
static volatile u32 audio_worker_group = AUDIO_NO_ID;
static volatile int audio_checkpoint_dirty;
static int audio_worker_pending, audio_free_pending;
/* 1 = manual cleanup, 2 = automatic cleanup; a queued replacement survives
 * automatic cleanup. Never roll back while either trainer preview is live. */
static int audio_checkpoint_used;
static u32 audio_free_delay, audio_free_wait;
static u32 audio_retired_music_id = AUDIO_NO_ID;
#define AUDIO_FREE_QUIET 30u
#define AUDIO_FREE_WAIT_LIMIT 300u
extern int native_load_group(void *, u32, void *, u32);
__asm__(".text\n.globl native_load_group\nnative_load_group:\nstwu 1,-576(1)\nlis 12," TR_STRING(
    TR_CONT_AUDIO_GROUP_HI) "\nori 12,12," TR_STRING(TR_CONT_AUDIO_GROUP_LO) "\nmtctr 12\nbctr\n");
/* Native group loads pass through this hook, including other mods' direct
 * calls. Availability checks with NULL heap cannot allocate. Only the
 * single queued trainer worker job may extend our saved section. */
int trainer_audio_group(void *p, u32 group, void *h, u32 arg) {
    if (h == AUDIO_MGR + 0x2cc && audio_checkpoint >= 0) {
        if (audio_worker_group == group && W(AUDIO_MGR, 0x37c) == 2 && W(AUDIO_MGR, 0x36c) == (u32)p &&
            W(AUDIO_MGR, 0x370) == (u32)h && W(AUDIO_MGR, 0x374) == group) {
            audio_worker_group = AUDIO_NO_ID;
        } else {
            audio_checkpoint_dirty = 1;
        }
    }
    return native_load_group(p, group, h, arg);
}

static int audio_ready(void) {
    return B((void *)TR_l_sndReady, 0) && B((void *)TR__GUARD_getInstance__12SoundManagerFv_instance, 0) &&
           !B(AUDIO_MGR, 0x69c) && !B(AUDIO_MGR, 0x69d) &&
           FN(TR_fn_8026AF84, int (*)(void *))(AUDIO_MGR + 0x1b8);
}
/* The loaded RSAR reader has independent INFO and SYMB allocations. Bound
 * every table and string by its own chunk, not just by the Wii RAM range. */
static int audio_within(const void *p, u32 n, const void *base, u32 size) {
    u32 a = (u32)p, b = (u32)base;
    return n && size && raw_range(b, size) && a >= b && a - b < size && n <= size - (a - b);
}
static u8 *audio_reader(void) {
    u8 *r = (u8 *)W(AUDIO_ARCH, 4);
    return audio_ready() && ptr(r, 0x44) && W(r, 0) == 0x52534152 && H(r, 6) == 0x104 ? r : 0;
}
static u8 *audio_info_table(u8 *r) {
    if (!r) {
        return 0;
    }
    u8 *b = (u8 *)W(r, 0x28);
    u32 n = W(r, 0x1c);
    if (n < 0x38 || !ptr(b, 8) || !audio_within(b, 8, b, n - 8) || B(b, 0) != 1) {
        return 0;
    }
    u32 o = W(b, 4);
    if (o > n - 12) {
        return 0;
    }
    u8 *t = b + o;
    return ptr(t, 4) && audio_within(t, 4, b, n - 8) && W(t, 0) <= 65536 &&
                   audio_within(t, 4 + W(t, 0) * 8, b, n - 8)
               ? t
               : 0;
}
/* RSAR 1.4 relative references are based on the INFO payload (not its
 * eight-byte chunk header). Every reference and table stays within INFO. */
static u8 *audio_info_ref(u8 *r, u8 *ref, u32 size) {
    if (!r) {
        return 0;
    }
    u8 *b = (u8 *)W(r, 0x28);
    u32 n = W(r, 0x1c);
    if (n < 8 || !ptr(b, n - 8) || !audio_within(ref, 8, b, n - 8) || B(ref, 0) != 1) {
        return 0;
    }
    n -= 8;
    u32 off = W(ref, 4);
    return off <= n && size <= n - off && !(off & 3) ? b + off : 0;
}
static u8 *audio_ref_table(u8 *r, u8 *ref) {
    u8 *t = audio_info_ref(r, ref, 4);
    if (!t) {
        return 0;
    }
    u32 n = W(t, 0);
    return n <= 65536 && audio_within(t, 4 + n * 8, (void *)W(r, 0x28), W(r, 0x1c) - 8) ? t : 0;
}
static u8 *audio_table_entry(u8 *r, u8 *t, u32 id, u32 size) {
    return t && id < W(t, 0) ? audio_info_ref(r, t + 4 + id * 8, size) : 0;
}
static u8 *audio_file_table(u8 *r) {
    return r ? audio_ref_table(r, (u8 *)W(r, 0x28) + 0x18) : 0;
}
static u8 *audio_group_table(u8 *r) {
    return r ? audio_ref_table(r, (u8 *)W(r, 0x28) + 0x20) : 0;
}
/* One sequence and its instrument bank, or a wave sound's file; streams
 * open their external file directly and have no resident group dependency. */
static int audio_dependencies(u8 *r, u32 id, u32 files[2]) {
    u8 *t = audio_info_table(r), *s = audio_table_entry(r, t, id, 0x2c);
    if (!s) {
        return -1;
    }
    u32 type = B(s, 0x16);
    if (type == 2) {
        return 0;
    }
    if (type != 1 && type != 3) {
        return -1;
    }
    files[0] = W(s, 4);
    int count = 1;
    if (type == 1) {
        u8 *seq = audio_info_ref(r, s + 0x18, 0x14);
        if (!seq) {
            return -1;
        }
        u8 *bank = audio_table_entry(r, audio_ref_table(r, (u8 *)W(r, 0x28) + 8), W(seq, 4), 0x0c);
        if (!bank) {
            return -1;
        }
        files[1] = W(bank, 4);
        if (files[1] != files[0]) {
            count = 2;
        }
    }
    u8 *ft = audio_file_table(r);
    for (int i = 0; i < count; i++) {
        if (!audio_table_entry(r, ft, files[i], 0x1c)) {
            return -1;
        }
    }
    return count;
}
static int audio_file_ready(u8 *r, u32 id) {
    u8 *f = audio_table_entry(r, audio_file_table(r), id, 0x1c);
    if (!f) {
        return 0;
    }
    void *player = AUDIO_MGR + 0x1b8;
    return FN(TR_fn_8026BA84, void *(*)(void *, u32))(player, id) != 0 &&
           (!W(f, 4) || FN(TR_fn_8026BBD4, void *(*)(void *, u32))(player, id) != 0);
}
static int audio_group_loaded(u32 group) {
    /* Native LoadGroup(group, NULL, 0) is a read-only availability check. */
    return FN(TR_fn_801CFB88, int (*)(void *, u32))(AUDIO_MGR, group) != 0;
}
static int audio_tried(u32 group) {
    for (u32 i = 0; i < audio_attempt_count; i++) {
        if (audio_attempted[i] == group) {
            return 1;
        }
    }
    return 0;
}
/* Find the least expensive native group containing this missing file. If a
 * group contains both missing files, prefer it over loading two groups when
 * it provides greater coverage per byte. Check the FilePos entry against
 * the group's actual item table; never guess group IDs from room numbers. */
static void audio_group_candidates(u8 *r, u32 file, u32 other, u32 free, u32 *best, u32 *cost,
                                   u32 *coverage, int *found) {
    u8 *ft = audio_file_table(r), *gt = audio_group_table(r), *f = audio_table_entry(r, ft, file, 0x1c);
    if (!f || !gt) {
        return;
    }
    u8 *positions = audio_ref_table(r, f + 0x14);
    if (!positions) {
        return;
    }
    for (u32 i = 0; i < W(positions, 0); i++) {
        u8 *pos = audio_table_entry(r, positions, i, 8);
        if (!pos) {
            continue;
        }
        u32 g = W(pos, 0);
        u8 *group = audio_table_entry(r, gt, g, 0x28);
        if (!group) {
            continue;
        }
        u8 *items = audio_ref_table(r, group + 0x20), *item = audio_table_entry(r, items, W(pos, 4), 0x18);
        if (!item || W(item, 0) != file || !W(item, 8) || (W(f, 4) && !W(item, 0x10))) {
            continue;
        }
        if (audio_group_loaded(g) || audio_tried(g)) {
            continue;
        }
        u32 size = W(group, 0x14), wave = W(group, 0x1c);
        if (!size || size > 0x2000000u || wave > 0x2000000u) {
            continue;
        }
        u32 need = size + wave + AUDIO_GROUP_OVERHEAD;
        *found = 1;
        if (free < AUDIO_HEAP_RESERVE || need > free - AUDIO_HEAP_RESERVE) {
            continue;
        }
        u32 covers = 1;
        if (other != AUDIO_NO_ID) {
            u8 *of = audio_table_entry(r, ft, other, 0x1c);
            for (u32 j = 0; of && items && j < W(items, 0); j++) {
                u8 *it = audio_table_entry(r, items, j, 0x18);
                if (it && W(it, 0) == other && W(it, 8) && (!W(of, 4) || W(it, 0x10))) {
                    covers = 2;
                    break;
                }
            }
        }
        if (*best == AUDIO_NO_ID || need * (*coverage) < (*cost) * covers ||
            (need * (*coverage) == (*cost) * covers && covers > *coverage)) {
            *best = g;
            *cost = need;
            *coverage = covers;
        }
    }
}
static u32 audio_heap_free(void) {
    void *h = (void *)W(AUDIO_MGR, 0x2e8);
    if (!ptr(h, 0x48) || W(h, 0) != 0x46524d48) {
        return 0;
    }
    return FN(TR_MEMGetAllocatableSizeForFrmHeapEx, u32 (*)(void *, int))(h, 32);
}
static void audio_forget_checkpoint(void) {
    audio_checkpoint = -1;
    audio_checkpoint_dirty = 0;
    audio_checkpoint_used = 0;
    audio_worker_pending = 0;
    audio_worker_group = AUDIO_NO_ID;
}
static void audio_checkpoint_tick(void) {
    if (audio_checkpoint < 0) {
        return;
    }
    if (W(AUDIO_MGR, 0x37c)) {
        return;
    }
    if (!audio_ready()) {
        audio_checkpoint_dirty = 1;
        return;
    }
    /* A native teardown resets the FrameHeap section list. Never roll back a
     * checkpoint belonging to a former heap/section. */
    if (W(AUDIO_MGR, 0x2e8) != audio_checkpoint_heap || W(AUDIO_MGR, 0x2ec) != audio_checkpoint_level ||
        W(AUDIO_MGR, 0x2f4) != audio_checkpoint_tail) {
        audio_forget_checkpoint();
        return;
    }
    if (loading() || scene() != audio_checkpoint_room || W(AUDIO_MGR, 0x77c) != audio_checkpoint_group) {
        audio_checkpoint_dirty = 1;
    }
    u32 free = audio_heap_free();
    if (audio_worker_pending) {
        if (audio_worker_group != AUDIO_NO_ID) {
            audio_checkpoint_dirty = 1;
        }
        audio_worker_group = AUDIO_NO_ID;
        audio_worker_pending = 0;
        if (free > audio_expected_free) {
            audio_checkpoint_dirty = 1;
        }
        audio_expected_free = free;
    } else if (free != audio_expected_free) {
        audio_checkpoint_dirty = 1;
    }
}
static void audio_begin_checkpoint(void) {
    if (audio_checkpoint >= 0 || !audio_ready() || W(AUDIO_MGR, 0x37c)) {
        return;
    }
    u32 free = audio_heap_free(), level = W(AUDIO_MGR, 0x2ec);
    if (free < AUDIO_HEAP_RESERVE || !level || level > 64) {
        return;
    }
    int cp = FN(TR_fn_8026D518, int (*)(void *))(AUDIO_MGR + 0x2cc);
    if (cp < 0 || W(AUDIO_MGR, 0x2ec) != level + 1 || (u32)cp != level) {
        return;
    }
    audio_checkpoint = cp;
    audio_checkpoint_heap = W(AUDIO_MGR, 0x2e8);
    audio_checkpoint_level = level + 1;
    audio_checkpoint_tail = W(AUDIO_MGR, 0x2f4);
    audio_checkpoint_room = scene();
    audio_checkpoint_group = W(AUDIO_MGR, 0x77c);
    audio_expected_free = audio_heap_free();
    audio_checkpoint_dirty = 0;
}
/* Return 1 when playable, 0 while waiting, -1 on a bounded failure.
 * The shared native worker owns all reads and allocations. Native scene
 * teardown releases the added groups; don't clear/unload a shared heap. */
static int audio_prepare(u32 id) {
    u8 *r = audio_reader();
    u32 files[2], missing[2];
    int n = audio_dependencies(r, id, files), m = 0;
    if (n < 0) {
        audio_status = "SOUND RESOURCE METADATA UNAVAILABLE";
        return -1;
    }
    if (W(AUDIO_MGR, 0x37c)) {
        audio_status = "WAITING FOR NATIVE AUDIO LOADER";
        return 0;
    }
    for (int i = 0; i < n; i++) {
        if (!audio_file_ready(r, files[i])) {
            missing[m++] = files[i];
        }
    }
    if (!m) {
        return 1;
    }
    if (audio_group_wait) {
        --audio_group_wait;
        return 0;
    }
    if (audio_attempt_count >= AUDIO_GROUP_LIMIT) {
        audio_status = "SOUND BANK LOAD LIMIT REACHED";
        return -1;
    }
    u32 free = audio_heap_free(), best = AUDIO_NO_ID, cost = 0, coverage = 0;
    int found = 0;
    for (int i = 0; i < m; i++) {
        audio_group_candidates(r, missing[i], m == 2 ? missing[1 - i] : AUDIO_NO_ID, free, &best, &cost,
                               &coverage, &found);
    }
    if (best == AUDIO_NO_ID) {
        audio_status =
            found ? "AUDIO HEAP FULL - USE FREE AUDIO HEAP" : "NO AVAILABLE SOUND GROUP FOR THIS ID";
        return -1;
    }
    /* Direct use of the native scene worker avoids the unrelated special
     * scene-group-134 preloads in SoundManager's scene selection wrapper. */
    audio_begin_checkpoint();
    if (audio_checkpoint >= 0 && !audio_checkpoint_dirty) {
        audio_worker_group = best;
        audio_worker_pending = 1;
    }
    if (FN(TR_fn_801E2D28, int (*)(void *, u32, void *, void *))(AUDIO_MGR + 0x35c, best, AUDIO_MGR + 0x1b8,
                                                                 AUDIO_MGR + 0x2cc)) {
        if (audio_checkpoint >= 0 && !audio_checkpoint_dirty) {
            audio_checkpoint_used = 1;
        }
        audio_attempted[audio_attempt_count++] = best;
        audio_group_wait = 2;
        audio_status = "LOADING SOUND BANK FROM DISC";
    } else {
        audio_worker_pending = 0;
        audio_worker_group = AUDIO_NO_ID;
        audio_status = "WAITING FOR NATIVE AUDIO LOADER";
    }
    return 0;
}
static const char *audio_native_label(u8 *r, u8 *t, u32 id) {
    if (!t || id >= W(t, 0)) {
        return 0;
    }
    u8 *b = (u8 *)W(r, 0x28), *ref = t + 4 + id * 8;
    u32 n = W(r, 0x1c) - 8;
    if (B(ref, 0) != 1 || W(ref, 4) > n - 0x2c) {
        return 0;
    }
    u8 *info = b + W(ref, 4);
    if (!ptr(info, 0x2c) || !audio_within(info, 0x2c, b, n)) {
        return 0;
    }
    u32 i = W(info, 0);
    u8 *s = (u8 *)W(r, 0x2c), *tab = (u8 *)W(r, 0x30);
    u32 sz = W(r, 0x14);
    if (sz <= 8 || !ptr(tab, 4) || !audio_within(tab, 4, s, sz - 8)) {
        return 0;
    }
    sz -= 8;
    u32 c = W(tab, 0);
    if (c > 65536 || i >= c || !audio_within(tab, 4 + c * 4, s, sz)) {
        return 0;
    }
    u32 o = W(tab, 4 + i * 4);
    if (o >= sz) {
        return 0;
    }
    const char *l = (const char *)s + o;
    for (u32 k = 0; k < 128 && o + k < sz; k++) {
        if (!l[k]) {
            return k ? l : 0;
        }
        if ((u8)l[k] < 32 || (u8)l[k] > 126) {
            return 0;
        }
    }
    return 0;
}
/* SYMB is normally discarded by the game. Exact names are recovered from
 * the original archive, stored as front-coded blocks of 16 labels. */
static const char *audio_label(u8 *r, u8 *t, u32 id) {
    const char *l = audio_native_label(r, t, id);
    return l ? l : catalog_label(id);
}
static int audio_sep(char c) {
    return c == ' ' || c == '_' || c == '.' || c == '-' || c == '\'';
}
static int audio_contains(const char *s, const char *q) {
    if (!*q) {
        return 1;
    }
    if (!s) {
        return 0;
    }
    for (; *s; s++) {
        const char *a = s, *b = q;
        for (;;) {
            while (audio_sep(*a)) {
                a++;
            }
            while (audio_sep(*b)) {
                b++;
            }
            if (!*b) {
                return 1;
            }
            if (!*a || lower(*a) != lower(*b)) {
                break;
            }
            a++;
            b++;
        }
    }
    return 0;
}
static int audio_is_music(u32 id, const char *l) {
    (void)id;
    return l && ((l[0] == 'B' && l[1] == 'G' && l[2] == 'M' && l[3] == '_') ||
                 (l[0] == 'S' && l[1] == 'T' && l[2] == 'R' && l[3] == 'M' && l[4] == '_'));
}
static int audio_valid(u32 id) {
    return audio_ready() && id <= 0xffff && FN(TR_fn_802690A4, int (*)(void *, u32))(AUDIO_ARCH, id) != 0;
}
/* Native labels are authoritative. For undocumented effects, show a readable
 * formatting of that label, not a guessed description of how it sounds. */
static void audio_readable(const char *l, char out[64]) {
    int n = 0;
    out[0] = 0;
    if (!l) {
        return;
    }
    if (l[0] == 'S' && l[1] == 'E' && l[2] == '_') {
        l += 3;
    }
    for (int i = 0; l[i] && n < 62; i++) {
        char c = l[i];
        if (c == '_') {
            c = ' ';
        }
        if (i && c >= 'A' && c <= 'Z' && l[i - 1] >= 'a' && l[i - 1] <= 'z' && n < 61) {
            out[n++] = ' ';
        }
        out[n++] = c;
    }
    out[n] = 0;
}
static int audio_match(u8 *r, u8 *t, u32 id) {
    const char *l = audio_label(r, t, id);
    if (audio_is_music(id, l) != audio_music) {
        return 0;
    }
    u32 exact = 0;
    int by_id = item_hex_query(audio_query, &exact);
    if (by_id && exact == id) {
        return audio_valid(id);
    }
    if (explicit_hex(audio_query)) {
        return 0;
    }
    return (audio_contains(l, audio_query) || audio_contains(catalog_alias(id), audio_query)) &&
           audio_valid(id);
}
static void audio_scan(int direction, u32 start) {
    audio_count = 0;
    u8 *r = audio_reader(), *t = audio_info_table(r);
    if (!t) {
        audio_status = "SOUND ARCHIVE UNAVAILABLE";
        return;
    }
    u32 n = W(t, 0);
    if (direction > 0) {
        for (u32 i = start; i < n && audio_count < 5; i++) {
            if (audio_match(r, t, i)) {
                audio_ids[audio_count++] = (u16)i;
            }
        }
    } else {
        if (start > n) {
            start = n;
        }
        while (start && audio_count < 5) {
            --start;
            if (audio_match(r, t, start)) {
                audio_ids[audio_count++] = (u16)start;
            }
        }
        for (int i = 0; i < audio_count / 2; i++) {
            u16 a = audio_ids[i];
            audio_ids[i] = audio_ids[audio_count - 1 - i];
            audio_ids[audio_count - 1 - i] = a;
        }
    }
}
static void audio_begin(int music) {
    audio_music = music;
    audio_query[0] = 0;
    audio_status = "";
    audio_scan(1, 0);
    set_screen(AUDIO_BROWSE);
}
static int audio_page(int d) {
    if (!audio_count) {
        return 0;
    }
    u16 old[5];
    int n = audio_count;
    memcpy(old, audio_ids, sizeof(old));
    audio_scan(d, d > 0 ? (u32)old[n - 1] + 1 : old[0]);
    if (!audio_count) {
        memcpy(audio_ids, old, sizeof(old));
        audio_count = n;
        return 0;
    }
    cursor = 2;
    return 1;
}
static u8 *audio_find_music(void) {
    return FN(TR_findPrio__Q24dBgm7Queue_cFi, u8 * (*)(void *, int))(AUDIO_QUEUE, audio_music_prio);
}
static int audio_owns(void) {
    if (!audio_request || !audio_ready()) {
        return 0;
    }
    u8 *q = audio_find_music();
    return q == audio_request && ptr(q, 0x18) && W(q, 0) == (u32)audio_music_prio && W(q, 4) == audio_music_id &&
           !B(q, 0x14);
}
static void audio_cancel_pending(void) {
    audio_requested = AUDIO_NO_ID;
    audio_pending_room = AUDIO_NO_ID;
    audio_pending_ticks = audio_attempt_count = audio_group_wait = 0;
}
static void audio_release_music(void) {
    if (audio_owns()) {
        audio_retired_music_id = audio_music_id;
        B(audio_request, 0x14) = 1;
    }
    audio_request = 0;
    audio_music_id = audio_music_room = AUDIO_NO_ID;
    audio_music_watch = audio_music_retries = 0;
}
static void audio_stop_music(void) {
    if (audio_pending_music) {
        audio_cancel_pending();
    }
    audio_release_music();
}
static void audio_release_effect(void) {
    u8 *s = (u8 *)audio_effect_handle;
    if (ptr(s, 0x9c)) {
        FN(TR_fn_8025ED4C, void (*)(void *, int))(s, 0);
        FN(TR_DetachSound__Q34nw4r3snd11SoundHandleFv, void (*)(void *))(&audio_effect_handle);
    }
    audio_effect_handle = 0;
    audio_effect_room = AUDIO_NO_ID;
}
static void audio_stop_effect(void) {
    if (!audio_pending_music) {
        audio_cancel_pending();
    }
    audio_release_effect();
}
static int audio_playing(u32 id);
static int audio_priority_busy(void) {
    u8 *q = FN(TR_findPrio__Q24dBgm7Queue_cFi, u8 * (*)(void *, int))(AUDIO_QUEUE, 0);
    return ptr(q, 0x18) && !B(q, 0x14);
}
static void audio_schedule_free(int mode) {
    audio_free_pending = mode;
    audio_free_delay = 0;
    audio_free_wait = 0;
}
static void audio_free_tick(void) {
    if (!audio_free_pending) {
        return;
    }
    if (loading() || saving() || !local_session()) {
        audio_free_pending = 0;
        audio_status = "AUDIO CLEANUP CANCELLED - SCENE CHANGING";
        return;
    }
    if (!audio_ready() || W(AUDIO_MGR, 0x37c)) {
        audio_free_delay = 0;
        audio_status = "WAITING FOR NATIVE AUDIO LOADER";
        return;
    }
    if (audio_checkpoint < 0 || !audio_checkpoint_used) {
        audio_free_pending = 0;
        audio_status = "NO TRACKED PREVIEW BANKS TO FREE";
        return;
    }
    if (audio_checkpoint_dirty || audio_worker_pending) {
        audio_free_pending = 0;
        audio_status = "HEAP SHARED - CHANGE AUDIO SCENE";
        return;
    }
    if (audio_priority_busy()) {
        audio_free_pending = 0;
        audio_status = "PRIORITY AUDIO ACTIVE - CLEANUP DEFERRED";
        return;
    }
    /* Releasing a BGM request merely marks it for deletion. Let the native
     * sound update remove it and finish playback before reclaiming its files. */
    if (audio_owns() || audio_effect_handle || audio_find_music() ||
        (audio_retired_music_id != AUDIO_NO_ID && audio_playing(audio_retired_music_id))) {
        audio_free_delay = 0;
        if (++audio_free_wait >= AUDIO_FREE_WAIT_LIMIT) {
            audio_free_pending = 0;
            audio_status = "AUDIO STILL ACTIVE - CLEANUP DEFERRED";
        }
        return;
    }
    if (++audio_free_delay < AUDIO_FREE_QUIET) {
        return;
    }
    audio_free_pending = 0;
    audio_retired_music_id = AUDIO_NO_ID;
    /* Native disposal callbacks detach handles and registered file pointers.
     * Never clear the shared heap; preserve all pre-checkpoint allocations. */
    u32 before = audio_heap_free();
    FN(TR_fn_8026D56C, void (*)(void *, int))(AUDIO_MGR + 0x2cc, audio_checkpoint);
    u32 after = audio_heap_free();
    if (W(AUDIO_MGR, 0x2e8) != audio_checkpoint_heap || W(AUDIO_MGR, 0x2ec) != audio_checkpoint_level) {
        audio_forget_checkpoint();
        audio_status = "NATIVE HEAP STATE CHANGED";
        return;
    }
    audio_checkpoint_tail = W(AUDIO_MGR, 0x2f4);
    audio_expected_free = after;
    audio_checkpoint_used = 0;
    audio_status = after > before ? "PREVIEW BANKS FREED - NORMAL AUDIO PRESERVED"
                                  : "NO ADDITIONAL PREVIEW BANKS TO FREE";
}
static void audio_free_request(void) {
    audio_cancel_pending();
    audio_release_music();
    audio_release_effect();
    audio_schedule_free(1);
    audio_status = "FREEING TRAINER AUDIO BANKS";
}
/* A queue entry is not proof of playback. Use the live native BGM handle
 * and only retry an owned, highest-priority, settled silent request. This
 * never forces a trainer song over the boss's priority-zero request. */
static int audio_playing(u32 id) {
    int irq = FN(TR_OSDisableInterrupts, int (*)(void))();
    u8 *o = (u8 *)W((void *)TR__LOCAL_getInstance__11SoundSystemFv_instance, 0x44);
    int playing = 0;
    if (ptr(o, 0x2a0) && W(o, 0x98) == id) {
        u8 *p = o + 0x10c;
        if (W(o, 0) == TR_lbl_805222E0) {
            for (int i = 0; i < 16; i++) {
                u8 *t = (u8 *)W(p, 0x120 + i * 4);
                if (ptr(t, 0xc8) && B(t, 5) && W(t, 0xc0) == (u32)p) {
                    playing = 1;
                    break;
                }
            }
        } else if (W(p, 0) == TR_lbl_80522408 && B(p, 0x123)) {
            playing = 1;
        }
    }
    FN(TR_OSRestoreInterrupts, void (*)(int))(irq);
    return playing;
}
static void audio_watch_music(void) {
    if (!audio_owns()) {
        return;
    }
    u8 *p = (u8 *)TR_BGM_TRANSITION_STATE;
    if (W(AUDIO_QUEUE, 0) != (u32)audio_request || W(p, 8) != audio_music_id || B(p, 1) || B(p, 2)) {
        audio_music_watch = 0;
        return;
    }
    if (audio_playing(audio_music_id)) {
        audio_music_watch = 0;
        return;
    }
    if (audio_music_retries < 2 && ++audio_music_watch >= 180) {
        audio_music_watch = 0;
        audio_music_retries++;
        FN(TR_stop__Q24dBgm8Player_cFi, void (*)(void *, int))(p, 0);
        FN(TR_start__Q24dBgm8Player_cFUliUc, void (*)(void *, u32, int, u8))(p, audio_music_id, 0,
                                                                             B(audio_request, 0x15));
        B((void *)TR_BGM_PENDING_FLAG, 0) = 1;
        if (audio_requested == AUDIO_NO_ID) {
            audio_status = "RETRYING NATIVE MUSIC PLAYBACK";
        }
    }
}
static void audio_tick(void) {
    audio_checkpoint_tick();
    int transition = loading() || saving() || !local_session();
    u32 room = scene();
    if (audio_requested != AUDIO_NO_ID && (transition || room != audio_pending_room)) {
        audio_cancel_pending();
        audio_status = "AUDIO REQUEST CANCELLED ON SCENE CHANGE";
    }
    if (!audio_ready()) {
        return;
    }
    if (audio_request && (transition || room != audio_music_room)) {
        audio_release_music();
    }
    if (audio_effect_handle && (transition || room != audio_effect_room)) {
        audio_release_effect();
    }
    if (audio_request && !audio_owns()) {
        audio_retired_music_id = audio_music_id;
        audio_request = 0;
        audio_music_id = audio_music_room = AUDIO_NO_ID;
    }
    if (audio_free_pending) {
        audio_free_tick();
        return;
    }
    if (transition) {
        return;
    }
    if (audio_requested == AUDIO_NO_ID) {
        audio_watch_music();
        /* Native SoundHandle detaches on natural completion. Keep banks only
         * while a trainer sound, music override, or asynchronous job uses them. */
        if (audio_checkpoint_used && !audio_checkpoint_dirty && !audio_worker_pending && !audio_request &&
            !audio_effect_handle && !audio_priority_busy() && !audio_find_music() &&
            (audio_retired_music_id == AUDIO_NO_ID || !audio_playing(audio_retired_music_id))) {
            audio_schedule_free(2);
        }
        return;
    }
    if (++audio_pending_ticks > AUDIO_BANK_TIMEOUT) {
        audio_cancel_pending();
        audio_status = "AUDIO LOAD TIMED OUT - TRY AGAIN";
        return;
    }
    if (!audio_valid(audio_requested)) {
        audio_cancel_pending();
        audio_status = "SOUND ID UNAVAILABLE";
        return;
    }
    int prepared = audio_prepare(audio_requested);
    if (prepared < 0) {
        audio_cancel_pending();
        return;
    }
    if (!prepared) {
        return;
    }
    u32 id = audio_requested;
    if (!audio_pending_music) {
        audio_release_effect();
        int ok = FN(TR_fn_801CF820, int (*)(void *, void *, u32))(AUDIO_MGR, &audio_effect_handle, id);
        audio_cancel_pending();
        if (ok) {
            audio_effect_room = room;
            audio_status = "SOUND STARTED";
        } else {
            audio_status = "NATIVE PLAYBACK REFUSED SOUND";
        }
        return;
    }
    if (audio_owns() && audio_music_id == id) {
        audio_cancel_pending();
        audio_status = "MUSIC ALREADY REQUESTED";
        return;
    }
    if (FN(TR_findId__Q24dBgm7Queue_cFUl, void *(*)(void *, u32))(AUDIO_QUEUE, id)) {
        audio_cancel_pending();
        audio_status = "TRACK ALREADY IN NATIVE QUEUE";
        return;
    }
    if (audio_owns()) {
        audio_release_music();
        return;
    }
    /* Native removeDeleted runs on the sound update. Wait for that update
     * instead of reusing an occupied priority slot. */
    audio_music_prio = room == AUDIO_TITLE_SCENE ? AUDIO_TITLE_PRIO : AUDIO_PRIO;
    u8 *q = audio_find_music();
    if (q) {
        if (!B(q, 0x14)) {
            audio_cancel_pending();
            audio_status = "MUSIC PRIORITY IN USE";
        }
        return;
    }
    FN(TR_play__Q24dBgm5Mgr_cFiUliUc, void (*)(void *, int, u32, int, u8))((void *)TR_l_mgr__4dBgm,
                                                                           audio_music_prio, id, 0, 0);
    q = audio_find_music();
    audio_cancel_pending();
    if (q && W(q, 4) == id && !B(q, 0x14)) {
        audio_request = q;
        audio_music_id = id;
        audio_music_room = room;
        audio_music_watch = audio_music_retries = 0;
        audio_status = "MUSIC REQUESTED - BANK READY";
    } else {
        audio_status = "NATIVE MUSIC QUEUE FULL";
    }
}
static void audio_play(u32 id) {
    if (audio_free_pending == 1) {
        audio_status = "WAIT FOR AUDIO CLEANUP";
        return;
    }
    if (!audio_valid(id) || loading() || saving() || !local_session()) {
        audio_status = "SOUND ID OR GAME STATE UNAVAILABLE";
        return;
    }
    u8 *r = audio_reader(), *t = audio_info_table(r);
    if (audio_music && !audio_is_music(id, audio_label(r, t, id))) {
        audio_status = "NOT A MUSIC ID - USE SOUND PREVIEW";
        return;
    }
    /* Replacing the last active preview can reclaim its banks before loading
     * the next selection. If music and SFX coexist, retain both banks until
     * both finish; never interrupt music simply to preview an effect. */
    if (audio_checkpoint_used && !audio_checkpoint_dirty && !audio_priority_busy()) {
        if (audio_music && !audio_effect_handle && (!audio_owns() || audio_music_id != id)) {
            audio_release_music();
            audio_schedule_free(2);
        } else if (!audio_music && !audio_owns()) {
            audio_release_effect();
            audio_schedule_free(2);
        }
    }
    audio_cancel_pending();
    audio_requested = id;
    audio_pending_music = audio_music;
    audio_pending_room = scene();
    audio_status = audio_free_pending ? "RECLAIMING OLD PREVIEW BANKS" : "CHECKING SOUND BANKS";
}
static void audio_render(void) {
    if (screen == AUDIO) {
        line(0, "AUDIO / FREE HEAP: ");
        dec(0, (int)(audio_heap_free() / 1024));
        add(0, " KIB");
        line(1, "MUSIC BROWSER / BGM OVERRIDE");
        line(2, "SOUND EFFECT BROWSER");
        line(3, "STOP TRAINER MUSIC / RESTORE NORMAL");
        line(4, "STOP SOUND PREVIEW");
        line(5, "PLAY HOURLY CHIME");
        line(6, "PLAY TOWN TUNE");
        line(7, "FREE AUDIO HEAP (AUTO ENABLED)");
        line(8, audio_status[0] ? audio_status : "A SELECT   B BACK");
        return;
    }
    line(0, audio_music ? "MUSIC BROWSER" : "SOUND EFFECT BROWSER");
    if (audio_owns()) {
        add(0, "   OVERRIDE 0x");
        hex(0, audio_music_id, 4);
    }
    line(1, "SEARCH NAME / ID ");
    add(1, audio_query);
    line(2, "ENTER HEX SOUND ID / PLAY");
    u8 *r = audio_reader(), *t = audio_info_table(r);
    for (int i = 0; i < audio_count; i++) {
        u32 id = audio_ids[i];
        const char *l = audio_label(r, t, id);
        line(i + 3, "0x");
        hex(i + 3, id, 4);
        add(i + 3, " ");
        const char *alias = catalog_alias(id);
        if (alias) {
            add(i + 3, alias);
        } else {
            char name[64];
            audio_readable(l, name);
            add(i + 3, name[0] ? name : "UNNAMED SOUND");
        }
    }
    line(8, audio_status[0] ? audio_status : "A PLAY   LEFT/RIGHT PAGE   B BACK");
}
static void audio_activate(void) {
    if (screen == AUDIO) {
        switch (cursor) {
        case 0:
            audio_begin(1);
            break;
        case 1:
            audio_begin(0);
            break;
        case 2:
            audio_stop_music();
            audio_status = "NORMAL MUSIC RESTORED";
            break;
        case 3:
            audio_stop_effect();
            audio_status = "SOUND STOPPED";
            break;
        case 4:
            if (audio_ready() && town_data()) {
                FN(TR_playHourlyChime__Fv, void (*)(void))();
                audio_status = "HOURLY CHIME REQUESTED";
            }
            break;
        case 5:
            if (audio_ready() && town_data()) {
                FN(TR_playTune__FUl, void (*)(u32))(0xec5);
                audio_status = "TOWN TUNE REQUESTED";
            }
            break;
        case 6:
            audio_free_request();
            break;
        }
        return;
    }
    if (cursor == 0) {
        keyboard(11);
    } else if (cursor == 1) {
        keyboard(12);
    } else if (cursor - 2 < audio_count) {
        audio_play(audio_ids[cursor - 2]);
    }
}
