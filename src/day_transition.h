/* Suppress the day-change demo at its source, before it requests the town-hall
 * warp. Reload the current scene at the player's current position instead.
 * The native stage create still runs all daily updates; only then clear the
 * warp flag, before scene actors and the growup announcement are created. */
static int day_patch_active, day_silent_pending, day_resolution_attempted;
static u32 day_site, day_finish, day_old_call, day_old_finish;
static u32 day_start_warp, day_clear_warp, day_reset_offset, day_can_demo, day_ready;
static void day_silent_request(void) {
    if (day_silent_pending || !local_session() || loading() || saving()) return;
    u32 room = scene();
    if (room != 0 && room != 0x2d) return;
    u8 *a = player();
    if (!ready(a) || !ptr(a, 0x90)) return;
    if (!FN(day_ready, int (*)(void))() && !FN(day_can_demo, int (*)(void))()) return;
    Vec pos = POS(a);
    if (!(pos.x >= -100000.f && pos.x <= 100000.f && pos.y >= -100000.f && pos.y <= 100000.f &&
          pos.z >= -100000.f && pos.z <= 100000.f)) return;
    void *c = FN(TR_getSceneChange__Fv, void *(*)(void))();
    if (!ptr(c, 0x20)) return;
    if (FN(TR_request__14dSceneChange_cFUcPC7mVec3_cUlsii,
           int (*)(void *, u8, const Vec *, u32, s16, int, int))(c, room, &pos, 8, (s16)H(a, 0x7e), 5, 5)) {
        day_silent_pending = 1;
        FN(day_start_warp, void (*)(void))();
    }
}
static void day_finish_update(void) {
    FN(day_reset_offset, void (*)(void))();
    if (day_silent_pending) {
        FN(day_clear_warp, void (*)(void))();
        day_silent_pending = 0;
    }
}
static u32 day_branch(u32 from, u32 to, int link) {
    int diff = (int)(to - from);
    if ((diff & 3) || diff < -0x02000000 || diff >= 0x02000000) return 0;
    return 0x48000000 | ((u32)diff & 0x03fffffc) | (u32)link;
}
static int day_locate(void) {
    u32 frame = SN(fgMngProc_updateFrame__Fv), proc = SN(fgMngProc_procDayChange__Fi);
    day_clear_warp = SN(offDayChangeWarp__5dDemoFv);
    day_can_demo = SN(canStartDemo__10dPlayerMgrFv);
    if (!frame || !proc || !day_clear_warp || !day_can_demo) return 0;
    /* Match the live-day path and its original exit. Check the tail of the
     * daily-update routine separately. Never overwrite unexpected code. */
    static const RFInstructionPattern check[] = {
        {0x48000001,0xfc000003}, {0x2c030001,0xffffffff}, {0x41800108,0xffffffff},
        {0x880d0000,0xffff0000}, {0x60000002,0xffffffff}, {0x980d0000,0xffff0000},
        {0x48000001,0xfc000003}, {0x2c030000,0xffffffff}, {0x418200e8,0xffffffff},
        {0x48000001,0xfc000003}, {0x48000001,0xfc000003}, {0x5463063e,0xffffffff},
        {0x48000001,0xfc000003}, {0x7c7f1b78,0xffffffff}
    };
    static const RFInstructionPattern end[] = {
        {0x8001000c,0xffffffff}, {0x38600000,0xffffffff}, {0x906d0000,0xffff0000},
        {0x2c000000,0xffffffff}, {0x41820008,0xffffffff}, {0x48000001,0xfc000003},
        {0x48000001,0xfc000003}, {0x39610120,0xffffffff}, {0x48000001,0xfc000003},
        {0x80010124,0xffffffff}, {0x7c0803a6,0xffffffff}, {0x38210120,0xffffffff}, {0x4e800020,0xffffffff}
    };
    RFExecutableSection a = {(const volatile u8 *)frame,frame,0x214,0,RF_SECTION_DOL};
    RFExecutableSection b = {(const volatile u8 *)proc,proc,0x860,0,RF_SECTION_DOL};
    RFSignatureAlternative aa = {check,sizeof(check)/sizeof(*check),24,0};
    RFSignatureAlternative ba = {end,sizeof(end)/sizeof(*end),24,0};
    RFSignature as = {81,&aa,1,0}, bs = {82,&ba,1,0};
    RFResolveResult ar, br;
    if (!rf_resolve_section(&a,&as,&ar) || !rf_resolve_section(&b,&bs,&br)) return 0;
    u32 site = ar.address, finish = br.address;
    /* The conditional elapsed-day branch must land at updateShellSpawn.
     * Its following epilogue is the same one used by requestDayChange. */
    u32 tail = site + 0xf4;
    if (W((void *)tail,0) != 0x48000010 || W((void *)tail,16) != 0x80010044 ||
        W((void *)tail,20) != 0x83e1003c || W((void *)tail,24) != 0x7c0803a6 ||
        W((void *)tail,28) != 0x38210040 || W((void *)tail,32) != 0x4e800020) return 0;
    if (!rf_branch_target(site,W((void *)site,0),&day_ready) ||
        !rf_branch_target(site+12,W((void *)site,12),&day_start_warp) ||
        !rf_branch_target(finish,W((void *)finish,0),&day_reset_offset)) return 0;
    if (!ptr((void *)day_ready,8) || !ptr((void *)day_start_warp,0x2c) || !ptr((void *)day_reset_offset,4)) return 0;
    day_site = site; day_finish = finish;
    day_old_call = W((void *)site,0); day_old_finish = W((void *)finish,0);
    return 1;
}
static void day_write(u32 site, u32 word) {
    W((void *)site,0) = word;
    FN(TR_DCFlushRange,void (*)(void *,u32))((void *)site,4);
    FN(TR_ICInvalidateRange,void (*)(void *,u32))((void *)site,4);
}
static void day_transition_tick(void) {
    int enable = (skip_6am_sequence && local_session()) || day_silent_pending;
    if (enable == day_patch_active) return;
    if (!day_site) {
        if (day_resolution_attempted) return;
        day_resolution_attempted = 1;
        if (!day_locate()) return;
    }
    u32 call = day_branch(day_site,(u32)day_silent_request,1);
    u32 jump = day_branch(day_site+4,day_site+0x104,0);
    u32 finish = day_branch(day_finish,(u32)day_finish_update,1);
    if (!call || !jump || !finish) return;
    if (enable) {
        if (W((void *)day_site,0) != day_old_call || W((void *)day_site,4) != 0x2c030000 ||
            W((void *)day_finish,0) != day_old_finish) return;
        day_write(day_finish,finish);
        day_write(day_site+4,jump);
        day_write(day_site,call);
    } else {
        if (W((void *)day_site,0) != call || W((void *)day_site,4) != jump ||
            W((void *)day_finish,0) != finish) return;
        day_write(day_site,day_old_call);
        day_write(day_site+4,0x2c030000);
        day_write(day_finish,day_old_finish);
    }
    day_patch_active = enable;
}
