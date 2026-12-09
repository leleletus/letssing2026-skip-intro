#include "lib.hpp"

/*
 * Static hooks: the build for hosts whose code cannot be written once it is loaded (peanuts-native on Android, which
 * rewrites main and keeps it read-only). build.sh --static links exl_static.s (made by tools/static_hooks.py) into this
 * module and writes an exefs patch for main: each hooked function's first instruction becomes a branch to its
 * Callback here, at the distance the console's loader puts between main and subsdk9. The trampoline of each hook
 * (its Orig) runs that instruction and jumps back to the function's second one through the main module's base, which
 * a relocation in exl_static.s gives (the host's loader aims it at main, peanuts' xmod ptr rows).
 * Here: the lookup of each hook's trampoline.
 */
#ifdef EXL_STATIC_HOOKS

#include <cstdio>

extern "C" {
    struct ExlStaticHook { u64 offset; u64 trampoline; };
    extern const ExlStaticHook exl_static_hooks[];
    extern const u64 exl_static_hook_count;
    extern const uintptr_t exl_static_main_ptr;

    uintptr_t exl_static_main_base() { return exl_static_main_ptr; }

    uintptr_t exl_static_hook(uintptr_t offset, uintptr_t callback) {
        // No look at main's code to check the branch: a host may keep the game's code execute-only (peanuts-native on
        // Android: reading it stopped the game before it started, 2026-12-09). The build checked the bytes instead
        (void)callback;
        for (u64 i = 0; i < exl_static_hook_count; i++) {
            if (exl_static_hooks[i].offset == offset) return exl_static_hooks[i].trampoline;
        }
        EXL_ABORT("static hook without trampoline");
    }
}

#endif
