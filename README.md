# Let's Sing 2026: random song, skip the intro and skip the ending

Mod for **Let's Sing 2026** (Nintendo Switch, Atmosphère). It adds three things to the game, all with **ZL and ZR**, raises
the USB microphone limit from 2 to 4 and, since v8, lets you use your **phone as a microphone** with the CantaMic app and
**sing remotely** with friends, each with their own copy of the game:

| What | Where | How |
|---|---|---|
| **Random song** | In the song list | Press **ZL and ZR at the same time** |
| **Skip the intro** | During a song's intro | **Press** ZR or ZL (SL/SR on a single Joy-Con) |
| **Skip the ending** | When there are no notes left and the video goes on | **Hold** ZR or ZL for 1.5 seconds |
| **Up to 4 USB microphones** | Player selection | Plug them in (the game only supports 2) |
| **Phone as a microphone** (v8) | Main menu, top right | The console gives the "Code appli" code; CantaMic connects by itself |
| **Remote rooms** (v8) | CantaMic app, "Sala" (Room) tab | Create or join with a code; the song starts at the same time in every house |
| **Friends inside the game** (v9) | Player selection | Your friends in the room join by themselves as one more player and their real score is shown live and in the results |
| **Offline** (v11) | At startup and in the karaoke area | Without internet, or on a local network without internet access, the game does not ask to link the Nintendo account or warn about the connection |

