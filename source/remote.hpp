#pragma once

#include "lib.hpp"

/*
 * Friends in the room as players of this game (v9). Each friend singing in another house gets a "virtual phone":
 * the mod connects to the game's own phone-microphone server (inside this console, see companion.hpp) as one more
 * phone. In the player selection the friends join by themselves after 5 s
 * without a popup (the people at home sing first), or at once with ZL+ZR or "Sumar amigos" in the app: each virtual phone sings
 * a short note and takes the next free player, and the host accepts the avatar with A. During the song the mod writes
 * the friend's live score (sent by their console through the room server) into that player, so the bars, the results
 * screen and the medal show it as if they were singing here. The virtual phones never sing during a song.
 */
namespace remote {
    constexpr int MAX = 3;

    struct Friend {
        char id[16];
        char name[32];
    };

    void SetFriends(const Friend *list, int count);   // room thread: the other games in the room
    void SetScore(const char *id, float pct);         // room thread: that friend's best player, 0-100

    void RequestJoin();                               // any thread: the friends take the next free players
    void PlayerSelectionFrame(u64 buttons, bool classic);   // main thread, every frame of the player selection
    void ApplyScores(void *ingame, bool classic);     // main thread, every frame of a song
    void BeforeCompile(void *stats);                  // PlayerStats.CompileData: the friend's final score
    void OnTeamInit(void *team);                      // TeamStats.TeamInit: the teams of this song
    void BeforeTeamCompile(void *team);               // TeamStats.CompileData: what the results screen shows
    bool IsFriendPlayer(int index);                   // a player slot (0-3) that belongs to a friend
    int Count();                                      // friends with a virtual phone
    int Joined();                                     // friends already assigned to a player
    bool InPlayerSelection();                         // the game shows the player selection now
}
