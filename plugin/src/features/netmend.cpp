// Online co-op: the failsafe. Both PCs compute the same game; should the two ever differ, the second player's game is put right from the
// host's in the middle of the mission.
//
// The game keeps a table of every block of memory it has, numbered in the order they were made, and makes (nearly) none while a
// mission runs: about 20 MB in 30000 blocks, the same blocks on both PCs. So one state can be written down in a way that means the same
// on both (Capture): the blocks one after the other in the order of their numbers, addresses as places in that row. At a frame both
// know beforehand (netlink.cpp) each PC captures its own; the second one asks, by checksums (groups of pages, then pages of 512 bytes),
// what is different, gets those pages and writes the host's values over its own (Apply). That takes some tenths of a second.
//
// Left alone: whatever belongs to the PC and not to the mission: the blocks of drawing, sound and the display (Own); words that nobody
// has changed since the level began (options, keys, sizes). An address of other memory (Direct3D's, this DLL's) means nothing to the
// other PC: such a word is given as "what has stood at this place since the level began", and each PC takes its own value from there.
#include "features.h"

#include "../core/log.h"
#include "../core/patch.h"
#include "netlink.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <array>
#include <string>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <unordered_map>
#include <vector>

namespace {
constexpr uint32_t kUnits = 0x61EA30, kNumber = 0x622A3C;   // the game's table: [4096] chains by +0x74; +4 size, +0xC address, +0x6C number
constexpr uint32_t kData = 0x5E6000, kDataEnd = 0x773000;   // the game's variables: the first "block"
constexpr uint32_t kWords = 128, kGroup = 64;               // words in a page, pages in a group

// Variables that belong to the PC: window, clock, input, the C library, the memory table itself, drawing.
constexpr uint32_t kOwnData[][2] = {
    {0x5F9C30, 0x5F9C38}, {0x5FE854, 0x606000}, {0x606900, 0x606A70}, {0x60EC8C, 0x60EC90}, {0x60ED40, 0x60ED84}, {0x60EE20, 0x60EE34},
    {0x60F238, 0x60F23C}, {0x60F9D8, 0x60F9DC}, {0x60FE50, 0x60FE54} /* the players' heartbeat */, {0x60FD40, 0x60FD44}, {0x617A00, 0x617C10}, {0x618340, 0x6183E0}, {0x61E080, 0x622A60}, {0x63C924, 0x63C928},
    {0x63CA2C, 0x63CA54}, {0x63CD98, 0x63CDA0}, {0x63CDFC, 0x63D14C}, {0x63EA3C, 0x63ECB8}, {0x64042C, 0x640430}, {0x640ADC, 0x640AEC}, {0x640B48, 0x640FFC},
    {0x641058, 0x6410BC}, {0x641148, 0x641190}, {0x643CA8, 0x643D04}, {0x643D70, 0x643DA4}, {0x643DE8, 0x643DF4}, {0x643ED8, 0x643EE4}, {0x646F60, 0x646F64},
    {0x646FD0, 0x647014}, {0x647190, 0x6471EC}, {0x753800, 0x754D00}, {0x755028, 0x755030}, {0x75690C, 0x756954}, {0x756AA0, 0x756AE8}, {0x759180, 0x764980},
    {0x770898, 0x7708AC}, {0x771900, 0x773000}};

struct Block { uint32_t at, size, number, place; bool own; uint32_t old = ~0u; bool picture = false; };   // old: its place in the level's beginning

// What a PC keeps for its picture only: which textures it loads (detail textures, sky) depends on the graphics card as Direct3D describes
// it, so a Deck has a few more blocks than a PC with dgVoodoo. Known by the source file the game notes for each block. They don't
// come from the shared memory below (all other addresses stay the same on both) and stand behind all others in the row, not compared.
// The same goes for the language: each has its own number of recorded sentences and its own texts (mission 1: 34116 blocks in English, 33846 in
// German), so two players with different languages could never be put right. (A German sentence that is streamed has no file name: it's the
// block of 21 or 22 made right after the cache's own.)
bool Unnamed(const char* file) { return !file || !*file || !strcmp(file, "??"); }
enum After : uint8_t { kNothing, kTexture, kSoundCache };
bool Picture(const char* file, uint32_t line, uint32_t size, After after) {
    if (Unnamed(file)) return after == kSoundCache && (size == 0x21 || size == 0x22);
    auto is = [&](const char* name) {
        const size_t n = strlen(file), k = strlen(name);
        return n >= k && !_stricmp(file + n - k, name);
    };
    return is("TextureManager.cpp") || is("Sky.cpp") || (is("Skin.cpp") && line == 768) || (after == kTexture && size == 0x54 && is("ListTemp.h")) ||   // (a texture's own list)
           is("SoundCache.cpp") || is("SoundEvent.cpp") || is("SoundBank.cpp") || is("WaveDataSourcePsf.cpp") || is("WaveDataSourcePsfStream.cpp") || is("WaveDataSourceIMus.cpp") || is("Locale.cpp");
}
After Before(const char* file, After after) {   // what the next block may belong to (a sentence's name is made by way of another block without a name)
    if (after == kSoundCache && Unnamed(file)) return after;
    const size_t n = file ? strlen(file) : 0;
    return n >= 18 && !_stricmp(file + n - 18, "TextureManager.cpp") ? kTexture : n && (strstr(file, "SoundCache.cpp") || strstr(file, "WaveDataSource")) ? kSoundCache : kNothing;
}
struct State {
    uint32_t frame = 0, mark = 0;
    std::vector<Block> blocks;                              // in the order of their numbers
    std::vector<uint32_t> words, pages, groups;             // values (kAddress: place in the row); checksums
    std::vector<uint8_t> kinds;
} g_now;
enum Kind : uint8_t { kPlain, kAddress, kForeign, kOwn, kChanged = 4, kNamed = 8 };   // kOwn: belongs to the PC; kForeign | kNamed: a texture, by its name's number
bool Tests() { static const bool on = testenv("DS_MENDTELL") != nullptr && features::ProbeTest(); return on; }
void Leave(uint8_t* kind, uint32_t n) { memset(kind, kOwn, n); }
std::unordered_map<uint32_t, uint32_t> g_textures;          // name's number -> address
std::vector<uint32_t> g_base, g_raw;                        // the level's beginning; this PC's own values as they are
std::vector<Block> g_baseBlocks;
uint32_t g_first = 0;                                       // number of the level's first block

uint32_t Mix(uint32_t h, uint32_t v) { h = (h ^ v) * 0x9E3779B1u; return h ^ h >> 15; }

// The memory of an online mission: from one place, the same on both PCs, handed out by the same rule in the same order. So a block has the
// same address on both, and there's no telling apart addresses and numbers that look like one. (Where the place isn't free, or for what
// the game made before: translated, see Capture.)
class Place {
public:
    uint32_t Take(uint32_t size) {
        size = (size + 31) & ~15u;                          // (16 to spare)
        auto it = free_.lower_bound({size, 0});
        uint32_t at;
        if (it != free_.end()) {
            const auto [had, where] = *it;
            free_.erase(it), byAddress_.erase(where), at = where;
            if (had - size >= 64) Add(where + size, had - size);
            else size = had;
        } else {
            if (!base_ || top_ + size > kSize) return 0;
            if (const uint32_t end = (top_ + size + 0xFFFFF) & ~0xFFFFFu; end > ready_) {
                if (!VirtualAlloc(reinterpret_cast<void*>(base_ + ready_), end - ready_, MEM_COMMIT, PAGE_READWRITE)) return 0;
                ready_ = end;
            }
            at = base_ + top_, top_ += size, most_ = std::max(most_, top_);
        }
        used_[at] = size;
        memset(reinterpret_cast<void*>(at), 0, size);
        return at;
    }
    bool Has(uint32_t at) const { return base_ && at >= base_ && at < base_ + kSize; }
    uint32_t Size(uint32_t at) const { auto it = used_.find(at); return it == used_.end() ? 0 : it->second; }
    void Give(uint32_t at) {
        auto it = used_.find(at);
        if (it == used_.end()) return;
        uint32_t size = it->second;
        used_.erase(it);
        if (used_.empty()) { free_.clear(), byAddress_.clear(), top_ = 0; return; }   // as new
        auto next = byAddress_.lower_bound(at);
        if (next != byAddress_.end() && next->first == at + size) size += next->second, Remove(next++);
        if (next != byAddress_.begin())
            if (auto before = std::prev(next); before->first + before->second == at) at = before->first, size += before->second, Remove(before);
        if (at + size == base_ + top_) top_ -= size;
        else Add(at, size);
    }
    bool Open(uint32_t base) {
        if (!base_) base_ = reinterpret_cast<uint32_t>(VirtualAlloc(reinterpret_cast<void*>(base), kSize, MEM_RESERVE, PAGE_READWRITE));
        return base_ != 0;
    }
    size_t Blocks() const { return used_.size(); }
    uint32_t Most() const { return most_; }
private:
    static constexpr uint32_t kSize = 96 << 20;
    void Add(uint32_t at, uint32_t size) { free_.insert({size, at}), byAddress_[at] = size; }
    void Remove(std::map<uint32_t, uint32_t>::iterator it) { free_.erase({it->second, it->first}), byAddress_.erase(it); }
    uint32_t base_ = 0, top_ = 0, ready_ = 0, most_ = 0;
    std::set<std::pair<uint32_t, uint32_t>> free_;          // size, address
    std::map<uint32_t, uint32_t> byAddress_;
    std::unordered_map<uint32_t, uint32_t> used_;
} g_places[2];                                              // the next level may begin before the last one is all gone
constexpr uint32_t kPlaces[2] = {0x30000000, 0x38000000};
int g_place = -1;                                           // the one in use; -1 = none, the C library's as always
CRITICAL_SECTION g_placeLock;
struct PlaceLock { PlaceLock() { EnterCriticalSection(&g_placeLock); } ~PlaceLock() { LeaveCriticalSection(&g_placeLock); } };
uint32_t PlaceTake(uint32_t size) {
    if (g_place < 0) return 0;
    PlaceLock lock;
    return g_places[g_place].Take(size);
}
bool PlaceGive(uint32_t at) {
    for (Place& p : g_places)
        if (p.Has(at)) {
            PlaceLock lock;
            p.Give(at);
            return true;
        }
    return false;
}
void* __cdecl GameMalloc(uint32_t size) {
    if (const uint32_t p = PlaceTake(size)) return reinterpret_cast<void*>(p);
    return reinterpret_cast<void*(__cdecl*)(uint32_t)>(0x568946)(size);
}
// The game's one place for new blocks (0x4B8763); its frame has the source file, the line and (ebx) the size asked for.
void* __cdecl NewBlock(uint32_t size, uint32_t asked, const uint32_t* frame) {
    static After after = kNothing;
    const auto* file = reinterpret_cast<const char*>(frame[2]);
    const bool picture = Picture(file, frame[3], asked, after);
    after = Before(file, after);
    return picture ? reinterpret_cast<void*(__cdecl*)(uint32_t)>(0x568946)(size) : GameMalloc(size);
}
__declspec(naked) void NewBlockCall() {
    __asm {
        mov eax, [esp + 4]
        push ebp
        push ebx
        push eax
        call NewBlock
        add esp, 12
        ret
    }
}
void __cdecl GameFree(void* p) {
    if (!PlaceGive(reinterpret_cast<uint32_t>(p))) reinterpret_cast<void(__cdecl*)(void*)>(0x568DD7)(p);
}
void* __cdecl GameRealloc(void* p, uint32_t size) {
    const uint32_t at = reinterpret_cast<uint32_t>(p);
    for (const Place& place : g_places)
        if (place.Has(at)) {
            void* to = GameMalloc(size);
            if (to) memcpy(to, p, std::min(size, place.Size(at))), PlaceGive(at);
            return to;
        }
    return reinterpret_cast<void*(__cdecl*)(void*, uint32_t)>(0x5686A6)(p, size);
}

// The physics library (Karma) has its memory from the C library, by way of five pointers: noted here, with a running number.
constexpr uint32_t kKarma = 0x602E48, kKarmaNumber = 0x40000000;   // create, create empty, create aligned, destroy, destroy aligned
struct Piece { uint32_t size, number; };
std::map<uint32_t, Piece> g_pieces;
uint32_t g_pieceCount = 0;
uint32_t g_karma[5];
bool g_hooked = false;
template <int kWhich> uint32_t __stdcall Create(uint32_t size) {
    uint32_t p = PlaceTake(size);
    if (!p) p = reinterpret_cast<uint32_t(__stdcall*)(uint32_t)>(g_karma[kWhich])(size);
    if (p) g_pieces[p] = {size, kKarmaNumber + ++g_pieceCount};
    return p;
}
uint32_t __stdcall CreateAligned(uint32_t size, uint32_t to) {
    uint32_t p = PlaceTake(size + to + 4);
    if (p) {                                                // as the original lays it out: the way back to the start is kept in front
        const uint32_t start = p;
        p = (p + 4 + to - 1) / to * to;
        reinterpret_cast<uint32_t*>(p)[-1] = p - start;
    } else {
        p = reinterpret_cast<uint32_t(__stdcall*)(uint32_t, uint32_t)>(g_karma[2])(size, to);
    }
    if (p) g_pieces[p] = {size, kKarmaNumber + ++g_pieceCount};
    return p;
}
template <int kWhich> void __stdcall Destroy(uint32_t p) {
    g_pieces.erase(p);
    if (p && PlaceGive(kWhich == 4 ? p - reinterpret_cast<uint32_t*>(p)[-1] : p)) return;
    reinterpret_cast<void(__stdcall*)(uint32_t)>(g_karma[kWhich])(p);
}


std::vector<Block> Blocks() {
    std::vector<Block> all;
    all.reserve(50000);
    all.push_back({kData, kDataEnd - kData, 0, 0, false});
    for (int i = 0; i < 4096; ++i)
        for (auto* u = reinterpret_cast<uint8_t* const*>(kUnits)[i]; u; u = *reinterpret_cast<uint8_t**>(u + 0x74))
            all.push_back({*reinterpret_cast<uint32_t*>(u + 0xC), *reinterpret_cast<uint32_t*>(u + 4), *reinterpret_cast<uint32_t*>(u + 0x6C), reinterpret_cast<uint32_t>(u), false});
    for (const auto& [at, piece] : g_pieces) all.push_back({at, piece.size, piece.number, 0, false});
    std::sort(all.begin(), all.end(), [](const Block& a, const Block& b) { return a.number < b.number; });
    After after = kNothing;
    for (Block& b : all) {
        const auto* u = reinterpret_cast<const uint8_t*>(b.place);   // the table's entry
        const char* file = u ? reinterpret_cast<const char*>(u + 0x10) : nullptr;
        b.picture = b.own = Picture(file, u ? *reinterpret_cast<const uint32_t*>(u + 0x60) : 0, b.size, after);
        after = Before(file, after);
    }
    std::stable_partition(all.begin(), all.end(), [](const Block& b) { return !b.picture; });
    uint32_t place = 0;
    bool behind = false;
    for (Block& b : all) {
        if (b.picture && !behind) behind = true, place = (place + kWords - 1) / kWords * kWords;   // from a new page on
        b.place = place, place += b.size / 4 + 1;
    }   // (+ 1: the address just behind a block isn't the next one's)
    return all;
}

// Addresses to blocks, and which other memory there is.
struct Map {
    std::vector<const Block*> sorted;
    std::vector<uint32_t> first;                            // per 64 KB: the first block that ends in or behind it
    std::vector<uint8_t> used;                              // per 64 KB: memory of anybody
    explicit Map(const std::vector<Block>& blocks) : first(65537), used(65536) {
        for (const Block& b : blocks) sorted.push_back(&b);
        std::sort(sorted.begin(), sorted.end(), [](const Block* a, const Block* b) { return a->at < b->at; });
        uint32_t k = 0;
        for (uint32_t i = 0; i < 65536; ++i) {
            while (k < sorted.size() && sorted[k]->at + sorted[k]->size < i << 16) ++k;
            first[i] = k;
        }
        MEMORY_BASIC_INFORMATION m;
        for (uint32_t a = 0x10000; VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m); ) {
            const uint32_t from = reinterpret_cast<uint32_t>(m.BaseAddress), to = from + static_cast<uint32_t>(m.RegionSize);
            if (m.State == MEM_COMMIT)
                for (uint32_t i = from >> 16; i <= (to - 1) >> 16; ++i) used[i] = 1;
            if (to <= a) break;
            a = to;
        }
        for (uint32_t i = 0x40; i < 0x5E; ++i) used[i] = 0;   // the program itself: the same on both
    }
    const Block* Find(uint32_t v) const {
        for (uint32_t k = first[v >> 16]; k < sorted.size() && sorted[k]->at <= v; ++k)
            if (v <= sorted[k]->at + sorted[k]->size) return sorted[k];
        return nullptr;
    }
};

