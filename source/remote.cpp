#include "lib.hpp"
#include "modlog.hpp"
#include "remote.hpp"
#include "companion.hpp"
#include "net.hpp"
#include "nn/os.hpp"

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace remote {
namespace {
    namespace off {
        // Linkable<int>.set_Value(int), virtual slot 5: called through the object's vtable, with the MethodInfo that the
        // vtable gives (IL2CPP's generic code reads it; a null one crashed the game, 2026-12-08)
        constexpr ptrdiff_t Class_vtable = 0x138;                   // VirtualInvokeData { methodPtr, method } per slot
        constexpr int Linkable_set_Value_slot = 5;
        constexpr ptrdiff_t InGame_ingameLayoutSetter = 0xB8;
        constexpr ptrdiff_t IngameLayoutSetter_Players = 0x28;     // List<Player>
        constexpr ptrdiff_t Player_Index = 0x38;
        constexpr ptrdiff_t Player_Stats = 0x90;                   // PlayerStatsVariable
        constexpr ptrdiff_t Variable_value = 0x18;
        constexpr ptrdiff_t PlayerStats_Index = 0x14;
        // What the results screen shows: TeamStats (in Classic each player is a team of one, same index).
        // TeamStats.CompileData: ScoreTeamPercentage (+0x40) = ScoreTeam / ScoreTeamMax * 100, then the medal.
        constexpr ptrdiff_t TeamStats_Index = 0x14;
        constexpr ptrdiff_t TeamStats_ScoreTeam = 0x30;           // LinkableInt
        constexpr ptrdiff_t TeamStats_ScoreTeamMax = 0x38;        // LinkableInt
        constexpr ptrdiff_t PlayerStats_Score = 0x20;              // LinkableInt
        constexpr ptrdiff_t PlayerStats_ScoreMax = 0x28;
        constexpr ptrdiff_t Linkable_value = 0x10;
        constexpr ptrdiff_t List_items = 0x10, List_size = 0x18, Array_items = 0x20;
        // PlayerController: the voice analysis of one player (letssing-port/docs/07_RE_TONO_Y_FEAT.md)
        constexpr ptrdiff_t PlayerController_Player = 0x20;
        constexpr ptrdiff_t PlayerController_time = 0xB0;          // analysis time, s (song time minus the microphone delay)
        constexpr ptrdiff_t PlayerController_energy = 0xC4;
        constexpr ptrdiff_t PlayerController_quality = 0xC8;
    }

    // LiteNetLib 0.9.5 packet properties and the game's message types (letssing-port/docs/05_COMPANION_RE.md)
    constexpr int UNRELIABLE = 0, CHANNELED = 1, ACK = 2, PING = 3, PONG = 4, CONNECT_REQUEST = 5, CONNECT_ACCEPT = 6,
                  DISCONNECT = 7, MTU_CHECK = 9, MTU_OK = 10, MERGED = 12;
    constexpr int MIC_ON = 48, MIC_OFF = 49, MSG_DISCONNECT = 56, ASSIGN = 54, AUDIO_DATA = 59, UNASSIGN = 67,
                  MSG_PING = 68, MIC_SPECS = 70;
    constexpr int RATE = 24000, FRAME = 480;          // 20 ms
    constexpr long long SING_MS = 4000;               // how long a virtual phone sings to be assigned
    constexpr int SING_AMPLITUDE = 15000;             // about -7 dBFS: the game needs a clear voice to assign

    struct Mic {
        // set by the room thread
        char id[16];
        char name[32];
        bool wanted;
        // network thread only
        int fd = -1;
        int state;                // 0 off, 1 connecting, 2 connected
        int conn;
        long long ticks;          // ConnectRequest time (LiteNetLib's connection id)
        long long last_try, last_rx, last_keep;
        bool mic_on;
        bool rejoin;              // reconnected to be listened to: sings as soon as the game turns its microphone on
        double phase;
        u16 win_start[8];
        u64 win_bits[8];
        bool win_used[8];
        // shared
        std::atomic<int> player{-1};      // 0-3 once the game assigned it
        std::atomic<int> pct10{0};        // friend's score, tenths of a percent
        std::atomic<long long> sing_until{0};
        std::atomic<bool> before{false};  // in the room's order before this console (the host first)
        std::atomic<bool> confirm{false}; // had a player in the last song: a new player selection wants it to sing again
        // the friend's voice: the room thread writes, the main thread reads (one writer, one reader)
        struct Tone { int t, hz10, e, q; };
        static constexpr unsigned TONES = 1024;   // about 17 s at 60 samples a second
        Tone tones[TONES];
        std::atomic<unsigned> tone_w{0};
    };

    Mic s_mics[MAX];
    net::Lock s_lock;                   // guards id/name/wanted
    std::atomic<unsigned> s_offered{0};         // friends already asked to join in this visit to the player selection
    std::atomic<unsigned> s_join{0};            // virtual phones (bits) that take the next free players
    std::atomic<int> s_count{0};
    bool s_started = false;
    std::atomic<long long> s_last_select{0};       // last frame of the player selection
    std::atomic<long long> s_last_song{0};         // last frame of a song
    std::atomic<bool> s_select_classic{true};      // the player selection is for Classic
    bool s_combo_was = true;
    alignas(0x1000) u8 s_stack[0x8000];
    nn::os::ThreadType s_thread;

    void Log(const char *fmt, ...) {
        char line[200];
        va_list args;
        va_start(args, fmt);
        int n = vsnprintf(line, sizeof line, fmt, args);
        va_end(args);
        if (n > 0) {
            svcOutputDebugString(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
            modlog::Add(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
        }
    }

    void Lock() { s_lock.lock(); }
    void Unlock() { s_lock.unlock(); }

    template<typename T>
    T At(void *object, ptrdiff_t offset) {
        return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
    }

    void Put16(u8 *p, int v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
    void Put32(u8 *p, u32 v) { for (int i = 0; i < 4; i++) p[i] = (u8)(v >> (8 * i)); }
    void Put64(u8 *p, u64 v) { for (int i = 0; i < 8; i++) p[i] = (u8)(v >> (8 * i)); }

    u8 Header(Mic &m, int prop) { return (u8)((prop & 0x1F) | (m.conn << 5)); }

    void Send(Mic &m, const u8 *data, int len) { nn::socket::Send(m.fd, data, len, 0); }

    void SendMessage(Mic &m, int type, const u8 *body, int len) {
        u8 buf[16];
        buf[0] = Header(m, UNRELIABLE);
        buf[1] = (u8)type;
        if (len > 0) std::memcpy(buf + 2, body, len);
        Send(m, buf, 2 + len);
    }

    void Close(Mic &m, bool polite) {
        if (m.fd >= 0) {
            if (polite && m.state == 2) {
                SendMessage(m, MSG_DISCONNECT, nullptr, 0);
                u8 d[9];
                d[0] = Header(m, DISCONNECT);
                Put64(d + 1, (u64)m.ticks);
                Send(m, d, 9);
            }
            nn::socket::Close(m.fd);
        }
        m.fd = -1;
        m.state = 0;
        m.mic_on = false;
        m.player = -1;
    }

    bool Open(Mic &m, int port) {
        m.fd = nn::socket::Socket(net::AF_INET, net::SOCK_DGRAM, 0);
        if (m.fd < 0) return false;
        u32 loopback = 0x0100007F;    // 127.0.0.1, network order
        auto sa = net::Addr(loopback, port);
        if (nn::socket::Connect(m.fd, reinterpret_cast<const ::sockaddr *>(&sa), sizeof sa) < 0) {
            Close(m, false);
            return false;
        }
        m.state = 1;
        m.last_rx = net::NowMs();
        m.conn = (int)(net::NowMs() & 3);
        m.ticks = 621355968000000000ll + net::NowMs() * 10000ll + (long long)(&m - s_mics);
        m.last_try = 0;
        std::memset(m.win_used, 0, sizeof m.win_used);
        return true;
    }

    void ConnectRequest(Mic &m, const char *code, int port) {
        u8 p[64];
        int klen = (int)std::strlen(code);
        if (klen > 24) klen = 24;
        p[0] = Header(m, CONNECT_REQUEST);
        Put32(p + 1, 11);                       // ProtocolId of LiteNetLib 0.9.5
        Put64(p + 5, (u64)m.ticks);
        p[13] = 16;                             // .NET SocketAddress of 127.0.0.1:port
        p[14] = 2; p[15] = 0; p[16] = (u8)(port >> 8); p[17] = (u8)port;
        p[18] = 127; p[19] = 0; p[20] = 0; p[21] = 1;
        std::memset(p + 22, 0, 8);
        Put32(p + 30, (u32)klen);
        std::memcpy(p + 34, code, klen);
        Send(m, p, 34 + klen);
    }

    void SendAck(Mic &m, int chan) {
        u8 a[12];
        a[0] = Header(m, ACK);
        Put16(a + 1, m.win_start[chan]);
        a[3] = (u8)chan;
        Put64(a + 4, m.win_bits[chan]);
        Send(m, a, 12);
    }

    int Digit(const u8 *s, int n) {
        for (int i = n - 1; i >= 0; i--) {
            if (s[i] >= '1' && s[i] <= '9') return s[i] - '1';
        }
        return -1;
    }

    void User(Mic &m, const u8 *d, int len) {
        if (len < 1) return;
        int type = d[0];
        if (type == MIC_ON) {
            m.mic_on = true;
            if (m.rejoin && m.player < 0) {
                m.rejoin = false;
                m.sing_until = net::NowMs() + SING_MS;
            }
        } else if (type == MIC_OFF) {
            m.mic_on = false;
        } else if (type == ASSIGN && len >= 5) {
            int n = (int)(d[1] | d[2] << 8 | d[3] << 16 | d[4] << 24);
            if (n > 0 && n <= len - 5) {
                m.player = Digit(d + 5, n);
                m.sing_until = 0;
                m.confirm = false;
                char label[24];
                int k = n < (int)sizeof label - 1 ? n : (int)sizeof label - 1;
                for (int i = 0; i < k; i++) label[i] = d[5 + i] >= 32 && d[5 + i] < 127 ? (char)d[5 + i] : '?';
                label[k] = 0;
                Log("[remoto] %s es el jugador %d (\"%s\")", m.name, (int)m.player + 1, label);
            }
        } else if (type == UNASSIGN) {
            m.player = -1;
        } else if (type == MSG_PING && len >= 5) {
            SendMessage(m, MSG_PING, d + 1, 4);
        }
    }

    void Handle(Mic &m, const u8 *d, int len) {
        if (len < 1) return;
        int prop = d[0] & 0x1F;
        if (prop == MERGED) {
            int p = 1;
            while (p + 2 <= len) {
                int n = d[p] | d[p + 1] << 8;
                if (p + 2 + n > len) break;
                Handle(m, d + p + 2, n);
                p += 2 + n;
            }
        } else if (prop == PING && len >= 3) {
            u8 r[11];
            r[0] = Header(m, PONG);
            r[1] = d[1]; r[2] = d[2];
            Put64(r + 3, (u64)(621355968000000000ll + net::NowMs() * 10000ll));
            Send(m, r, 11);
        } else if (prop == UNRELIABLE) {
            User(m, d + 1, len - 1);
        } else if (prop == CHANNELED && len >= 4) {
            int seq = d[1] | d[2] << 8, chan = d[3], method = chan % 4;
            if (chan < 8 && (method == 0 || method == 2)) {
                if (!m.win_used[chan]) {
                    m.win_used[chan] = true;
                    m.win_start[chan] = 0;
                    m.win_bits[chan] = 0;
                }
                int rel = (seq - m.win_start[chan] + 32768) % 32768;
                if (rel >= 16384) {
                    SendAck(m, chan);
                    return;
                }
                while (rel >= 64) {     // move the window: forget the oldest sequence
                    m.win_bits[chan] &= ~(1ull << (m.win_start[chan] % 64));
                    m.win_start[chan] = (u16)((m.win_start[chan] + 1) % 32768);
                    rel--;
                }
                u64 bit = 1ull << (seq % 64);
                bool dup = (m.win_bits[chan] & bit) != 0;
                m.win_bits[chan] |= bit;
                SendAck(m, chan);
                if (!dup) User(m, d + 4, len - 4);
            } else if (method == 3) {
                u8 a[4] = { Header(m, ACK), (u8)seq, (u8)(seq >> 8), (u8)chan };
                Send(m, a, 4);
                User(m, d + 4, len - 4);
            } else {
                User(m, d + 4, len - 4);
            }
        } else if (prop == MTU_CHECK && len <= 1500) {
            static u8 ok[1500];
            std::memcpy(ok, d, len);
            ok[0] = (u8)((d[0] & 0xE0) | MTU_OK);
            Send(m, ok, len);
        } else if (prop == DISCONNECT) {
            m.state = 0;
        }
    }

    void SendAudio(Mic &m, long long now) {
        static u8 pkt[4 + FRAME * 2];
        pkt[0] = Header(m, UNRELIABLE);
        pkt[1] = AUDIO_DATA;
        Put16(pkt + 2, FRAME * 2);
        bool sing = now < m.sing_until;
        for (int i = 0; i < FRAME; i++) {
            int v = 0;
            if (sing) {
                v = (int)(SING_AMPLITUDE * std::sin(m.phase));
                m.phase += 2.0 * 3.14159265358979 * 330.0 / RATE;
                if (m.phase > 6.283185307179586) m.phase -= 6.283185307179586;
            }
            Put16(pkt + 4 + 2 * i, v);
        }
        Send(m, pkt, sizeof pkt);
    }

    void Main(void *) {
        static u8 buf[1600];
        long long next = net::NowMs();
        long long prev_loop = next;   // never a function-local static with a runtime value here (thread-safe init guard)
        for (;;) {
            long long now = net::NowMs();
            long long loop_dt = now - prev_loop;
            prev_loop = now;
            char code[16] = "";
            int port = 0;
            bool ready = companion::Info(code, sizeof code, &port) && port > 0 && code[0];

            // the friends take the next free players one after another
            if (unsigned join = s_join.exchange(0)) {
                long long start = now;
                for (int k = 0; k < MAX; k++) {
                    Mic &m = s_mics[k];
                    if ((join >> k & 1) && m.state == 2 && (m.player < 0 || m.confirm)) {
                        m.confirm = false;   // one try: if the game kept its player, singing changes nothing
                        if (!m.mic_on) {
                            // the game does not listen to this phone (it connected in another screen and got no MIC_ON:
                            // Android, 2026-12-09): connect it again, as a phone that arrives now, and sing once it listens
                            Log("[remoto] el juego no escucha el teléfono de %s: lo conecto de nuevo", m.name);
                            Close(m, true);
                            m.rejoin = true;
                            continue;
                        }
                        m.sing_until = start + SING_MS;
                        start += SING_MS + 1500;     // the next one after the avatar popup of this one
                    }
                }
            }
            for (auto &m : s_mics) {
                Lock();
                bool wanted = m.wanted;
                Unlock();
                if (!wanted) {
                    // a friend who left (their game closed, no Wi-Fi...): their phone goes away, but never in the middle
                    // of a song or of the player selection (the game would pause with "microphone disconnected" and
                    // stop the people at home). Until then it stays, silent, and keeps answering the game.
                    if (m.fd < 0) continue;
                    if (now - s_last_song > 3000 && now - s_last_select > 3000) {
                        Close(m, true);
                        continue;
                    }
                }
                if (m.fd < 0) {
                    if (!ready || !Open(m, port)) continue;
                }
                if (m.state == 0) {
                    Close(m, false);
                    continue;
                }
                for (int k = 0; k < 16; k++) {
                    net::PollFd pf = { m.fd, net::POLLIN, 0 };
                    if (nn::socket::Poll(reinterpret_cast<::pollfd *>(&pf), 1, 0) <= 0) break;
                    long n = nn::socket::Recv(m.fd, buf, sizeof buf, 0);
                    if (n <= 0) break;
                    m.last_rx = now;
                    if (m.state == 1) {
                        if ((buf[0] & 0x1F) == CONNECT_ACCEPT && n >= 11) {
                            m.conn = buf[9] & 3;
                            m.state = 2;
                            m.last_keep = 0;
                            u8 specs[5];
                            Put32(specs, RATE);
                            specs[4] = 1;
                            SendMessage(m, MIC_SPECS, specs, 5);
                            Log("[remoto] teléfono virtual de %s conectado", m.name);
                        } else if ((buf[0] & 0x1F) == DISCONNECT) {
                            m.state = 0;
                        }
                    } else {
                        Handle(m, buf, (int)n);
                    }
                }
                if (m.state == 1 && now - m.last_try >= 500) {
                    ConnectRequest(m, code, port);
                    m.last_try = now;
                }
                if (m.state == 2) {
                    // audio only to be assigned or once assigned: an unassigned microphone is never read by the game
                    // the singing that gets it assigned only while the player selection really runs: assigned while
                    // the song scene is being built, the game had a player without a piano roll and closed (Switch,
                    // InGameClassic.PreAwake → PianoRollController.NotifyPlayerNote, 2026-12-09)
                    bool selecting = now - s_last_select < 250;
                    if (m.player < 0 && !selecting && now < m.sing_until) {
                        m.sing_until = m.sing_until + loop_dt;   // a popup stopped the screen: its turn waits
                    }
                    if (m.mic_on && (m.player >= 0 || (now < m.sing_until && selecting))) SendAudio(m, now);
                    if (now - m.last_keep >= 1000) {
                        u8 v[4];
                        Put32(v, (u32)(now & 0x7FFFFFFF));
                        SendMessage(m, MSG_PING, v, 4);
                        m.last_keep = now;
                    }
                }
                if (m.state != 0 && now - m.last_rx > 8000) {
                    Log("[remoto] el teléfono virtual de %s no tiene respuesta; reconectando", m.name);
                    Close(m, false);
                }
            }
            next += 20;
            long long wait = next - net::NowMs();
            if (wait < 0) {
                next = net::NowMs();
                wait = 0;
            }
            svcSleepThread(wait * 1000000ll);
        }
    }

    void Start() {
        if (s_started) return;
        s_started = true;
        if (R_SUCCEEDED(nn::os::CreateThread(&s_thread, Main, nullptr, s_stack, sizeof s_stack, 21))) {
            nn::os::StartThread(&s_thread);
        } else {
            Log("[remoto] no se pudo crear el hilo de los teléfonos virtuales");
        }
    }
}

void SongAlive() {
    s_last_song = net::NowMs();
}

void SongStarting() {
    for (auto &m : s_mics) {
        if (m.player < 0) m.sing_until = 0;   // nobody gets assigned once the song scene is being built
        m.confirm = false;
    }
}

void ResetScores() {
    for (auto &m : s_mics) m.pct10 = 0;   // the last song's score would paint the progress bar from the start
}

void SetFriends(const Friend *list, int count) {
    if (count > MAX) count = MAX;
    Lock();
    // keep each friend in the same virtual phone; free the ones that left; give new ones a free phone
    bool keep[MAX] = {};
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < MAX; k++) {
            if (s_mics[k].wanted && !std::strcmp(s_mics[k].id, list[i].id)) {
                keep[k] = true;
                snprintf(s_mics[k].name, sizeof s_mics[k].name, "%s", list[i].name);
                s_mics[k].before = list[i].before;
            }
        }
    }
    for (int k = 0; k < MAX; k++) {
        if (!keep[k]) s_mics[k].wanted = false;
    }
    for (int i = 0; i < count; i++) {
        bool found = false;
        for (int k = 0; k < MAX; k++) {
            if (s_mics[k].wanted && !std::strcmp(s_mics[k].id, list[i].id)) found = true;
        }
        for (int k = 0; k < MAX && !found; k++) {
            if (!s_mics[k].wanted && s_mics[k].fd < 0) {
                snprintf(s_mics[k].id, sizeof s_mics[k].id, "%s", list[i].id);
                snprintf(s_mics[k].name, sizeof s_mics[k].name, "%s", list[i].name);
                s_mics[k].pct10 = 0;
                s_mics[k].before = list[i].before;
                s_mics[k].wanted = true;
                found = true;
            }
        }
    }
    int n = 0;
    for (auto &m : s_mics) n += m.wanted ? 1 : 0;
    s_count = n;
    Unlock();
    if (n > 0) Start();
}

void SetScore(const char *id, float pct) {
    Lock();
    for (auto &m : s_mics) {
        if (m.wanted && !std::strcmp(m.id, id)) m.pct10 = (int)(pct * 10.0f + 0.5f);
    }
    Unlock();
}

namespace {
    unsigned Unassigned(int group) {   // virtual phones of connected friends without a player: group 0 all, 1 before this console, 2 after
        unsigned bits = 0;
        Lock();
        for (int k = 0; k < MAX; k++) {
            const Mic &m = s_mics[k];
            if (!m.wanted || (m.player >= 0 && !m.confirm)) continue;
            if (group >= 10 && m.state != 2) continue;   // 10/11/12: the same groups, only phones already connected
            int g = group % 10;
            if (g == 1 && !m.before) continue;
            if (g == 2 && m.before) continue;
            bits |= 1u << k;
        }
        Unlock();
        return bits;
    }

    void Join(unsigned bits, const char *why) {
        if (!bits) return;
        s_offered |= bits;
        s_join |= bits;
        Log("[remoto] %s", why);
    }
}

void RequestJoin() {
    if (!InPlayerSelection()) return;   // the app's "Sumar amigos" in the middle of a song: nothing to do
    Join(Unassigned(0), "los amigos de la sala toman los siguientes jugadores");
}

void PlayerSelectionFrame(u64 buttons, bool classic) {
    constexpr u64 ZL = 1ull << 8, ZR = 1ull << 9;
    constexpr long long AUTO_JOIN_MS = 4000;   // the people at home sing first (4 s without a popup); then the friends join by themselves
    constexpr long long FIRST_JOIN_MS = 200;   // Feat: the friends before this console in the room join first (at once: before
                                               // anyone at home holds a note long enough to take player 1)
    static long long steady_since = 0;          // the selection running without a popup (its UpdateVx every frame)
    static bool auto_done = false, first_done = false;
    static long long last_late = 0;
    long long now = net::NowMs();
    if (now - s_last_select > 3000) {           // a new visit to the player selection
        auto_done = first_done = false;
        s_offered = 0;
        steady_since = now;
        // the game keeps the phones of the last song in order but each one sings again to keep its player (J2 shows
        // "waiting for player 1"): friends who had one join again like the others (Switch, 2026-12-09)
        for (auto &m : s_mics) {
            if (m.wanted && m.player >= 0) m.confirm = true;
            if (m.player < 0) m.sing_until = 0;   // a turn left from an earlier visit waits for the new auto-join
        }
        Log("[remoto] selección de jugadores, %s (%d amigo(s) en la sala)", classic ? "Classic" : "Feat", (int)s_count);
    } else if (now - s_last_select > 300) {     // an avatar popup or calibration stopped the screen for a moment
        steady_since = now;
    }
    s_last_select = now;
    s_select_classic = classic;
    bool combo = (buttons & ZL) && (buttons & ZR);
    if (combo && !s_combo_was) {
        auto_done = first_done = true;
        RequestJoin();
    } else if (!classic && !first_done && now - steady_since >= FIRST_JOIN_MS) {
        // Feat shares the song's parts by player number, the same way in every house: the players must have the
        // same numbers everywhere, so the friends who come before this console in the room take the first ones
        first_done = true;
        Join(Unassigned(1), "Feat: primero los amigos que van antes en la sala");
    } else if (!auto_done && (classic || first_done) && now - steady_since >= AUTO_JOIN_MS) {
        auto_done = true;
        Join(Unassigned(classic ? 10 : 12), "los amigos de la sala toman los siguientes jugadores");
    } else if (auto_done && now - last_late >= 1000 && now - steady_since >= 1500) {
        // a friend whose phone connected after that (their game joined the room late): it joins the same way
        last_late = now;
        Join(Unassigned(classic ? 10 : 12) & ~s_offered, "un amigo que llegó tarde toma el siguiente jugador");
    }
    s_combo_was = combo;
}

bool InPlayerSelection() {
    return net::NowMs() - s_last_select < 1500;
}

bool IsFriendPlayer(int index) {
    for (auto &m : s_mics) {
        if (m.player == index) return true;
    }
    return false;
}

int Count() {
    return s_count;
}

int Joined() {
    int n = 0;
    for (auto &m : s_mics) n += m.player >= 0 ? 1 : 0;
    return n;
}

namespace {
    using SetValueFn = void (*)(void *self, int value, void *method);
    int s_song_max = 0;     // the song's maximum, seen during the song (main thread)
    void *s_teams[4];       // TeamStats of this song, by index (TeamInit)
    bool s_classic = false; // the song is Classic: one player per team (in Feat a team has two)

    void RawSet(void *linkable, int value) {
        if (linkable) *reinterpret_cast<int *>(reinterpret_cast<uintptr_t>(linkable) + off::Linkable_value) = value;
    }

    void *Stats(void *player) {
        void *var = player ? At<void *>(player, off::Player_Stats) : nullptr;
        return var ? At<void *>(var, off::Variable_value) : nullptr;
    }

    /* LinkableInt = value, through Linkable<int>.set_Value so that whatever shows it is updated */
    void SetLinkable(void *linkable, int value) {
        if (!linkable || At<int>(linkable, off::Linkable_value) == value) return;
        void *klass = At<void *>(linkable, 0);
        auto slot = reinterpret_cast<void *const *>(reinterpret_cast<uintptr_t>(klass) + off::Class_vtable
                                                   + off::Linkable_set_Value_slot * 2 * sizeof(void *));
        auto fn = reinterpret_cast<SetValueFn>(slot[0]);
        if (fn && slot[1]) {
            fn(linkable, value, slot[1]);
        } else {
            *reinterpret_cast<int *>(reinterpret_cast<uintptr_t>(linkable) + off::Linkable_value) = value;
        }
    }
}

void ApplyScores(void *ingame, bool classic) {
    s_last_song = net::NowMs();
    s_classic = classic;
    if (!ingame || Joined() == 0 || !classic) return;   // Feat: the friend's voice does it (Voice)
    void *setter = At<void *>(ingame, off::InGame_ingameLayoutSetter);
    void *list = setter ? At<void *>(setter, off::IngameLayoutSetter_Players) : nullptr;
    if (!list) return;
    int count = At<int>(list, off::List_size);
    void *items = At<void *>(list, off::List_items);
    if (!items || count <= 0) return;
    if (count > 4) count = 4;
    // the song's maximum: the same for every player in Classic; a friend's own slot never sings here, so its
    // maximum would stay at 0 (and its percentage and medal with it)
    int most = 0;
    for (int i = 0; i < count; i++) {
        void *stats = Stats(At<void *>(items, off::Array_items + i * sizeof(void *)));
        void *max = stats ? At<void *>(stats, off::PlayerStats_ScoreMax) : nullptr;
        int v = max ? At<int>(max, off::Linkable_value) : 0;
        if (v > most) most = v;
    }
    if (most > 0) s_song_max = most;
    static long long last_log = 0;
    bool log = net::NowMs() - last_log >= 5000;
    for (auto &m : s_mics) {
        int index = m.player;
        if (index < 0) continue;
        for (int i = 0; i < count; i++) {
            void *player = At<void *>(items, off::Array_items + i * sizeof(void *));
            if (!player || At<int>(player, off::Player_Index) != index) continue;
            void *stats = Stats(player);
            if (!stats) break;
            int want = (int)((long long)most * m.pct10 / 1000);
            SetLinkable(At<void *>(stats, off::PlayerStats_ScoreMax), most);
            SetLinkable(At<void *>(stats, off::PlayerStats_Score), want);
            if (classic && index < 4 && s_teams[index]) {
                SetLinkable(At<void *>(s_teams[index], off::TeamStats_ScoreTeamMax), most);
                SetLinkable(At<void *>(s_teams[index], off::TeamStats_ScoreTeam), want);
            }
            if (log) {
                Log("[remoto] %s (jugador %d): %d.%d %% = %d de %d", m.name, index + 1, (int)m.pct10 / 10,
                    (int)m.pct10 % 10, want, most);
                last_log = net::NowMs();
            }
            break;
        }
    }
}

void BeforeCompile(void *stats) {
    if (!stats || Joined() == 0 || !s_classic) return;
    int index = At<int>(stats, off::PlayerStats_Index);
    for (auto &m : s_mics) {
        if (m.player != index) continue;
        int most = s_song_max > 0 ? s_song_max : 100000;
        int want = (int)((long long)most * m.pct10 / 1000);
        // the values only, without set_Value: the song's screen is going away and its links with it (calling
        // set_Value here froze the game on the way to the results, 2026-12-08); CompileData reads the values
        RawSet(At<void *>(stats, off::PlayerStats_ScoreMax), most);
        RawSet(At<void *>(stats, off::PlayerStats_Score), want);
        Log("[remoto] resultado de %s (jugador %d): %d.%d %%", m.name, index + 1, (int)m.pct10 / 10, (int)m.pct10 % 10);
        return;
    }
}

void OnTeamInit(void *team) {
    if (!team) return;
    int index = At<int>(team, off::TeamStats_Index);
    if (index >= 0 && index < 4) s_teams[index] = team;
}

void BeforeTeamCompile(void *team) {
    if (!team || Joined() == 0 || !s_classic) return;
    int index = At<int>(team, off::TeamStats_Index);
    for (auto &m : s_mics) {
        if (m.player != index) continue;
        int most = s_song_max > 0 ? s_song_max : 100000;
        RawSet(At<void *>(team, off::TeamStats_ScoreTeamMax), most);
        RawSet(At<void *>(team, off::TeamStats_ScoreTeam), (int)((long long)most * m.pct10 / 1000));
        return;
    }
}

namespace {
    constexpr float FRIEND_DELAY_S = 0.5f;   // a friend's voice arrives this late: their microphone, ~100 ms batches, the network
    constexpr int MATCH_MS = 70;             // a friend's sample serves a frame this close in time
    Mic::Tone s_mine[64];                    // this console's voice since the last TakeTone (main thread)
    int s_mine_n = 0;

    int PlayerOf(void *controller) {
        void *player = controller ? At<void *>(controller, off::PlayerController_Player) : nullptr;
        return player ? At<int>(player, off::Player_Index) : -1;
    }

    Mic *FriendAt(int index) {
        if (index < 0) return nullptr;
        for (auto &m : s_mics) {
            if (m.player == index) return &m;
        }
        return nullptr;
    }

    int FirstLocal() {   // the first player who sings in this house
        for (int i = 0; i < 4; i++) {
            if (!FriendAt(i)) return i;
        }
        return -1;
    }

    float &F(void *object, ptrdiff_t offset) { return *reinterpret_cast<float *>(reinterpret_cast<uintptr_t>(object) + offset); }
}

void Voice(void *controller, float *hz) {
    int index = PlayerOf(controller);
    if (index < 0 || index > 3) return;
    int t = (int)(F(controller, off::PlayerController_time) * 1000.0f);
    if (Mic *m = Joined() ? FriendAt(index) : nullptr) {
        unsigned w = m->tone_w.load(std::memory_order_acquire);
        int best = MATCH_MS + 1;
        const Mic::Tone *found = nullptr;
        // the whole ring: after a pause the two consoles resume at different moments, and a console that is behind
        // still finds the friend's sample for its own song time among the older ones
        for (unsigned k = 1; k <= Mic::TONES - 64 && k <= w; k++) {   // never the slots being written
            const Mic::Tone &x = m->tones[(w - k) % Mic::TONES];
            int d = x.t > t ? x.t - t : t - x.t;
            if (d < best) {
                best = d;
                found = &x;
            }
        }
        static int frames = 0, hits = 0;
        static long long last_log = 0;
        frames++;
        // a sample with no voice, or a pitch the game never hears (it takes 37 to 87 in MIDI, about 69 to 1245 Hz), is silence
        if (found && (found->hz10 < 500 || found->hz10 > 20000 || found->e <= 0)) found = nullptr;
        if (found) {   // as if the friend sang into this player's microphone; without a sample the phone's silence stays
            F(controller, off::PlayerController_energy) = found->e / 1000.0f;
            F(controller, off::PlayerController_quality) = found->q / 1000.0f;
            *hz = found->hz10 / 10.0f;
            hits++;
        }
        long long now = net::NowMs();
        if (now - last_log >= 10000) {
            Log("[remoto] voz de %s en el jugador %d: %d de %d cuadros (t %d ms, %u muestras)", m->name, index + 1, hits,
                frames, t, w);
            frames = hits = 0;
            last_log = now;
        }
        return;
    }
    if (index != FirstLocal()) return;
    if (s_mine_n == 64) s_mine_n = 0;   // nobody took them (no room song): start again
    s_mine[s_mine_n++] = {t, (int)(*hz * 10.0f), (int)(F(controller, off::PlayerController_energy) * 1000.0f),
                          (int)(F(controller, off::PlayerController_quality) * 1000.0f)};
}

bool FriendOffset(void *player, float *offset) {
    if (!player || Joined() == 0 || !FriendAt(At<int>(player, off::Player_Index))) return false;
    *offset = FRIEND_DELAY_S;
    return true;
}

int TakeTone(char *out, size_t size) {
    size_t k = 0;
    out[0] = 0;
    for (int i = 0; i < s_mine_n; i++) {
        const Mic::Tone &x = s_mine[i];
        int n = snprintf(out + k, size - k, "%s%d,%d,%d,%d", k ? ";" : "", x.t, x.hz10 < 0 ? 0 : x.hz10, x.e, x.q);
        if (n <= 0 || k + n >= size) break;
        k += n;
    }
    s_mine_n = 0;
    return (int)k;
}

void AddTone(const char *id, const char *v) {
    Mic *m = nullptr;
    Lock();
    for (auto &x : s_mics) {
        if (x.wanted && !std::strcmp(x.id, id)) m = &x;
    }
    Unlock();
    if (!m || !v) return;
    while (*v) {
        int f[4] = {0, 0, 0, 0}, n = 0;
        while (*v && *v != ';' && n < 4) {
            f[n++] = (int)std::strtol(v, const_cast<char **>(&v), 10);
            if (*v == ',') v++;
        }
        while (*v && *v != ';') v++;
        if (*v == ';') v++;
        if (n < 4) continue;
        unsigned w = m->tone_w.load(std::memory_order_relaxed);
        m->tones[w % Mic::TONES] = {f[0], f[1], f[2], f[3]};
        m->tone_w.store(w + 1, std::memory_order_release);
    }
}

}  // namespace remote
