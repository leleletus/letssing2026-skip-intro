#include "lib.hpp"
#include "modlog.hpp"
#include "duo.hpp"
#include "companion.hpp"
#include "remote.hpp"
#include "lang.hpp"
#include <cstring>
#include <initializer_list>

/*
 * Let's Sing 2026 (base 0100EE4020D18000 + update v131072, build id 1C344DD17322D4FA3E8F50063340C7D0):
 * skip a long intro and the wait after the last note. In a normal game (InGameClassic) or a Feat game (InGameFeat);
 * never Fest/online or Career:
 *   - pressing ZR or ZL (SL/SR on a single Joy-Con) while more than 3.5 s are left before the first note jumps to 3 s
 *     before it;
 *   - holding one of them for 1.5 s after the last note jumps to 1 s before the end of the song: the game then ends
 *     the song itself (results and saved score as always).
 * The jumps use the game's own InGameSimple.SetTime, which moves the audio and the video; the lyrics follow the audio.
 * InGameFeat has no UpdateVx of its own (it runs InGameSimple's) and InGameClassic's does not call InGameSimple's,
 * so each one is hooked.
 *
 * Random song (v3): in the song list (KaraokeHub, SongsScreen), pressing ZL and ZR together starts a random song,
 * as if it had been chosen with A: the game goes on to the player selection with that song, and B comes back to
 * the list. Where the song comes from depends on the order of the list (v4): in Recommended, Language, Year, Theme
 * and Genre, from the row the cursor is in ("For you", "Top 10", "All songs", a language, a year...); in Title,
 * Artist and Favorites the rows are only letters, so from all the songs listed. Coming back with B, the game puts
 * the cursor on that song in the first row that has it, which may be another row ("All songs" when "For you" was
 * made again without it): while the cursor is still on the song the mod started, the next one comes from the row
 * that song was taken from. The mod does what
 * SongsScreen.UpdateVx does when a cover is validated: SuggestionsManager.CurrentSuggestions (the suggestion list the
 * song came from, or null), GameManager.CurrentGameSong = song, GameManager.GoTo("PlayerSelection4P"). Locked songs
 * and songs whose data is not on the console are never picked. The category is read when the first of the two
 * buttons goes down, before the game sees it, so whatever that button does alone in the list changes nothing.
 * Addresses are offsets in the main module (Il2CppDumper RVAs) and only valid for this build.
 */

namespace offsets {
    constexpr uintptr_t InGameClassic_UpdateVx = 0x47A2E50;   // public override void UpdateVx()
    constexpr uintptr_t InGameSimple_UpdateVx = 0x47A4700;    // the one InGameFeat runs; ends the song at songEnd
    constexpr uintptr_t InGameSimple_SetTime = 0x47A9C20;     // protected override void SetTime(float time), seconds
    constexpr uintptr_t InGameSimple_PauseVx = 0x47A9E00;     // public override void PauseVx(bool interactable): any pause
    constexpr uintptr_t InGameSimple_ResumeVx = 0x47A9D40;    // protected override void ResumeVx()
    constexpr uintptr_t MainPauseLayer_UpdateVx = 0x47AF560;  // the pause menu, every frame while it is open
    constexpr uintptr_t MainPauseLayer_OnResume = 0x47AF7C0;  // public void OnResume(): its "Resume" button
    constexpr ptrdiff_t Class_vtable_CallPause = 0x3F8;       // InGame slot 44: protected virtual bool CallPause(bool force)
    constexpr ptrdiff_t GameSong_Id = 0x10;                   // string (Singable.Id)
    constexpr uintptr_t InGameSimple_StartSong = 0x47A3590;   // public override void StartSong() (Feat): duo mode holds it
    constexpr uintptr_t InGameClassic_StartSong = 0x47A3C90;  // public override void StartSong() (Classic)
    constexpr uintptr_t KaraokeHubLoading_DisplayError = 0x4800E90;    // public void DisplayError(ServicesManager.ServicesErrors)
    constexpr uintptr_t KaraokeHubLoading_GoToKaraokehub = 0x4800FB0;  // public void GoToKaraokehub()
    constexpr uintptr_t NetworkServiceAccount_EnsureAvailable = 0x4505300;  // static Result EnsureAvailable(UserHandle): "link your Nintendo Account"
    constexpr uintptr_t NetworkServiceAccount_IsAvailable = 0x4505330;  // static Result IsAvailable(ref bool, UserHandle)
    constexpr uintptr_t GameScreen_CheckInternet = 0x476F330;  // private void CheckInternet(): "check your internet connection"
    constexpr uintptr_t KaraokeManager_get_Instance = 0x45908B0;
    constexpr uintptr_t KaraokeManager_get_KTime = 0x4590970;  // song clock in seconds, follows the audio

    constexpr uintptr_t SongsScreen_UpdateVx = 0x46014C0;     // song list of the KaraokeHub, every frame
    constexpr uintptr_t PlayerSelection4P_UpdateVx = 0x4620DB0;  // player selection (1 to 4 players), every frame
    constexpr uintptr_t PlayerStats_CompileData = 0x46B6740;     // end of a song: percentage and medal from the score
    constexpr uintptr_t TeamStats_TeamInit = 0x46B6CA0;          // each team (in Classic, each player) of a song
    constexpr uintptr_t TeamStats_CompileData = 0x46B6EE0;       // the team's percentage and medal: what Result shows
    constexpr uintptr_t PlayerController_ComputeVoiceMidiPitch = 0x47D1E60;  // each frame, each player: Hz to the note
    constexpr uintptr_t Player_get_MicrophoneOffset = 0x47D8A80;              // the player's microphone delay, s
    constexpr uintptr_t TeamFeatController_UpdateVx = 0x47E7900;              // Feat's team, every frame of the song
    constexpr ptrdiff_t TeamFeatController_sections = 0x70;                   // set when the song really starts
    constexpr uintptr_t GameManager_get_Instance = 0x4580350;
    constexpr uintptr_t SortManager_get_Instance = 0x45A5D80;
    constexpr uintptr_t SortManager_get_CurrentSortType = 0x45A62D0;  // 0 = Recommended
    constexpr uintptr_t SuggestionsManager_get_Instance = 0x45A8630;
    constexpr uintptr_t PlaylistManager_get_Instance = 0x46A0920;
    constexpr uintptr_t PlaylistManager_get_IsInPlaylist = 0x46A0150;  // editing a playlist: A adds songs to it
    constexpr uintptr_t GameSong_get_IsLocked = 0x477B9F0;
    constexpr uintptr_t GameSong_get_CanRetrieveData = 0x477B970;
    constexpr uintptr_t InitializeRuntimeMetadata = 0x75BE00;   // il2cpp_codegen_initialize_runtime_metadata(slot *)
    constexpr uintptr_t WriteBarrier = 0x75BD30;                // Il2CppCodeGenWriteBarrier(field *, value)
    constexpr uintptr_t String_PlayerSelection4P = 0x85204E0;   // metadata slot of the scene name (a string literal)