void Own(std::vector<Block>& blocks, const Map& map) {
    auto block = [&](uint32_t at) { return const_cast<Block*>(at >= 0x10000 && map.used[at >> 16] ? map.Find(at) : nullptr); };
    auto value = [](uint32_t at) { return *reinterpret_cast<const uint32_t*>(at); };
    for (uint32_t root : {0x63C924u, 0x63C940u, 0x63C950u, 0x63C95Cu, 0x63C960u, 0x63C96Cu, 0x63C9ACu, 0x60EE28u})
        if (Block* b = block(value(root)); b && b->number) {
            b->own = true;
            const uint32_t inner = root == 0x63C95C ? 8 : root == 0x63C9AC ? 0x34 : 0;   // decals; the voices of the sound card
            if (Block* c = inner ? block(value(b->at + inner)) : nullptr; c && c->number) c->own = true;
        }
    // What these keep for themselves (lists of what to draw, made anew each frame), from before the level; but not the world and the
    // other parts of the game they know.
    std::vector<uint32_t> parts;
    for (uint32_t at = 0x63C900; at < 0x63CA00; at += 4)
        if (const Block* b = block(value(at))) parts.push_back(b->number);
    std::vector<Block*> kept;
    for (Block& b : blocks)
        if (b.own) kept.push_back(&b);
    for (size_t i = 0; i < kept.size(); ++i)
        for (uint32_t k = 0; k + 4 <= kept[i]->size; k += 4)
            if (Block* c = block(value(kept[i]->at + k)); c && c->number && !c->own && c->number <= g_first && c->at == value(kept[i]->at + k) && std::find(parts.begin(), parts.end(), c->number) == parts.end())
                c->own = true, kept.push_back(c);
    // The display's parts: small blocks that hang on these variables, laid out for this PC's picture.
    std::vector<Block*> next;
    for (uint32_t at = 0x617A00; at < 0x617C10; at += 4)
        if (Block* b = block(value(at)); b && b->number && b->size < 0x200 && b->at == value(at)) next.push_back(b);
    for (int depth = 0; depth < 4; ++depth) {
        std::vector<Block*> more;
        for (Block* b : next) {
            if (b->own) continue;
            b->own = true;
            for (uint32_t k = 0; k + 4 <= b->size; k += 4)
                if (Block* c = block(value(b->at + k)); c && c->number && !c->own && c->size < 0x200 && c->at == value(b->at + k)) more.push_back(c);
        }
        next.swap(more);
    }
    for (Block& b : blocks) b.own |= b.size == 0xA4 && b.number <= g_first;   // (later ones are the mission's: crates, barrels)
}

