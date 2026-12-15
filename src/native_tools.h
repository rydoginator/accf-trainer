/* Inventory editors, player animation preview and dialogue locks. */
#include "player_animation_names.h"
static int storage_page, preview_frames;
static u32 preview_player, preview_room;
static int storage_limit(void) {
    return screen == PLAYER_CLOSET ? 160 : 15;
}
static int storage_count(void) {
    return min(7, storage_limit() - storage_page * 7);
}
static u8 *closet_box(u8 *p) {
    u8 *b = p ? FN(TR_fn_801394D0__14dPrivateData_cFv, u8 * (*)(void *))(p) : 0;
    return ptr(b, 0x140) ? b : 0;
}
static void storage_render(void) {
    u8 *p = priv();
    int closet = screen == PLAYER_CLOSET;
    u8 *b = closet ? closet_box(p) : p;
    line(0, closet ? "CLOSET / 160 SLOTS / PAGE " : "INVENTORY / 15 POCKETS / PAGE ");
    dec(0, storage_page + 1);
    if (!b) {
        line(1, "SAVE STORAGE UNAVAILABLE");
        return;
    }
    for (int i = 0; i < storage_count(); i++) {
        int n = storage_page * 7 + i;
        line(i + 1, "#");
        dec(i + 1, n + 1);
        add(i + 1, " 0x");
        item_label(i + 1,
                   closet ? FN(TR_get__14dSaveItemBox_cFii, u16 (*)(void *, int, int))(b, n / 10, n % 10)
                          : H(p, TR_PLAYER_POCKETS + n * 2));
        if (!closet && FN(TR_getPocketFlag__14dPrivateData_cCFi, int (*)(void *, int))(p, n)) {
            add(i + 1, " [LOCKED]");
        }
    }
    line(8, "A ITEM SEARCH / FFF1 EMPTY   LEFT/RIGHT PAGE");
}
static int storage_commit(int page, int row, u16 id) {
    u8 *p = priv();
    int n = storage_page * 7 + row;
    if (!p || !valid_item(id) || row < 0 || row >= 7) {
        return 0;
    }
    if (page == PLAYER_INVENTORY) {
        if (n >= 15 || FN(TR_getPocketFlag__14dPrivateData_cCFi, int (*)(void *, int))(p, n)) {
            return 0;
        }
        FN(TR_setPocket__14dPrivateData_cFPCQ25dItem4Itemii,
           void (*)(void *, const u16 *, int, int))(p, &id, n, 0);
        return H(p, TR_PLAYER_POCKETS + n * 2) == id;
    }
    u8 *b = closet_box(p);
    if (!b || n >= 160) {
        return 0;
    }
    FN(TR_set__14dSaveItemBox_cFiiPCQ25dItem4Item, u16 (*)(void *, int, int, const u16 *))(b, n / 10,
                                                                                           n % 10, &id);
    return FN(TR_get__14dSaveItemBox_cFii, u16 (*)(void *, int, int))(b, n / 10, n % 10) == id;
}
/* OSLink's loaded REL list: locate the native player action table, not a fixed heap address. */
static u32 trainer_player_rel(void) {
    u32 r = trainer_rel_section(REL_PLAYER_MODULE, 1, REL_PLAYER_TEXT_SIZE, 1);
    return ptr((void *)r, REL_PLAYER_TEXT_SIZE) && W((void *)r, REL_PLAYER_SET_ACTION) == 0x9421ffe0 &&
                   (W((void *)r, REL_PLAYER_SET_ANIMATION) & 0xffff0000) == 0x3ce00000
               ? r
               : 0;
}
static int trainer_dialogue_visible(void) {
    u8 *c = *(u8 **)TR_mInstance__Q24dMsg6Comp_c;
    return scene() <= 0x37 && ptr(c, 0x6c70) &&
           !(W(c, 0x78) == TR_executeHidden__Q24dMsg6Comp_cFv && !W(c, 0x6c6c));
}
static u32 move_table, move_rel, move_prev[3];
static int trainer_move_lock(u8 *a) {
    return a == active_player() && ptr(a, 0x2274) && W(a, 0x222c) <= 2 &&
           (trainer_dialogue_visible() ||
            (preview_frames && W(a, 0) == preview_player && scene() == preview_room));
}
static void trainer_move_do(u8 *a, int i) {
    if (!move_rel || trainer_player_rel() != move_rel) {
        return;
    }
    if (trainer_move_lock(a)) {
        if (W(a, 0x222c) && move_rel) {
            FN(move_rel + REL_PLAYER_SET_ACTION, void (*)(void *, int))(a, 0);
        }
        W(a, 0x88) = 0;
        W(a, 0x21cc) = 0;
        return;
    }
    if (move_prev[i] >= move_rel && move_prev[i] - move_rel < REL_PLAYER_TEXT_SIZE) {
        FN(move_prev[i], void (*)(void *))(a);
    }
}
static void trainer_move_idle(u8 *a) {
    trainer_move_do(a, 0);
}
static void trainer_move_walk(u8 *a) {
    trainer_move_do(a, 1);
}
static void trainer_move_run(u8 *a) {
    trainer_move_do(a, 2);
}
static int trainer_install_move_lock(void) {
    u32 r = trainer_player_rel(), d = trainer_rel_section(REL_PLAYER_MODULE, REL_PLAYER_ACTION_SECTION,
                                                          REL_PLAYER_ACTION_TABLE + 108, 0);
    if (!r || !ptr((void *)d, (REL_PLAYER_ACTION_TABLE + 108))) {
        return 0;
    }
    u32 *t = (u32 *)(d + REL_PLAYER_ACTION_TABLE);
    u32 own[3] = {(u32)trainer_move_idle, (u32)trainer_move_walk, (u32)trainer_move_run};
    if (move_table == (u32)t && move_rel == r && t[5] == own[0] && t[14] == own[1] && t[23] == own[2]) {
        return 1;
    }
    /* sStateProcs holds three member-function descriptors per state. Resolve
     * all nine callbacks against the currently linked player module before
     * replacing the idle, walk and run execute slots. */
    const u32 offsets[] = {REL_PLAYER_ACTION_CB_0, REL_PLAYER_ACTION_CB_1, REL_PLAYER_ACTION_CB_2,
                           REL_PLAYER_ACTION_CB_3, REL_PLAYER_ACTION_CB_4, REL_PLAYER_ACTION_CB_5,
                           REL_PLAYER_ACTION_CB_6, REL_PLAYER_ACTION_CB_7, REL_PLAYER_ACTION_CB_8};
    for (int i = 0; i < 9; i++) {
        if (t[3 * i] != 0 || t[3 * i + 1] != ~0u || t[3 * i + 2] != r + offsets[i]) {
            return 0;
        }
    }
    int irq = FN(TR_OSDisableInterrupts, int (*)(void))();
    move_table = (u32)t;
    move_rel = r;
    for (int i = 0; i < 3; i++) {
        move_prev[i] = t[i * 9 + 5];
        t[i * 9 + 5] = own[i];
    }
    FN(TR_OSRestoreInterrupts, void (*)(int))(irq);
    return 1;
}
static void trainer_release_move_lock(void) {
    u32 d =
        trainer_rel_section(REL_PLAYER_MODULE, REL_PLAYER_ACTION_SECTION, REL_PLAYER_ACTION_TABLE + 108, 0);
    if (move_table && d + REL_PLAYER_ACTION_TABLE == move_table && trainer_player_rel() == move_rel) {
        u32 *t = (u32 *)move_table;
        u32 own[3] = {(u32)trainer_move_idle, (u32)trainer_move_walk, (u32)trainer_move_run};
        int irq = FN(TR_OSDisableInterrupts, int (*)(void))();
        for (int i = 0; i < 3; i++) {
            if (t[i * 9 + 5] == own[i]) {
                t[i * 9 + 5] = move_prev[i];
            }
        }
        FN(TR_OSRestoreInterrupts, void (*)(int))(irq);
    }
    move_table = move_rel = 0;
    for (int i = 0; i < 3; i++) {
        move_prev[i] = 0;
    }
}
static int player_preview(u8 *a, int id, int stop) {
    u32 r = trainer_player_rel();
    if (!r || !warp_safe(a) || trainer_dialogue_visible() || id < 0 || id >= 444 ||
        !FN(TR_getResAnmChr__9dHmnAnm_cFi, u32 (*)(int))(id)) {
        return 0;
    }
    if (!trainer_install_move_lock()) {
        return 0;
    }
    FN(r + REL_PLAYER_SET_ACTION, void (*)(void *, int))(a, 0);
    FN(r + REL_PLAYER_SET_ANIMATION, void (*)(void *, int, int))(a, id, 1);
    preview_player = W(a, 0);
    preview_room = scene();
    preview_frames = stop ? 0 : 180;
    return 1;
}
static void player_preview_tick(void) {
    u8 *a = active_player();
    if (preview_frames) {
        if (!safe(a) || scene() != preview_room || W(a, 0) != preview_player || gui_open ||
            trainer_dialogue_visible()) {
            preview_frames = 0;
        } else if (!--preview_frames) {
            u32 r = trainer_player_rel();
            if (r && W(a, 0x222c) == 0) {
                FN(r + REL_PLAYER_SET_ANIMATION, void (*)(void *, int, int))(a, 0, 1);
            }
        }
    }
    if (preview_frames || trainer_dialogue_visible()) {
        trainer_install_move_lock();
    } else if (move_table) {
        trainer_release_move_lock();
    }
}
/* Preserve original prologue. merge.py may chain a verified boss HUD wrapper
 * at these exact trampolines; no other overlapping hooks are accepted. */
#define HUD_WRAP(name, hi, lo)                                                                             \
    extern int native_##name(u8 *);                                                                        \
    __asm__(".text\n.globl native_" #name "\nnative_" #name                                                \
            ":\nstwu 1,-16(1)\nlis 12," TR_STRING(hi) "\nori 12,12," TR_STRING(lo) "\nmtctr 12\nbctr\n");  \
    int trainer_##name(u8 *a) {                                                                            \
        return trainer_dialogue_visible() ? 1 : native_##name(a);                    \
    }
HUD_WRAP(clock_draw, TR_CONT_CLOCK_DRAW_HI, TR_CONT_CLOCK_DRAW_LO)
HUD_WRAP(icons_draw, TR_CONT_ICONS_DRAW_HI, TR_CONT_ICONS_DRAW_LO)
HUD_WRAP(keyboard_draw, TR_CONT_KEYBOARD_DRAW_HI, TR_CONT_KEYBOARD_DRAW_LO)
HUD_WRAP(money_draw, TR_CONT_MONEY_DRAW_HI, TR_CONT_MONEY_DRAW_LO)
