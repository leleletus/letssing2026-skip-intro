#pragma once

#include "lib.hpp"

/* The game's own phone microphone ("companion"): the pairing code comes from the mod instead of the official server,
   so any phone app speaking the game's protocol (LiteNetLib 0.9.5, see letssing-port/docs/05_COMPANION_RE.md) can
   connect as a real in-game microphone. */
namespace companion {
    void Install();                               // hooks only (from exl_main)
    bool Info(char *code, size_t size, int *port, bool asked = false);   // the code on screen and the game's UDP port
                                                  // (asked: a phone looks for it, so an expired one is made again)
}
