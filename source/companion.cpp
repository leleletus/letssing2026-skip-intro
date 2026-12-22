#include "lib.hpp"
#include "modlog.hpp"
#include "companion.hpp"
#include "duo.hpp"
#include "net.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace companion {
namespace {
    namespace off {
        constexpr uintptr_t ConsoleConnector_RequestCode = 0x4750280;          // RequestCode(callback, sku, args)
        // LiteNetCodeGenerator.GenerateNewCode waits for the network (b__20_0, ConnectionStates: 0 Connected) and then
        // for the Nintendo account's online sign-in (b__20_1, SIGNINSTATUS: 2 SignedInUnrestricted) before asking for
        // the code; anything else shows "Servicio no disponible". The code is now made here, on the home network, so
        // neither matters: a console without Nintendo's online service (error 2123-0011) showed no code at all
        constexpr uintptr_t CodeGenerator_NetworkReady = 0x47FE740;            // void (self, int state, MethodInfo*)
        constexpr uintptr_t CodeGenerator_SignedIn = 0x47FE870;                // void (self, uint status, MethodInfo*)
        // The code expires (CODETIMEOUT_S) and the menu then shows "R: Generar código": a phone looking for the console
        // (LSLINK1 FIND) makes the mod press it, so nobody has to touch the console
        constexpr uintptr_t CodeGenerator_Update = 0x47FE1C0;                  // public void Update()
        constexpr uintptr_t CodeGenerator_get_CodeValid = 0x47FD740;           // private bool get_CodeValid()
        constexpr uintptr_t CodeGenerator_GenerateNewCode = 0x47FDD70;         // public void GenerateNewCode()
        // MicrophoneManagerLetsSing.OnMobileDisconnect passes the phone's microphone to MicrophoneDisconnect without a check, and that reads
        // microphone+0x30: a phone that leaves without a microphone (one that never sent audio, or a friend's virtual phone after its song)
        // closed the game (Switch and Android, 2026-12-09)
        constexpr uintptr_t MicrophoneManager_MicrophoneDisconnect = 0x4598010; // static void (Microphone*, MethodInfo*)
        constexpr uintptr_t MicrophoneManager_OnMobileDisconnect = 0x4598A50;   // static void (IMobile*, MethodInfo*)
        constexpr uintptr_t MobileHelper_GetMobileMicrophone = 0x4703510;       // static MicrophoneMobile (IMobile*, MethodInfo*)
        constexpr uintptr_t WebCodeRequestRequest_HandleResponse = 0x47508F0;  // object HandleResponse(error, text)
        constexpr uintptr_t String_CreateString = 0x49B8410;                  // string CreateString(sbyte *)
        constexpr uintptr_t IPManager_GetIP = 0x474F9E0;                      // static string GetIP(ADDRESSFAM)
        constexpr uintptr_t WriteBarrier = 0x75BD30;                          // Il2CppCodeGenWriteBarrier(field *, value)
        constexpr ptrdiff_t Connector_pingURL = 0x18;
        constexpr ptrdiff_t ConsoleConnector_codeRequestURL = 0x30;
        constexpr ptrdiff_t ConsoleConnector_localPort = 0x40;
        constexpr ptrdiff_t String_length = 0x10, String_chars = 0x14;
    }

    using CreateStringFn = void *(*)(void *self, const char *value, void *method);
    using GetIPFn = void *(*)(int family, void *method);
    using WriteBarrierFn = void (*)(void **field, void *value);

