#ifndef ACCF_NATIVE_LOADING_H
#define ACCF_NATIVE_LOADING_H

#include "signature_resolver.h"

/* dBlackWait::BlackWait_c, using its original four boot-loaded textures.
 * Unique masked signatures, checked against USA/PAL Rev 0. The bounded
 * text range also contains this module in every known disc layout. */
static u32 black_wait_get, black_wait_draw;
static int black_wait_resolved;
static unsigned black_wait_ticks;

static void native_loading_reset(void) {
    black_wait_ticks = 0;
}

static void native_loading_draw(void) {
    if (!black_wait_resolved) {
        static const RFInstructionPattern get_pattern[] = {
            {0x806d0000u, 0xffff0000u}, {0x4e800020u, 0xffffffffu},
            {0x9421ffd0u, 0xffffffffu}, {0x7c0802a6u, 0xffffffffu},
            {0x90010034u, 0xffffffffu}, {0x39610030u, 0xffffffffu},
            {0x48000001u, 0xfc000003u}, {0x3fc00000u, 0xffff0000u},
        };
        static const RFInstructionPattern draw_pattern[] = {
            {0x9421ff20u, 0xffffffffu}, {0x7c0802a6u, 0xffffffffu},
            {0x900100e4u, 0xffffffffu}, {0x93e100dcu, 0xffffffffu},
            {0x7c7f1b78u, 0xffffffffu}, {0x8003006cu, 0xffffffffu},
            {0x2c000000u, 0xffffffffu}, {0x41800000u, 0xffff0003u},
        };
        static const RFSignatureAlternative get_alt = {
            get_pattern, sizeof(get_pattern) / sizeof(*get_pattern), 0, 0,
        };
        static const RFSignatureAlternative draw_alt = {
            draw_pattern, sizeof(draw_pattern) / sizeof(*draw_pattern), 0, 0,
        };
        static const RFSignature get_sig = {0x425701, &get_alt, 1, 0};
        static const RFSignature draw_sig = {0x425702, &draw_alt, 1, 0};
        const RFExecutableSection code = {
            (const volatile u8 *)0x80078000u, 0x80078000u, 0x10000u, 0, RF_SECTION_DOL,
        };
        RFResolveResult get_match, draw_match;
        if (rf_resolve_section(&code, &get_sig, &get_match) &&
            rf_resolve_section(&code, &draw_sig, &draw_match)) {
            black_wait_get = get_match.address;
            black_wait_draw = draw_match.address;
        }
        black_wait_resolved = 1;
    }
    if (!black_wait_get || !black_wait_draw) return;
    u8 *wait = FN(black_wait_get, u8 *(*)(void))();
    if (!ptr(wait, 0x78) || W(wait, 0x64) < 1 || W(wait, 0x64) > 2) return;
    for (unsigned i = 0; i < 4; ++i) {
        if (!ptr((void *)W(wait, 0x54 + i * 4), 4)) return;
    }
    /* Keep the native state machine and scene fader untouched. Only borrow
     * the frame/hide fields for one draw, then restore them immediately.
     * dSys draws the normal waiting icon after the HBM hook, so let it do
     * that itself if it is already visible. */
    u32 frame = W(wait, 0x6c);
    u8 hide = B(wait, 0x74);
    unsigned icon = (black_wait_ticks / 45u) & 3u;
    black_wait_ticks = (black_wait_ticks + 1u) % 180u;
    if (frame < 4 && !hide) return;
    W(wait, 0x6c) = icon;
    B(wait, 0x74) = 0;
    FN(black_wait_draw, void (*)(void *))(wait);
    B(wait, 0x74) = hide;
    W(wait, 0x6c) = frame;
}

#endif