    constexpr ptrdiff_t GameManager_CurrentGameMode = 0x50;   // GameModes: 0 Career, 1 Classic, 2 Feat, 3 Fest
    constexpr ptrdiff_t SongsScreen_songsGrid = 0xF8;
    constexpr ptrdiff_t SongsGrid_state = 0x2C;               // 0: covers, 1: details of a cover
    constexpr uintptr_t GridSongCover_get_Song = 0x45EB4F0;
    constexpr ptrdiff_t SongsGrid_currentCover = 0x120;       // GridSongCover under the cursor
    constexpr ptrdiff_t BaseHubCategory_Name = 0x20;          // string
    constexpr ptrdiff_t String_length = 0x10;
    constexpr ptrdiff_t String_chars = 0x14;                  // UTF-16
    constexpr ptrdiff_t SongsGrid_CurrentCategory = 0x130;    // GridSongCategory
    constexpr ptrdiff_t SongsGrid_Categories = 0x148;         // GridSongCategory[]: every row of the list
    constexpr ptrdiff_t GridSongCategory_Category = 0xD0;     // BaseHubCategory
    constexpr ptrdiff_t BaseHubCategory_songs = 0x30;         // List<GameSong>
    constexpr ptrdiff_t SuggestionCategory_Suggestions = 0x40;
    constexpr ptrdiff_t SuggestionsManager_CurrentSuggestions = 0xC0;
    constexpr ptrdiff_t List_items = 0x10;
    constexpr ptrdiff_t List_size = 0x18;
    constexpr ptrdiff_t Class_vtable_set_CurrentGameSong = 0x1A8;  // GameManager, slot 7: method pointer, MethodInfo
    constexpr ptrdiff_t Class_vtable_GoTo = 0x2E8;                 // GameManager, slot 27

    constexpr ptrdiff_t Object_klass = 0x0;
    constexpr ptrdiff_t Class_name = 0x10;
    constexpr ptrdiff_t InGame_songEnd = 0xA8;                // the song ends when karaokeTime passes it
    constexpr ptrdiff_t InGame_karaokeTime = 0xAC;
    constexpr ptrdiff_t KaraokeManager_KaraokeSong = 0x20;
    constexpr ptrdiff_t KaraokeSong_KaraokeNotes = 0x10;      // KaraokeNote[][] (one array per voice)
    constexpr ptrdiff_t KaraokeSong_KaraokeNotesAll = 0x18;   // KaraokeNote[][]: every voice (Feat parts too)
    constexpr ptrdiff_t Array_length = 0x18;
    constexpr ptrdiff_t Array_items = 0x20;
    constexpr ptrdiff_t KaraokeObject_StartTime = 0x10;
    constexpr ptrdiff_t KaraokeObject_EndTime = 0x14;
}

constexpr float MIN_LEFT = 3.5f;   // seconds before the first note for the skip to be allowed: half a second more than where it lands (v6; was 6)
constexpr float LEAD_IN = 3.0f;    // land this many seconds before the first note
constexpr float END_HOLD = 1.5f;   // seconds the button must stay held after the last note to end the song (v6; was 3)
constexpr float END_AFTER = 0.5f;  // the hold only counts this long after the last note ended
constexpr float END_LEAD = 1.0f;   // land this many seconds before the end of the song
constexpr float END_MIN = 2.0f;    // with less than this left the song is ending anyway

namespace nn::nifm {
    bool IsNetworkAvailable();
}

namespace nn::hid {
    struct NpadBaseState {
        s64 sampling_number;
        u64 buttons;
        s32 analog_stick_l[2];
        s32 analog_stick_r[2];
        u32 attributes;
        u32 reserved;
    };
    struct NpadFullKeyState : NpadBaseState {};
    struct NpadHandheldState : NpadBaseState {};
    struct NpadJoyDualState : NpadBaseState {};
    struct NpadJoyLeftState : NpadBaseState {};
    struct NpadJoyRightState : NpadBaseState {};

    void GetNpadState(NpadFullKeyState *, const u32 &);
    void GetNpadState(NpadHandheldState *, const u32 &);
    void GetNpadState(NpadJoyDualState *, const u32 &);
    void GetNpadState(NpadJoyLeftState *, const u32 &);
    void GetNpadState(NpadJoyRightState *, const u32 &);
}

namespace {
    constexpr u64 BUTTON_ZL = 1ull << 8, BUTTON_ZR = 1ull << 9;
    constexpr u64 BUTTON_SL_SR = (1ull << 24) | (1ull << 25) | (1ull << 26) | (1ull << 27);
    constexpr u64 SKIP_BUTTONS = BUTTON_ZL | BUTTON_ZR | BUTTON_SL_SR;

    using GetInstanceFn = void *(*)(void *method);
    using GetKTimeFn = float (*)(void *self, void *method);
    using SetTimeFn = void (*)(void *self, float time, void *method);

    template<typename T>
    T At(void *object, ptrdiff_t offset) {
        return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
    }

    template<typename State>
    u64 Buttons(u32 id) {
        State state = {};
        nn::hid::GetNpadState(&state, id);
        return state.buttons;
    }

    u64 AllButtons() {
        u64 buttons = Buttons<nn::hid::NpadHandheldState>(0x20);
        for (u32 id = 0; id < 8; id++) {
            buttons |= Buttons<nn::hid::NpadFullKeyState>(id) | Buttons<nn::hid::NpadJoyDualState>(id)
                     | Buttons<nn::hid::NpadJoyLeftState>(id) | Buttons<nn::hid::NpadJoyRightState>(id);
        }
        return buttons;
    }

    bool SkipPressed() {
        return (AllButtons() & SKIP_BUTTONS) != 0;
    }

    bool IsClassName(void *object, const char *name) {
        void *klass = At<void *>(object, offsets::Object_klass);
        const char *klass_name = klass ? At<const char *>(klass, offsets::Class_name) : nullptr;
        return klass_name && std::strcmp(klass_name, name) == 0;
    }

    /* Start of the first note and end of the last one, of any voice. False when the song has no notes yet. */
    bool NoteRange(void *manager, float *first, float *last) {
        void *song = At<void *>(manager, offsets::KaraokeManager_KaraokeSong);
        if (!song) {
            return false;
        }
        bool found = false;
        for (ptrdiff_t field : {offsets::KaraokeSong_KaraokeNotes, offsets::KaraokeSong_KaraokeNotesAll}) {
            void *voices = At<void *>(song, field);
            if (!voices) {
                continue;
            }
            uintptr_t count = At<uintptr_t>(voices, offsets::Array_length);
            for (uintptr_t i = 0; i < count && i < 16; i++) {
                void *notes = At<void *>(voices, offsets::Array_items + i * sizeof(void *));
                uintptr_t length = notes ? At<uintptr_t>(notes, offsets::Array_length) : 0;
                for (uintptr_t k = 0; k < length && k < 20000; k++) {
                    void *note = At<void *>(notes, offsets::Array_items + k * sizeof(void *));
                    if (!note) {
                        continue;
                    }
                    float start = At<float>(note, offsets::KaraokeObject_StartTime);
                    float end = At<float>(note, offsets::KaraokeObject_EndTime);
                    if (!found || start < *first) {
                        *first = start;
                    }
                    if (!found || end > *last) {
                        *last = end;
                    }
                    found = true;
                }
            }
        }
        return found;
    }

