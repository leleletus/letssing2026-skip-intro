#include "lib.hpp"

/*
 * Static hooks: the build for hosts whose code cannot be written once it is loaded (peanuts-native on Android, which
 * rewrites main and keeps it read-only). build.sh --static links exl_static.s (made by tools/static_hooks.py) into this
 * module and writes an exefs patch for main: each hooked function's first instruction becomes a branch to its
 * Callback here, at the distance the console's loader puts between main and subsdk9. The trampoline of each hook
 * (its Orig) runs that instruction and jumps back to the function's second one through the main module's base, which
 * a relocation in exl_static.s gives (the host's loader aims it at main, peanuts' xmod ptr rows).
 * Here: the lookup of each hook's trampoline, and a check that main really branches to the hook (else the hook does
 * nothing and the log says why; the game runs as it is).
 */
#ifdef EXL_STATIC_HOOKS

#include <cstdio>

extern "C" {
    struct ExlStaticHook { u64 offset; u64 trampoline; };
    extern const ExlStaticHook exl_static_hooks[];
    extern const u64 exl_static_hook_count;
    extern const uintptr_t exl_static_main_ptr;

    uintptr_t exl_static_main_base() { return exl_static_main_ptr; }

    static void StaticLog(const char *fmt, unsigned long a, unsigned long b, unsigned long c) {
        char line[160];
        int n = snprintf(line, sizeof line, fmt, a, b, c);
        if (n > 0) svcOutputDebugString(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
    }

    uintptr_t exl_static_hook(uintptr_t offset, uintptr_t callback) {
        const uintptr_t base = exl_static_main_base();
        for (u64 i = 0; i < exl_static_hook_count; i++) {
            if (exl_static_hooks[i].offset != offset) continue;
            const u32 insn = *reinterpret_cast<const u32 *>(base + offset);
            if ((insn & 0xFC000000u) != 0x14000000u) {
                StaticLog("[static] main+0x%lx: no branch there (0x%08lx): exefs patch missing, hook off (base 0x%lx)",
                          offset, insn, base);
            } else {
                s64 imm = static_cast<s64>(static_cast<s32>(insn << 6) >> 6) * 4;
                uintptr_t to = base + offset + imm;
                if (to != callback)
                    StaticLog("[static] main+0x%lx branches to 0x%lx, not to the hook 0x%lx: hook off",
                              offset, to, callback);
            }
            return exl_static_hooks[i].trampoline;
        }
        EXL_ABORT("static hook without trampoline");
    }
}

#endif
