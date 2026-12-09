#pragma once

#include "lib.hpp"

/*
 * Duo mode (v8): several players, each with their own copy of the game, sing the same song at the same time through a room
 * server (letssing-port/room/lsroom_server.py). Rooms have a code (K7P2): the phone app creates or joins one and passes
 * it to its own console over the home network (UDP 47810, "LSLINK1"), so nothing is typed on the console. Optional
 * fixed room in sd:/letssing/duo.ini:
 *     server=192.168.1.10      (an IP; the app resolves names for the console)
 *     port=47900
 *     name=Ana
 *     code=FAMILIA             (or group=, as in v7)
 *     platform=switch          (what the app shows: switch, pc, android)
 * The room's host chooses the song: the one their game opens. Whoever opens the same song joins; another song sings alone.
 * Each game holds the start of the song (player selection done) until the room gives the start: the host from the app or
 * with ZL+ZR, or the room when everyone is ready. ZL+ZR as a guest sings alone. Scores go to the room every second.
 * Without a room nothing changes.
 */
namespace duo {
    using StartSongFn = void (*)(void *self, void *method);

    void Install();                 // once the game's network is up (never from exl_main)
    bool HoldStart(void *ingame);   // from StartSong: true = do not start yet
    void Frame(void *ingame, StartSongFn start_song, u64 buttons);   // every frame of a song mode
    bool Held(void *ingame);        // its start is held for the room: the game's own Update must not run
    float CatchUp(void *ingame, float limit);   // after the game's Update: a song time (< limit) to jump to, or -1
}
