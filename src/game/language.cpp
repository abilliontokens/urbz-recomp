// The European release's language screen, answered from the `language` setting (common/language.h).
//
// How the European image picks its language (addresses are the European image's). At every start,
// before the EA logo, the game enters state 0xC8 (vtable 0x2C3910), unconditionally: its screen
// (vtable 0x2C3964, built by sub_000A89D0, menu "lang") lists seven rows from the table at 0x2E2D88,
// {game language, LanguageNames index, name hash, string}: English, French, German, Spanish,
// Italian, Dutch, Swedish. Up/down move the highlight, which always starts on English; select calls
// sub_000580F0(eax = row, ecx = screen), which writes the game's language number (1 En, 2 Fr, 3 De,
// 5 Es, 4 It, 6 Nl, 8 Sv) to [0x36D604] and [0x35A044], reloads the string tables and sets
// [screen+0x80]. The state's update moves on to the EA logo, in that language, once the byte is set.
// Fifteen seconds without input pick English the same way (`xor eax,eax; mov ecx,ebp; call
// 0x580F0` at 0x581B6).
//
// The console's own language setting (XGetLanguage, kernel XC_LANGUAGE) only seeds [0x36D604]
// before that screen, has no Dutch or Swedish, and is overwritten by it; the language is not kept in
// the save either. So the host does not touch the kernel answer: with a language set, the screen's
// update (vtable slot 1, sub_00058180, thiscall, no stack arguments) is preceded by the very call the
// timeout makes, with that row, and the original update then sees the screen done and returns.
// "ask" leaves the screen to the player.
#include <cctype>
#include <cstdint>
#include <string>

#include <toml++/toml.hpp>

#include "common/language.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "game/region.h"
#include "xdk/hle.h"

namespace language {

uint32_t g_choice = 0;  // ask

bool Available() {
#if defined(URBZ_REGION_EU)
    return true;
#else
    return false;
#endif
}

void Load(const void* table) {
    if (!Available()) return;
    const auto& t = *static_cast<const toml::table*>(table);
    std::string code = t["language"].value_or(std::string(kCodes[0]));
    for (char& c : code) c = char(std::tolower(uint8_t(c)));
    for (uint32_t i = 0; i < kCount; i++) {
        if (code == kCodes[i]) {
            g_choice = i;
            return;
        }
    }
    LOGW("settings: language = \"%s\" is not one of ask, en, fr, de, es, it, nl, sv; asking at start",
         code.c_str());
    g_choice = 0;
}

void Save(void* table) {
    if (!Available()) return;
    auto& t = *static_cast<toml::table*>(table);
    t.insert_or_assign("language", kCodes[g_choice < kCount ? g_choice : 0]);
}

}  // namespace language

#if defined(URBZ_REGION_EU)

X86_FUNC(URBZ_ORIGINAL(URBZ_FN_LANGUAGE_UPDATE));
X86_FUNC(URBZ_FN_LANGUAGE_UPDATE) {
    const uint32_t choice = language::g_choice;
    const uint32_t screen = ctx.ecx;
    if (choice > 0 && choice < language::kCount && X86_MEM8(screen + region::kLanguageScreenDone) == 0) {
        // the screen's rows are kCodes from "en" on, in the game's own order
        const uint32_t row = choice - 1;
        LOGI("language: %s from settings.toml answers the game's language screen (row %u)",
             language::kCodes[choice], row);
        static constexpr hle::Map kSelectAbi = hle::Make({hle::eax, hle::ecx});
        hle::Call(ctx, region::kLanguageSelect, kSelectAbi, {row, screen});
        LOGI("language: the game's text language is now %u, screen done = %u", X86_MEM32(region::kTextLanguage),
             unsigned(X86_MEM8(screen + region::kLanguageScreenDone)));
    }
    URBZ_ORIGINAL(URBZ_FN_LANGUAGE_UPDATE)(ctx, base);
}

#endif
