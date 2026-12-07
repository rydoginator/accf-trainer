/* Runs before the SDK clears registers and initializes its stack.  The disc
 * loader has already copied the DOL sections into MEM1 at this point. */
typedef struct {
    u32 start, words, exact_operands, digest;
} BootCheck;

typedef struct {
    u32 start, words, window, index, digest;
    u32 original, callee, replacement, link, entry;
} BootHook;

extern char __arena_guard[];
#include "bootstrap_data.h"

static u32 boot_normalize(u32 word) {
    u32 op = word >> 26, base = (word >> 16) & 31;
    if (op == 18) {
        return word & 0xfc000003;
    }
    if (op == 16) {
        return word & 0xffff0003;
    }
    if (op == 15 && base == 0 && (u16)word >= 0x8000 && (u16)word <= 0x9400) {
        return word & 0xffff0000;
    }
    if (op == 14 || op == 24 || op == 25 || (op >= 32 && op <= 55 && base != 0 && base != 1)) {
        return word & 0xffff0000;
    }
    return word;
}

static u32 boot_digest(const volatile u32 *code, u32 words, u32 exact_operands) {
    u32 digest = 2166136261u;
    for (u32 i = 0; i < words; i++) {
        u32 word = code[i];
        if (exact_operands == 2) {
            u32 op = word >> 26, base = (word >> 16) & 31;
            if (op < 32 || op > 55 || base == 0 || base == 1 || base == 2 || base == 13) {
                continue;
            }
        } else if (!exact_operands) {
            word = boot_normalize(word);
        } else if (word >> 26 == 18) {
            word &= 0xfc000003;
        }
        digest = (digest ^ word) * 16777619u;
    }
    return digest;
}

static int calls(u32 site, u32 target) {
    u32 word = *(volatile u32 *)site;
    return word == (0x48000001u | ((target - site) & 0x03fffffc));
}

static u32 boot_site(const BootHook *hook, u32 sda) {
    u32 match = 0;
    if (hook->window > hook->words) {
        return 0;
    }
    for (u32 i = 0; i <= hook->words - hook->window; i++) {
        u32 start = hook->start + i * 4, site = start + hook->index * 4;
        if (hook->entry && site != hook->start) {
            continue;
        }
        u32 word = *(volatile u32 *)site;
        if (hook->callee) {
            if (!calls(site, hook->callee)) {
                continue;
            }
        } else if (hook->start == TR_HOOK_WEATHER_GET_0) {
            if ((word >> 16) != 0x806d || sda + (s16)word != TR_lbl_8074EBFC) {
                continue;
            }
        } else if (word != hook->original) {
            continue;
        }
        if (boot_digest((const volatile u32 *)start, hook->window, 0) != hook->digest) {
            continue;
        }
        if (match) {
            return 0;
        }
        match = site;
    }
    return match;
}

__attribute__((used, noinline)) static void trainer_boot_check(void) {
    enum { count = sizeof(boot_hooks) / sizeof(*boot_hooks) };
    u32 sites[count], branches[count], sda = 0;
    if (!calls(TR_ORIGINAL_ENTRY, TR_INIT_REGISTERS)) {
        return;
    }
    /* Locate all three lis/ori pairs in the SDK routine. r1 supplies the
     * stack bound and r13 identifies the native weather getter's operand. */
    const volatile u32 *setup = (const volatile u32 *)TR_INIT_REGISTERS;
    for (unsigned i = 0; i + 6 <= TR_INIT_WORDS; i++) {
        if ((setup[i] >> 16) != 0x3c20 || (setup[i + 1] >> 16) != 0x6021 ||
            (setup[i + 2] >> 16) != 0x3c40 || (setup[i + 3] >> 16) != 0x6042 ||
            (setup[i + 4] >> 16) != 0x3da0 || (setup[i + 5] >> 16) != 0x61ad) {
            continue;
        }
        if (sda || ((setup[i] << 16) | (u16)setup[i + 1]) != TR_NATIVE_STACK) {
            return;
        }
        sda = (setup[i + 4] << 16) | (u16)setup[i + 5];
    }
    if (!sda) {
        return;
    }
    for (unsigned i = 0; i < sizeof(boot_checks) / sizeof(*boot_checks); i++) {
        const BootCheck *check = &boot_checks[i];
        if (boot_digest((const volatile u32 *)check->start, check->words, check->exact_operands) !=
            check->digest) {
            return;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        const BootHook *hook = &boot_hooks[i];
        u32 site = boot_site(hook, sda);
        if (!site) {
            return;
        }
        for (unsigned j = 0; j < i; j++) {
            if (sites[j] == site) {
                return;
            }
        }
        int delta = (int)(hook->replacement - site);
        if ((delta & 3) || delta < -0x2000000 || delta >= 0x2000000) {
            return;
        }
        sites[i] = site;
        branches[i] = 0x48000000u | ((u32)delta & 0x03fffffc) | hook->link;
    }
    /* All checks finish before the first native write. The CPU will fetch
     * these instructions from its separate instruction cache during startup. */
    for (unsigned i = 0; i < count; i++) {
        *(volatile u32 *)sites[i] = branches[i];
        __asm__ volatile("dcbst 0,%0; sync; icbi 0,%0" ::"r"(sites[i]) : "memory");
    }
    __asm__ volatile("sync; isync" ::: "memory");
}

__asm__(".pushsection .bss\n.balign 32\n.space 4096\nboot_stack_end:\n.popsection\n"
        ".text\n.globl trainer_boot\ntrainer_boot:\n"
        "lis 1,boot_stack_end@ha\naddi 1,1,boot_stack_end@l\nstwu 1,-32(1)\n"
        "bl trainer_boot_check\nlis 12," TR_STRING(TR_ENTRY_HI) "\nori 12,12," TR_STRING(
            TR_ENTRY_LO) "\nmtctr 12\nbctr\n");
