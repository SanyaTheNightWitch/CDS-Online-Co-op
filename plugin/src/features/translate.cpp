// The mod's own texts in the game's language. generated/translations.h (made by tools/translations.py from translations.txt)
// has a row per English text: French, German, Spanish, Italian, Polish, in the font's letters (Windows-1252).
// All of the mod's texts pass a few places - overlay::DrawLabel / TextWidth, the game's string lookup, the pop-up bar, the
// launcher's controls - and are translated there, so nothing but the picture depends on the language: online, both PCs keep
// calculating with the same English texts. A text is looked up as a whole, then as a sentence with something in it ("PROFILE %d
// LOADED"), then in the parts our screens are put together from ("NAME:   < VALUE >", "A     B", "A - B", an icon in front).
#include "features/translate.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/env.h"
#include "core/log.h"
#include "core/settings.h"
#include "generated/translations.h"

namespace {
using std::string;
using std::string_view;

constexpr int kPolish = 4, kPolishWide = 5;   // columns of the table after the English one: the last again with all its letters, in UTF-8
int Column() {   // -1 = English
    const uint32_t l = settings::Get().language;
    return l >= 1 && l <= gen::kLanguages ? static_cast<int>(l) - 1 : -1;
}
bool Letter(char c) { return isalpha(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) >= 0xC0; }

// ---- sentences with something in them: %d a number, %w a word of up to three signs ("5A"), %s anything ----
struct Pattern {
    const char* const* row;
    std::vector<string> parts;   // the text between the places, one more than kinds
    string kinds;
    size_t fixed = 0;            // letters that must be there: the fullest pattern goes first
};
const std::vector<Pattern>& Patterns() {
    static const std::vector<Pattern> all = [] {
        std::vector<Pattern> v;
        for (const auto& row : gen::kTexts) {
            if (!strchr(row[0], '%')) continue;
            Pattern p{row};
            string part;
            for (const char* c = row[0]; *c; ++c) {
                if (*c == '%' && (c[1] == 'd' || c[1] == 's' || c[1] == 'w')) p.parts.push_back(part), part.clear(), p.kinds += *++c;
                else part += *c, ++p.fixed;
            }
            p.parts.push_back(part);
            v.push_back(p);
        }
        std::stable_sort(v.begin(), v.end(), [](const Pattern& a, const Pattern& b) { return a.fixed > b.fixed; });
        return v;
    }();
    return all;
}
bool Fits(char kind, string_view s) {
    if (s.empty()) return false;
    if (kind == 's') return true;
    if (kind == 'w' && s.size() > 3) return false;
    for (char c : s)
        if (kind == 'd' ? !isdigit(static_cast<unsigned char>(c)) && c != '.' && c != '-' : !isalnum(static_cast<unsigned char>(c))) return false;
    return true;
}
bool Match(const Pattern& p, size_t i, string_view rest, std::vector<string_view>& found) {
    if (rest.substr(0, p.parts[i].size()) != p.parts[i]) return false;
    rest.remove_prefix(p.parts[i].size());
    if (i == p.kinds.size()) return rest.empty();
    for (size_t n = 1; n <= rest.size(); ++n) {
        if (!Fits(p.kinds[i], rest.substr(0, n))) {
            if (p.kinds[i] == 's') continue;
            return false;
        }
        found.push_back(rest.substr(0, n));
        if (Match(p, i + 1, rest.substr(n), found)) return true;
        found.pop_back();
    }
    return false;
}

const char* Whole(string_view s, int column) {
    static const std::unordered_map<string_view, const char* const*> rows = [] {
        std::unordered_map<string_view, const char* const*> m;
        for (const auto& row : gen::kTexts) m.emplace(row[0], row);
        return m;
    }();
    const auto it = rows.find(s);
    return it == rows.end() ? nullptr : it->second[column + 1];
}

string g_missing;   // tests: the parts of the last text that no row has
string Translate(string_view s, int column, int depth) {
    const auto again = [&](string_view part) { return Translate(part, column, depth + 1); };
    const auto cut = [&](size_t at, size_t length) { return again(s.substr(0, at)) + string(s.substr(at, length)) + again(s.substr(at + length)); };
    bool letters = false;
    for (char c : s) letters = letters || Letter(c);
    if (!letters || s.size() < 2 || depth > 12) return string(s);
    if (const char* whole = Whole(s, column)) return whole;
    size_t a = 0, b = s.size();   // icons (signs below the space) and spaces round it
    while (a < b && (static_cast<unsigned char>(s[a]) <= ' ' || (s[a] == '+' && a))) ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= ' ') --b;
    if (a || b < s.size()) return string(s.substr(0, a)) + again(s.substr(a, b - a)) + string(s.substr(b));
    for (const Pattern& p : Patterns()) {
        std::vector<string_view> found;
        if (!Match(p, 0, s, found)) continue;
        string out;
        for (const char* c = p.row[column + 1]; *c; ++c) {
            if (*c == '%' && c[1] >= '1' && c[1] <= '9' && static_cast<size_t>(c[1] - '1') < found.size()) out += again(found[*++c - '1']);
            else out += *c;
        }
        return out;
    }
    if (const size_t at = s.find("   "); at != string_view::npos) {
        size_t end = at;
        while (s[end] == ' ') ++end;
        return cut(at, end - at);
    }
    if (const size_t at = s.find_first_of("<>"); at != string_view::npos) return cut(at, 1);
    if (const size_t at = s.find(": "); at != string_view::npos) return cut(at, 2);
    if (const size_t at = s.find(" - "); at != string_view::npos) return cut(at, 3);
    if (const size_t at = s.find("  "); at != string_view::npos) return cut(at, 2);
    if (s.back() == ':') return again(s.substr(0, s.size() - 1)) + ":";
    for (const char* key : {"Enter", "Delete", "ESC", "SPACE", "F5", "F6", "F7"})   // "F5 close"
        if (const size_t n = strlen(key); s.size() > n + 1 && s.substr(0, n) == key && s[n] == ' ') return again(key) + " " + again(s.substr(n + 1));
    if (g_missing.size() < 200) g_missing += '[', g_missing += s, g_missing += ']';
    return string(s);
}
}  // namespace

