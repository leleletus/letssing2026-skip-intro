#include "lib.hpp"
#include "modlog.hpp"
#include "duo.hpp"
#include "companion.hpp"
#include "remote.hpp"
#include "nn/fs.hpp"
#include "nn/os.hpp"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "net.hpp"

namespace nn::fs {
    void SetEnabledAutoAbort(bool enabled);   // with it on, an unexpected fs failure aborts the game
    void Unmount(const char *mount);
}

// The SDK's focus state (one byte: 1 in focus, 2 out of focus, 3 background). Declared here, at the global scope: inside
// namespace duo it named duo::nn::oe::..., an import nobody exports, and the call jumped to 0 (Switch crash, 2026-12-09)
namespace nn::oe { unsigned char GetCurrentFocusState(); }

namespace duo {
namespace {
    namespace off {
        constexpr ptrdiff_t InGame_currentGameSong = 0x88;    // GameSongVariable
        constexpr ptrdiff_t InGame_songEnd = 0xA8;
        constexpr ptrdiff_t InGame_karaokeTime = 0xAC;
        constexpr ptrdiff_t InGame_ingameLayoutSetter = 0xB8;
        constexpr ptrdiff_t IngameLayoutSetter_NbPlayers = 0x20;  // IntOnChangeVariable: players in this song
        constexpr ptrdiff_t IngameLayoutSetter_Players = 0x28;  // List<Player> (all four slots)
        constexpr ptrdiff_t Variable_value = 0x18;            // ScriptableObjectVariable<T>.value (after UnityEngine.Object's m_CachedPtr)
        constexpr ptrdiff_t GameSong_Id = 0x10;               // string (Singable.Id)
        constexpr ptrdiff_t GameSong_Artist = 0x60;
        constexpr ptrdiff_t GameSong_Title = 0x68;
        constexpr ptrdiff_t Player_Index = 0x38;
        constexpr ptrdiff_t Player_Stats = 0x90;              // PlayerStatsVariable
        constexpr ptrdiff_t PlayerStats_Score = 0x20;         // LinkableInt
        constexpr ptrdiff_t PlayerStats_ScoreMax = 0x28;      // LinkableInt
        constexpr ptrdiff_t PlayerStats_ScorePercentage = 0x30;   // only set at the end of the song
        constexpr ptrdiff_t Linkable_value = 0x10;
        constexpr ptrdiff_t List_items = 0x10, List_size = 0x18, Array_items = 0x20;
        constexpr ptrdiff_t String_length = 0x10, String_chars = 0x14;
        constexpr ptrdiff_t Object_klass = 0x0, Class_name = 0x10;
    }

    constexpr u64 BUTTON_ZL = 1ull << 8, BUTTON_ZR = 1ull << 9;
    constexpr long long HOLD_MAX_MS = 10 * 60 * 1000;   // never hold a song longer than this
    constexpr long long SCORE_EVERY_MS = 500;
    constexpr long long TONE_EVERY_MS = 100;
    constexpr long long PING_EVERY_MS = 2000;

    struct Config {
        char server[64] = {};
        int port = 47900;
        char name[32] = "Jugador";
        char code[32] = {};         // room code (v7: group)
        char link[40] = {};         // shared with the phone that linked this console
        char platform[16] = "switch";
    } s_cfg;                        // written by the home-network thread under s_cfg_lock, read by the network thread
    net::Lock s_cfg_lock;
    std::atomic<bool> s_reconnect{false};
    std::atomic<bool> s_enabled{false};      // a room is configured
    std::atomic<bool> s_in_room{false};      // the server confirmed the room
    std::atomic<bool> s_song_out{false};     // the server says the song in player selection is not the room's
    constexpr int LINK_PORT = 47810;

    /* Shared with the network thread */
    std::atomic<bool> s_connected{false};
    std::atomic<bool> s_have_offset{false};
    std::atomic<long long> s_offset{0};      // server ms - local ms
    std::atomic<long long> s_go_at{0};       // the room's start, server ms (0: none yet)
    std::atomic<bool> s_host{false};
    char s_id[16] = {};

    net::Lock s_out_lock;
    char s_out[4096];
    size_t s_out_len = 0;

    /* Main thread only */
    void *s_held = nullptr;                  // the InGame whose StartSong is held
    long long s_held_since = 0;
    void *s_playing = nullptr;               // the InGame sending scores
    long long s_last_score = 0;
    bool s_end_sent = false;
    bool s_combo_was = true;
    std::atomic<int> s_friend_ms{-1};       // the furthest friend's song time (ms) in its last score, -1: none
    std::atomic<long long> s_friend_at{0};   // when that score arrived (local ms)
    // room pause (network thread writes the requests, main thread takes them)
    std::atomic<long long> s_remote_pause_at{0}, s_remote_resume_at{0};
    bool s_paused = false;                   // main thread: this song is paused
    long long s_quiet_until = 0;             // main thread: a pause or resume made for a friend is not sent back
    net::Lock s_room_lock;
    char s_room_song[64] = {};               // the room's song while it waits (state "waiting"), else empty
    bool s_applying_remote = false;          // main thread: pressing Resume for a friend (not sent back)
    bool s_synced = false;                   // main thread: this song started with the room (not alone)
    bool s_releasing = false;                // starting a held song: Classic's StartSong calls the base one, which must pass

