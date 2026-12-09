/* DOL signatures verified against USA Rev 0 and PAL Rev 0. */
enum StartupNative { SN_FAAttach, SN_FADetach, SN_FAMount, SN_FAUnmount, SN_pf2_fopen, SN_pf2_fread, SN_pf2_fwrite, SN_pf2_fclose, SN_NANDGetHomeDir, SN_NANDCreate, SN_NANDOpen, SN_NANDRead, SN_NANDWrite, SN_NANDClose, SN_fgMngProc_updateFrame__Fv, SN_fgMngProc_procDayChange__Fi, SN_offDayChangeWarp__5dDemoFv, SN_isIdle__11dScreenshotFv, SN_canStartDemo__10dPlayerMgrFv, SN_COUNT };
typedef struct { int offset; u32 count; const RFInstructionPattern *pattern; } StartupPattern;
static const RFInstructionPattern sn_FAAttach_0[] = {
    {0x9421ff80u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x28030004u, 0xffffffffu},
    {0x90010084u, 0xffffffffu},
    {0x93e1007cu, 0xffffffffu},
    {0x7cdf3378u, 0xffffffffu},
    {0x93c10078u, 0xffffffffu},
    {0x7cbe2b78u, 0xffffffffu}
};
static const RFInstructionPattern sn_FADetach_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x3ca00000u, 0xffff0000u},
    {0x3c800000u, 0xffff0000u},
    {0x90010014u, 0xffffffffu},
    {0x7c630774u, 0xffffffffu},
    {0x38030000u, 0xffff0000u},
    {0x38a50000u, 0xffff0000u}
};
static const RFInstructionPattern sn_FAMount_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x7c630774u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x7c0300d0u, 0xffffffffu},
    {0x7c001b78u, 0xffffffffu},
    {0x7c03fe70u, 0xffffffffu}
};
static const RFInstructionPattern sn_FAUnmount_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x7c630774u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x2c03ffffu, 0xffffffffu},
    {0x40820000u, 0xffff0003u},
    {0x3860ffffu, 0xffffffffu}
};
static const RFInstructionPattern sn_pf2_fopen_0[] = {
    {0x2c030000u, 0xffffffffu},
    {0x7c7f1b78u, 0xffffffffu},
    {0x40820000u, 0xffff0003u},
    {0x3c800000u, 0xffff0000u},
    {0x3800000au, 0xffffffffu},
    {0x38840000u, 0xffff0000u},
    {0x38600000u, 0xffffffffu},
    {0x90040040u, 0xffffffffu},
    {0x48000000u, 0xfc000003u},
    {0x7fc4f378u, 0xffffffffu},
    {0x38610010u, 0xffffffffu},
    {0x38a00001u, 0xffffffffu}
};
static const RFInstructionPattern sn_pf2_fread_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x38e10008u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x80010014u, 0xffffffffu},
    {0x80610008u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x48000001u, 0xfc000003u},
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x48000001u, 0xfc000003u}
};
static const RFInstructionPattern sn_pf2_fwrite_0[] = {
    {0x7c0803a6u, 0xffffffffu},
    {0x38210020u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x48000001u, 0xfc000003u},
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x38e10008u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x80010014u, 0xffffffffu},
    {0x80610008u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu}
};
static const RFInstructionPattern sn_pf2_fclose_0[] = {
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x48000001u, 0xfc000003u},
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421ffd0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x38a00001u, 0xffffffffu}
};
static const RFInstructionPattern sn_NANDGetHomeDir_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x800d0000u, 0xffff0000u},
    {0x2c000002u, 0xffffffffu},
    {0x40820000u, 0xffff0003u},
    {0x38000001u, 0xffffffffu},
    {0x48000008u, 0xffffffffu}
};
static const RFInstructionPattern sn_NANDCreate_0[] = {
    {0x7cbf2b78u, 0xffffffffu},
    {0x93c10018u, 0xffffffffu},
    {0x7c9e2378u, 0xffffffffu},
    {0x93a10014u, 0xffffffffu},
    {0x7c7d1b78u, 0xffffffffu},
    {0x48002a0du, 0xffffffffu},
    {0x2c030000u, 0xffffffffu},
    {0x41820000u, 0xffff0003u}
};
static const RFInstructionPattern sn_NANDOpen_0[] = {
    {0x7cbf2b78u, 0xffffffffu},
    {0x93c10018u, 0xffffffffu},
    {0x7c9e2378u, 0xffffffffu},
    {0x93a10014u, 0xffffffffu},
    {0x7c7d1b78u, 0xffffffffu},
    {0x48001831u, 0xffffffffu},
    {0x2c030000u, 0xffffffffu},
    {0x40820000u, 0xffff0003u}
};
static const RFInstructionPattern sn_NANDRead_0[] = {
    {0x7cbf2b78u, 0xffffffffu},
    {0x93c10018u, 0xffffffffu},
    {0x7c9e2378u, 0xffffffffu},
    {0x93a10014u, 0xffffffffu},
    {0x7c7d1b78u, 0xffffffffu},
    {0x480026a5u, 0xffffffffu},
    {0x2c030000u, 0xffffffffu},
    {0x41820000u, 0xffff0003u}
};
static const RFInstructionPattern sn_NANDWrite_0[] = {
    {0x7cbf2b78u, 0xffffffffu},
    {0x93c10018u, 0xffffffffu},
    {0x7c9e2378u, 0xffffffffu},
    {0x93a10014u, 0xffffffffu},
    {0x7c7d1b78u, 0xffffffffu},
    {0x480025c5u, 0xffffffffu},
    {0x2c030000u, 0xffffffffu},
    {0x41820000u, 0xffff0003u}
};
static const RFInstructionPattern sn_NANDClose_0[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x93e1000cu, 0xffffffffu},
    {0x7c7f1b78u, 0xffffffffu},
    {0x480015c1u, 0xffffffffu},
    {0x2c030000u, 0xffffffffu},
    {0x40820000u, 0xffff0003u}
};
static const RFInstructionPattern sn_fgMngProc_updateFrame__Fv_0[] = {
    {0x9421ffc0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010044u, 0xffffffffu},
    {0x93e1003cu, 0xffffffffu},
    {0x880d0000u, 0xffff0000u},
    {0x28000001u, 0xffffffffu},
    {0x41820000u, 0xffff0003u},
    {0x48000001u, 0xfc000003u}
};
static const RFInstructionPattern sn_fgMngProc_procDayChange__Fi_0[] = {
    {0x9421fee0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010124u, 0xffffffffu},
    {0x39610120u, 0xffffffffu},
    {0x48000001u, 0xfc000003u},
    {0x7c7e1b78u, 0xffffffffu},
    {0x38610010u, 0xffffffffu},
    {0x3880009du, 0xffffffffu}
};
static const RFInstructionPattern sn_offDayChangeWarp__5dDemoFv_0[] = {
    {0x38600002u, 0xffffffffu},
    {0x48000000u, 0xfc000003u},
    {0x38600008u, 0xffffffffu},
    {0x48000000u, 0xfc000003u},
    {0x38600008u, 0xffffffffu},
    {0x48000000u, 0xfc000003u},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu}
};
static const RFInstructionPattern sn_isIdle__11dScreenshotFv_0[] = {
    {0x800d0000u, 0xffff0000u},
    {0x38600000u, 0xffffffffu},
    {0x2c000000u, 0xffffffffu},
    {0x4c820020u, 0xffffffffu},
    {0x800d0000u, 0xffff0000u},
    {0x2c000000u, 0xffffffffu},
    {0x4c820020u, 0xffffffffu},
    {0x38600001u, 0xffffffffu}
};
static const RFInstructionPattern sn_canStartDemo__10dPlayerMgrFv_0[] = {
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x3c600000u, 0xffff0000u},
    {0x38630000u, 0xffff0000u},
    {0x90010014u, 0xffffffffu},
    {0x3c630002u, 0xffffffffu},
    {0x880394a9u, 0xffffffffu},
    {0x2c000000u, 0xffffffffu}
};
/* Korean SDK wrappers have alignment padding between functions; match the
 * complete revision-specific wrappers including relative call displacement. */