    template<typename T>
    T Game(uintptr_t offset) {
        return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(offset));
    }

    template<typename T>
    T At(void *object, ptrdiff_t offset) {
        return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
    }

    /* Nowhere: the request fails at once and never reaches the official server; HandleResponse supplies the code. */
    constexpr const char *LOCAL_URL = "https://127.0.0.1:9/consoleconnect";

    std::atomic<bool> s_valid{false};            // the game's code is valid (its generator's Update, main thread)
    std::atomic<long long> s_wanted{0};          // a phone asked for the code when there was none (ms)
    char s_code[16] = {};
    int s_port = 0;
    volatile bool s_ready = false;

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

    int ToAscii(void *str, char *out, size_t size) {
        size_t k = 0;
        if (str) {
            int len = At<int>(str, off::String_length);
            auto chars = reinterpret_cast<const u16 *>(reinterpret_cast<uintptr_t>(str) + off::String_chars);
            for (int i = 0; i < len && k + 1 < size; i++) out[k++] = chars[i] < 0x80 ? (char)chars[i] : '?';
        }
        out[k] = 0;
        return (int)k;
    }

    void SetString(void *object, ptrdiff_t offset, const char *text) {
        void *str = Game<CreateStringFn>(off::String_CreateString)(nullptr, text, nullptr);
        auto field = reinterpret_cast<void **>(reinterpret_cast<uintptr_t>(object) + offset);
        *field = str;
        Game<WriteBarrierFn>(off::WriteBarrier)(field, str);
    }

    void Base64(const char *in, char *out) {
        static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        size_t n = std::strlen(in), k = 0;
        for (size_t i = 0; i < n; i += 3) {
            u32 v = (u8)in[i] << 16 | (i + 1 < n ? (u8)in[i + 1] << 8 : 0) | (i + 2 < n ? (u8)in[i + 2] : 0);
            out[k++] = t[(v >> 18) & 63];
            out[k++] = t[(v >> 12) & 63];
            out[k++] = i + 1 < n ? t[(v >> 6) & 63] : '=';
            out[k++] = i + 2 < n ? t[v & 63] : '=';
        }
        out[k] = 0;
    }

    /* "<last number of the console's IP>-<3 random digits>", e.g. 23-481: the app finds the console on its own
       network from the first part, and the whole code is the connection key the game checks. */
    void NewCode() {
        char ip[48];
        ToAscii(Game<GetIPFn>(off::IPManager_GetIP)(0, nullptr), ip, sizeof ip);
        const char *dot = std::strrchr(ip, '.');
        int last = dot ? std::atoi(dot + 1) : 0;
        u64 tick;
        asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
        int rnd = (int)((tick ^ (tick >> 17) ^ (tick >> 29)) % 1000);
        snprintf(s_code, sizeof s_code, "%d-%03d", last, rnd);
        Log("[companion] código %s (IP %s, puerto %d)", s_code, ip, s_port);
    }
}