    template<typename T>
    T At(void *object, ptrdiff_t offset) {
        return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
    }

    void Log(const char *fmt, ...) {
        char line[256];
        va_list args;
        va_start(args, fmt);
        int n = vsnprintf(line, sizeof line, fmt, args);
        va_end(args);
        if (n > 0) {
            svcOutputDebugString(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
            modlog::Add(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
        }
    }

    long long LocalMs() {
        u64 tick;
        asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
        return (long long)(tick / 19200);   // the system counter runs at 19.2 MHz
    }

    void Queue(const char *fmt, ...) {
        char line[512];
        va_list args;
        va_start(args, fmt);
        int n = vsnprintf(line, sizeof line - 1, fmt, args);
        va_end(args);
        if (n <= 0 || n >= (int)sizeof line - 1) {
            return;
        }
        line[n++] = '\n';
        s_out_lock.lock();
        if (s_out_len + n <= sizeof s_out) {
            std::memcpy(s_out + s_out_len, line, n);
            s_out_len += n;
        }
        s_out_lock.unlock();
    }

    /* A C# string as JSON-safe ASCII (other characters become '?') */
    void Ascii(void *str, char *out, size_t size) {
        size_t k = 0;
        if (str) {
            int len = At<int>(str, off::String_length);
            const u16 *chars = reinterpret_cast<const u16 *>(reinterpret_cast<uintptr_t>(str) + off::String_chars);
            for (int i = 0; i < len && k + 1 < size; i++) {
                u16 c = chars[i];
                if (c == 0x2018 || c == 0x2019) c = '\'';    // typographic apostrophes, common in titles
                out[k++] = (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') ? (char)c : '?';
            }
        }
        out[k] = 0;
    }

    bool IsSongMode(void *ingame) {
        void *klass = At<void *>(ingame, off::Object_klass);
        const char *name = klass ? At<const char *>(klass, off::Class_name) : nullptr;
        return name && (!std::strcmp(name, "InGameClassic") || !std::strcmp(name, "InGameFeat"));
    }

    void *Song(void *ingame) {
        void *var = At<void *>(ingame, off::InGame_currentGameSong);
        return var ? At<void *>(var, off::Variable_value) : nullptr;
    }

    void *Players(void *ingame, int *count) {
        *count = 0;
        void *setter = At<void *>(ingame, off::InGame_ingameLayoutSetter);
        void *list = setter ? At<void *>(setter, off::IngameLayoutSetter_Players) : nullptr;
        if (!list) {
            return nullptr;
        }
        *count = At<int>(list, off::List_size);
        void *nb = At<void *>(setter, off::IngameLayoutSetter_NbPlayers);
        int playing = nb ? At<int>(nb, off::Variable_value) : 0;
        if (playing > 0 && playing < *count) {
            *count = playing;   // the list keeps all four slots; the first ones are the players of this song
        }
        return At<void *>(list, off::List_items);
    }

    /* "p":[{"i":0,"s":1234,"pct":12.5},...] of every player of the song */
    int ScoresJson(void *ingame, char *out, size_t size) {
        int count = 0, sent = 0;
        void *items = Players(ingame, &count);
        int n = snprintf(out, size, "[");
        for (int i = 0; items && i < count && i < 4 && n < (int)size; i++) {
            void *player = At<void *>(items, off::Array_items + i * sizeof(void *));
            if (player && remote::IsFriendPlayer(At<int>(player, off::Player_Index))) {
                continue;   // a friend from another house: their own console reports them
            }
            void *var = player ? At<void *>(player, off::Player_Stats) : nullptr;
            void *stats = var ? At<void *>(var, off::Variable_value) : nullptr;
            void *score = stats ? At<void *>(stats, off::PlayerStats_Score) : nullptr;
            int points = score ? At<int>(score, off::Linkable_value) : 0;
            void *max = stats ? At<void *>(stats, off::PlayerStats_ScoreMax) : nullptr;
            int most = max ? At<int>(max, off::Linkable_value) : 0;
            float pct = most > 0 ? 100.0f * (float)points / (float)most : 0.0f;
            n += snprintf(out + n, size - n, "%s{\"i\":%d,\"s\":%d,\"pct\":%.1f}", sent++ ? "," : "",
                          player ? At<int>(player, off::Player_Index) : i, points, (double)pct);
        }
        if (n < (int)size - 1) {
            out[n++] = ']';
            out[n] = 0;
        }
        return sent;
    }

    /* ---- network thread ---- */
    using net::SockAddrIn;
    using net::PollFd;

    /* The value after "key": in a one-line JSON object (with or without spaces), or null */
    const char *JsonValue(const char *line, const char *key) {
        char quoted[40];
        snprintf(quoted, sizeof quoted, "\"%s\"", key);
        const char *p = std::strstr(line, quoted);
        if (!p) return nullptr;
        p += std::strlen(quoted);
        while (*p == ' ') p++;
        if (*p != ':') return nullptr;
        p++;
        while (*p == ' ') p++;
        return p;
    }

    long long JsonInt(const char *line, const char *key) {
        const char *p = JsonValue(line, key);
        return p ? std::strtoll(p, nullptr, 10) : 0;
    }

    bool JsonStr(const char *line, const char *key, char *out, size_t size) {
        const char *p = JsonValue(line, key);
        out[0] = 0;
        if (!p || *p != '"') return false;
        size_t k = 0;
        for (p++; *p && *p != '"' && k + 1 < size; p++) out[k++] = *p;
        out[k] = 0;
        return true;
    }

    bool IsType(const char *line, const char *type) {
        char t[24];
        return JsonStr(line, "t", t, sizeof t) && !std::strcmp(t, type);
    }

    void CfgLock() { s_cfg_lock.lock(); }
    void CfgUnlock() { s_cfg_lock.unlock(); }

    /* End of the JSON value (object or array) that starts at p ('{' or '['), strings taken into account */
    const char *JsonEnd(const char *p) {
        int depth = 0;
        bool str = false;
        for (; *p; p++) {
            if (str) {
                if (*p == '\\' && p[1]) p++;
                else if (*p == '"') str = false;
            } else if (*p == '"') {
                str = true;
            } else if (*p == '{' || *p == '[') {
                depth++;
            } else if (*p == '}' || *p == ']') {
                if (--depth == 0) return p;
            }
        }
        return nullptr;
    }

    /* The other games of the room ("games":[{...},...]) as remote::Friend, without this one */
    int ParseFriends(const char *line, const char *host, remote::Friend *out, int max) {
        const char *p = JsonValue(line, "games");
        if (!p || *p != '[') return 0;
        const char *end = JsonEnd(p);
        int n = 0;
        bool me_seen = false, me_host = host && s_id[0] && !std::strcmp(host, s_id);
        p++;
        while (p && end && p < end && n < max) {
            const char *obj = std::strchr(p, '{');
            if (!obj || obj > end) break;
            const char *close = JsonEnd(obj);
            if (!close) break;
            char item[512];
            size_t len = (size_t)(close - obj + 1);
            if (len < sizeof item) {
                std::memcpy(item, obj, len);
                item[len] = 0;
                char id[16], name[32];
                // only top-level keys of the game object matter; "id" and "name" come before "scores"
                if (JsonStr(item, "id", id, sizeof id) && std::strcmp(id, s_id) != 0) {
                    JsonStr(item, "name", name, sizeof name);
                    snprintf(out[n].id, sizeof out[n].id, "%s", id);
                    snprintf(out[n].name, sizeof out[n].name, "%s", name);
                    // the room's order with the host first: before this console if it is the host, or if neither
                    // is the host and it joined the room earlier
                    bool is_host = host && !std::strcmp(id, host);
                    out[n].before = !me_host && (is_host || !me_seen);
                    n++;
                } else if (s_id[0] && !std::strcmp(id, s_id)) {
                    me_seen = true;
                }
            }
            p = close + 1;
        }
        return n;
    }

    /* Best percentage in "p":[{"i":0,"s":..,"pct":45.1},...] */
    float BestPct(const char *line) {
        const char *p = JsonValue(line, "p");
        float best = 0.0f;
        while (p && (p = std::strstr(p, "\"pct\""))) {
            p += 5;
            while (*p == ' ' || *p == ':') p++;
            float v = std::strtof(p, nullptr);
            if (v > best) best = v;
        }
        return best;
    }

    void Handle(const char *line) {
        if (IsType(line, "pong")) {
            long long sent = JsonInt(line, "c"), server = JsonInt(line, "s"), now = LocalMs();
            s_offset = server - (sent + now) / 2;
            s_have_offset = true;
        } else if (IsType(line, "welcome")) {
            JsonStr(line, "id", s_id, sizeof s_id);
            Log("[duo] conectado como %s", s_id);
        } else if (IsType(line, "joined")) {
            char code[32];
            JsonStr(line, "code", code, sizeof code);
            s_in_room = true;
            Log("[duo] en la sala %s", code);
        } else if (IsType(line, "go")) {
            s_go_at = JsonInt(line, "at");
            Log("[duo] salida a las %lld (en %lld ms)", (long long)s_go_at, (long long)s_go_at - (LocalMs() + s_offset));
        } else if (IsType(line, "song")) {
            const char *ok = JsonValue(line, "ok");
            bool in = ok && !std::strncmp(ok, "true", 4);
            const char *room_song = JsonValue(line, "room_song");
            if (!in && room_song && !std::strncmp(room_song, "null", 4)) {
                // the room has no song yet (the host has not chosen): keep waiting, the server
                // lets this game in when the host opens the same song
                s_song_out = false;
                Log("[duo] la sala aún no tiene canción: espera al anfitrión (ZL+ZR para cantar solo)");
            } else {
                s_song_out = !in;
                Log("[duo] la canción %s la de la sala", in ? "es" : "no es");
            }
        } else if (IsType(line, "room")) {
            char host[24];
            JsonStr(line, "host", host, sizeof host);
            s_host = s_id[0] && !std::strcmp(host, s_id);
            {
                char state[16], song[64];
                JsonStr(line, "state", state, sizeof state);
                if (!JsonStr(line, "song", song, sizeof song)) song[0] = 0;
                s_room_lock.lock();
                snprintf(s_room_song, sizeof s_room_song, "%s", !std::strcmp(state, "waiting") ? song : "");
                s_room_lock.unlock();
            }
            remote::Friend friends[remote::MAX];
            remote::SetFriends(friends, ParseFriends(line, host, friends, remote::MAX));
        } else if (IsType(line, "ev")) {
            char k[20], name[40];
            JsonStr(line, "k", k, sizeof k);
            JsonStr(line, "name", name, sizeof name);
            if (!std::strcmp(k, "pause")) {
                s_remote_pause_at = LocalMs();
                Log("[duo] %s pausó la canción: pausa para toda la sala", name);
            } else if (!std::strcmp(k, "resume")) {
                s_remote_resume_at = LocalMs();
                Log("[duo] %s reanudó la canción", name);
            }
        } else if (IsType(line, "tone")) {
            static char v[2100];
            char from[16];
            if (JsonStr(line, "from", from, sizeof from) && JsonStr(line, "v", v, sizeof v)) remote::AddTone(from, v);
        } else if (IsType(line, "scores")) {
            char from[16];
            if (JsonStr(line, "from", from, sizeof from)) remote::SetScore(from, BestPct(line));
            const char *tv = JsonValue(line, "time");
            if (tv && *tv != 'n') {   // "end" has no time (null)
                int ms = (int)(std::strtof(tv, nullptr) * 1000.0f);
                long long now = LocalMs();
                // the furthest friend: a newer score of a friend further behind does not replace it for 2 s
                if (ms > s_friend_ms + (int)(now - s_friend_at) || now - s_friend_at > 2000) {
                    s_friend_ms = ms;
                    s_friend_at = now;
                }
            }
        } else if (IsType(line, "left")) {
            s_in_room = false;
            remote::SetFriends(nullptr, 0);
        } else if (IsType(line, "error")) {
            Log("[duo] el servidor dice: %s", line);
        }
    }

    void NetworkMain(void *) {
        static char in[8192];
        size_t in_len = 0;
        for (int attempt = 0;; attempt++) {
            Config cfg;
            CfgLock();
            cfg = s_cfg;
            s_reconnect = false;
            CfgUnlock();
            u32 addr = 0;
            if (!cfg.server[0] || !cfg.code[0] || !nn::socket::InetAton(cfg.server, reinterpret_cast<::in_addr *>(&addr))) {
                s_enabled = false;
                svcSleepThread(300000000ll);   // no room yet: the phone app can link one at any moment
                attempt = -1;
                continue;
            }
            s_enabled = true;
            int fd = nn::socket::Socket(2, 1, 0);   // AF_INET, SOCK_STREAM
            SockAddrIn sa = { sizeof(SockAddrIn), 2, (u16)((cfg.port >> 8) | (cfg.port << 8)), addr, {} };
            int rc = fd < 0 ? -1 : net::ConnectTimeout(fd, &sa, sizeof sa, 5000);
            if (rc < 0) {
                if (attempt % 10 == 0) {
                    Log("[duo] sin servidor (socket %d, connect %d, error %d); reintento cada 3 s", fd, rc, nn::socket::GetLastError());
                }
                if (fd >= 0) nn::socket::Close(fd);
                for (int i = 0; i < 30 && !s_reconnect; i++) svcSleepThread(100000000ll);
                continue;
            }
            in_len = 0;
            s_out_lock.lock();
            s_out_len = 0;   // nothing from an earlier connection or room
            s_out_lock.unlock();
            Queue("{\"t\":\"hello\",\"v\":2,\"kind\":\"game\",\"name\":\"%s\",\"code\":\"%s\",\"link\":\"%s\"}",
                  cfg.name, cfg.code, cfg.link);
            s_connected = true;
            Log("[duo] servidor %s:%d, sala %s", cfg.server, cfg.port, cfg.code);
            long long last_ping = 0;
            long long last_beat = 0;
            long long last_rx = LocalMs();
            for (;;) {
                if (LocalMs() - last_rx >= 15000) {
                    // the server answers every ping: 15 s of silence is a connection that died without closing
                    // (Wi-Fi or internet gone); a new one finds the room again
                    Log("[duo] el servidor no contesta hace 15 s: reconectando");
                    break;
                }
                if (LocalMs() - last_beat >= 15000) {   // heartbeat in the log: the thread is alive
                    last_beat = LocalMs();
                    Log("[duo] red viva (sala %s, %s)", cfg.code, s_in_room ? "dentro" : "entrando");
                }
                if (s_reconnect) {
                    Log("[duo] la sala cambió: reconectando");
                    break;
                }
                long long now = LocalMs();
                if (now - last_ping >= PING_EVERY_MS) {
                    Queue("{\"t\":\"ping\",\"c\":%lld}", now);
                    last_ping = now;
                }
                char out[4096];
                size_t out_len;
                s_out_lock.lock();
                out_len = s_out_len;
                std::memcpy(out, s_out, out_len);
                s_out_len = 0;
                s_out_lock.unlock();
                if (out_len) {
                    // never a Send that blocks: with the Wi-Fi gone the buffer fills and Send would wait for minutes,
                    // past the silence watchdog. Not writable now: this batch (voice, a score) is dropped
                    PollFd po = { fd, 4, 0 };   // POLLOUT
                    if (nn::socket::Poll(reinterpret_cast<::pollfd *>(&po), 1, 100) > 0 && (po.revents & 4)) {
                        if (nn::socket::Send(fd, out, out_len, 0) != (long)out_len) break;
                    }
                }
                PollFd pf = { fd, 1, 0 };   // POLLIN
                if (nn::socket::Poll(reinterpret_cast<::pollfd *>(&pf), 1, 50) > 0) {
                    long r = nn::socket::Recv(fd, in + in_len, sizeof in - 1 - in_len, 0);
                    if (r <= 0) {
                        break;
                    }
                    last_rx = LocalMs();
                    in_len += r;
                    in[in_len] = 0;
                    char *start = in, *nl;
                    while ((nl = std::strchr(start, '\n'))) {
                        *nl = 0;
                        Handle(start);
                        start = nl + 1;
                    }
                    in_len -= start - in;
                    std::memmove(in, start, in_len);
                    if (in_len >= sizeof in - 1) {
                        in_len = 0;   // a line that long is not ours
                    }
                }
            }
            nn::socket::Close(fd);
            s_connected = false;
            s_in_room = false;
            s_go_at = 0;
            s_host = false;
            if (!s_reconnect) {
                Log("[duo] sin conexión con el servidor; reintentando");
                svcSleepThread(1000000000ll);
            }
        }
    }

    void ReadConfig(const char *text) {
        const char *line = text;
        while (line && *line) {
            const char *end = std::strchr(line, '\n');
            size_t len = end ? (size_t)(end - line) : std::strlen(line);
            char buf[128];
            if (len < sizeof buf) {
                std::memcpy(buf, line, len);
                buf[len] = 0;
                if (len && buf[len - 1] == '\r') buf[len - 1] = 0;
                char *eq = std::strchr(buf, '=');
                if (eq && buf[0] != '#') {
                    *eq = 0;
                    const char *v = eq + 1;
                    auto copy = [&](char *dst, size_t size) {
                        size_t k = 0;
                        for (; v[k] && k + 1 < size; k++) dst[k] = (v[k] == '"' || v[k] == '\\') ? '_' : v[k];
                        dst[k] = 0;
                    };
                    if (!std::strcmp(buf, "server")) copy(s_cfg.server, sizeof s_cfg.server);
                    else if (!std::strcmp(buf, "port")) s_cfg.port = std::atoi(v);
                    else if (!std::strcmp(buf, "name")) copy(s_cfg.name, sizeof s_cfg.name);
                    else if (!std::strcmp(buf, "group") || !std::strcmp(buf, "code")) copy(s_cfg.code, sizeof s_cfg.code);
                    else if (!std::strcmp(buf, "platform")) copy(s_cfg.platform, sizeof s_cfg.platform);
                }
            }
            line = end ? end + 1 : nullptr;
        }
    }

    /* ---- home network: the phone app finds this console and gives it a room (UDP 47810, text "LSLINK1") ---- */
    void LineValue(const char *msg, const char *key, char *out, size_t size) {
        out[0] = 0;
        size_t klen = std::strlen(key);
        for (const char *line = msg; line && *line;) {
            const char *end = std::strchr(line, '\n');
            size_t len = end ? (size_t)(end - line) : std::strlen(line);
            if (len > klen && !std::strncmp(line, key, klen) && line[klen] == '=') {
                size_t k = 0;
                for (size_t i = klen + 1; i < len && k + 1 < size; i++) {
                    char c = line[i];
                    out[k++] = (c == '"' || c == '\\' || c == '\r') ? '_' : c;
                }
                out[k] = 0;
                return;
            }
            line = end ? end + 1 : nullptr;
        }
    }

    void LinkMain(void *) {
        int fd = -1;
    reopen:
        for (;;) {
            fd = nn::socket::Socket(2, 2, 0);   // AF_INET, SOCK_DGRAM
            SockAddrIn any = { sizeof(SockAddrIn), 2, (u16)((LINK_PORT >> 8) | ((LINK_PORT & 0xFF) << 8)), 0, {} };
            if (fd >= 0 && nn::socket::Bind(fd, reinterpret_cast<const ::sockaddr *>(&any), sizeof any) == 0) {
                break;
            }
            Log("[duo] no se pudo abrir el puerto %d (error %d); reintento", LINK_PORT, nn::socket::GetLastError());
            if (fd >= 0) nn::socket::Close(fd);
            svcSleepThread(5000000000ll);
        }
        Log("[duo] esperando la app en el puerto UDP %d", LINK_PORT);
        static char msg[1024], reply[512];
        int errors = 0;
        for (;;) {
            SockAddrIn from = {};
            unsigned int from_len = sizeof from;
            long n = nn::socket::RecvFrom(fd, msg, sizeof msg - 1, 0, reinterpret_cast<::sockaddr *>(&from), &from_len);
            if (n <= 0) {
                // a socket that keeps failing (the system's network restarted, the socket closed under us) is opened
                // again: without it the phone app could never reach this console
                int err = nn::socket::GetLastError();
                if (err != 4 && err != 11 && ++errors >= 20) {   // EINTR (Android pauses threads), EAGAIN: normal
                    Log("[duo] el puerto UDP %d dejó de funcionar (error %d): lo abro de nuevo", LINK_PORT, err);
                    nn::socket::Close(fd);
                    fd = -1;
                    goto reopen;
                }
                svcSleepThread(100000000ll);
                continue;
            }
            errors = 0;
            msg[n] = 0;
            int len = 0;
            if (!std::strncmp(msg, "LSLINK1 FIND", 12)) {
                char ccode[16] = "";
                int cport = 0;
                companion::Info(ccode, sizeof ccode, &cport, true);
                CfgLock();
                len = snprintf(reply, sizeof reply,
                               "LSLINK1 HERE\nplatform=%s\nname=%s\nroom=%s\nlink=%s\nserver=%d\ncport=%d\nccode=%s\n"
                               "friends=%d\njoined=%d\nselect=%d\n",
                               s_cfg.platform, s_cfg.name, s_cfg.code, s_cfg.link, s_in_room ? 1 : 0, cport, ccode,
                               remote::Count(), remote::Joined(), remote::InPlayerSelection() ? 1 : 0);
                CfgUnlock();
            } else if (!std::strncmp(msg, "LSLINK1 ROOM", 12)) {
                char server[64], port[8], code[32], link[40], name[32];
                LineValue(msg, "server", server, sizeof server);
                LineValue(msg, "port", port, sizeof port);
                LineValue(msg, "code", code, sizeof code);
                LineValue(msg, "link", link, sizeof link);
                LineValue(msg, "name", name, sizeof name);
                u32 check = 0;
                if (code[0] && nn::socket::InetAton(server, reinterpret_cast<::in_addr *>(&check))) {
                    int p = std::atoi(port) > 0 ? std::atoi(port) : 47900;
                    CfgLock();
                    bool same = !std::strcmp(s_cfg.server, server) && s_cfg.port == p &&
                                !std::strcmp(s_cfg.code, code) && !std::strcmp(s_cfg.link, link);
                    snprintf(s_cfg.server, sizeof s_cfg.server, "%s", server);
                    s_cfg.port = p;
                    snprintf(s_cfg.code, sizeof s_cfg.code, "%s", code);
                    snprintf(s_cfg.link, sizeof s_cfg.link, "%s", link);
                    if (name[0]) snprintf(s_cfg.name, sizeof s_cfg.name, "%s", name);
                    CfgUnlock();
                    if (!same) {
                        s_reconnect = true;
                        Log("[duo] la app pide la sala %s en %s:%d", code, server, p);
                    }
                    len = snprintf(reply, sizeof reply, "LSLINK1 OK\nroom=%s\n", code);
                } else {
                    len = snprintf(reply, sizeof reply, "LSLINK1 ERROR\nmsg=datos incompletos\n");
                }
            } else if (!std::strncmp(msg, "LSLINK1 ADD", 11)) {
                remote::RequestJoin();   // the app's "Sumar amigos": same as ZL+ZR in the player selection
                len = snprintf(reply, sizeof reply, "LSLINK1 OK\nfriends=%d\njoined=%d\n", remote::Count(),
                               remote::Joined());
            } else if (!std::strncmp(msg, "LSLINK1 LOG", 11)) {
                // the mod's last log lines, in packets of up to 1200 bytes ("LSLINK1 LOG <first line>" for the next ones)
                static char logs[1300];
                int first = std::atoi(msg + 11), next = 0;
                int k = snprintf(logs, sizeof logs, "LSLINK1 LOGS\n");
                k += modlog::Lines(first, logs + k, 1200, &next);
                k += snprintf(logs + k, sizeof logs - k, "next=%d\n", next);
                nn::socket::SendTo(fd, logs, k, 0, reinterpret_cast<const ::sockaddr *>(&from), from_len);
            } else if (!std::strncmp(msg, "LSLINK1 LEAVE", 13)) {
                char link[40];
                LineValue(msg, "link", link, sizeof link);
                CfgLock();
                bool mine = !s_cfg.link[0] || !std::strcmp(s_cfg.link, link);
                if (mine) s_cfg.code[0] = 0;
                CfgUnlock();
                if (mine) {
                    remote::SetFriends(nullptr, 0);
                    s_reconnect = true;
                    Log("[duo] la app sacó a esta consola de la sala");
                }
                len = snprintf(reply, sizeof reply, "LSLINK1 OK\n");
            }
            if (len > 0) {
                nn::socket::SendTo(fd, reply, len, 0, reinterpret_cast<const ::sockaddr *>(&from), from_len);
            }
        }
    }

    alignas(0x1000) u8 s_stack[0x10000];
    nn::os::ThreadType s_thread;
    alignas(0x1000) u8 s_link_stack[0x8000];
    nn::os::ThreadType s_link_thread;
}


/* sd:/letssing/duo.ini into `text`; false without it. A missing SD access or file must never stop the game: the SDK's
   automatic abort on fs failures is off while it looks (the game runs with it on, as it was). */
bool ReadConfigFile(char *text, size_t size) {
    nn::fs::SetEnabledAutoAbort(false);
    bool ok = false;
    if (R_SUCCEEDED(nn::fs::MountSdCardForDebug("lsduo"))) {
        nn::fs::FileHandle file;
        if (R_SUCCEEDED(nn::fs::OpenFile(&file, "lsduo:/letssing/duo.ini", 1))) {
            long length = 0;
            if (R_SUCCEEDED(nn::fs::GetFileSize(&length, file)) && length > 0 && length < (long)size &&
                R_SUCCEEDED(nn::fs::ReadFile(file, 0, text, length))) {
                text[length] = 0;
                ok = true;
            }
            nn::fs::CloseFile(file);
        }
        nn::fs::Unmount("lsduo");
    }
    nn::fs::SetEnabledAutoAbort(true);
    return ok;
}

/* Once the game's network is up (its code request or the first song list), never from exl_main: the game registers its
   fs allocator in nnMain, and any fs call before that made nnMain abort (2002-6459, Lichii 2026-12-08). Without
   duo.ini and without the app nothing changes: the threads only wait. */
void Install() {
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    static char text[1024];
    if (ReadConfigFile(text, sizeof text)) {
        ReadConfig(text);
        Log("[duo] duo.ini: %s, sala %s, servidor %s:%d", s_cfg.name, s_cfg.code[0] ? s_cfg.code : "-",
            s_cfg.server[0] ? s_cfg.server : "-", s_cfg.port);
    }
    if (R_SUCCEEDED(nn::os::CreateThread(&s_thread, NetworkMain, nullptr, s_stack, sizeof s_stack, 20))) {
        nn::os::StartThread(&s_thread);
    } else {
        Log("[duo] no se pudo crear el hilo de red");
    }
    if (R_SUCCEEDED(nn::os::CreateThread(&s_link_thread, LinkMain, nullptr, s_link_stack, sizeof s_link_stack, 22))) {
        nn::os::StartThread(&s_link_thread);
    } else {
        Log("[duo] no se pudo crear el hilo de la red local");
    }
}

bool HoldStart(void *ingame) {
    Install();
    if (s_releasing || !s_enabled || !s_connected || !s_in_room || !ingame || !IsSongMode(ingame)) {
        return false;
    }
    if (s_held == ingame) {
        return true;
    }
    void *song = Song(ingame);
    char id[64], title[96], artist[64];
    Ascii(song ? At<void *>(song, off::GameSong_Id) : nullptr, id, sizeof id);
    Ascii(song ? At<void *>(song, off::GameSong_Title) : nullptr, title, sizeof title);
    Ascii(song ? At<void *>(song, off::GameSong_Artist) : nullptr, artist, sizeof artist);
    int players = 0;
    Players(ingame, &players);
    players -= remote::Joined();   // the friends' virtual phones are reported by their own consoles
    s_go_at = 0;
    s_song_out = false;
    Queue("{\"t\":\"enter\",\"song\":\"%s\",\"title\":\"%s - %s\"}", id, artist, title);
    Queue("{\"t\":\"ready\",\"players\":%d}", players > 0 ? players : 1);
    s_held = ingame;
    s_held_since = LocalMs();
    s_friend_ms = -1;
    remote::SongStarting();
    s_paused = false;
    s_remote_pause_at = 0;
    s_remote_resume_at = 0;
    remote::ResetScores();
    s_combo_was = true;
    Log("[duo] canción %s (%s - %s), %d jugador(es): esperando la salida de la sala", id, artist, title, players);
    return true;
}

float CatchUp(void *ingame, float limit) {
    // A friend who skipped the intro leaves this console behind: it jumps to the furthest friend's time, never back,
    // never while paused, and only before the first note (limit). A jump with notes running breaks the game's
    // note chunks (ChunkController.EndChunk on a null one, seen on Android): after a pause mid-song the consoles
    // stay apart until the next song; the one behind still draws the friend's voice (it searches the whole ring).
    constexpr float BEHIND_S = 1.5f, RUNNING_S = 1.0f, GAP_S = 5.0f, END_MARGIN_S = 4.0f;
    static void *song = nullptr;
    static float last_clock = 0.0f;
    static long long running_since = 0, last_jump = 0;
    if (!ingame || s_playing != ingame || !s_synced || s_end_sent || !s_connected) {
        song = nullptr;
        return -1.0f;
    }
    long long now = LocalMs();
    float clock = At<float>(ingame, off::InGame_karaokeTime);
    if (song != ingame || clock < last_clock) {
        song = ingame;
        running_since = now;
        last_jump = 0;
    } else if (clock == last_clock) {
        running_since = now;   // paused (menu, a microphone gone): wait until it runs again
    }
    last_clock = clock;
    int fms = s_friend_ms;
    long long age = now - s_friend_at;
    if (fms < 0 || age > 2000 || now - running_since < (long long)(RUNNING_S * 1000) ||
        (last_jump && now - last_jump < (long long)(GAP_S * 1000))) {
        return -1.0f;
    }
    float target = fms / 1000.0f + age / 1000.0f;
    float end = At<float>(ingame, off::InGame_songEnd);
    if (clock <= 0.0f || target - clock < BEHIND_S || target > limit || (end > 0.0f && target > end - END_MARGIN_S)) {
        return -1.0f;
    }
    last_jump = now;
    Log("[duo] esta consola va %.1f s detrás de la sala: salta a %.1f s", (double)(target - clock), (double)target);
    return target;
}

namespace {
    bool Singing(void *ingame) {   // this song is the room's and runs (not held, not over)
        return ingame && s_playing == ingame && s_synced && !s_end_sent && s_connected && s_in_room;
    }
}

void OnPaused(void *ingame) {
    if (!Singing(ingame)) return;
    long long now = LocalMs();
    bool was = s_paused;
    s_paused = true;
    if (was || now < s_quiet_until) return;
    Queue("{\"t\":\"ev\",\"k\":\"pause\",\"a\":%.2f}", (double)At<float>(ingame, off::InGame_karaokeTime));
    Log("[duo] pausa: la sala también pausa");
}

void OnResumed(void *ingame) {
    if (!ingame || s_playing != ingame) return;
    s_paused = false;   // the room heard of it when "Resume" was pressed (OnResumePressed)
}

void OnResumePressed() {
    // sent when the countdown starts, not after it (ResumeVx): every house counts down at the same time
    if (!s_paused || !Singing(s_playing) || s_applying_remote) return;
    Queue("{\"t\":\"ev\",\"k\":\"resume\"}");
    Log("[duo] reanudar: la sala también reanuda");
}

bool TakeRemotePause(void *ingame) {
    long long at = s_remote_pause_at, now = LocalMs();
    if (!at) return false;
    s_remote_pause_at = 0;
    if (now - at > 3000 || s_paused || !Singing(ingame)) return false;   // late, already paused, or not singing
    s_quiet_until = now + 1500;
    return true;
}

bool FocusLost(void *ingame) {
    // HOME on the console or the Android app sent to the background: the system stops the game a moment later and the
    // other houses would sing on alone. Pausing here (the game's own pause) pauses the whole room first. The value the
    // song started with is "in focus" (whatever its number); a change from it is the focus lost.
    static void *song = nullptr;
    static int base = -1, last = -1;
    if (!Singing(ingame)) return false;
    int focus = ::nn::oe::GetCurrentFocusState();
    if (song != ingame) {
        song = ingame;
        base = last = focus;
        Log("[duo] foco al empezar la canción: %d", focus);
    }
    bool lost = !s_paused && focus != base && last == base;
    if (focus != last) Log("[duo] el foco cambió: %d -> %d", last, focus);
    last = focus;
    if (lost) Log("[duo] la consola perdió el foco: pausa para toda la sala");
    return lost;
}

bool TakeRemoteResume() {
    long long at = s_remote_resume_at, now = LocalMs();
    if (!at) return false;
    s_remote_resume_at = 0;
    if (now - at > 3000 || !s_paused) return false;
    return true;
}

void ApplyingRemote(bool on) {
    s_applying_remote = on;
}

bool RoomSong(char *id, size_t size) {
    if (!s_enabled || !s_connected || !s_in_room) return false;
    s_room_lock.lock();
    snprintf(id, size, "%s", s_room_song);
    s_room_lock.unlock();
    return id[0] != 0;
}

bool Held(void *ingame) {
    // "Repeat" restarts the song in the same scene: its clock still says the end of the last run until StartSong.
    // Updating that scene while held fires the old position's events (a rap part) on objects not set up yet: crash.
    return ingame && s_held == ingame;
}

void Frame(void *ingame, StartSongFn start_song, u64 buttons) {
    if (!ingame || (!s_enabled && s_held != ingame)) {
        return;
    }
    long long now = LocalMs();
    if (s_held == ingame) {
        bool combo = (buttons & BUTTON_ZL) && (buttons & BUTTON_ZR);
        bool pressed = combo && !s_combo_was;
        s_combo_was = combo;
        static bool plus_was = true;
        bool plus = (buttons & (1ull << 10)) != 0;   // +: the game cannot pause a held song (its Update waits too)
        bool plus_pressed = plus && !plus_was;
        plus_was = plus;
        const char *why = nullptr;
        long long go = s_go_at;
        if (!s_enabled) {
            why = "sin sala: la app la quitó";
        } else if (!s_connected) {
            why = "sin servidor";
        } else if (s_song_out) {
            why = "sola: la sala canta otra canción";
        } else if (go && s_have_offset && now + s_offset >= go) {
            why = "salida de la sala";
        } else if (pressed && s_host) {
            Queue("{\"t\":\"start\"}");   // the room answers with "go" for everyone
        } else if (pressed || plus_pressed) {
            Queue("{\"t\":\"leave\"}");
            why = plus_pressed ? "sola: + mientras esperaba" : "sola, fuera de la sala";
        } else if (now - s_held_since > HOLD_MAX_MS) {
            why = "demasiada espera";
        }
        if (why) {
            Log("[duo] empieza la canción (%s)", why);
            s_held = nullptr;
            s_playing = ingame;
            s_synced = !std::strcmp(why, "salida de la sala");
            s_end_sent = false;
            s_last_score = now;
            s_releasing = true;
            start_song(ingame, nullptr);
            s_releasing = false;
        }
        return;
    }
    if (s_playing != ingame || !s_connected || s_end_sent) {
        return;
    }
    float clock = At<float>(ingame, off::InGame_karaokeTime);
    float end = At<float>(ingame, off::InGame_songEnd);
    bool ended = end > 0.0f && clock >= end - 0.25f;
    static long long last_tone = 0;
    if (now - last_tone >= TONE_EVERY_MS && remote::Count() > 0) {   // this house's voice, for the friends' screens
        char v[440];
        if (remote::TakeTone(v, sizeof v) > 0) Queue("{\"t\":\"tone\",\"v\":\"%s\"}", v);
        last_tone = now;
    }
    if (ended || now - s_last_score >= SCORE_EVERY_MS) {
        char scores[400];
        ScoresJson(ingame, scores, sizeof scores);
        if (ended) {
            Queue("{\"t\":\"end\",\"p\":%s}", scores);
            Log("[duo] fin: %s", scores);
            s_end_sent = true;
        } else {
            Queue("{\"t\":\"score\",\"time\":%.1f,\"p\":%s}", (double)clock, scores);
        }
        s_last_score = now;
    }
}

}  // namespace duo
