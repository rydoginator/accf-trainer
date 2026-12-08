/* Skip only the native day-change announcement, not the day-change itself.
 * The growup actor still waits for the native fade, requests the normal
 * return scene, clears the day-warp flag and releases its hold on deletion. */
static int skip_6am_sequence, day_patch_active;

static void day_transition_tick(void) {
    int enable = skip_6am_sequence && local_session();
    if (!enable && !day_patch_active) {
        return;
    }
    u32 size, base = trainer_rel_section_info(17, 1, 0x40, 1, &size);
    if (!base) {
        day_patch_active = 0;
        return;
    }
    /* daGrowupMsg_c::execute: WAIT_FADE, immediately before attaching
     * the message. Ignore relocated operands and the reversible patch word. */
    static const RFInstructionPattern wait[] = {
        {0x2c1c0000, 0xffffffff}, {0x40820000, 0xffff0003},
        {0x3c600000, 0xffff0000}, {0, 0},
        {0x83830000, 0xffff0000}, {0x7fe4fb78, 0xffffffff},
        {0x41820008, 0xffffffff}, {0x389f0064, 0xffffffff},
        {0x7f83e378, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x387f0064, 0xffffffff}, {0x389d0020, 0xffffffff},
        {0x48000001, 0xfc000003}, {0x387f0064, 0xffffffff},
        {0x38800001, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x7f83e378, 0xffffffff}, {0x38800000, 0xffffffff},
        {0x48000001, 0xfc000003}, {0x38000001, 0xffffffff},
        {0x901f00c8, 0xffffffff}, {0x48000000, 0xfc000003},
    };
    /* STEP_SHOW completion: select town/city exit, request it, call
     * offDayChangeWarp, and store STEP_DONE. Preserve all of that code. */
    static const RFInstructionPattern finish[] = {
        {0x48000001, 0xfc000003}, {0x5463063e, 0xffffffff},
        {0x48000001, 0xfc000003}, {0x2c030000, 0xffffffff},
        {0x4182001c, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x38800001, 0xffffffff}, {0x38a00000, 0xffffffff},
        {0x38c00000, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x48000018, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x38800000, 0xffffffff}, {0x38a00000, 0xffffffff},
        {0x38c00000, 0xffffffff}, {0x48000001, 0xfc000003},
        {0x48000001, 0xfc000003}, {0x38000003, 0xffffffff},
        {0x901f00c8, 0xffffffff},
    };
    RFExecutableSection code = {(const volatile u8 *)base, base, size, 1, RF_SECTION_REL};
    RFSignatureAlternative wa = {wait, sizeof(wait) / sizeof(*wait), 0, 0};
    RFSignatureAlternative fa = {finish, sizeof(finish) / sizeof(*finish), 0, 0};
    RFSignature ws = {17, &wa, 1, 0}, fs = {17, &fa, 1, 0};
    RFResolveResult w, f;
    if (!rf_resolve_section(&code, &ws, &w) || !rf_resolve_section(&code, &fs, &f)) {
        return;
    }
    u32 site = w.address + 12;
    /* Both native paths must join the same epilogue. This prevents matching
     * similar instructions in unrelated functions or incompatible layouts. */
    u32 fade_branch = w.address + 4;
    u32 fade_exit = fade_branch + (s16)(W((void *)fade_branch, 0) & 0xfffc);
    if (f.address <= site || f.address - site > 0x200 || fade_exit != f.address + sizeof(finish) / sizeof(*finish) * 4) {
        return;
    }
    u32 original = 0x2c1f0000;
    u32 branch = 0x48000000 | (f.address - site);
    volatile u32 *instruction = (volatile u32 *)site;
    if (*instruction != original && *instruction != branch) {
        return; /* Unknown instruction: do not overwrite another patch. */
    }
    u32 desired = enable ? branch : original;
    if (*instruction != desired) {
        *instruction = desired;
        FN(TR_DCFlushRange, void (*)(void *, u32))((void *)site, 4);
        FN(TR_ICInvalidateRange, void (*)(void *, u32))((void *)site, 4);
    }
    day_patch_active = enable;
}
