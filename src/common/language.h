// The game's text language, for the European release (src/game/language.cpp).
//
// The European disc holds English, French, German, Spanish, Italian, Dutch and Swedish, and the game
// asks at every start on its own language screen, before the EA logo. The `language` setting either
// leaves that screen to the player ("ask", the default) or answers it at once with one language.
// The USA release has English alone and no such screen: there the setting does not exist.
#pragma once

#include <cstdint>

namespace language {

// Whether this build's release has a language choice at all (the European one).
bool Available();

// "ask", then the languages in the order of the game's own screen
constexpr const char* kCodes[] = {"ask", "en", "fr", "de", "es", "it", "nl", "sv"};
constexpr const char* kNames[] = {"Ask at start (the game's own screen)",
                                  "English", "Fran\xC3\xA7" "ais", "Deutsch", "Espa\xC3\xB1" "ol",
                                  "Italiano", "Nederlands", "Svenska"};
constexpr uint32_t kCount = uint32_t(sizeof(kCodes) / sizeof(kCodes[0]));

// The setting, an index into kCodes: written by the F1 panel and the settings file, read by the
// language screen hook. Takes effect at the next start once the game has picked its language.
extern uint32_t g_choice;

// GameInfo::load / save: the `language` key of settings.toml, as one of kCodes
void Load(const void* table);
void Save(void* table);

}  // namespace language