void Capture(uint32_t frame) {
    State& s = g_now;
    s.frame = frame, s.blocks = Blocks();
    const Map map(s.blocks);
    Own(s.blocks, map);
    const uint32_t total = s.blocks.back().place + s.blocks.back().size / 4 + 1, allPages = (total + kWords - 1) / kWords;
    const auto behind = std::find_if(s.blocks.begin(), s.blocks.end(), [](const Block& b) { return b.picture; });
    const uint32_t pages = behind == s.blocks.end() ? allPages : behind->place / kWords;   // the pages compared
    s.words.assign(allPages * kWords, 0), s.kinds.assign(allPages * kWords, kOwn), g_raw.assign(allPages * kWords, 0);
    s.mark = 2166136261u + (g_place >= 0);
    g_textures.clear();
    for (const Block& b : s.blocks)
        if (b.picture && b.size == 0x54) g_textures.emplace(reinterpret_cast<const uint32_t*>(b.at)[1], b.at);   // (0x54: only textures among these)
    size_t old = 0;
    std::vector<uint32_t> foreign;                          // changed words that lead out of the game's memory
    std::unordered_map<uint32_t, uint32_t> stands;          // such addresses that have stood somewhere since the beginning: where
    std::unordered_map<uint32_t, uint32_t> standsHere;      // the same, among the particles
    const uint32_t world = *reinterpret_cast<uint32_t*>(0x63C948), clock = *reinterpret_cast<uint32_t*>(0x63C958), models = *reinterpret_cast<uint32_t*>(0x63CDF0), particles = *reinterpret_cast<uint32_t*>(0x5FE840);
    // What waits to be drawn, by distance: places for lists (+1C, as many as +10), of which only those from +14 to +18 are emptied for each
    // picture. With the other PC's +14 a list stayed behind and was drawn when its things were long gone: a crash up to seconds after a repair.
    uint32_t drawn[3][2] = {};
    if (const uint32_t list = world ? *reinterpret_cast<uint32_t*>(world + 0x1A6C) : 0, things = world ? *reinterpret_cast<uint32_t*>(world + 0x1A68) : 0; list && things) {
        const auto *l = reinterpret_cast<const uint32_t*>(list), *t = reinterpret_cast<const uint32_t*>(things);
        drawn[0][0] = list, drawn[0][1] = list + 0x2C, drawn[1][0] = l[7], drawn[1][1] = l[7] + l[4] * 4, drawn[2][0] = t[1], drawn[2][1] = t[2];
    }
    for (Block& b : s.blocks) {
        if (!b.picture) s.mark = Mix(s.mark, b.size);
        while (old < g_baseBlocks.size() && (g_baseBlocks[old].picture != b.picture ? b.picture : g_baseBlocks[old].number < b.number)) ++old;
        if (old < g_baseBlocks.size() && g_baseBlocks[old].picture == b.picture && g_baseBlocks[old].number == b.number && g_baseBlocks[old].size == b.size) b.old = g_baseBlocks[old].place;
        const uint32_t* before = b.old != ~0u ? g_base.data() + b.old : nullptr;
        const bool full = b.number >= kKarmaNumber || (particles >= b.at && particles - b.at < b.size);   // compared in full: these differ from the beginning (what lay in the physics' pools before; particles have their own dice)
        // The physics keep keys of two numbers (05700006) and bytes in fours (0D0D0C0C), but nothing of theirs leads to older memory.
        const bool physics = b.number >= kKarmaNumber && g_place >= 0;
        const uint32_t n = b.size / 4;
        uint32_t* raw = g_raw.data() + b.place;
        memcpy(raw, reinterpret_cast<const uint32_t*>(b.at), n * 4);
        uint32_t* to = s.words.data() + b.place;
        uint8_t* kind = s.kinds.data() + b.place;
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t v = raw[i];
            uint8_t k = kPlain;
            to[i] = v;
            const bool same = before && before[i] == v && !full;
            if (v >= 0x10000 && map.used[v >> 16] && !(physics && !(v >= kPlaces[0] && v < kPlaces[1] + (96 << 20)))) {
                if (const Block* t = map.Find(v); t && !t->picture) k = kAddress, to[i] = t->place * 4 + (v - t->at);
                else if (t && t->size == 0x54 && t->at == v && !b.picture) k = kForeign | kNamed, to[i] = reinterpret_cast<const uint32_t*>(v)[1];
                else if (v >= 0x400000 && !(v & 3) && b.number < kKarmaNumber) {   // (small, odd or the physics': a number that only looks like an address)
                    k = kForeign, to[i] = 0;
                    if (before && before[i] == v) (full ? standsHere : stands).emplace(v, b.place + i);
                    if (!same && !b.own) foreign.push_back(b.place + i);
                }
            }
            kind[i] = same ? k : k | kChanged;
        }
        if (b.own) Leave(kind, n);
        for (const auto& own : drawn)
            if (const uint32_t from = std::max(own[0], b.at), end = std::min(own[1], b.at + n * 4); from < end) Leave(kind + (from - b.at) / 4, (end - from) / 4);
        if (b.at == world) Leave(kind + 0x170 / 4, (0x420 - 0x170) / 4), Leave(kind + 0x544 / 4, 1), Leave(kind + 0x690 / 4, (0x910 - 0x690) / 4);   // the light as this PC's camera has it
        if (const bool all = models - b.at < 0x40; all || b.size == 0x214 || b.size == 0x2C8)   // a model's frame and distance when it was last drawn
            for (uint32_t i = all ? (models - b.at) / 4 : 0; i + 0x214 / 4 <= n; i += 0x214 / 4) Leave(kind + i + 0xCC / 4, 3), Leave(kind + i + 0x1C4 / 4, 1);
        if (b.size == 0x224) Leave(kind + 0x48 / 4, 2);
        if (b.at == clock) Leave(kind + 3, 1);                                          // the PC's own time
        if (b.at == kData) {
            for (const auto& own : kOwnData) Leave(kind + (own[0] - kData) / 4, (own[1] - own[0]) / 4);
            const uint32_t dice = (0x5FE850 - kData) / 4;   // a number, whatever it looks like
            kind[dice] = kPlain | kChanged, to[dice] = raw[dice];
        }
    }
    for (const uint32_t at : foreign) {
        if (s.kinds[at] != (kForeign | kChanged)) continue;
        auto it = stands.find(g_raw[at]);
        const bool known = it != stands.end() || (it = standsHere.find(g_raw[at])) != standsHere.end();
        if (known && it->second >= pages * kWords) s.kinds[at] = kOwn;   // stands only among the blocks not compared (a sound): no common name for it
        else if (known) s.words[at] = it->second;
        else s.kinds[at] = kPlain | kChanged, s.words[at] = g_raw[at];   // nowhere else: a number after all
        if (static int told = 0; Tests() && (!known || !stands.count(g_raw[at])) && told++ < 300)
            if (auto b = std::upper_bound(s.blocks.begin(), s.blocks.end(), at, [](uint32_t p, const Block& x) { return p < x.place; }); b-- != s.blocks.begin())
                dslog::Write("Mend: %s %u %X +%X %08X", known ? "among particles" : "unknown", b->number, b->size, (at - b->place) * 4, g_raw[at]);
    }
    s.pages.resize(pages), s.groups.assign((pages + kGroup - 1) / kGroup, 0);
    for (uint32_t p = 0; p < pages; ++p) {
        uint32_t h = p;
        for (uint32_t i = p * kWords; i < (p + 1) * kWords; ++i) h = Mix(h, s.kinds[i] == kOwn || !(s.kinds[i] & kChanged) ? 0xF0F0 : s.words[i] + (s.kinds[i] & 3) * 0x51ED270Bu + 1);
        s.pages[p] = h;
        s.groups[p / kGroup] = Mix(s.groups[p / kGroup], h);
    }
}

