#pragma once

#include "lib.hpp"

/*
 * Friends in the room as players of this game (v9). Each friend singing in another house gets a "virtual phone":
 * the mod connects to the game's own phone-microphone server (inside this console, see companion.hpp) as one more
 * phone. In the player selection the friends join by themselves after 10 s
 * without a popup (the people at home sing first), or at once with ZL+ZR or "Sumar amigos" in the app: each virtual phone sings
 * a short note and takes the next free player, and the host accepts the avatar with A. During the song the mod writes
 * the friend's live score (sent by their console through the room server) into that player, so the bars, the results
 * screen and the medal show it as if they were singing here. The virtual phones never sing during a song.
 * v10: the friend's voice too. Each console sends the analysis of its first player's voice (pitch, energy, quality,
 * about 10 times a second, through the room server); here it goes straight into the game's analysis of that friend's
 * player half a second later (their microphone delay), so the piano roll draws their line, their notes light up and,
 * in Feat, their parts fill the team's gauge. In Classic the score stays the one their console reports.
 * Feat (one team of 2 to 4 that share the parts): every console takes the players in the same order, the room's host
 * first, so that each person sings the same parts in every house.
 */
namespace remote {
    constexpr int MAX = 3;

    struct Friend {
        char id[16];
        char name[32];
        bool before;      // comes before this console in the room's order (the host first): in Feat it joins first
    };

    void SetFriends(const Friend *list, int count);   // room thread: the other games in the room
    void SetScore(const char *id, float pct);         // room thread: that friend's best player, 0-100
    void SongAlive();                                 // a held song (its Update does not run): still in a song
    void SongStarting();                              // the song begins: unassigned friends stop singing to join
    void ResetScores();                               // a new song: the friends start again from 0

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

    void AddTone(const char *id, const char *v);     // room thread: a friend's voice, "t,hz,e,q;..." (see tone in the server)
    void Voice(void *controller, float *hz);         // main thread, PlayerController.ComputeVoiceMidiPitch: keeps this
                                                      // console's first player's voice; gives a friend's player theirs
    bool FriendOffset(void *player, float *offset);  // Player.get_MicrophoneOffset: a friend's player is half a second late
    int TakeTone(char *out, size_t size);             // main thread: this console's voice since the last call, "t,hz,e,q;..."
}