const char* lang::Tr(const char* english) {
    const int column = Column();
    if (column < 0 || !english || !*english) return english;
    // What was looked up stays: twice as many texts as are ever on the screens, and the older half goes when both are full.
    static std::unordered_map<string, string> now, before;
    static std::mutex one;
    static int of = -1;
    std::lock_guard lock(one);
    if (of != column) now.clear(), before.clear(), of = column;
    if (const auto it = now.find(english); it != now.end()) return it->second.c_str();
    if (now.size() >= 4000) before = std::move(now), now.clear();
    g_missing.clear();
    string out = Translate(english, column, 0);
#ifndef DS_DIST
    if (!g_missing.empty() && testenv("DS_LANG")) dslog::Write("[dev]  no translation: \"%s\" %s", english, g_missing.c_str());
#endif
    return now.emplace(english, std::move(out)).first->second.c_str();
}

bool lang::On() { return Column() >= 0; }

const char* lang::Fill(const char* text) {
    if (Column() != kPolish || !text || !*text) return text;
    static const std::unordered_map<string_view, const char*> texts = [] {
        std::unordered_map<string_view, const char*> m;
        for (const auto& row : gen::kPolishGame) m.emplace(row[0], row[1]);
        return m;
    }();
    const auto it = texts.find(text);
    return it == texts.end() ? text : it->second;
}

std::wstring lang::Wide(const char* english) {
    int column = Column();
    if (column == kPolish) column = kPolishWide;
    string text = column < 0 || !english ? string(english ? english : "") : Translate(english, column, 0);
    UINT page = column == kPolishWide ? CP_UTF8 : 1252;
    if (page == CP_UTF8 && english && text == english) {   // not one of ours: the game's own, in the font's letters
        page = 1252;
        for (const auto& row : gen::kPolishGame)
            if (text == row[0] || text == row[1]) { text = row[2], page = CP_UTF8; break; }
    }
    std::wstring wide(text.size() + 1, 0);
    wide.resize(MultiByteToWideChar(page, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), static_cast<int>(wide.size())));
    return wide;
}