    bool s_WasPressed = true;  // a button held while the song starts does not count
    void *s_Screen = nullptr;
    float s_LastTime = 0.0f;
    float s_HeldSince = -1.0f;  // game clock when the hold after the last note began

    void Tick(void *self) {
        auto get_instance = reinterpret_cast<GetInstanceFn>(exl::util::modules::GetTargetOffset(
            offsets::KaraokeManager_get_Instance));
        auto get_ktime = reinterpret_cast<GetKTimeFn>(exl::util::modules::GetTargetOffset(
            offsets::KaraokeManager_get_KTime));
        void *manager = get_instance(nullptr);
        if (!manager) {
            return;
        }
        float now = get_ktime(manager, nullptr);
        if (self != s_Screen || now + 1.0f < s_LastTime) {  // another song, or the same one restarted (Retry)
            s_Screen = self;
            s_WasPressed = true;
            s_HeldSince = -1.0f;
        }
        s_LastTime = now;

        bool pressed = SkipPressed();
        bool just_pressed = pressed && !s_WasPressed;
        s_WasPressed = pressed;
        float first = 0.0f, last = 0.0f;
        if (!pressed || now < 0.0f || !NoteRange(manager, &first, &last)) {
            s_HeldSince = -1.0f;
            return;
        }
        auto set_time = reinterpret_cast<SetTimeFn>(exl::util::modules::GetTargetOffset(offsets::InGameSimple_SetTime));
        if (first > 0.0f && first - now >= MIN_LEFT) {  // the intro: one press
            s_HeldSince = -1.0f;
            if (just_pressed) {
                set_time(self, first - LEAD_IN, nullptr);
            }
            return;
        }
        float clock = At<float>(self, offsets::InGame_karaokeTime);
        float end = At<float>(self, offsets::InGame_songEnd);
        if (now < last + END_AFTER || end - clock < END_MIN) {  // still singing, or about to end
            s_HeldSince = -1.0f;
            return;
        }
        if (s_HeldSince < 0.0f || clock < s_HeldSince) {  // the wait after the last note: a held button
            s_HeldSince = clock;
        } else if (clock - s_HeldSince >= END_HOLD) {
            s_HeldSince = -1.0f;
            set_time(self, end - END_LEAD, nullptr);
        }
    }
}

namespace {
    /* A friend paused: this song pauses too, as with the + button (the game's own CallPause, forced). */
    void RoomPause(void *self) {
        if (!duo::TakeRemotePause(self) && !duo::FocusLost(self)) return;
        void *klass = At<void *>(self, offsets::Object_klass);
        if (!klass) return;
        using CallPauseFn = bool (*)(void *self, bool force, void *method);
        At<CallPauseFn>(klass, offsets::Class_vtable_CallPause)(
            self, true, At<void *>(klass, offsets::Class_vtable_CallPause + sizeof(void *)));
    }
}

namespace {
    /* The room's songs run together: a console left behind (a pause, a friend who skipped the intro) catches up. */
    void CatchUpRoom(void *self) {
        auto get_instance = reinterpret_cast<GetInstanceFn>(exl::util::modules::GetTargetOffset(
            offsets::KaraokeManager_get_Instance));
        void *manager = get_instance(nullptr);
        float first = 0.0f, last = 0.0f;
        if (!manager || !NoteRange(manager, &first, &last) || first <= LEAD_IN) {
            return;
        }
        float target = duo::CatchUp(self, first - 1.0f);   // only in the intro: never across the notes
        if (target > 0.0f) {
            auto set_time = reinterpret_cast<SetTimeFn>(exl::util::modules::GetTargetOffset(offsets::InGameSimple_SetTime));
            set_time(self, target, nullptr);
        }
    }
}

namespace {
    /* ---- random song of the current category (ZL + ZR in the song list) ---- */
    constexpr int MAX_SONGS = 4096;
    constexpr u64 RANDOM_COOLDOWN_S = 3;   // the list keeps updating for a moment while the game leaves it

    using BoolGetterFn = bool (*)(void *self, void *method);
    using IntGetterFn = int (*)(void *self, void *method);
    using InitMetadataFn = void (*)(void **slot);
    using WriteBarrierFn = void (*)(void **field, void *value);
    using SetSongFn = void (*)(void *self, void *song, void *method);
    using GoToFn = void (*)(void *self, void *scene_name, bool back, void *method);

    template<typename Fn>
    Fn Game(uintptr_t offset) {
        return reinterpret_cast<Fn>(exl::util::modules::GetTargetOffset(offset));
    }

    u64 Ticks() {
        u64 value;
        __asm__ volatile("mrs %0, cntpct_el0" : "=r"(value));
        return value;
    }

