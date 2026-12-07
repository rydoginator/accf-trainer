/* Native insect manager, RUUE01 Rev 0. Insects are not fBase actors.
 * Walk the manager's active list, never the pending or deletion lists. */
static int insect_page, insect_kind;
static u32 insect_ptr, insect_serial, insect_mgr_id;
static Vec insect_draft;
static struct {
    u32 mgr, mgr_id, ptr, serial;
    int kind, old, wait;
    Vec pos, oldpos;
    s16 angle[3];
} insect_pending;
static const char *insect_names[] = {"COMMON BUTTERFLY",
                                     "YELLOW BUTTERFLY",
                                     "TIGER BUTTERFLY",
                                     "PEACOCK BUTTERFLY",
                                     "MONARCH BUTTERFLY",
                                     "EMPEROR BUTTERFLY",
                                     "AGRIAS BUTTERFLY",
                                     "RAJA BROOKE",
                                     "BIRDWING BUTTERFLY",
                                     "MOTH",
                                     "OAK SILK MOTH",
                                     "HONEYBEE",
                                     "BEE",
                                     "LONG LOCUST",
                                     "MIGRATORY LOCUST",
                                     "MANTIS",
                                     "ORCHID MANTIS",
                                     "BROWN CICADA",
                                     "ROBUST CICADA",
                                     "WALKER CICADA",
                                     "EVENING CICADA",
                                     "LANTERN FLY",
                                     "RED DRAGONFLY",
                                     "DARNER DRAGONFLY",
                                     "BANDED DRAGONFLY",
                                     "GIANT PETALTAIL",
                                     "ANT",
                                     "POND SKATER",
                                     "DIVING BEETLE",
                                     "SNAIL",
                                     "CRICKET",
                                     "BELL CRICKET",
                                     "GRASSHOPPER",
                                     "MOLE CRICKET",
                                     "WALKING LEAF",
                                     "WALKING STICK",
                                     "BAGWORM",
                                     "LADYBUG",
                                     "VIOLIN BEETLE",
                                     "LONGHORN BEETLE",
                                     "DUNG BEETLE",
                                     "FIREFLY",
                                     "DRONE BEETLE",
                                     "SCARAB BEETLE",
                                     "JEWEL BEETLE",
                                     "MIYAMA STAG",
                                     "SAW STAG",
                                     "GIANT STAG",
                                     "RAINBOW STAG",
                                     "CYCLOMMATUS STAG",
                                     "GOLDEN STAG",
                                     "DYNASTID BEETLE",
                                     "ATLAS BEETLE",
                                     "ELEPHANT BEETLE",
                                     "HERCULES BEETLE",
                                     "GOLIATH BEETLE",
                                     "FLEA",
                                     "PILL BUG",
                                     "MOSQUITO",
                                     "FLY",
                                     "CENTIPEDE",
                                     "SPIDER",
                                     "TARANTULA",
                                     "SCORPION"};