// ---- the talk ----
constexpr uint32_t kMagic = 0x444E454D;
enum Say : uint8_t { AskGroups = 1, Groups, AskPages, Pages, AskData, Data, Done, NoMatch };
#pragma pack(push, 1)
struct Head { uint32_t magic; uint64_t token; uint8_t epoch, say; uint16_t count; uint32_t frame, from, mark; };
#pragma pack(pop)
constexpr uint32_t kPerAsk = 240;                           // groups' checksums in a packet
std::vector<uint8_t> g_hadGroups, g_hadPages;               // (the second player's side) answered already
std::vector<uint32_t> g_wantGroups, g_wantPages;
struct Got { bool here = false; uint8_t kinds[kWords / 2]; uint32_t words[kWords]; std::vector<uint32_t> raw; };
std::vector<std::vector<uint8_t>> g_data;                   // per page in g_wantPages, as it came
std::vector<uint32_t> g_slot;                               // page -> its place in g_data + 1
uint32_t g_dataHere = 0;
bool g_noMatch = false;
bool g_done[net::kMaxPlayers] = {};                         // the host's: this guest won't ask any more
int g_news = 0;                                             // the host's: how the last one went, 1 done, 2 not possible for somebody
int g_noMatches = 0;                                        // in this level
bool AllDone() {
    for (int i = 0; i < net::kMaxPlayers; ++i)
        if (net::Linked(i) && !g_done[i]) return false;
    return true;
}

