#include "signature_resolver.h"

static u32 trainer_rel_section_info(u32 id, u32 section, u32 minimum_size, int executable, u32 *size_out);

enum { ROVER_MODULE = 24, REL_CODE_SECTION = 1, RESIDENT_LOAD_MODE = 4 };

typedef struct {
    void *context;
    void (*reset)(void *);
    int (*process)(void *, int);
} ResidentLoad;

static int resolve_resident_load(ResidentLoad *load) {
    /* Rover's adjacent initGrowth and executeGrowth methods refer to the
     * same dSvProc instance. Follow their relocated reset and process branches. */
    static const RFInstructionPattern rover_growth[] = {
        {0x3c600000, 0xffff0000}, /* lis r3, sProc@ha */
        {0x38630000, 0xffff0000}, /* addi r3, r3, sProc@l */
        {0x48000000, 0xfc000003}, /* b reset */
        {0x9421ffb0, 0xffffffff},
        {0x7c0802a6, 0xffffffff},
        {0x3c800000, 0xffff0000}, /* lis r4, sProc@ha */
        {0x90010054, 0xffffffff},
        {0x93e1004c, 0xffffffff},
        {0x7c7f1b78, 0xffffffff},
        {0x38640000, 0xffff0000}, /* addi r3, r4, sProc@l */
        {0x38800000 | RESIDENT_LOAD_MODE, 0xffffffff},
        {0x93c10048, 0xffffffff},
        {0x93a10044, 0xffffffff},
        {0x48000001, 0xfc000003}, /* bl process */
        {0x2c030000, 0xffffffff},
        {0x41820000, 0xffff0003},
    };
    static const RFSignatureAlternative alternative = {
        rover_growth, sizeof(rover_growth) / sizeof(*rover_growth), 0, 0,
    };
    static const RFSignature signature = {1, &alternative, 1, 0};
    u32 size;
    u32 base = trainer_rel_section_info(ROVER_MODULE, REL_CODE_SECTION, alternative.instruction_count * sizeof(u32),
                                        1, &size);
    if (!base) {
        return 0;
    }
    RFExecutableSection code = {(const volatile u8 *)base, base, size, 0, RF_SECTION_REL};
    RFResolveResult match;
    if (!rf_resolve_section(&code, &signature, &match)) {
        return 0;
    }

    const volatile u32 *growth = (const volatile u32 *)match.address;
    u32 context, reset, process;
    if (!rf_reconstruct_lis_pair(growth[0], growth[1], &context) ||
        (u16)growth[0] != (u16)growth[5] || (u16)growth[1] != (u16)growth[9] ||
        !ptr((void *)context, 8) ||
        !rf_branch_target((u32)&growth[2], growth[2], &reset) ||
        !rf_branch_target((u32)&growth[13], growth[13], &process)) {
        return 0;
    }

    /* Check the two DOL entries before invoking the relocated targets. */
    static const u32 reset_entry[] = {
        0x38800003, 0x38000000, 0x98830005, 0x98030004, 0x4e800020,
    };
    static const u32 process_entry[] = {
        0x9421fff0, 0x7c0802a6, 0x90010014, 0x93e1000c, 0x93c10008, 0x7c7e1b78,
    };
    if (!ptr((void *)reset, sizeof(reset_entry)) || !ptr((void *)process, sizeof(process_entry))) {
        return 0;
    }
    for (unsigned i = 0; i < sizeof(reset_entry) / sizeof(*reset_entry); i++) {
        if (((const volatile u32 *)reset)[i] != reset_entry[i]) {
            return 0;
        }
    }
    for (unsigned i = 0; i < sizeof(process_entry) / sizeof(*process_entry); i++) {
        if (((const volatile u32 *)process)[i] != process_entry[i]) {
            return 0;
        }
    }
    load->context = (void *)context;
    load->reset = FN(reset, void (*)(void *));
    load->process = FN(process, int (*)(void *, int));
    return 1;
}