    u64 TicksPerSecond() {
        u64 value;
        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(value));
        return value ? value : 19200000;
    }

    void *s_Songs[MAX_SONGS];      // the songs of the category when the first button went down
    int s_SongCount = 0;
    void *s_Suggestions = nullptr; // BaseSuggestions of that category when it is a suggestion list, else null
    bool s_AnyHeld = true;         // buttons held when the list opens do not count
    bool s_Fired = false;
    u64 s_LastLaunch = 0;
    void *s_LastSong = nullptr;
    u64 s_Random = 0;

    constexpr int SORT_RECOMMENDED = 0, SORT_FAVORITE = 1, SORT_TITLE = 2, SORT_ARTIST = 3;
    constexpr int SEEN_SLOTS = 2 * MAX_SONGS;  // power of two
    void *s_Seen[SEEN_SLOTS];

    /* False when the song was already added (a song can be in two rows). */
    bool FirstTime(void *song) {
        uintptr_t slot = (reinterpret_cast<uintptr_t>(song) >> 4) * 0x9E3779B97F4A7C15ull >> 51;  // 13 bits
        for (int tries = 0; tries < SEEN_SLOTS; tries++, slot = (slot + 1) & (SEEN_SLOTS - 1)) {
            if (s_Seen[slot] == song) {
                return false;
            }
            if (!s_Seen[slot]) {
                s_Seen[slot] = song;
                return true;
            }
        }
        return false;
    }

    /* Adds the songs of a row (GridSongCategory) that can be sung now. */
    void AddRow(void *row) {
        void *category = row ? At<void *>(row, offsets::GridSongCategory_Category) : nullptr;
        void *list = category ? At<void *>(category, offsets::BaseHubCategory_songs) : nullptr;
        void *items = list ? At<void *>(list, offsets::List_items) : nullptr;
        if (!items) {
            return;
        }
        int size = At<int>(list, offsets::List_size);
        uintptr_t capacity = At<uintptr_t>(items, offsets::Array_length);
        auto is_locked = Game<BoolGetterFn>(offsets::GameSong_get_IsLocked);
        auto has_data = Game<BoolGetterFn>(offsets::GameSong_get_CanRetrieveData);
        for (int i = 0; i < size && static_cast<uintptr_t>(i) < capacity && s_SongCount < MAX_SONGS; i++) {
            void *song = At<void *>(items, offsets::Array_items + i * sizeof(void *));
            if (song && !is_locked(song, nullptr) && has_data(song, nullptr) && FirstTime(song)) {
                s_Songs[s_SongCount++] = song;
            }
        }
    }

    constexpr int ROW_NAME_MAX = 96;
    char16_t s_RowName[ROW_NAME_MAX];  // name of the row the last random song was taken from
    int s_RowNameLength = 0;       // 0: none
    int s_RowOrder = -1;           // order of the list then
    char16_t s_SnapshotName[ROW_NAME_MAX];  // the same for the snapshot in use
    int s_SnapshotNameLength = 0;
    int s_SnapshotOrder = -1;

    int RowName(void *row, char16_t *out) {
        void *category = row ? At<void *>(row, offsets::GridSongCategory_Category) : nullptr;
        void *name = category ? At<void *>(category, offsets::BaseHubCategory_Name) : nullptr;
        int length = name ? At<int>(name, offsets::String_length) : 0;
        if (length <= 0 || length > ROW_NAME_MAX) {
            return 0;
        }
        std::memcpy(out, reinterpret_cast<char *>(name) + offsets::String_chars, length * sizeof(char16_t));
        return length;
    }

    /* The row the last random song came from, when the cursor is still on that song in another row. */
    void *RememberedRow(void *grid, void *row, void *rows, int order) {
        void *cover = At<void *>(grid, offsets::SongsGrid_currentCover);
        if (!cover || !rows || !s_LastSong || s_RowNameLength <= 0 || order != s_RowOrder
                || Game<void *(*)(void *, void *)>(offsets::GridSongCover_get_Song)(cover, nullptr) != s_LastSong) {
            return row;
        }
        char16_t name[ROW_NAME_MAX];
        uintptr_t count = At<uintptr_t>(rows, offsets::Array_length);
        for (uintptr_t i = 0; i < count && i < 512; i++) {
            void *other = At<void *>(rows, offsets::Array_items + i * sizeof(void *));
            if (other && RowName(other, name) == s_RowNameLength
                    && std::memcmp(name, s_RowName, s_RowNameLength * sizeof(char16_t)) == 0) {
                return other;
            }
        }
        return row;
    }

    /* The songs a random one is taken from: the row the cursor is in, or every row when the rows are letters. */
    void Snapshot(void *screen) {
        s_SongCount = 0;
        s_Suggestions = nullptr;
        std::memset(s_Seen, 0, sizeof(s_Seen));
        void *grid = At<void *>(screen, offsets::SongsScreen_songsGrid);
        if (!grid || At<u8>(grid, offsets::SongsGrid_state) > 1) {
            return;
        }
        void *playlists = Game<GetInstanceFn>(offsets::PlaylistManager_get_Instance)(nullptr);
        if (playlists && Game<BoolGetterFn>(offsets::PlaylistManager_get_IsInPlaylist)(playlists, nullptr)) {
            return;
        }
        void *row = At<void *>(grid, offsets::SongsGrid_CurrentCategory);
        if (!row) {
            return;
        }
        void *sort = Game<GetInstanceFn>(offsets::SortManager_get_Instance)(nullptr);
        int order = sort ? Game<IntGetterFn>(offsets::SortManager_get_CurrentSortType)(sort, nullptr) : -1;
        void *rows = At<void *>(grid, offsets::SongsGrid_Categories);
        bool whole_list = order == SORT_FAVORITE || order == SORT_TITLE || order == SORT_ARTIST;
        if (!whole_list) {
            row = RememberedRow(grid, row, rows, order);
        }
        void *category = At<void *>(row, offsets::GridSongCategory_Category);
        if (!category) {
            return;
        }
        s_SnapshotOrder = order;
        s_SnapshotNameLength = whole_list ? 0 : RowName(row, s_SnapshotName);
        if (rows && whole_list) {
            uintptr_t count = At<uintptr_t>(rows, offsets::Array_length);
            for (uintptr_t i = 0; i < count && i < 512; i++) {
                AddRow(At<void *>(rows, offsets::Array_items + i * sizeof(void *)));
            }
        }
        if (s_SongCount == 0) {  // the row itself (also if the list of rows gave nothing)
            AddRow(row);
        }
        if (order == SORT_RECOMMENDED && IsClassName(category, "SuggestionCategory")) {
            s_Suggestions = At<void *>(category, offsets::SuggestionCategory_Suggestions);
        }
    }

    bool SameId(void *str, const char *id) {
        int length = str ? At<int>(str, offsets::String_length) : 0;
        if (length <= 0 || length != (int)std::strlen(id)) return false;
        auto chars = reinterpret_cast<const char16_t *>(reinterpret_cast<uintptr_t>(str) + offsets::String_chars);
        for (int i = 0; i < length; i++) {
            if (chars[i] != static_cast<unsigned char>(id[i])) return false;
        }
        return true;
    }

    /* In a room that waits in a song, "random" opens that song (every house the same one), if this game has it. */
    void *RoomSongInList(void *screen) {
        char id[64];
        if (!duo::RoomSong(id, sizeof id)) return nullptr;
        void *grid = At<void *>(screen, offsets::SongsScreen_songsGrid);
        void *rows = grid ? At<void *>(grid, offsets::SongsGrid_Categories) : nullptr;
        if (!rows) return nullptr;
        uintptr_t count = At<uintptr_t>(rows, offsets::Array_length);
        auto is_locked = Game<BoolGetterFn>(offsets::GameSong_get_IsLocked);
        for (uintptr_t i = 0; i < count && i < 512; i++) {
            void *row = At<void *>(rows, offsets::Array_items + i * sizeof(void *));
            void *category = row ? At<void *>(row, offsets::GridSongCategory_Category) : nullptr;
            void *list = category ? At<void *>(category, offsets::BaseHubCategory_songs) : nullptr;
            void *items = list ? At<void *>(list, offsets::List_items) : nullptr;
            if (!items) continue;
            int size = At<int>(list, offsets::List_size);
            uintptr_t capacity = At<uintptr_t>(items, offsets::Array_length);
            for (int k = 0; k < size && static_cast<uintptr_t>(k) < capacity; k++) {
                void *song = At<void *>(items, offsets::Array_items + k * sizeof(void *));
                if (song && SameId(At<void *>(song, offsets::GameSong_Id), id) && !is_locked(song, nullptr)) return song;
            }
        }
        return nullptr;
    }

    /* The songs that came already in this round of the shuffle (a round: every song of the list once). */
    void *s_Played[MAX_SONGS];
    int s_PlayedCount = 0;
    bool Played(void *song) {
        for (int i = 0; i < s_PlayedCount; i++)
            if (s_Played[i] == song) return true;
        return false;
    }
    /* What the game does when a cover is validated, with a random song of the snapshot. False if it could not. */
    bool Launch(void *screen) {
        void *room_song = RoomSongInList(screen);
        void *manager = Game<GetInstanceFn>(offsets::GameManager_get_Instance)(nullptr);
        void *klass = manager ? At<void *>(manager, offsets::Object_klass) : nullptr;
        auto slot = reinterpret_cast<void **>(exl::util::modules::GetTargetOffset(offsets::String_PlayerSelection4P));
        Game<InitMetadataFn>(offsets::InitializeRuntimeMetadata)(slot);
        void *scene = *slot;
        if (!klass || !scene || (reinterpret_cast<uintptr_t>(scene) & 1) || (s_SongCount <= 0 && !room_song)) {
            return false;
        }
        s_Random ^= Ticks();
        s_Random ^= s_Random << 13;
        s_Random ^= s_Random >> 7;
        s_Random ^= s_Random << 17;
        void *song = room_song;
        if (!song) {
            // (shuffled while one is looked for: none comes again before every song of the list has come once, and the round starts
            // over once a song is sung (StartSong); a plain draw of 10
            // songs gave some three or four times in 15 tries and others never, and "not the last one" gave the next one twice
            // the chances; 2026-12-22)
            int left = 0;
            for (int i = 0; i < s_SongCount; i++) left += !Played(s_Songs[i]);
            if (left == 0) {
                s_PlayedCount = 0;  // every one has come: a new round
                left = s_SongCount;
            }
            int pick = static_cast<int>(s_Random % static_cast<u64>(left));
            for (int i = 0; i < s_SongCount; i++) {
                if (Played(s_Songs[i])) continue;
                if (pick-- == 0) { song = s_Songs[i]; break; }
            }
            if (song == s_LastSong && left > 1) {  // (a new round's first one isn't the last one of the round before)
                for (int i = 0; i < s_SongCount; i++)
                    if (!Played(s_Songs[i]) && s_Songs[i] != s_LastSong) { song = s_Songs[i]; break; }
            }
            if (s_PlayedCount < MAX_SONGS) s_Played[s_PlayedCount++] = song;
        }
        s_LastSong = song;
        s_RowOrder = s_SnapshotOrder;
        s_RowNameLength = s_SnapshotNameLength;
        std::memcpy(s_RowName, s_SnapshotName, sizeof(s_RowName));

        void *suggestions = Game<GetInstanceFn>(offsets::SuggestionsManager_get_Instance)(nullptr);
        if (suggestions) {
            auto field = reinterpret_cast<void **>(reinterpret_cast<uintptr_t>(suggestions)
                                                   + offsets::SuggestionsManager_CurrentSuggestions);
            *field = s_Suggestions;
            Game<WriteBarrierFn>(offsets::WriteBarrier)(field, s_Suggestions);
        }
        At<SetSongFn>(klass, offsets::Class_vtable_set_CurrentGameSong)(
            manager, song, At<void *>(klass, offsets::Class_vtable_set_CurrentGameSong + sizeof(void *)));
        At<GoToFn>(klass, offsets::Class_vtable_GoTo)(
            manager, scene, false, At<void *>(klass, offsets::Class_vtable_GoTo + sizeof(void *)));
        return true;
    }

    /* True when a random song was started: the list is not updated that frame (the game returns there too). */
    bool RandomTick(void *screen) {
        u64 buttons = AllButtons();
        bool zl = buttons & BUTTON_ZL, zr = buttons & BUTTON_ZR;
        bool any = zl || zr;
        if (any && !s_AnyHeld) {
            Snapshot(screen);
            s_Fired = false;
        }
        s_AnyHeld = any;
        if (!(zl && zr) || s_Fired) {
            return false;
        }
        s_Fired = true;  // once per press, also when nothing could be started
        u64 now = Ticks();
        if (s_LastLaunch && now - s_LastLaunch < RANDOM_COOLDOWN_S * TicksPerSecond()) {
            return false;
        }
        if (!Launch(screen)) {
            return false;
        }
        s_LastLaunch = now;
        s_SongCount = 0;
        return true;
    }
}