void Tell(int to, Say say, uint32_t from, uint32_t count, const void* p, size_t size) {
    uint8_t packet[1500];
    Head h{kMagic, net::Token(), static_cast<uint8_t>(features::NetEpoch()), say, static_cast<uint16_t>(count), g_now.frame, from, g_now.mark};
    memcpy(packet, &h, sizeof h);
    if (size) memcpy(packet + sizeof h, p, size);
    net::SendRaw(to, packet, static_cast<int>(sizeof h + size));
}

void Answer(int to, const Head& h, const uint8_t* p, size_t size) {   // the host's side
    const State& s = g_now;
    if (h.frame != s.frame) return;                         // not there yet: they ask again
    if (h.say == Done) {
        g_done[to] = true;
        if (AllDone() && !g_news) g_news = 1;
        return;
    }
    if (h.mark != s.mark) {
        if (!g_done[to]) ++g_noMatches, g_news = 2;
        g_done[to] = true;                                      // (nothing more will be asked: the next time has nobody to wait for)
        return Tell(to, NoMatch, 0, 0, nullptr, 0);
    }
    const auto* v = reinterpret_cast<const uint32_t*>(p);
    if (h.say == AskGroups && size == h.count * 4u && h.count <= kPerAsk && h.from + h.count <= s.groups.size()) {
        uint8_t differ[kPerAsk] = {};
        for (uint32_t i = 0; i < h.count; ++i) differ[i] = s.groups[h.from + i] != v[i];
        Tell(to, Groups, h.from, h.count, differ, h.count);
    } else if (h.say == AskPages && size == h.count * 4u && h.count <= 64) {
        for (uint32_t i = 0; i < h.count; ++i)
            if (v[i] < s.groups.size()) Tell(to, Pages, v[i], 0, &s.pages[v[i] * kGroup], std::min<size_t>(kGroup, s.pages.size() - v[i] * kGroup) * 4);
    } else if (h.say == AskData && size == h.count * 4u && h.count <= 64) {
        for (uint32_t i = 0; i < h.count; ++i) {
            if (v[i] >= s.pages.size()) continue;
            uint32_t out[kWords / 8 + 2 * kWords];
            memset(out, 0, sizeof out);
            uint32_t n = kWords / 8 + kWords;
            for (uint32_t k = 0; k < kWords; ++k) {
                const uint32_t at = v[i] * kWords + k;
                out[k / 8] |= static_cast<uint32_t>(s.kinds[at]) << k % 8 * 4;
                out[kWords / 8 + k] = s.words[at];
                if ((s.kinds[at] & 3) == kAddress) out[n++] = g_raw[at];   // an address, or a number that only looks like one
            }
            Tell(to, Data, v[i], 0, out, n * 4);
        }
    }
}

void Take(const Head& h, const uint8_t* p, size_t size) {     // the second player's side
    const State& s = g_now;
    if (h.frame != s.frame) return;
    if (h.say == NoMatch) g_noMatch = true;
    if (h.say == Groups && size == h.count && h.from % kPerAsk == 0 && h.from + h.count <= s.groups.size() && !g_hadGroups[h.from / kPerAsk]) {
        g_hadGroups[h.from / kPerAsk] = 1;
        for (uint32_t i = 0; i < h.count; ++i)
            if (p[i]) g_wantGroups.push_back(h.from + i);
    } else if (h.say == Pages && h.from < s.groups.size() && size == std::min<size_t>(kGroup, s.pages.size() - h.from * kGroup) * 4 && !g_hadPages[h.from]) {
        g_hadPages[h.from] = 1;
        for (uint32_t i = 0; i < size / 4; ++i)
            if (reinterpret_cast<const uint32_t*>(p)[i] != s.pages[h.from * kGroup + i]) g_wantPages.push_back(h.from * kGroup + i);
    } else if (h.say == Data && h.from < g_slot.size() && g_slot[h.from] && size >= (kWords / 8 + kWords) * 4 && size <= (kWords / 8 + 2 * kWords) * 4) {
        auto& d = g_data[g_slot[h.from] - 1];
        if (d.empty()) d.assign(p, p + size), ++g_dataHere;
    }
}

