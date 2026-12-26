// The game's language. Its data holds the texts and the squad's speech in English, French, German, Spanish and Italian (also in
// the copies sold as "English only"), but which one is used is built into the exe: FUN_0040be60 sets the text table's language
// ([0x60EDCC]+0x44) to 0, before the texts are loaded. The setting takes that place. Speech ([0x63C9AC]+0x24) is only set by the
// uniform setter FUN_0040a320, and only in English (0 SAS, 6 Delta); in another language it stayed 0, so that is set here too.
// Not in the game's files: the films' and objectives' sound (Data\Sound\<language>) - mods.cpp plays the English one instead.
#include <windows.h>

#include <cstdio>
#include <iterator>
#include <string>

#include "core/env.h"
#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/features.h"
#include "generated/translations.h"

namespace {
constexpr uint32_t kSetText = 0x40BE60, kSetUniform = 0x40A320;
constexpr uint8_t kSetTextCode[] = {0xA1, 0xCC, 0xED, 0x60, 0x00, 0xC7, 0x40, 0x44, 0x00, 0x00, 0x00, 0x00, 0xC3};
constexpr uint8_t kSetUniformCode[] = {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x0D, 0xCC, 0xED, 0x60, 0x00, 0xA3, 0x1C, 0xED, 0x60, 0x00};
struct Language { const char* name; int text; const wchar_t* own; };
constexpr Language kLanguages[] = {{"English", 0, L"English"}, {"French", 1, L"Fran\u00E7ais"}, {"German", 2, L"Deutsch"}, {"Spanish", 3, L"Espa\u00F1ol"},
                                   {"Italian", 4, L"Italiano"}, {"Polish (text only)", 7, L"Polski (tylko teksty)"}};
constexpr int kPolish = 7;   // no speech of its own

int& TextLanguage() { return *reinterpret_cast<int*>(*reinterpret_cast<uint8_t**>(0x60EDCC) + 0x44); }

void __cdecl SetText() {
    const Language& l = kLanguages[settings::Get().language];
    TextLanguage() = l.text;
    dslog::Write("Language: %s", l.name);
}

void __cdecl SetUniform(int uniform) {
    *reinterpret_cast<int*>(0x60ED1C) = uniform;
    int& speech = *reinterpret_cast<int*>(*reinterpret_cast<uint8_t**>(0x63C9AC) + 0x24);
#ifndef DS_DIST
    if (testenv("DS_LANG")) {   // tests: every text the game has now, for net/langcheck.py
        auto* t = *reinterpret_cast<uint8_t**>(0x60EDCC);
        if (FILE* f = fopen("lang.txt", "a")) {
            for (uint32_t i = 0, n = *reinterpret_cast<uint32_t*>(t + 0x4C); i < n; ++i) {
                auto* e = *reinterpret_cast<uint32_t**>(t + 0x40) + i * 3;
                fprintf(f, "%08X ", e[0]);
                for (auto* c = reinterpret_cast<const uint8_t*>(e[1]); c && *c; ++c) fprintf(f, "%02X", *c);
                fputc('\n', f);
            }
            fclose(f);
            for (uint32_t font : {0x60EDB4, 0x60EDB8})
                if (auto* p = *reinterpret_cast<uint8_t**>(font))
                    if (auto* g = *reinterpret_cast<uint16_t**>(p + 0x20))
                        dslog::Write("Test: font %X glyphs: 01 %d, OE %d oe %d, D6 %d FC %d F3 %d, ? %d O %d", font, g[1], g[0x8C], g[0x9C], g[0xD6], g[0xFC], g[0xF3], g['?'], g['O']);
            for (uint32_t font : {0x60EDB4, 0x60EDB8})   // letters of our own texts that the font lacks
                if (auto* p = *reinterpret_cast<uint8_t**>(font))
                    if (auto* g = *reinterpret_cast<uint16_t**>(p + 0x20)) {
                        std::string none;
                        for (const auto& row : gen::kTexts)
                            for (int i = 0; i <= gen::kLanguages; ++i)
                                for (auto* c = reinterpret_cast<const uint8_t*>(row[i]); *c; ++c)
                                    if (*c != ' ' && g[*c] == g[1] && none.find(static_cast<char>(*c)) == none.npos) none += static_cast<char>(*c);
                        dslog::Write("Test: font %X lacks %zu letters: %s", font, none.size(), none.c_str());
                    }
        }
    }
#endif
    if (const int text = TextLanguage(); text && text != kPolish) speech = text;
    else if (uniform == 0 || uniform == 1) speech = uniform ? 6 : 0;
}
// The texts are UTF-16 in the file; FUN_004f5ff0(text, char** out, 1) keeps the low byte of each letter, so what is not Western
// European came out as another sign: "MANRUVRER" for the French word with OE, most Polish words. The letter without its mark is
// put there instead. One for one: the caller finds the next text by this one's length (0x4F6521).
constexpr uint32_t kNarrowCall = 0x4F650B, kNarrow = 0x4F5FF0;
constexpr struct { wchar_t from; char to; } kLetters[] = {
    {0x0104, 'A'}, {0x0105, 'a'}, {0x0106, 'C'}, {0x0107, 'c'}, {0x0118, 'E'}, {0x0119, 'e'}, {0x0141, 'L'}, {0x0142, 'l'},
    {0x0143, 'N'}, {0x0144, 'n'}, {0x015A, 'S'}, {0x015B, 's'}, {0x0179, 'Z'}, {0x017A, 'z'}, {0x017B, 'Z'}, {0x017C, 'z'},
    {0x0152, 'O'}, {0x0153, 'o'}, {0x2013, '-'}, {0x2018, '\''}, {0x2019, '\''}, {0x2026, '.'}};
int __fastcall Narrow(void* self, void*, const wchar_t* text, char** out, int own) {
    const int r = reinterpret_cast<int(__thiscall*)(void*, const wchar_t*, char**, int)>(kNarrow)(self, text, out, own);
    if (char* c = out ? *out : nullptr)
        for (; *c && *text; ++c, ++text)
            if (*text > 0xFF)
                for (const auto& l : kLetters)
                    if (l.from == *text) *c = l.to;
    return r;
}
}  // namespace

const wchar_t* features::LanguageName(uint32_t i) { return i < std::size(kLanguages) ? kLanguages[i].own : nullptr; }

void features::ApplyLanguage() {
    if (!patch::Matches(kSetText, kSetTextCode, sizeof kSetTextCode) || !patch::Matches(kSetUniform, kSetUniformCode, sizeof kSetUniformCode)) {
        dslog::Write("[fail] Language: unexpected game code");
        return;
    }
    patch::WriteJump(kSetText, reinterpret_cast<const void*>(&SetText));
    patch::WriteJump(kSetUniform, reinterpret_cast<const void*>(&SetUniform));
    if (!patch::HookCall(kNarrowCall, reinterpret_cast<const void*>(&Narrow), kNarrow)) dslog::Write("[fail] Language: letters of the texts");
    dslog::Write("[ok]   Language: chosen in the launcher's settings");
}