HOOK_DEFINE_TRAMPOLINE(SongsScreenUpdate) {
    static void Callback(void *self, void *method) {
        LS_FIRST("SongsScreenUpdate");
        duo::Install();  // once: the duo mode connects while the songs are chosen
        if (self && RandomTick(self)) {
            return;
        }
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(EnsureNsa) {   // NetworkServiceAccount.EnsureAvailable: no "Please link your Nintendo Account" at the start
    static u32 Callback(const void *handle, void *method) {  // (the handle, 24 bytes, is passed by its address)
        LS_FIRST("EnsureNsa");
        // (offline, 2026-12-22: with no network, or a user with no Nintendo Account linked, the system's dialog came at every start,
        // "link your Nintendo Account" or a connection error; answered as when Cancel is pressed there, the game goes on without its
        // online parts. A linked account with a network signs in as before)
        bool linked = false;
        if (nn::nifm::IsNetworkAvailable() &&
            Game<u32 (*)(bool *, const void *)>(offsets::NetworkServiceAccount_IsAvailable)(&linked, handle) == 0 && linked) {
            return Orig(handle, method);
        }
        static const char line[] = "[offline] sin red o sin cuenta vinculada: sin el dialogo de la cuenta Nintendo";
        modlog::Add(line, sizeof line - 1);
        return 0x7C | (0x8A << 9);  // a failed Result of nn::account (module 124): not available
    }
};

HOOK_DEFINE_TRAMPOLINE(CheckInternetPopup) {   // GameScreen.CheckInternet: no "check your internet connection" on entering a screen
    static void Callback(void *self, void *method) {
        LS_FIRST("CheckInternetPopup");
        (void)self, (void)method;  // (offline: the screens' online parts say so themselves when used)
    }
};

HOOK_DEFINE_TRAMPOLINE(HubLoadingError) {   // KaraokeHubLoading.DisplayError: no "check your internet connection" with no connection
    static void Callback(void *self, int error, void *method) {
        LS_FIRST("HubLoadingError");
        // (offline, 2026-12-22: a console on a LAN with no internet, or none at all, goes on to the karaoke hub as it does once
        // the checks pass, "online data of the song unreachable" left out; the online things in it say so themselves when used.
        // An update that must be installed (4) and a restricted account (3) are still shown)
        if (error != 3 && error != 4) {  // (all but UserRestricted 3 and GameUpdateExists 4)
            static const char line[] = "[offline] sin conexion: a la zona karaoke sin el aviso";
            modlog::Add(line, sizeof line - 1);
            Game<void (*)(void *, void *)>(offsets::KaraokeHubLoading_GoToKaraokehub)(self, nullptr);
            return;
        }
        Orig(self, error, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(StartSong) {           // InGameSimple's (Feat), also reached from Classic's through base.StartSong()
    static void Callback(void *self, void *method) {
        LS_FIRST("StartSong");
        s_PlayedCount = 0;  // (a song is sung: the next random one is of the whole list again, the shuffle starts over)
        if (duo::HoldStart(self)) {  // duo mode (v7): the room gives the start, see duo.hpp
            return;
        }
        Orig(self, method);
    }
    static void Start(void *self, void *method) { Orig(self, method); }
};

HOOK_DEFINE_TRAMPOLINE(ClassicStartSong) {
    static void Callback(void *self, void *method) {
        LS_FIRST("ClassicStartSong");
        s_PlayedCount = 0;  // (a song is sung: the next random one is of the whole list again, the shuffle starts over)
        if (duo::HoldStart(self)) {
            return;
        }
        Orig(self, method);
    }
    static void Start(void *self, void *method) { Orig(self, method); }
};

HOOK_DEFINE_TRAMPOLINE(PlayerSelectionUpdate) {   // PlayerSelection4P.UpdateVx: ZL+ZR adds the room's friends
    static void Callback(void *self, void *method) {
        LS_FIRST("PlayerSelectionUpdate");
        void *manager = reinterpret_cast<GetInstanceFn>(exl::util::modules::GetTargetOffset(
            offsets::GameManager_get_Instance))(nullptr);
        int mode = manager ? At<int>(manager, offsets::GameManager_CurrentGameMode) : 1;
        remote::PlayerSelectionFrame(AllButtons(), mode == 1);   // GameModes.Classic
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(StatsCompile) {   // PlayerStats.CompileData: percentage and medal at the end of the song
    static void Callback(void *self, void *method) {
        LS_FIRST("StatsCompile");
        remote::BeforeCompile(self);
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(TeamInit) {   // TeamStats.TeamInit(index): each team of the song
    static void Callback(void *self, int index, void *method) {
        LS_FIRST("TeamInit");
        Orig(self, index, method);
        remote::OnTeamInit(self);
    }
};

HOOK_DEFINE_TRAMPOLINE(TeamCompile) {   // TeamStats.CompileData: what the results screen shows
    static void Callback(void *self, void *method) {
        LS_FIRST("TeamCompile");
        remote::BeforeTeamCompile(self);
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(VoicePitch) {   // the voice analysis of each player: this house's goes to the friends, theirs comes in
    static void Callback(void *self, float hz, void *method) {
        LS_FIRST("VoicePitch");
        remote::Voice(self, &hz);
        Orig(self, hz, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicOffset) {    // a friend's voice comes late: the game reads their player's analysis that much later
    static float Callback(void *self, void *method) {
        LS_FIRST("MicOffset");
        float offset;
        if (remote::FriendOffset(self, &offset)) return offset;
        return Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(TeamFeatUpdate) {
    // Feat's team reads +0x70 every frame and it is only set when the song starts: while a room holds the start (duo
    // mode) the frame ran on a null and the game closed (Switch, 2026-12-08). Nothing to update before the start
    static void Callback(void *self, void *method) {
        LS_FIRST("TeamFeatUpdate");
        if (self && !*reinterpret_cast<void **>(reinterpret_cast<uintptr_t>(self) + offsets::TeamFeatController_sections))
            return;
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(ClassicUpdate) {
    static void Callback(void *self, void *method) {
        LS_FIRST("ClassicUpdate");
        if (self) {
            duo::Frame(self, &ClassicStartSong::Start, AllButtons());
            if (duo::Held(self)) {   // waiting for the room: the scene stays still
                remote::SongAlive();
                return;
            }
        }
        Orig(self, method);
        if (self && IsClassName(self, "InGameClassic")) {  // not its subclasses: Fest (online), Career
            CatchUpRoom(self);
            RoomPause(self);
            Tick(self);
            remote::ApplyScores(self, true);   // after the game's own scoring: the friend's score wins
        }
    }
};

HOOK_DEFINE_TRAMPOLINE(SimplePause) {
    static void Callback(void *self, bool interactable, void *method) {
        LS_FIRST("SimplePause");
        duo::OnPaused(self);
        Orig(self, interactable, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(SimpleResume) {
    static void Callback(void *self, void *method) {
        LS_FIRST("SimpleResume");
        Orig(self, method);
        duo::OnResumed(self);
    }
};

HOOK_DEFINE_TRAMPOLINE(PauseResumePressed) {
    static void Callback(void *self, void *method) {
        LS_FIRST("PauseResumePressed");
        duo::OnResumePressed();
        Orig(self, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(PauseMenuUpdate) {
    static void Callback(void *self, void *method) {
        LS_FIRST("PauseMenuUpdate");
        Orig(self, method);
        if (self && duo::TakeRemoteResume()) {   // a friend resumed: the same as pressing "Resume" here
            duo::ApplyingRemote(true);
            PauseResumePressed::Callback(self, nullptr);
            duo::ApplyingRemote(false);
        }
    }
};

HOOK_DEFINE_TRAMPOLINE(SimpleUpdate) {
    static void Callback(void *self, void *method) {
        LS_FIRST("SimpleUpdate");
        bool feat = self && IsClassName(self, "InGameFeat");  // not Career's Feat and Duel, nor the singing class
        if (feat) {
            duo::Frame(self, &StartSong::Start, AllButtons());
            if (duo::Held(self)) {   // waiting for the room: the scene stays still
                remote::SongAlive();
                return;
            }
        }
        Orig(self, method);  // may leave the song (results): the song clock is read after it, as in Classic
        if (feat) {
            CatchUpRoom(self);
            RoomPause(self);
            Tick(self);
            remote::ApplyScores(self, false);
        }
    }
};

/*
 * Microphones (v6): up to four USB microphones (the game alone takes two). Splitting a two-input adapter (SingStar's USB
 * adapter in SingStar mode) into two players was tried in v5 and is off (see SplitInputs): the console mixes both inputs.
 *   - The game creates at most two FMOD microphones: MicrophoneManager's constructor sets MaxMicrophones (+0x20) to 2
 *     (main+0x4597460, mov w8, #2). That instruction becomes mov w8, #4 (checked against the original word first).
 *   - FMOD (fmod_output_nnaudio.cpp) lists the inputs with nn::audio::ListAudioIns and records each one in stereo, and the
 *     game averages the two channels into one voice (MicrophoneFmod.Update): two singers on one adapter are one player.
 *     With SplitInputs on, the SDK's AudioIn calls are hooked: every USB input ("uac...") is listed twice, as itself
 *     (its left channel) and as "<name>#R" (its right channel). Both open the same USB input once; each buffer it
 *     records is handed to each of the two with its own channel in both halves, so the game's average is that one voice. FMOD and the game see two microphones,
 *     and "hold a note to join" assigns the players as usual, the first singer first.
 *   - A microphone that gives the same signal on both channels (a mono microphone) leaves its "#R" twin silent: it never
 *     takes a player.
 * Other inputs (the console's headset jack) go to the SDK untouched.
 */
namespace nn::audio {
    struct AudioIn;          // the SDK's own object; FMOD keeps it at the start of a 0x220-byte block (its buffers from +0x170)
    struct AudioInBuffer;
    struct AudioInInfo { char name[256]; };
    struct AudioInParameter { s32 sampleRate; s32 channelCount; s32 reserved[2]; };
    enum SampleFormat : s32 {};
    int ListAudioIns(AudioInInfo *, int);
    void InitializeAudioInParameter(AudioInParameter *);
    Result OpenAudioIn(AudioIn *, const char *, const AudioInParameter &);
    Result StartAudioIn(AudioIn *);
    void StopAudioIn(AudioIn *);
    void CloseAudioIn(AudioIn *);
    bool AppendAudioInBuffer(AudioIn *, AudioInBuffer *);
    AudioInBuffer *GetReleasedAudioInBuffer(AudioIn *);
    int GetAudioInSampleRate(const AudioIn *);
    int GetAudioInChannelCount(const AudioIn *);
    SampleFormat GetAudioInSampleFormat(const AudioIn *);
    void SetAudioInBufferInfo(AudioInBuffer *, void *, size_t, size_t);
    void *GetAudioInBufferDataPointer(const AudioInBuffer *);
}

namespace mics {
    constexpr uintptr_t MaxMicrophonesInst = 0x4597460;   // MicrophoneManager..ctor: mov w8, #2; str w8, [x19, #0x20]
    constexpr u32 MovW8_2 = 0x52800048, MovW8_4 = 0x52800088;

    // Splitting is off: tested on a Switch with SingStar's adapter (2026-12-01), the console's audio service already mixes the two
    // inputs into both channels (the blue microphone was heard on the red one's player, softer; the right channel came identical,
    // so its twin stayed silent). Only the four-microphone limit is in use; the splitting code stays for a console that keeps them apart.
    constexpr bool SplitInputs = false;
    constexpr int RealMax = 2, VirtMax = 4, Queue = 16, Frames = 512;   // FMOD's buffers: 512 stereo frames (2048 bytes)
    constexpr size_t BufBytes = Frames * 4;

    struct Real {
        bool open, started;
        bool stereo;                       // its two channels have differed at least once
        char name[256];
        alignas(16) u8 ain[0x200];         // the SDK's AudioIn (FMOD's block keeps it under 0x170 bytes)
        alignas(16) u8 buf[4][0x40];       // AudioInBuffer, the SDK's layout (+8 data, +0x10 size, +0x18 data size)
    };
    struct Virt {
        nn::audio::AudioIn *guest;         // FMOD's AudioIn for this microphone
        int real, chan;                    // the USB input it records from, 0 = left, 1 = right
        bool started;
        nn::audio::AudioInBuffer *q[Queue]; int qh, qt;     // appended by FMOD, to fill
        nn::audio::AudioInBuffer *rel[Queue]; int rh, rt;   // filled, for FMOD
    };
    static Real s_Real[RealMax];
    alignas(0x1000) static u8 s_RealMem[RealMax][4][0x1000];
    static Virt s_Virt[VirtMax];
    static int s_Lock;

    struct Guard {
        Guard() { while (__atomic_exchange_n(&s_Lock, 1, __ATOMIC_ACQUIRE)) {} }
        ~Guard() { __atomic_store_n(&s_Lock, 0, __ATOMIC_RELEASE); }
    };

    static bool IsUsb(const char *n) { return (n[0] == 'u' || n[0] == 'U') && (n[1] == 'a' || n[1] == 'A') && (n[2] == 'c' || n[2] == 'C'); }
    static bool IsRight(const char *n) { size_t l = strlen(n); return l > 2 && n[l - 2] == '#' && n[l - 1] == 'R'; }
    static Virt *VirtOf(const nn::audio::AudioIn *a) {
        for (auto &v : s_Virt) if (v.guest == a) return &v;
        return nullptr;
    }
}

HOOK_DEFINE_TRAMPOLINE(MicList) {
    static int Callback(nn::audio::AudioInInfo *info, int n) {
        LS_FIRST("MicList");
        static nn::audio::AudioInInfo real[8];
        int count = Orig(real, 8), out = 0;
        for (int i = 0; i < count && out < n; i++) {
            info[out++] = real[i];
            if (mics::SplitInputs && mics::IsUsb(real[i].name) && out < n) {
                info[out] = real[i];
                size_t l = strlen(info[out].name);
                if (l + 2 < sizeof info[out].name) { info[out].name[l] = '#'; info[out].name[l + 1] = 'R'; info[out].name[l + 2] = 0; out++; }
            }
        }
        return out;
    }
};

HOOK_DEFINE_TRAMPOLINE(MicOpen) {
    static Result Callback(nn::audio::AudioIn *a, const char *name, const nn::audio::AudioInParameter &p) {
        LS_FIRST("MicOpen");
        if (!mics::SplitInputs || !name || !(mics::IsUsb(name))) return Orig(a, name, p);
        char base[256];
        size_t nl = strnlen(name, sizeof base - 1); memcpy(base, name, nl); base[nl] = 0;
        int chan = mics::IsRight(base) ? 1 : 0;
        if (chan) base[strlen(base) - 2] = 0;
        mics::Guard g;
        int r = -1;
        for (int i = 0; i < mics::RealMax; i++) if (mics::s_Real[i].open && !strcmp(mics::s_Real[i].name, base)) r = i;
        if (r < 0) {
            for (int i = 0; i < mics::RealMax; i++) if (!mics::s_Real[i].open) { r = i; break; }
            if (r < 0) return Orig(a, name, p);
            auto &R = mics::s_Real[r];
            memset(&R, 0, sizeof R);
            memcpy(R.name, base, strlen(base) + 1);
            nn::audio::AudioInParameter rp;
            nn::audio::InitializeAudioInParameter(&rp);
            rp.sampleRate = 48000;
            Result rc = Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain), base, rp);
            if (rc) return rc;
            for (int b = 0; b < 4; b++)
                nn::audio::SetAudioInBufferInfo(reinterpret_cast<nn::audio::AudioInBuffer *>(R.buf[b]), mics::s_RealMem[r][b], 0x1000, mics::BufBytes);
            R.open = true;
        }
        for (auto &v : mics::s_Virt) if (!v.guest) {
            memset(&v, 0, sizeof v);
            v.guest = a; v.real = r; v.chan = chan;
            return 0;
        }
        return Orig(a, name, p);   // more than four microphones: the SDK answers
    }
};

namespace mics {
    // The USB input's recorded buffers, each one handed to every started microphone of that input with its own channel
    static void Pump(int r);
}
HOOK_DEFINE_TRAMPOLINE(MicAppend) {
    static bool Callback(nn::audio::AudioIn *a, nn::audio::AudioInBuffer *b) {
        LS_FIRST("MicAppend");
        mics::Virt *v;
        {
            mics::Guard g;
            v = mics::VirtOf(a);
            if (v) {
                if (v->qt - v->qh >= mics::Queue) return false;
                v->q[v->qt++ % mics::Queue] = b;
                return true;
            }
        }
        return Orig(a, b);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicReleased) {
    static nn::audio::AudioInBuffer *Callback(nn::audio::AudioIn *a) {
        {
            mics::Guard g;
            mics::Virt *v = mics::VirtOf(a);
            if (v) {
                mics::Pump(v->real);
                if (v->rh == v->rt) return nullptr;
                return v->rel[v->rh++ % mics::Queue];
            }
        }
        return Orig(a);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicStart) {
    static Result Callback(nn::audio::AudioIn *a) {
        LS_FIRST("MicStart");
        mics::Guard g;
        mics::Virt *v = mics::VirtOf(a);
        if (!v) return Orig(a);
        auto &R = mics::s_Real[v->real];
        if (!R.started) {
            for (int b = 0; b < 4; b++) MicAppend::Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain), reinterpret_cast<nn::audio::AudioInBuffer *>(R.buf[b]));   // the SDK's own (the hook would take the lock again)
            Result rc = Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain));
            if (rc) return rc;
            R.started = true;
        }
        v->started = true;
        return 0;
    }
};

void mics::Pump(int r) {
    auto &R = s_Real[r];
    if (!R.started) return;
    for (int guard = 0; guard < 8; guard++) {
        nn::audio::AudioInBuffer *b = MicReleased::Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain));
        if (!b) return;
        const s16 *src = static_cast<const s16 *>(nn::audio::GetAudioInBufferDataPointer(b));
        if (!R.stereo) for (int i = 0; i < Frames && src; i++) if (src[2 * i] != src[2 * i + 1]) { R.stereo = true; break; }
        for (auto &v : s_Virt) {
            if (!v.guest || v.real != r || !v.started || v.qh == v.qt) continue;
            nn::audio::AudioInBuffer *d = v.q[v.qh++ % Queue];
            s16 *dst = static_cast<s16 *>(nn::audio::GetAudioInBufferDataPointer(d));
            size_t want = *reinterpret_cast<const u64 *>(reinterpret_cast<const u8 *>(d) + 0x18);
            int n = (int)(want / 4); if (n > Frames) n = Frames;
            bool silent = v.chan == 1 && !R.stereo;   // a mono microphone: its right twin never sings
            for (int i = 0; i < n && dst; i++) { s16 s = silent || !src ? 0 : src[2 * i + v.chan]; dst[2 * i] = s; dst[2 * i + 1] = s; }
            if (v.rt - v.rh < Queue) v.rel[v.rt++ % Queue] = d;
        }
        MicAppend::Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain), b);
    }
}

HOOK_DEFINE_TRAMPOLINE(MicStop) {
    static void Callback(nn::audio::AudioIn *a) {
        LS_FIRST("MicStop");
        {
            mics::Guard g;
            mics::Virt *v = mics::VirtOf(a);
            if (v) {
                v->started = false;
                while (v->qh != v->qt && v->rt - v->rh < mics::Queue) v->rel[v->rt++ % mics::Queue] = v->q[v->qh++ % mics::Queue];   // given back, as the SDK does
                auto &R = mics::s_Real[v->real];
                bool any = false;
                for (auto &o : mics::s_Virt) if (o.guest && o.real == v->real && o.started) any = true;
                if (!any && R.started) { Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain)); R.started = false; }
                return;
            }
        }
        Orig(a);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicClose) {
    static void Callback(nn::audio::AudioIn *a) {
        LS_FIRST("MicClose");
        {
            mics::Guard g;
            mics::Virt *v = mics::VirtOf(a);
            if (v) {
                int r = v->real;
                memset(v, 0, sizeof *v);
                bool any = false;
                for (auto &o : mics::s_Virt) if (o.guest && o.real == r) any = true;
                auto &R = mics::s_Real[r];
                if (!any && R.open) {
                    if (R.started) { MicStop::Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain)); R.started = false; }
                    Orig(reinterpret_cast<nn::audio::AudioIn *>(R.ain));
                    R.open = false;
                }
                return;
            }
        }
        Orig(a);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicRate) {
    static int Callback(const nn::audio::AudioIn *a) { { mics::Guard g; if (mics::VirtOf(a)) return 48000; } return Orig(a); }
};
HOOK_DEFINE_TRAMPOLINE(MicChannels) {
    static int Callback(const nn::audio::AudioIn *a) { { mics::Guard g; if (mics::VirtOf(a)) return 2; } return Orig(a); }
};
HOOK_DEFINE_TRAMPOLINE(MicFormat) {
    static nn::audio::SampleFormat Callback(const nn::audio::AudioIn *a) {
        LS_FIRST("MicFormat");
        { mics::Guard g; if (mics::VirtOf(a)) return static_cast<nn::audio::SampleFormat>(2); }   // PCM16
        return Orig(a);
    }
};

#ifndef EXL_STATIC_HOOKS   // static build (Android): peanuts has its own microphones and the 4-microphone cut in its profile
static void InstallMicrophones() {
    // four microphones instead of two, only on this build (the original instruction must be there)
    uintptr_t at = exl::util::modules::GetTargetOffset(mics::MaxMicrophonesInst);
    if (*reinterpret_cast<const u32 *>(at) == mics::MovW8_2) {
        exl::patch::CodePatcher p(mics::MaxMicrophonesInst);
        p.WriteInst(exl::armv8::InstBitSet(mics::MovW8_4));
    }
    MicList::InstallAtFuncPtr(&nn::audio::ListAudioIns);
    MicOpen::InstallAtFuncPtr(static_cast<Result (*)(nn::audio::AudioIn *, const char *, const nn::audio::AudioInParameter &)>(&nn::audio::OpenAudioIn));
    MicStart::InstallAtFuncPtr(&nn::audio::StartAudioIn);
    MicAppend::InstallAtFuncPtr(&nn::audio::AppendAudioInBuffer);
    MicReleased::InstallAtFuncPtr(&nn::audio::GetReleasedAudioInBuffer);
    MicStop::InstallAtFuncPtr(&nn::audio::StopAudioIn);
    MicClose::InstallAtFuncPtr(&nn::audio::CloseAudioIn);
    MicRate::InstallAtFuncPtr(&nn::audio::GetAudioInSampleRate);
    MicChannels::InstallAtFuncPtr(&nn::audio::GetAudioInChannelCount);
    MicFormat::InstallAtFuncPtr(&nn::audio::GetAudioInSampleFormat);
}
#endif

extern "C" void exl_main(void *x0, void *x1) {
#ifndef EXL_STATIC_HOOKS
    exl::hook::Initialize();   // the static build's hooks are patched into main before it loads (static_hooks.cpp)
#endif
    ClassicUpdate::InstallAtOffset(offsets::InGameClassic_UpdateVx);
    SimpleUpdate::InstallAtOffset(offsets::InGameSimple_UpdateVx);
    SimplePause::InstallAtOffset(offsets::InGameSimple_PauseVx);
    SimpleResume::InstallAtOffset(offsets::InGameSimple_ResumeVx);
    PauseMenuUpdate::InstallAtOffset(offsets::MainPauseLayer_UpdateVx);
    PauseResumePressed::InstallAtOffset(offsets::MainPauseLayer_OnResume);
    SongsScreenUpdate::InstallAtOffset(offsets::SongsScreen_UpdateVx);
    StartSong::InstallAtOffset(offsets::InGameSimple_StartSong);
    ClassicStartSong::InstallAtOffset(offsets::InGameClassic_StartSong);
    HubLoadingError::InstallAtOffset(offsets::KaraokeHubLoading_DisplayError);
    EnsureNsa::InstallAtOffset(offsets::NetworkServiceAccount_EnsureAvailable);
    CheckInternetPopup::InstallAtOffset(offsets::GameScreen_CheckInternet);
    companion::Install();
    PlayerSelectionUpdate::InstallAtOffset(offsets::PlayerSelection4P_UpdateVx);
    StatsCompile::InstallAtOffset(offsets::PlayerStats_CompileData);
    TeamInit::InstallAtOffset(offsets::TeamStats_TeamInit);
    TeamCompile::InstallAtOffset(offsets::TeamStats_CompileData);
    VoicePitch::InstallAtOffset(offsets::PlayerController_ComputeVoiceMidiPitch);
    MicOffset::InstallAtOffset(offsets::Player_get_MicrophoneOffset);
    TeamFeatUpdate::InstallAtOffset(offsets::TeamFeatController_UpdateVx);
    lang::Install();
#ifndef EXL_STATIC_HOOKS
    InstallMicrophones();
#endif
    static const char ready[] = "[mod] ganchos instalados (v10)";
    svcOutputDebugString(ready, sizeof ready - 1);
    modlog::Add(ready, sizeof ready - 1);
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