const Block* At(uint32_t place) {   // the block with this place
    const auto& blocks = g_now.blocks;
    auto it = std::upper_bound(blocks.begin(), blocks.end(), place, [](uint32_t p, const Block& x) { return p < x.place; });
    if (it == blocks.begin()) return nullptr;
    --it;
    return place - it->place <= it->size / 4 ? &*it : nullptr;
}
bool Beginning(uint32_t place, uint32_t& value) {   // this PC's value there when the level began
    const Block* b = At(place);
    if (!b || b->old == ~0u || place - b->place >= b->size / 4) return false;
    value = g_base[b->old + (place - b->place)];
    return true;
}
uint32_t Apply(uint32_t& changedBlocks) {
    const State& s = g_now;
    uint32_t changed = 0;
    const Block* last = nullptr;
    int told = 0;
    for (uint32_t i = 0; i < g_wantPages.size(); ++i) {
        const auto* in = reinterpret_cast<const uint32_t*>(g_data[i].data());
        const uint32_t* raws = in + kWords / 8 + kWords;
        const uint32_t* const end = in + g_data[i].size() / 4;
        for (uint32_t k = 0; k < kWords; ++k) {
            const uint32_t at = g_wantPages[i] * kWords + k;
            const uint8_t theirs = in[k / 8] >> k % 8 * 4 & 15, ours = s.kinds[at];
            const uint32_t v = in[kWords / 8 + k];
            uint32_t put = v;
            if ((theirs & 3) == kAddress) {
                if (raws >= end) return changed;
                put = *raws++;                               // in case it's a number
            }
            if (theirs == kOwn || ours == kOwn || !((theirs | ours) & kChanged) || (theirs == ours && v == s.words[at])) continue;
            const Block* b = At(at);
            if (!b || at - b->place >= b->size / 4) continue;
            uint32_t mine = 0;
            const bool had = Beginning(at, mine);
            if (!(theirs & kChanged) && ((theirs & 3) == kForeign || b->number <= g_first)) {
                if (!had) continue;                          // the host still has the beginning's: so does this PC then
                put = mine;
            } else if (had && mine == put && (theirs & 3) != kForeign) {
                                                             // the same on both at the beginning: a number, whatever it looks like
            } else if (theirs & kNamed) {
                if (const auto it = g_textures.find(v); it != g_textures.end()) put = it->second;
                else if (!g_raw[at] && !g_textures.empty()) put = g_textures.begin()->second;   // a texture this PC hasn't: any is better than none
                else continue;
            } else if ((theirs & 3) == kForeign) {
                if (!Beginning(v, put)) continue;
            } else if ((theirs & 3) == kAddress && !((v & 3) && (ours & 3) == kPlain)) {   // (odd, and ours is a number: so is theirs)
                const Block* t = At(v / 4);
                if (!t || v - t->place * 4 > t->size) continue;
                put = t->at + (v - t->place * 4);
            }
            if (put == g_raw[at]) continue;
            reinterpret_cast<uint32_t*>(b->at)[at - b->place] = put;
            ++changed;
            if (b != last) ++changedBlocks, last = b;
            if (Tests() && told++ < 40000) {
                const Block *x = (ours & 3) == kAddress ? At(s.words[at] / 4) : nullptr, *y = (theirs & 3) == kAddress ? At(v / 4) : nullptr;
                dslog::Write("Mend: block %u (%X bytes) +%X: %X -> %X kinds %d %d, %u+%X to %u+%X", b->number, b->size, (at - b->place) * 4, g_raw[at], put, theirs, ours, x ? x->number : 0,
                             x ? s.words[at] - x->place * 4 : 0, y ? y->number : 0, y ? v - y->place * 4 : 0);
            }
        }
    }
    return changed;
}
// Tests: everything as it stands right after a repair, to be compared word for word (dumpcmp.py).
void Dump(uint32_t frame) {
    static int times = 0;
    if (!Tests() || !testenv("DS_MENDDUMP") || times >= atoi(testenv("DS_MENDDUMP"))) return;
    char name[32];
    sprintf_s(name, "mend%d.bin", times++);
    FILE* f = nullptr;
    if (fopen_s(&f, name, "wb") || !f) return;
    const uint32_t n = static_cast<uint32_t>(g_now.blocks.size());
    fwrite(&frame, 4, 1, f), fwrite(&n, 4, 1, f), fwrite(&g_first, 4, 1, f);
    for (const Block& b : g_now.blocks) {
        const uint32_t head[4] = {b.at, b.size, b.number, b.own};
        fwrite(head, 4, 4, f), fwrite(g_now.kinds.data() + b.place, 1, b.size / 4, f), fwrite(reinterpret_cast<void*>(b.at), 4, b.size / 4, f);
    }
    fclose(f);
}
double Ms() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return t.QuadPart * 1000.0 / f.QuadPart;
}
}  // namespace

void features::MendPacket(int from, const void* packet, int size) {
    Head h;
    if (size < static_cast<int>(sizeof h)) return;
    memcpy(&h, packet, sizeof h);
    if (h.magic != kMagic || h.token != net::Token() || h.epoch != static_cast<uint8_t>(features::NetEpoch()) || !g_now.frame) return;
    static uint32_t body[512];
    const size_t n = std::min<size_t>(size - sizeof h, sizeof body);
    memcpy(body, static_cast<const uint8_t*>(packet) + sizeof h, n);
    if (features::NetPlayer() == net::Host()) Answer(from, h, reinterpret_cast<uint8_t*>(body), n);
    else Take(h, reinterpret_cast<uint8_t*>(body), n);
}
bool features::IsMendPacket(const void* packet, int size) { return size >= 4 && *static_cast<const uint32_t*>(packet) == kMagic; }

