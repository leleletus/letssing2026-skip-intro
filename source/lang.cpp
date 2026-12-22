#include "lib.hpp"
#include "lang.hpp"
#include "modlog.hpp"

#include <cstdio>

/*
 * The game's language (letssing-port/docs/08_RE_IDIOMA.md).
 * 1. GameGlobals.GetSystemLanguage compares the console's language code exactly: "en-GB", "fr", "it", "de", "es", "ja";
 *    anything else is English. A console in Latin American Spanish ("es-419") or Canadian French ("fr-CA") started the
 *    game in English. Here every Spanish is Spanish and every French is French.
 * 2. On a new save the game shows its own language chooser once (FRANCAIS, ENGLISH, DEUTSCH, ESPANOL, POLSKI) with the
 *    cursor always on FRANCAIS: pressing A kept French. Here the cursor starts on the console's language; the player
 *    still chooses.
 */
namespace lang {
namespace {
    constexpr uintptr_t GameGlobals_GetSystemLanguage = 0x4652F30;   // static Voxler.Language (MethodInfo*)
    constexpr uintptr_t GameGlobals_get_IsFirstSession = 0x4653890;  // static bool (MethodInfo*)
    constexpr uintptr_t OeLanguage_GetDesired = 0x44DA440;           // static string (MethodInfo*): the console's code
    constexpr uintptr_t TutorialPopUp_InitVx = 0x46C8860;            // void (TutorialPopUp*, MethodInfo*)
    constexpr ptrdiff_t TutorialPopUp_popUpType = 0x124;            // 1 Choice, 3 Illustrated_Choice
    constexpr ptrdiff_t TutorialPopUp_ChoicesButtons = 0x138;       // List<...>
    constexpr ptrdiff_t TutorialPopUp_firstSelectedIndex = 0x140;
    constexpr ptrdiff_t List_size = 0x18;
    constexpr ptrdiff_t String_length = 0x10, String_chars = 0x14;
    enum { En = 1, Fr = 2, It = 3, De = 4, Es = 5, Pl = 6, Ja = 7 };   // Voxler.Language

    template <typename T> T Game(uintptr_t offset) { return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(offset)); }

    bool s_chooser_done = false;

    void Log(const char *what, int a, int b) {
        char line[120];
        int n = snprintf(line, sizeof line, "[idioma] %s %d %d", what, a, b);
        if (n > 0) {
            svcOutputDebugString(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
            modlog::Add(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
        }
    }

    int FromConsole() {   // the console's code by its language alone ("es-419" -> Es), 0 when it is none of the game's
        void *s = Game<void *(*)(void *)>(OeLanguage_GetDesired)(nullptr);
        if (!s || *reinterpret_cast<int *>(reinterpret_cast<uintptr_t>(s) + String_length) < 2) return 0;
        auto c = reinterpret_cast<const u16 *>(reinterpret_cast<uintptr_t>(s) + String_chars);
        if (c[0] == 'e' && c[1] == 's') return Es;
        if (c[0] == 'f' && c[1] == 'r') return Fr;
        if (c[0] == 'd' && c[1] == 'e') return De;
        if (c[0] == 'i' && c[1] == 't') return It;
        if (c[0] == 'p' && c[1] == 'l') return Pl;
        if (c[0] == 'j' && c[1] == 'a') return Ja;
        return 0;
    }
}

HOOK_DEFINE_TRAMPOLINE(SystemLanguage) {
    static int Callback(void *method) {
        LS_FIRST("SystemLanguage");
        int lang = Orig(method);
        if (lang == En) {   // the game's own answer stands unless the code is a variant of one of its languages
            int mine = FromConsole();
            if (mine) lang = mine;
        }
        return lang;
    }
};

HOOK_DEFINE_TRAMPOLINE(ChooserInit) {
    static void Callback(void *self, void *method) {
        LS_FIRST("ChooserInit");
        auto at = reinterpret_cast<uintptr_t>(self);
        int type = *reinterpret_cast<int *>(at + TutorialPopUp_popUpType);
        void *list = *reinterpret_cast<void **>(at + TutorialPopUp_ChoicesButtons);
        int n = list ? *reinterpret_cast<int *>(reinterpret_cast<uintptr_t>(list) + List_size) : 0;
        // the language chooser: a choice with five buttons in the first session (the telemetry question has two)
        if (!s_chooser_done && (type == 1 || type == 3) && n == 5 &&
            Game<bool (*)(void *)>(GameGlobals_get_IsFirstSession)(nullptr)) {
            int index;   // the buttons' order: FR 0, EN 1, DE 2, ES 3, PL 4
            switch (SystemLanguage::Callback(nullptr)) {
                case Fr: index = 0; break;
                case De: index = 2; break;
                case Es: index = 3; break;
                case Pl: index = 4; break;
                default: index = 1; break;
            }
            *reinterpret_cast<int *>(at + TutorialPopUp_firstSelectedIndex) = index;
            s_chooser_done = true;
            Log("selector de idioma: empieza en", index, n);
        }
        Orig(self, method);
    }
};

void Install() {
    SystemLanguage::InstallAtOffset(GameGlobals_GetSystemLanguage);
    ChooserInit::InstallAtOffset(TutorialPopUp_InitVx);
}

}  // namespace lang