It works in the normal mode (**Classic**) and in **Feat**, with the official songs, the DLC ones and those added
with [Let's Sing UltraStar Converter](https://github.com/leleletus/ultrastar2singIt). Never in the online modes (Fest)
or in Career. It does not change songs, scores or save data.

The CantaMic app's interface is in Spanish; its labels are quoted below with a translation.

## Random song

In the song list, **ZL and ZR at the same time** start a random song, just as if it had been chosen with A:
the game goes to player selection with that song. If it is not the one you feel like, **B** goes back to the list and ZL+ZR
draws another.

**Shuffle mode (v11).** While you are looking for a song, ZL+ZR does not repeat any until all those in the
row (or in the whole list) have come up; as soon as you **start singing** one, the count goes back to zero and the next ZL+ZR is
among all of them again. So, with 10 favourites, in 10 tries all 10 come up (before, being a pure draw, some came up several
times and others almost never).

Where the song comes from depends on how the list is sorted:

| List order | The song comes from |
|---|---|
| Recommended | the row where the cursor is: "For you", "Challenging songs", "Top 10", "All songs"... |
| Language, Year, Theme, Genre | the row where the cursor is: that language, that year, that genre... |
| Title, Artist, Favorites | all the songs in the list (there the rows are just letters) |

- **It stays on the same row when repeating.** When you go back with B, the game leaves the cursor on that song in the first
  row that has it, which may be another one (for example "All songs"). While the cursor stays on the song
  the mod picked, the next ZL+ZR chooses from the row it came from; if you move the cursor, from the row where you
  put it.
- You do not need to press both buttons exactly at the same time: the row is read when the first one goes down, before the
  game reacts to that button.
- It never picks a locked song or one whose data is not on the console.
- It also works with a song's detail view open. While a playlist is being edited it does nothing.
- The Recommended rows ("For you", the tops) are rebuilt by the game as you play: the song comes from whatever is
  in the row at that moment.

## Skip the intro

During a song's intro, **pressing** ZR or ZL jumps to 3 s before the first note.

- Only if there are more than 3.5 s left before the first note, that is, if the jump gains at least half a second (in songs
  with a very short intro it does nothing).
- It can be used again when retrying the song. A button that was already held when the song started does not count.

## Skip the ending

When there are no notes left and the video goes on, **holding** ZR or ZL for 1.5 s jumps to 1 s before the end. The song ends
as usual: results screen and score saved.

- Only after the last note of all voices and if there are more than 2 s of song left. In the middle of a song, holding
  the button does nothing.
- Either of the two buttons, ZL or ZR, is enough. It has to be held for 1.5 s in a row, so that it does not happen by accident; if you release it,
  the count starts again. It is timed with the song clock and there is no on-screen notice.
- The count starts half a second after the last note: holding the button before the lyrics end does
  nothing.

## Up to 4 USB microphones

The game creates at most 2 microphones even if more are connected. The mod raises that limit to 4, the same number of slots
the player selection has: with 3 or 4 USB microphones (or a hub with several) each one can be a player. Players
are assigned as usual: the first one to sing is player 1.

- A SingStar adapter with two microphones counts as **one** microphone: the console itself mixes its two inputs
  before they reach the game (tested in v5), so both singers add up as a single player. For two
  players you need two microphones or USB adapters.
- With 1 or 2 microphones nothing changes.

## How the jumps work

The jumps use the game's own function to move within the song (`InGameSimple.SetTime`): audio, video and
lyrics jump together. The random song does the same as the game does when you choose a cover with A.

## Compatibility

**The mod only works with one exact version of the game.** It calls game functions by their address inside the
executable, and those addresses change with every update.

| | Compatible |
|---|---|
| Game | Let's Sing 2026 (Nintendo Switch), title ID `0100EE4020D18000` |
| Update | **v131072** (version 0.2.0, title ID `0100EE4020D18800`), and no other |
| Executable build ID (`main`) | `1C344DD17322D4FA3E8F50063340C7D0` |
| Base game without update (v0) | No |
| DLC | Not needed. Works with and without DLC, with or without added songs |
| Custom firmware | Atmosphère (loads `atmosphere/contents/<title ID>/exefs/`) |
| Emulators | Citron (nightly `308bc267c`): it loads the mod and the game boots to the menu. The jump during a song is not tested on the emulator |
| Other editions (2018 to 2025) | No: they are different games, with a different executable |

Tested on a real console with Atmosphère:

| Version | Date | What was tested |
|---|---|---|
| v1 | 2026-11-01 | skip the intro in Classic |
| v2 | 2026-11-12 | skip the intro and the ending, in Classic and in Feat; holding the button in the middle of a song does nothing |
| v3 | 2026-11-15 | random song in Favorites |
| v4 | 2026-11-15 | random song repeated many times from the same row: it does not leave the row. Not yet confirmed: random song in Feat (from the game code, it is the same path as in Classic) |
| v5 | 2026-12-01 | separating the two microphones of a SingStar adapter: the console already delivers them mixed, it was dropped |

### How to know which version you have

- **DBI** → *Browse installed applications* → Let's Sing 2026: the update must be `v131072`
  (version 0.2.0).
- **Build ID**: if you have a dump of the game, `hactool -t nso main` shows the *Build ID* of the update's
  executable. It also appears in Atmosphère's error logs (`sd:/atmosphere/crash_reports/`).

### If the game is updated

With another version, the game will most likely close when you open it or when a song starts. To play again,
remove the mod (see below). Until a new version of the mod is published, do not update the game if you want to keep
using it. How to adapt it to another version: [Adapting it to another version](#adapting-it-to-another-version).

## Phone as a microphone (v8)

The game already has a system to use a phone as a microphone over the home network, but it requested the pairing
code from an official server. With the mod, **the console generates the code itself** (for example
`48-570`, shown at the top right of the main menu) and the request to the official server does not leave the console.

With the **CantaMic** app on a phone on the same Wi-Fi: "Micrófono" (Microphone) tab, **"Cantar"** (Sing). The app finds the console
by itself; if not, type the code. On the player selection screen, a long "aaa" and the game assigns the player, with their
colour in the app. The game scores it just like a USB microphone. It works with the phone screen off.

The console needs internet to be accepted (the same requirement the game had for the code). The official phone app
can no longer be newly paired with the mod installed; phones that were already paired keep working.

## Singing remotely (v8)

Each person at home, with their own copy of the game and the mod, and CantaMic on their phone:

1. One person creates a room in CantaMic ("Sala" tab) and shares the 4-letter code; the others join with it.
2. The app passes the room to their console over the home Wi-Fi: nothing has to be typed on the console.
3. Whoever created the room opens a song: it is the room's song. The others open the same one (another song = singing alone).
4. Each console waits on the player selection screen; whoever created the room presses **"¡Empezar ahora!"** (Start now!) in the app (or ZL+ZR on
   their console) and, after a 3-second countdown, the song starts at the same time in every house.
5. Everyone's scores are shown live in the app, and at the end the podium.

A guest can press ZL+ZR while waiting to sing alone. Without a room or the app, the mod behaves like v6.

### Your friends as one more player (v9)

Each friend in the room appears in your game as a player. The mod connects, inside your own console, one "virtual
phone" per friend to the game's phone microphone system:

1. On the player selection screen, the people at your home sing first (each chooses their avatar with A).
2. After 10 seconds with no windows open, each friend sings a short note and takes the next player (P2, P3...).
   To avoid waiting: **ZL+ZR** on the player selection screen or **"Sumar amigos al juego"** (Add friends to the game) in CantaMic. Accept their avatar
   with A.
3. During the song, their score is the one their console sends, every half second: you see it advance in the bottom bar.
4. In the results they appear with their score, percentage and medal, as if they were singing next to you.

**Their voice on your screen (v10).** Each console sends the analysis of its first player's voice (pitch, energy and
quality, about 10 times per second, very little data) and your game uses it as if your friend were singing into your microphone, half
a second later (the time it takes to arrive): their line is drawn on their staff and their notes light up. The game
compensates that half second just like the delay of any microphone, so the line falls into place. In Classic their
score is still the real one from their console. If a friend has several players at home, the voice of the first one travels and the
best score is shown.

**Feat (v10).** In Feat everyone is one team and the parts are split by player number, the same in every
house. That is why players join in the room's order, the room creator first: in their home the people there sing first
and after 10 seconds the friends join; in the other houses, on entering the selection screen the room creator appears
first and then the people at home sing. With everyone's voice on all screens, their parts fill the team
meter, and items, hearts and medal come out just as if they were together.

Optional: a fixed room in `sd:/letssing/duo.ini` (`server=<IP>`, `port=47900`, `name=Ana`, `code=FAMILIA`).

## Install / remove

1. Download the Switch 1 zip (`…_switch1_atmosphere.zip`) of the latest version from [Releases](../../releases/latest).
   For the Switch 2 use `…_switch2_nx2flow.zip` and follow the table in the release notes.
2. Unzip it to the root of the SD card. You get these two files:
   ```
   sd:/atmosphere/contents/0100EE4020D18000/exefs/subsdk9
   sd:/atmosphere/contents/0100EE4020D18000/exefs/main.npdm
   ```
3. Open the game normally (with Atmosphère). If it was open, close it completely and open it again: the mod is
   loaded when the game starts.

To update from an earlier version of the mod, just replace `subsdk9`; `main.npdm` is the same in all of them.

To remove it, delete the folder `sd:/atmosphere/contents/0100EE4020D18000`. It does not touch the songs (the song
patch goes in the DLC folder) or the save data.

### Why it ships `main.npdm`

`main.npdm` is the game's (v131072) with **only 4 system calls added**: `0x40`, `0x43`, `0x74` and `0x75`.
exlaunch needs them to install its hooks. Without them, the game closes on launch with "Undefined System Call
0x74" in `atmosphere/crash_reports`. All other permissions are identical to the original (compared field by field).

## Building

You need Linux (or WSL) with `git`, `make`, `python3` and [devkitPro](https://devkitpro.org/wiki/Getting_Started)
(devkitA64 and `switch-tools`, which includes `npdmtool`).

```
./build.sh
```

The script downloads [exlaunch](https://github.com/shadowninja108/exlaunch) into `build/` and pins it to commit
`f9f4b0d`. Then it applies `exlaunch.patch`, copies `source/main.cpp`, compiles and generates
`dist/letssing2026_saltar_intro.zip` with `subsdk9` and `main.npdm`. Optional variables:

| Variable | Default | Purpose |
|---|---|---|
| `DEVKITPRO` | `/opt/devkitpro` | where devkitPro is |
| `EXLAUNCH_URL` | the exlaunch repository | use a local clone of exlaunch, without downloading it |
| `GAME_EXEFS` | (required with `--static`) | folder with the exefs of the v131072 update from your dump (`main`, `main.npdm`, `rtld`, `sdk`, `subsdk0`) |

`./build.sh --static` generates the fixed-hook variant (`dist-static/`: `subsdk9` and the `exefs_patches` patch), which
is the one used by Android (peanuts-native), the Switch 2 with kaiHEN and Atmosphère without `main.npdm`. It needs `GAME_EXEFS`: the
builder of [letssing-port](https://github.com/leleletus/letssing-port) extracts it by itself from your dump.

The build is **reproducible**: build paths do not end up inside the binary
(`-ffile-prefix-map`) and the exlaunch folders are always linked in the same order, so the same commit gives the
same `subsdk9` byte for byte on any machine.

The folder path cannot contain apostrophes: the exlaunch Makefile fails with them.

`exlaunch.patch` changes three things: the game ID in `config.mk`; a gcc 16 warning that must not be an error; and the
symbol `g_LookupGlobalManualFunctionPointer`, which becomes weak because this game's SDK does not export it.

### Generating `main.npdm` from your own dump

```
python3 tools/npdm2json.py "<exefs de la actualización>/main.npdm" > juego.json
# add "svc40", "svc43", "svc74" and "svc75" to "syscalls" (npdm/main_npdm.json already has them)
npdmtool juego.json main.npdm
```

(`<exefs de la actualización>` = the exefs folder of the update.) Another option is `python3 tools/npdm_svc.py juego.npdm main.npdm 0x40,0x43,0x74,0x75`. It enables those calls
directly in the binary file and touches nothing else.

## Adapting it to another version

Function names do not change between versions, but their addresses do:

1. Get `exefs/main` and `global-metadata.dat` from the new version (nxdumptool on the console, with the update
   installed) and run both through [Il2CppDumper](https://github.com/Perfare/Il2CppDumper).
2. In `dump.cs`, find the addresses (RVA) of the functions in the `offsets` block of `source/main.cpp`:
   `InGameClassic.UpdateVx`, `InGameSimple.UpdateVx`, `InGameSimple.SetTime`, `KaraokeManager.get_Instance` and
   `KaraokeManager.get_KTime`. Also check the fields (`InGame.songEnd`, `InGame.karaokeTime`,
   `KaraokeManager.KaraokeSong`, `KaraokeSong.KaraokeNotes`, `KaraokeSong.KaraokeNotesAll`,
   `KaraokeObject.StartTime`, `KaraokeObject.EndTime`).
   For the random song: `SongsScreen.UpdateVx`, the `get_Instance` of `GameManager`, `SortManager`,
   `SuggestionsManager` and `PlaylistManager`, `GameSong.get_IsLocked` and `get_CanRetrieveData`,
   `GridSongCover.get_Song`, the fields of `SongsScreen`, `SongsGrid`, `GridSongCategory` and `BaseHubCategory`, the
   slots of `set_CurrentGameSong` and `GoTo` in the `GameManager` virtual table (`Slot` in `dump.cs`: 0x138 +
   16 × slot) and, by disassembling, the cell of the text `"PlayerSelection4P"`, the function that initializes those
   cells and the write barrier (all three can be seen in `SongsScreen.UpdateVx`, where the game chooses the song).
   For the microphones: the instruction `mov w8, #2` in the `MicrophoneManager` constructor that sets `MaxMicrophones`
   (`mics::MaxMicrophonesInst`); the mod only changes it if it finds the original one, so on another version it touches nothing.
3. Rebuild `main.npdm` with the new version's one (see above). Update the build ID and version in this README.

## Offline (v11)

To play without internet or on a local network (LAN) without internet access, for example with CantaMic and rooms at home:

| Game notice | With the mod |
|---|---|
| "Please link your Nintendo Account" (unlinked account) or error **2123-0011** (linked account that cannot reach Nintendo's servers) at startup | It is answered as if **Cancel** were pressed: the game continues without signing in to the Nintendo account. The phone code and the rooms belong to the mod and do not need it |
| «Comprueba tu conexión a internet» (Spanish UI: "Check your internet connection") on entering the karaoke area or other screens | It does not appear; the online parts report it themselves if used |
| «Imposible acceder a los datos en línea de la canción» (Spanish UI: "Unable to access the song's online data") on the Karaoke card | It goes straight to Classic/Feat, as when the connection works |

These still appear, on purpose: "there is a mandatory update" and "restricted account". Fest and online Career
need internet. Hooks: `NetworkServiceAccount.EnsureAvailable`, `GameScreen.CheckInternet` and
`KaraokeHubLoading.DisplayError`. Tested on the Switch 2 (nx2-flow) with Wi-Fi without a connection and on a LAN without
internet, and on the Switch 1 (Atmosphère) with the account linked and Nintendo blocked.

## Switch 2 (nx2-flow)

With [nx2-flow](https://github.com/Olmectron/nx2-flow) (game loader) the fixed-hook variant is used (`./build.sh
--static`), always both files **from the same build**:

```text
/nx2-flow/0100ee4020d18000/modsets/letssing_mod/exefs/subsdk9
/nx2-flow/0100ee4020d18000/exefs_patches/letssing_mod/1C344DD17322D4FA3E8F50063340C7D0.ips
```

and the mod checked in the game options (Mods). The `.ips` changes when the mod code changes: do not mix
files from different versions. USB microphones need a Switch 1 donor title with `audin` (for example
Minecraft).

## Language (v10)

- The game only recognised the exact codes "es", "fr", "de"...: a console in **Spanish (Latin America)**
  ("es-419") or Canadian French started in English. Now any Spanish is Spanish and any French is French.
- On a new save the game asks for the language once (FRANÇAIS, ENGLISH, DEUTSCH, ESPAÑOL, POLSKI) with the
  cursor always on FRANÇAIS. Now the cursor starts on your console's language; you still choose.
- The game has five interface languages: French, English, German, Spanish and Polish (Italian and Japanese appear in
  English).

## Android (v10, fixed-hook variant)

`./build.sh --static` builds the same mod for emulators that do not allow writing game code while it runs
(peanuts-native on Android): the jumps to the mod's functions are written beforehand, with a patch of the executable
(`dist-static/atmosphere/exefs_patches/letssing_mod/<build id>.ips`), and the module carries its trampolines
(`tools/static_hooks.py`). On the console and in Lichii it works the same.

## Pending

- Make the video jump directly: at present, after the jump, it catches up in a moment (you see it fast-forward) and then stays
  in sync.
- HOME on the Switch freezes the game instantly: the room's shared pause does not always reach the others.
- A room friend who did not join the song occupies a slot with 0 % on the other consoles (visual only).
- Tests on real devices and fixed bugs: repository `letssing-port`, `docs/09_SALAS_PRUEBAS.md` (in Spanish).

## Mod versions

| Version | Game | Changes |
|---|---|---|
| v1 (2026-11-01) | Let's Sing 2026 v131072 | First version: ZR/ZL during the intro → 3 s before the first note |
| v2 (2026-11-12) | Let's Sing 2026 v131072 | Also in Feat. Hold ZR/ZL 3 s after the last note → 1 s before the end (results and score as usual) |
| v3 (2026-11-15) | Let's Sing 2026 v131072 | ZL+ZR in the song list → random song from the row where the cursor is |
| v4 (2026-11-15) | Let's Sing 2026 v131072 | The random song comes from the current row in Recommended, Language, Year, Theme and Genre, and from the whole list in Title, Artist and Favorites. Repeating with B and ZL+ZR stays on the same row even if the game moves the cursor |
| v5 (2026-12-01, unpublished) | Let's Sing 2026 v131072 | Test: up to 4 USB microphones and the two microphones of a SingStar adapter as two players. The separation does not work on the console (it mixes the two inputs) |
| v6 (2026-12-01) | Let's Sing 2026 v131072 | Up to 4 USB microphones (the game only supported 2), without the v5 separation. Skip the ending: hold ZL or ZR 1.5 s (previously 3 s), only after the last note. Skip the intro: allowed if more than 3.5 s are left before the first note (previously 6 s); it still goes to 3 s before it |
| v7 (2026-12-08, unpublished) | Let's Sing 2026 v131072 | Duo mode with a fixed group in `duo.ini` (replaced by v8) |
| v8 (2026-12-08, in testing) | Let's Sing 2026 v131072 | The phone-as-microphone code is generated by the console (without the official server) and the CantaMic app is a real game microphone. Remote rooms with a code, synchronized start and live scores. Tested on an emulator; not yet on the console |
| v9 (2026-12-08, in testing) | Let's Sing 2026 v131072 | Friends in the room join as players of your game, with their real score live and in the results (medal included). Fixed a deadlock in the network threads (lock with priorities). Scores every half second. Tested on an emulator |
| v10 (2026-12-09) | Let's Sing 2026 v131072 | Each friend's voice is shown on their staff (pitch injected into the game's analysis, half a second of delay compensated). Friends also in Feat, in the same order in every house. Language: es-419/fr-CA recognised and the first-game selector starts on the console's language. Fixed-hook variant for Android (`--static`). **Tested on the Switch, Android (peanuts), Linux PC and Windows (Wine)**, rooms over the internet across platforms. Rooms: shared pause (anyone pauses or resumes and every house continues together), random song opens the room's one, a console that is behind catches up with the room during the intro, a guest who arrives early waits, friends who arrive late join by themselves and those from the previous song get their slot back, connection with a time limit and a 15 s watchdog (returns to the room by itself), an expired phone code is regenerated by itself. Fixed crashes: Retry with the song held, jump in the middle of a song, friend assigned while the scene is being built, phone that leaves without a microphone, hung link thread (static local), nonexistent import (build.sh now detects it) |
| v11 (2026-12-22) | Let's Sing 2026 v131072 | Random song in shuffle mode: no repeats until all have come up, reset when you start singing. Offline: without the Nintendo account dialog or error 2123-0011, without "check your connection" and without "unable to access online data". Installation on the Switch 2 with nx2-flow. **Tested on the Switch 2 and the Switch 1** |

## Licence

GPL-2.0, the same as exlaunch, on which it is based (see `LICENSE`).

---

[Leer en español](README.es.md)