// For a crash report: which block an address is in, as it was at the last repair.
void features::MendWhere(const char* name, uint32_t v) {
    for (const Block& b : g_now.blocks)
        if (v >= b.at && v < b.at + b.size) {
            const uint32_t at = b.place + (v - b.at) / 4;
            dslog::Write("CRASH: %s = %08X: block %u (%X bytes) +%X, own %d, kind %d, then %08X, now %08X %08X %08X", name, v, b.number, b.size, v - b.at, b.own, at < g_now.kinds.size() ? g_now.kinds[at] : -1,
                         at < g_raw.size() ? g_raw[at] : 0, reinterpret_cast<uint32_t*>(b.at)[(v - b.at) / 4], v - b.at + 0x2C < b.size ? *reinterpret_cast<uint32_t*>(v + 0x28) : 0, v + 0x24 + 0x26BC < b.at + b.size ? *reinterpret_cast<uint32_t*>(v + 0x26BC) : 0);
        }
}
// The physics' world is made first of all in a level, before NetLevelStart hears of it: its parts have to be in that memory as well. (They
// hold keys made of two bodies' numbers, 05700006: elsewhere such a number can look like an address, and was "translated" by a repair.)
bool g_early = false;                                       // done for the level that begins now
void*(__fastcall* g_makeWorld)(void*, void*, int) = nullptr;
void* __fastcall MakeWorld(void* physics, void* edx, int number) {
    if (net::Active() && !net::Alone()) features::MendPlace(true), g_early = g_place >= 0;
    return g_makeWorld(physics, edx, number);
}
void features::ApplyMend() {
    memcpy(g_karma, reinterpret_cast<void*>(kKarma), sizeof g_karma);
    if (g_karma[0] != 0x598F90 || g_karma[1] != 0x598FA0 || g_karma[2] != 0x598FF0 || g_karma[3] != 0x598FC0 || g_karma[4] != 0x599040) return;
    const uint32_t own[5] = {reinterpret_cast<uint32_t>(&Create<0>), reinterpret_cast<uint32_t>(&Create<1>), reinterpret_cast<uint32_t>(&CreateAligned),
                             reinterpret_cast<uint32_t>(&Destroy<3>), reinterpret_cast<uint32_t>(&Destroy<4>)};
    patch::Write(kKarma, own, sizeof own);
    InitializeCriticalSection(&g_placeLock);
    const bool hooked = patch::HookCall(0x4B911C, reinterpret_cast<const void*>(&GameFree), 0x568DD7) && patch::HookCall(0x4B8E3E, reinterpret_cast<const void*>(&GameRealloc), 0x5686A6) &&
                        patch::HookCall(0x4B8763, reinterpret_cast<const void*>(&NewBlockCall), 0x568946);
    if (!hooked) dslog::Write("[fail] Mend: the game's memory calls");
    g_hooked = hooked;
    g_makeWorld = reinterpret_cast<void*(__fastcall*)(void*, void*, int)>(0x4FDF70);
    for (const uint32_t at : {0x4CB4F9u, 0x4CC0B6u})
        if (!patch::HookCall(at, reinterpret_cast<const void*>(&MakeWorld), 0x4FDF70)) dslog::Write("[fail] Mend: the physics' world");
}
void features::MendPlace(bool on) {   // a level of an online game begins to load, or is over
    if (on && g_early) { g_early = false; return; }
    g_early = false, g_place = -1;
    if (!on || !g_hooked || (testenv("DS_NOPLACE") && features::ProbeTest())) return;
    for (int i = 0; i < 2; ++i)
        if (!g_places[i].Open(kPlaces[i])) return dslog::Write("Mend: the memory at %X isn't free - no putting right", kPlaces[i]);
    const int last = g_places[0].Blocks() <= g_places[1].Blocks() ? 0 : 1;   // the empty one; the same on both PCs, whatever was played before
    g_place = last;
    dslog::Write("Mend: the level's memory is place %d, %u and %u blocks left there, most %u KB", last, static_cast<unsigned>(g_places[0].Blocks()), static_cast<unsigned>(g_places[1].Blocks()), std::max(g_places[0].Most(), g_places[1].Most()) >> 10);
}
int features::MendNews() { const int news = g_news; g_news = 0; return news; }
bool features::MendHopeless() { return g_noMatches >= 3; }
void features::MendLevelStart() { g_noMatches = 0, g_news = 0, memset(g_done, 0, sizeof g_done), g_first = *reinterpret_cast<uint32_t*>(kNumber), g_now.frame = 0, g_baseBlocks.clear(); }
void features::MendBegin() {   // the level's first frames, while the two are still the same
    const double t = Ms();
    g_baseBlocks = Blocks();
    if (Tests() || (testenv("DS_BLOCKS") && features::ProbeTest()))
        if (FILE* f = fopen("blocks.txt", "w")) {
            for (int i = 0; i < 4096; ++i)
                for (auto* u = reinterpret_cast<uint8_t* const*>(kUnits)[i]; u; u = *reinterpret_cast<uint8_t**>(u + 0x74))
                    fprintf(f, "%u %X %X %.39s:%u %.39s\n", *reinterpret_cast<uint32_t*>(u + 0x6C), *reinterpret_cast<uint32_t*>(u + 4), *reinterpret_cast<uint32_t*>(u + 0xC), reinterpret_cast<char*>(u + 0x10), *reinterpret_cast<uint32_t*>(u + 0x60), reinterpret_cast<char*>(u + 0x38));
            for (const auto& [at, piece] : g_pieces) fprintf(f, "%u %X %X karma:0 -\n", piece.number, piece.size, at);
            fclose(f);
        }
    g_base.assign(g_baseBlocks.back().place + g_baseBlocks.back().size / 4 + 1, 0);
    uint32_t mark = 2166136261u;
    for (const Block& b : g_baseBlocks) memcpy(g_base.data() + b.place, reinterpret_cast<void*>(b.at), b.size / 4 * 4), mark = b.picture ? mark : Mix(mark, b.size);
    dslog::Write("Mend: %u blocks for the picture only", static_cast<unsigned>(std::count_if(g_baseBlocks.begin(), g_baseBlocks.end(), [](const Block& b) { return b.picture; })));
    dslog::Write("Mend: %u blocks (%u of the physics), %u KB, mark %08X, first %u, %.0f ms", static_cast<unsigned>(g_baseBlocks.size()), static_cast<unsigned>(g_pieces.size()), static_cast<unsigned>(g_base.size() / 256), mark, g_first, Ms() - t);
}