static const RFInstructionPattern sn_pf2_fread_1[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x38e10008u, 0xffffffffu},
    {0x4bff60c1u, 0xffffffffu},
    {0x80010014u, 0xffffffffu},
    {0x80610008u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
};
static const RFInstructionPattern sn_pf2_fwrite_1[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x38e10008u, 0xffffffffu},
    {0x4bff5fd1u, 0xffffffffu},
    {0x80010014u, 0xffffffffu},
    {0x80610008u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
};
static const RFInstructionPattern sn_pf2_fclose_1[] = {
    {0x9421fff0u, 0xffffffffu},
    {0x7c0802a6u, 0xffffffffu},
    {0x90010014u, 0xffffffffu},
    {0x4bff6055u, 0xffffffffu},
    {0x4bfff8b1u, 0xffffffffu},
    {0x80010014u, 0xffffffffu},
    {0x7c0803a6u, 0xffffffffu},
    {0x38210010u, 0xffffffffu},
    {0x4e800020u, 0xffffffffu},
};
static const StartupPattern startup_patterns[SN_COUNT][2] = {
    {{0, sizeof(sn_FAAttach_0)/sizeof(*sn_FAAttach_0), sn_FAAttach_0}, {0,0,0}},
    {{0, sizeof(sn_FADetach_0)/sizeof(*sn_FADetach_0), sn_FADetach_0}, {0,0,0}},
    {{0, sizeof(sn_FAMount_0)/sizeof(*sn_FAMount_0), sn_FAMount_0}, {0,0,0}},
    {{0, sizeof(sn_FAUnmount_0)/sizeof(*sn_FAUnmount_0), sn_FAUnmount_0}, {0,0,0}},
    {{-32, sizeof(sn_pf2_fopen_0)/sizeof(*sn_pf2_fopen_0), sn_pf2_fopen_0}, {0,0,0}},
    {{0, sizeof(sn_pf2_fread_0)/sizeof(*sn_pf2_fread_0), sn_pf2_fread_0}, {0, sizeof(sn_pf2_fread_1)/sizeof(*sn_pf2_fread_1), sn_pf2_fread_1}},
    {{48, sizeof(sn_pf2_fwrite_0)/sizeof(*sn_pf2_fwrite_0), sn_pf2_fwrite_0}, {0, sizeof(sn_pf2_fwrite_1)/sizeof(*sn_pf2_fwrite_1), sn_pf2_fwrite_1}},
    {{16, sizeof(sn_pf2_fclose_0)/sizeof(*sn_pf2_fclose_0), sn_pf2_fclose_0}, {0, sizeof(sn_pf2_fclose_1)/sizeof(*sn_pf2_fclose_1), sn_pf2_fclose_1}},
    {{0, sizeof(sn_NANDGetHomeDir_0)/sizeof(*sn_NANDGetHomeDir_0), sn_NANDGetHomeDir_0}, {0,0,0}},
    {{-16, sizeof(sn_NANDCreate_0)/sizeof(*sn_NANDCreate_0), sn_NANDCreate_0}, {0,0,0}},
    {{-16, sizeof(sn_NANDOpen_0)/sizeof(*sn_NANDOpen_0), sn_NANDOpen_0}, {0,0,0}},
    {{-16, sizeof(sn_NANDRead_0)/sizeof(*sn_NANDRead_0), sn_NANDRead_0}, {0,0,0}},
    {{-16, sizeof(sn_NANDWrite_0)/sizeof(*sn_NANDWrite_0), sn_NANDWrite_0}, {0,0,0}},
    {{0, sizeof(sn_NANDClose_0)/sizeof(*sn_NANDClose_0), sn_NANDClose_0}, {0,0,0}},
    {{0, sizeof(sn_fgMngProc_updateFrame__Fv_0)/sizeof(*sn_fgMngProc_updateFrame__Fv_0), sn_fgMngProc_updateFrame__Fv_0}, {0,0,0}},
    {{0, sizeof(sn_fgMngProc_procDayChange__Fi_0)/sizeof(*sn_fgMngProc_procDayChange__Fi_0), sn_fgMngProc_procDayChange__Fi_0}, {0,0,0}},
    {{0, sizeof(sn_offDayChangeWarp__5dDemoFv_0)/sizeof(*sn_offDayChangeWarp__5dDemoFv_0), sn_offDayChangeWarp__5dDemoFv_0}, {0,0,0}},
    {{0, sizeof(sn_isIdle__11dScreenshotFv_0)/sizeof(*sn_isIdle__11dScreenshotFv_0), sn_isIdle__11dScreenshotFv_0}, {0,0,0}},
    {{16, sizeof(sn_canStartDemo__10dPlayerMgrFv_0)/sizeof(*sn_canStartDemo__10dPlayerMgrFv_0), sn_canStartDemo__10dPlayerMgrFv_0}, {0,0,0}},
};