HOOK_DEFINE_TRAMPOLINE(CodeNetworkReady) {
    static void Callback(void *self, int state, void *method) {
        LS_FIRST("CodeNetworkReady");
        Orig(self, 0, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(CodeSignedIn) {
    static void Callback(void *self, unsigned status, void *method) {
        LS_FIRST("CodeSignedIn");
        if (status != 2) Log("[companion] sesión en línea %u: el código se hace igual, en la red de casa", status);
        Orig(self, 2, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(MicDisconnectGuard) {
    static void Callback(void *microphone, void *method) {
        LS_FIRST("MicDisconnectGuard");
        if (!microphone) {
            Log("[companion] un celular sin micrófono se desconectó (el juego se habría cerrado)");
            return;
        }
        Orig(microphone, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(MobileDisconnectGuard) {
    // OnMobileConnect makes the phone's microphone and counts the phone, together: a phone without a microphone was never
    // counted (its connect never ran), so there is nothing to undo. Counting it down here left the count negative and the
    // game took no new phone afterwards (2026-12-09)
    static void Callback(void *mobile, void *method) {
        LS_FIRST("MobileDisconnectGuard");
        void *mic = mobile ? Game<void *(*)(void *, void *)>(off::MobileHelper_GetMobileMicrophone)(mobile, nullptr) : nullptr;
        if (mobile && !mic) {
            Log("[companion] se fue un celular sin micrófono (el juego se habría cerrado)");
            return;
        }
        Orig(mobile, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(RequestCode) {
    static void Callback(void *self, void *callback, void *sku, void *args, void *method) {
        LS_FIRST("RequestCode");
        if (self) {
            char port[16];
            ToAscii(At<void *>(self, off::ConsoleConnector_localPort), port, sizeof port);
            s_port = std::atoi(port);
            SetString(self, off::ConsoleConnector_codeRequestURL, LOCAL_URL);
            SetString(self, off::Connector_pingURL, LOCAL_URL);
        }
        duo::Install();   // the network is up: the home-network listener and the rooms can start
        Orig(self, callback, sku, args, method);
    }
};

HOOK_DEFINE_TRAMPOLINE(CodeResponse) {
    static void *Callback(void *self, int error, void *text, void *method) {
        NewCode();
        char inner[96], b64[160], json[256];
        snprintf(inner, sizeof inner, "{\"code\":\"%s\",\"seed\":0,\"encKey\":\"\",\"authKey\":\"\"}", s_code);
        Base64(inner, b64);
        snprintf(json, sizeof json, "{\"success\":true,\"message\":\"\",\"result\":\"%s\"}", b64);
        void *str = Game<CreateStringFn>(off::String_CreateString)(nullptr, json, nullptr);
        s_ready = true;
        return Orig(self, 0, str, method);
    }
};

#ifdef COMPANION_DEBUG
HOOK_DEFINE_TRAMPOLINE(DebugAudio) {      // LiteNetMobile.OnReceiveData(NetDataReader): count and level, once a second
    static void Callback(void *self, void *reader, void *method) {
        LS_FIRST("DebugAudio");
        static int calls = 0, peak = 0;
        static u64 last = 0;
        u8 *data = At<u8 *>(reader, 0x10);   // NetDataReader._data (byte[])
        int pos = At<int>(reader, 0x18);     // _position
        if (data) {
            const u8 *bytes = data + 0x20 + pos;
            int n = (s16)(bytes[0] | bytes[1] << 8);
            for (int i = 0; i + 1 < n && i < 4096; i += 2) {
                int v = (s16)(bytes[2 + i] | bytes[3 + i] << 8);
                if (v < 0) v = -v;
                if (v > peak) peak = v;
            }
        }
        calls++;
        u64 tick;
        asm volatile("mrs %0, cntpct_el0" : "=r"(tick));
        if (tick - last > 19200000ull) {
            Log("[companion] audio: %d paquetes, pico %d", calls, peak);
            calls = 0;
            peak = 0;
            last = tick;
        }
        Orig(self, reader, method);
    }
};
#endif

HOOK_DEFINE_TRAMPOLINE(CodeGeneratorUpdate) {
    static void Callback(void *self, void *method) {
        LS_FIRST("CodeGeneratorUpdate");
        Orig(self, method);
        if (!self) return;
        bool valid = Game<bool (*)(void *, void *)>(off::CodeGenerator_get_CodeValid)(self, nullptr);
        s_valid = valid;
        static long long last = 0;
        long long now = net::NowMs(), wanted = s_wanted;
        if (!valid && wanted && now - wanted < 10000 && now - last > 5000) {
            last = now;
            s_wanted = 0;
            Log("[companion] el código había caducado y un celular lo busca: genero uno nuevo");
            Game<void (*)(void *, void *)>(off::CodeGenerator_GenerateNewCode)(self, nullptr);
        }
    }
};

void Install() {
#ifdef COMPANION_DEBUG
    DebugAudio::InstallAtOffset(0x4748E00);
#endif
    MicDisconnectGuard::InstallAtOffset(off::MicrophoneManager_MicrophoneDisconnect);
    MobileDisconnectGuard::InstallAtOffset(off::MicrophoneManager_OnMobileDisconnect);
    CodeNetworkReady::InstallAtOffset(off::CodeGenerator_NetworkReady);
    CodeSignedIn::InstallAtOffset(off::CodeGenerator_SignedIn);
    RequestCode::InstallAtOffset(off::ConsoleConnector_RequestCode);
    CodeResponse::InstallAtOffset(off::WebCodeRequestRequest_HandleResponse);
    CodeGeneratorUpdate::InstallAtOffset(off::CodeGenerator_Update);
}

bool Info(char *code, size_t size, int *port, bool asked) {
    if (!s_ready) return false;
    if (!s_valid) {   // expired: a new one comes in a moment (the phone asks again)
        if (asked) s_wanted = net::NowMs();
        code[0] = 0;
        *port = s_port;
        return true;
    }
    snprintf(code, size, "%s", s_code);
    *port = s_port;
    return true;
}

}  // namespace companion