// The mission's own script, a DLL (Mission6.dll): where it is loaded (0 = none), and its variables.
uint32_t Script() {
    HMODULE all[400];
    DWORD n = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &n)) return 0;
    for (DWORD i = 0; i < std::min<DWORD>(n / sizeof all[0], 400); ++i) {
        char path[MAX_PATH] = "";
        GetModuleFileNameA(all[i], path, sizeof path);
        const char* name = strrchr(path, '\\');
        if (name && (!_strnicmp(name + 1, "mission", 7) || !_strnicmp(name + 1, "training", 8))) return reinterpret_cast<uint32_t>(all[i]);
    }
    return 0;
}
std::pair<uint8_t*, uint32_t> ScriptData(uint32_t module) {
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(module + reinterpret_cast<const IMAGE_DOS_HEADER*>(module)->e_lfanew);
    const auto* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        if (s[i].Characteristics & IMAGE_SCN_MEM_WRITE) return {reinterpret_cast<uint8_t*>(module + s[i].VirtualAddress), s[i].Misc.VirtualSize & ~3u};
    return {nullptr, 0};
}
#ifndef DS_DIST
// Tests (DS_SURVEY): what a running mission has made, given back and changed since its beginning: what somebody joining later needs.
void features::MendSurvey(uint32_t frame) {
    const auto now = Blocks();
    std::unordered_map<uint32_t, const Block*> base, here;
    for (const Block& b : g_baseBlocks) base[b.number] = &b;
    std::map<std::string, std::array<uint32_t, 4>> kinds;   // by source file: new, gone (game), new, gone (picture)
    uint32_t changed = 0, words = 0;
    for (const Block& b : now) {
        here[b.number] = &b;
        if (!base.count(b.number)) ++kinds[b.number >= kKarmaNumber ? "physics" : std::to_string(b.size)][b.picture ? 2 : 0];
        else if (!b.picture) {
            const Block& was = *base[b.number];
            for (uint32_t i = 0; i < b.size / 4; ++i) words += 1, changed += reinterpret_cast<const uint32_t*>(b.at)[i] != g_base[was.place + i];
        }
    }
    for (const Block& b : g_baseBlocks)
        if (!here.count(b.number)) ++kinds[b.number >= kKarmaNumber ? "physics" : std::to_string(b.size)][b.picture ? 3 : 1];
    std::string text;
    for (const auto& [name, n] : kinds) text += " " + name + ":+" + std::to_string(n[0]) + "-" + std::to_string(n[1]) + " pic+" + std::to_string(n[2]) + "-" + std::to_string(n[3]);
    dslog::Write("Survey: frame %u, %u blocks, %u of %u words differ from the beginning; blocks by size:%s", frame, static_cast<unsigned>(now.size()), changed, words, text.substr(0, 700).c_str());
    static std::vector<uint8_t> dll;
    if (const uint32_t m = Script(); m) {
        const auto [at, n] = ScriptData(m);
        if (frame == 3) dll.assign(at, at + n);
        uint32_t d = 0, inPlace = 0, inScript = 0;
        std::string where;
        for (uint32_t k = 0; k + 4 <= n && dll.size() == n; k += 4)
            if (const uint32_t v = *reinterpret_cast<const uint32_t*>(at + k); memcmp(&dll[k], at + k, 4)) {
                ++d, inPlace += v >= kPlaces[0] && v < kPlaces[1] + (96 << 20), inScript += v >= m && v < m + 0x20000;
                char t[40];
                if (where.size() < 600) snprintf(t, sizeof t, " %X:%X", k, v), where += t;
            }
        dslog::Write("Survey: the mission's script at %08X, %u of %u words changed, %u lead to the game's memory, %u to its own:%s", m, d, n / 4, inPlace, inScript, where.c_str());
    } else dslog::Write("Survey: no script");
}
#endif

// At the frame both agreed on. The host notes its state and plays on (as far as it gets without the other's keys); true = done.
bool features::Mend(uint32_t frame) {
    const double begun = Ms();
    if (features::NetPlayer() == net::Host() && g_now.frame)   // the other PCs may still be asking about the last time
        while (!AllDone() && !net::Alone() && Ms() - begun < 2000) net::Poll();
    memset(g_done, 0, sizeof g_done);
    Capture(frame);
    const double noted = Ms();
    if (features::NetPlayer() == net::Host()) {
        dslog::Write("Mend: frame %u noted, %u blocks, mark %08X, %.0f ms", frame, static_cast<unsigned>(g_now.blocks.size()), g_now.mark, noted - begun);
        Dump(frame);
        return true;
    }
    const State& s = g_now;
    const uint32_t asks = (static_cast<uint32_t>(s.groups.size()) + kPerAsk - 1) / kPerAsk;
    g_hadGroups.assign(asks, 0), g_hadPages.assign(s.groups.size(), 0), g_wantGroups.clear(), g_wantPages.clear();
    g_data.clear(), g_slot.assign(s.pages.size(), 0), g_dataHere = 0, g_noMatch = false;
    int stage = 0, rounds = 0;
    double asked = 0;
    uint32_t cursor = 0, before = 0, start = 0, sentNow = 0;
    while (!net::Alone() && !g_noMatch && Ms() - noted < 8000) {
        const uint32_t here = stage == 0 ? static_cast<uint32_t>(std::count(g_hadGroups.begin(), g_hadGroups.end(), 1))
                            : stage == 1 ? static_cast<uint32_t>(std::count(g_hadPages.begin(), g_hadPages.end(), 1)) : g_dataHere;
        const uint32_t all = stage == 0 ? asks : static_cast<uint32_t>(stage == 1 ? g_wantGroups.size() : g_wantPages.size());
        if (here >= all) {
            if (stage == 2) break;
            if (++stage == 2) {
                g_data.resize(g_wantPages.size());
                for (uint32_t i = 0; i < g_wantPages.size(); ++i) g_slot[g_wantPages[i]] = i + 1;
            }
            asked = 0, before = 0, cursor = 0, start = 0, sentNow = 0;
            continue;
        }
        const double now = Ms();
        // Asked for in lots of 64, up to 6 lots on the way at once; from the start again for what got lost.
        static double heard = 0;
        if (here != before) heard = now, before = here;
        if (stage && asked && now - std::max(heard, asked) > 60) cursor = 0, start = here, sentNow = 0;
        if (stage == 0 ? !asked || now - asked > 60 : cursor < all && (!asked || now - asked > 60 || (now - asked > 4 && sentNow < here - start + 320))) {
            asked = now, ++rounds;
            if (stage == 0) {
                for (uint32_t i = 0; i < asks; ++i)
                    if (!g_hadGroups[i]) {
                        const uint32_t n = std::min<uint32_t>(kPerAsk, static_cast<uint32_t>(s.groups.size()) - i * kPerAsk);
                        Tell(net::Host(), AskGroups, i * kPerAsk, n, &s.groups[i * kPerAsk], n * 4);
                    }
            } else {
                uint32_t list[64], n = 0;
                const auto& want = stage == 1 ? g_wantGroups : g_wantPages;
                for (; cursor < want.size() && n < 64; ++cursor)
                    if (stage == 1 ? !g_hadPages[want[cursor]] : g_data[cursor].empty()) list[n++] = want[cursor];
                sentNow += n;
                if (n) Tell(net::Host(), stage == 1 ? AskPages : AskData, 0, n, list, n * 4);
            }
        }
        net::Poll();
    }
    const bool complete = stage == 2 && g_dataHere == g_wantPages.size() && !g_noMatch && !net::Alone();
    uint32_t blocks = 0;
    const double got = Ms();
    const uint32_t changed = complete ? Apply(blocks) : 0;
    if (complete || g_noMatch) Dump(frame);
    if (complete)
        for (int i = 0; i < 3; ++i) Tell(net::Host(), Done, 0, 0, nullptr, 0);
    dslog::Write("Mend: frame %u %s: %u of %u pages differed, %u values in %u blocks put right; %.0f ms to note, %.0f to ask (%d times), %.0f to write", frame,
                 complete ? "done" : g_noMatch ? "NOT POSSIBLE, the two PCs' memory isn't laid out alike" : "FAILED, no answer", static_cast<unsigned>(g_wantPages.size()), static_cast<unsigned>(s.pages.size()),
                 changed, blocks, noted - begun, got - noted, rounds, Ms() - got);
    return complete;
}