static u8 *insect_manager(void) {
    if (scene() != 0 || loading() || saving() || !local_session()) {
        return 0;
    }
    u8 *m = *(u8 **)TR_lbl_8074E838;
    return ptr(m, 0x7d0) && H(m, 8) == 0xb3 && B(m, 0xa) == 1 && !B(m, 0xb) ? m : 0;
}
static u32 insect_text(u8 *m) {
    if (!m) {
        return 0;
    }
    u8 *v = (u8 *)W(m, 0x60);
    if (!ptr(v, 48)) {
        return 0;
    }
    u32 b = trainer_rel_section(REL_INSECT_MODULE, 1, REL_INSECT_TEXT_SIZE, 1);
    if (!b || W(v, 20) != b + REL_INSECT_CREATE || W(v, 32) != b + REL_INSECT_EXECUTE ||
        W(v, 44) != b + REL_INSECT_DRAW || W((void *)b, REL_INSECT_SPAWN) != 0x9421ffc0 ||
        W((void *)b, REL_INSECT_DELETE) != 0x9421ffe0) {
        return 0;
    }
    return b;
}
static int insect_valid(u8 *m, u8 *f) {
    return ptr(f, 0x314) && W(f, 0x2f0) < 64 && W(f, 0x2f8) < 3 &&
           (W(f, 0x2e4) == (u32)(m + 0xa8) || W(f, 0x2e4) == (u32)(m + 0xb4));
}
static u8 *insect_at(int n) {
    u8 *m = insect_manager();
    if (!m || !insect_text(m) || n < 0) {
        return 0;
    }
    u8 *f = (u8 *)W(m, 0x764);
    for (int i = 0; i < 64 && ptr(f, 0x314); i++) {
        if (insect_valid(m, f) && n-- == 0) {
            return f;
        }
        u8 *q = (u8 *)W(f, 0x1ec);
        if (q == f) {
            break;
        }
        f = q;
    }
    return 0;
}
static int insect_count(void) {
    int n = 0;
    while (n < 64 && insect_at(n)) {
        n++;
    }
    return n;
}
static u8 *insect_selected(void) {
    u8 *m = insect_manager();
    if (!m || W(m, 0) != insect_mgr_id) {
        return 0;
    }
    for (int i = 0; i < 64; i++) {
        u8 *f = insect_at(i);
        if (!f) {
            break;
        }
        if ((u32)f == insect_ptr && W(f, 0x2fc) == insect_serial) {
            return f;
        }
    }
    return 0;
}
static int insect_contains(u8 *m, u32 off, u32 p, u32 serial) {
    u8 *f = (u8 *)W(m, off);
    for (int i = 0; i < 64 && ptr(f, 0x314); i++) {
        if ((u32)f == p && W(f, 0x2fc) == serial) {
            return 1;
        }
        u8 *q = (u8 *)W(f, 0x1ec);
        if (q == f) {
            break;
        }
        f = q;
    }
    return 0;
}
static int insect_spawn(u8 *m, u32 b, int kind, const Vec *p, const s16 *angle) {
    return FN(b + REL_INSECT_SPAWN, int (*)(void *, int, const Vec *, const s16 *, void *))(
        m, kind, p, angle, kind == 12 ? m + 0xb4 : 0);
}
/* Native remove queues resource disposal, so replacement is deferred until the
 * old object is absent from the deletion list; no dangling pointer is dereferenced. */
static void insect_tick(void) {
    if (!insect_pending.mgr) {
        return;
    }
    u8 *m = insect_manager();
    u32 b = insect_text(m);
    if (!m || !b || (u32)m != insect_pending.mgr || W(m, 0) != insect_pending.mgr_id) {
        insect_pending.mgr = 0;
        return;
    }
    if (insect_contains(m, 0x768, insect_pending.ptr, insect_pending.serial) ||
        insect_contains(m, 0x764, insect_pending.ptr, insect_pending.serial)) {
        if (++insect_pending.wait > 600) {
            insect_pending.mgr = 0;
        }
        return;
    }
    if (insect_spawn(m, b, insect_pending.kind, &insect_pending.pos, insect_pending.angle)) {
        insect_pending.mgr = 0;
        return;
    }
    if (++insect_pending.wait > 120) {
        insect_spawn(m, b, insect_pending.old, &insect_pending.oldpos, insect_pending.angle);
        insect_pending.mgr = 0;
    }
}
static int insect_apply(void) {
    u8 *m = insect_manager(), *f = insect_selected();
    u32 b = insect_text(m);
    if (!m || !f || !b || insect_pending.mgr || insect_kind < 0 || insect_kind >= 64 ||
        !finite(insect_draft.y) || insect_draft.x < 32 || insect_draft.x >= 3552 || insect_draft.z < 32 ||
        insect_draft.z >= 3552) {
        return 0;
    }
    insect_pending.mgr = (u32)m;
    insect_pending.mgr_id = W(m, 0);
    insect_pending.ptr = (u32)f;
    insect_pending.serial = W(f, 0x2fc);
    insect_pending.kind = insect_kind;
    insect_pending.old = W(f, 0x2f0);
    insect_pending.pos = insect_draft;
    insect_pending.oldpos = *(Vec *)(f + 0x1a0);
    insect_pending.wait = 0;
    for (int i = 0; i < 3; i++) {
        insect_pending.angle[i] = H(f, 0x1be + i * 2);
    }
    if (!FN(b + REL_INSECT_DELETE, int (*)(void *, void *))(m, f)) {
        insect_pending.mgr = 0;
        return 0;
    }
    return 1;
}
