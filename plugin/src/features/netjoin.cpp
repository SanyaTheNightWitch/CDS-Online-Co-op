// Joining a game that is already running. The host keeps a tape of the level: how it began (Head) and then, frame by frame, what every player
// did. A latecomer gets the tape in pieces, starts the same level and plays it again as fast as his PC can (netlink.cpp: CatchUp), unseen and
// unheard, until he is where the others are; from an agreed frame on his own keys count and he takes over one of the squad (TakeSeat).
//
// Here: the tape, its way over the line, and what a level begins with. He asks (Ask: which piece is the first he misses, and which of the next 64 he has)
// some 60 times a second and gets a few pieces each time, so lost ones are asked for again and nothing is resent for nothing.
#include "features/netlink.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

#include "core/log.h"
#include "features/features.h"
#include "features/steam.h"

namespace {
constexpr uint32_t kAskMagic = 0x34414A44, kPieceMagic = 0x34504A44, kCampaign = 0x60EDC0;
constexpr int kPiece = 1000, kWindow = 64, kAtOnce = 5, kPage = 1 << 16;
constexpr uint32_t kObjectives = 0x12E4;   // of the campaign's data: a pointer to the level's list, not for another PC
#pragma pack(push, 1)
struct Ask {
    uint32_t magic;
    uint64_t token, guest;
    uint8_t epoch;             // the level whose tape he has begun; 0 = none yet
    uint32_t first;            // the first piece he doesn't have whole, and how much of it is there
    uint16_t part;
    uint64_t have;             // of the ones after it
    uint32_t frame;            // so far he has played
};
struct Piece {
    uint32_t magic;
    uint64_t token;
    uint8_t epoch;             // 0 = no level runs now
    uint32_t index, total, frames;   // bytes and frames on the tape by now
    uint16_t size;
    uint8_t data[kPiece];
};
#pragma pack(pop)
constexpr int kPieceHead = offsetof(Piece, data);
double Ms() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return t.QuadPart * 1000.0 / f.QuadPart;
}

// ---- the host's ----
std::vector<std::unique_ptr<uint8_t[]>> g_pages;   // (pages: a long tape is never moved in memory)
uint32_t g_size = 0, g_frames = 0;
uint8_t g_epoch = 0;
struct Comer {                         // who is catching up, by his seat
    double heard = 0, sent[kWindow] = {};
    uint32_t base = 0, frame = 0;
    bool told = false;
} g_comers[net::kMaxPlayers];
void Append(const void* p, uint32_t n) {
    const auto* from = static_cast<const uint8_t*>(p);
    while (n) {
        const uint32_t at = g_size % kPage, now = std::min<uint32_t>(n, kPage - at);
        if (!at && g_size / kPage == g_pages.size()) g_pages.push_back(std::make_unique<uint8_t[]>(kPage));
        memcpy(g_pages[g_size / kPage].get() + at, from, now);
        g_size += now, from += now, n -= now;
    }
}
void Copy(uint32_t at, uint8_t* to, uint32_t n) {
    for (; n; --n, ++at) *to++ = g_pages[at / kPage][at % kPage];
}
void Answer(const Ask& a, int seat, const sockaddr_in& to) {
    Comer& c = g_comers[seat];
    const double now = Ms();
    c.heard = now;
    Piece p{};
    p.magic = kPieceMagic, p.token = net::Token(), p.epoch = g_epoch, p.total = g_size, p.frames = g_frames;
    int sent = 0;
    if (g_epoch && (a.epoch == g_epoch || !a.epoch)) {
        c.frame = a.frame;
        if (a.first != c.base) {       // the window moves on
            const uint32_t by = a.first - c.base;
            for (uint32_t i = 0; i < kWindow; ++i) c.sent[i] = by < kWindow && i + by < kWindow ? c.sent[i + by] : 0;
            c.base = a.first;
        }
        for (uint32_t i = 0; i < kWindow && sent < kAtOnce; ++i) {
            const uint32_t from = (a.first + i) * kPiece;
            if (a.first > g_size / kPiece || from >= g_size) break;
            const uint32_t size = std::min<uint32_t>(kPiece, g_size - from);
            if ((i ? a.have >> (i - 1) & 1 : a.part >= size) || (c.sent[i] && now - c.sent[i] < (size < kPiece ? 30 : 120))) continue;
            p.index = a.first + i, p.size = static_cast<uint16_t>(size), Copy(from, p.data, size);
            net::PutTo(to, &p, kPieceHead + static_cast<int>(size));
            c.sent[i] = now, ++sent;
        }
        if (!net::Linked(seat) && a.epoch && a.frame + 90 > g_frames && a.frame > 60) net::Admit(seat);
    }
    if (!sent) p.index = ~0u, net::PutTo(to, &p, kPieceHead);   // (a sign of life, and where the tape ends)
}

// ---- the latecomer's ----
std::vector<uint8_t> g_got;
std::vector<uint16_t> g_parts;         // how much of each piece is here
uint32_t g_whole = 0, g_read = 0;      // pieces from the beginning; bytes used up
uint32_t g_hostFrames = 0, g_total = 0;
uint64_t g_guest = 0, g_token = 0;
uint8_t g_wanted = 0;                  // the level's number
bool g_pulling = false, g_other = false, g_nothing = false;
double g_askedAt = 0, g_heardAt = 0;
sockaddr_in g_host{};
uint32_t Here() { return g_whole * kPiece + (g_whole < g_parts.size() ? g_parts[g_whole] : 0); }
void Take(const Piece& p) {
    if (p.epoch && g_wanted && p.epoch != g_wanted) {
        // Serial arithmetic: a delayed piece from before the current level is harmless.
        if (static_cast<uint8_t>(p.epoch - g_wanted) < 128) g_other = true;
        return;
    }
    g_heardAt = Ms(), g_hostFrames = p.frames, g_total = p.total;
    g_nothing = !p.epoch;
    if (!p.epoch) return;
    if (!g_wanted) g_wanted = p.epoch;
    if (p.index == ~0u || !p.size || p.size > kPiece || p.index < g_whole || p.index >= g_whole + kWindow) return;
    if (g_parts.size() <= p.index) g_parts.resize(p.index + 1), g_got.resize((p.index + 1) * static_cast<size_t>(kPiece));
    if (p.size <= g_parts[p.index]) return;
    memcpy(g_got.data() + p.index * static_cast<size_t>(kPiece), p.data, p.size), g_parts[p.index] = p.size;
    while (g_whole < g_parts.size() && g_parts[g_whole] == kPiece) ++g_whole;
}
}  // namespace

// ---- the host: recording ----
void net::TapeStart(const Head& head) {
    TapeStop();
    g_epoch = head.epoch;
    Append(&head, sizeof head);
    for (Comer& c : g_comers) {
        const double heard = c.heard;
        c = Comer{}, c.heard = heard;
    }
}
void net::TapeStop() { g_pages.clear(), g_size = g_frames = 0, g_epoch = 0; }
bool net::TapeRuns() { return g_epoch != 0; }
void net::TapeAdd(const void* p, int size) {
    if (!g_epoch) return;
    const uint16_t n = static_cast<uint16_t>(size);
    Append(&n, sizeof n), Append(p, size), ++g_frames;
    if (g_frames % 3600 == 0) dslog::Write("Tape: %u frames, %u KB", g_frames, g_size / 1024);
}
double net::ComerSilence(int seat) { return Ms() - g_comers[seat].heard; }
void net::ComerHere(int seat) { g_comers[seat] = Comer{}, g_comers[seat].heard = Ms(); }

bool net::OnTapePacket(const void* data, int size, const sockaddr_in& from) {
    uint32_t magic = 0;
    if (size < 4) return false;
    memcpy(&magic, data, 4);
    if (magic == kAskMagic) {
        Ask a;
        if (size != sizeof a) return true;
        memcpy(&a, data, sizeof a);
        if (a.token != Token() || !Hosting()) return true;
        if (const int seat = SeatOf(a.guest, from); seat > 0) Answer(a, seat, from);
        return true;
    }
    if (magic != kPieceMagic) return false;
    static Piece p;
    if (!g_pulling || size < kPieceHead || size > static_cast<int>(sizeof p) || from.sin_addr.s_addr != g_host.sin_addr.s_addr || from.sin_port != g_host.sin_port) return true;
    memcpy(&p, data, size);
    if (p.token == g_token && (p.index == ~0u || size == kPieceHead + p.size)) Take(p);
    return true;
}

// ---- the latecomer: fetching and reading ----
void net::TapeFetch(uint64_t token, uint64_t guest, const sockaddr_in& host) {
    if (g_pulling && g_token == token && g_guest == guest) return;
    TapeDone();
    g_pulling = true, g_token = token, g_guest = guest, g_host = host, g_heardAt = Ms();
    dslog::Write("Join: fetching what has been so far");
}
void net::TapeDone() {
    g_pulling = g_other = g_nothing = false, g_wanted = 0, g_whole = g_read = g_hostFrames = g_total = 0, g_askedAt = 0;
    std::vector<uint8_t>().swap(g_got), std::vector<uint16_t>().swap(g_parts);
}
void net::TapePull(uint32_t frame) {
    if (!g_pulling || Ms() - g_askedAt < 12) return;
    g_askedAt = Ms();
    Ask a{};
    a.magic = kAskMagic, a.token = g_token, a.guest = g_guest, a.epoch = g_wanted, a.first = g_whole, a.frame = frame;
    a.part = g_whole < g_parts.size() ? g_parts[g_whole] : 0;
    for (uint32_t i = 1; i < kWindow; ++i)
        if (g_whole + i < g_parts.size() && g_parts[g_whole + i] == kPiece) a.have |= 1ull << (i - 1);
    PutTo(g_host, &a, sizeof a);
}
const net::Head* net::TapeHead() {
    static Head head;
    if (!g_pulling || Here() < sizeof head) return nullptr;
    memcpy(&head, g_got.data(), sizeof head);
    return &head;
}
const uint8_t* net::TapeNext(int& size) {
    if (!g_pulling) return nullptr;
    if (!g_read) g_read = sizeof(Head);
    uint16_t n = 0;
    if (Here() < g_read + sizeof n) return nullptr;
    memcpy(&n, g_got.data() + g_read, sizeof n);
    if (Here() < g_read + sizeof n + n) return nullptr;
    const uint8_t* p = g_got.data() + g_read + sizeof n;
    g_read += sizeof n + n, size = n;
    return p;
}
double net::TapeSilence() { return Ms() - g_heardAt; }
bool net::TapeOver() { return g_other || g_nothing; }
uint32_t net::TapeFrames() { return g_hostFrames; }
uint32_t net::TapeHave() { return Here() / 1024; }

// ---- what a level begins with ----
// Noted and put back at the same moment: as the level is about to be set up. The missions before it are in the campaign's data (who is alive,
// what they carry, their experience, the medals), a few of the game's own switches, and what our own code carries from one mission to the next.
void net::HeadNow(Head& h, const char* level) {
    strncpy_s(h.level, level, _TRUNCATE);
    h.fromList = *reinterpret_cast<const int*>(0x60EE14), h.next = *reinterpret_cast<const int*>(0x60EE3C), h.loaded = *reinterpret_cast<const int*>(0x606424);
    h.rules = OwnRules();
    features::LevelCarryNow(h.carry);
    if (const auto* campaign = *reinterpret_cast<const uint8_t* const*>(kCampaign)) memcpy(h.campaign, campaign, sizeof h.campaign);
    memset(h.campaign + kObjectives, 0, 4);
}
void net::HeadBack(const Head& h) {
    *reinterpret_cast<int*>(0x60EE14) = h.fromList, *reinterpret_cast<int*>(0x60EE3C) = h.next, *reinterpret_cast<int*>(0x606424) = h.loaded;
    features::LevelCarryBack(h.carry);
    auto* campaign = *reinterpret_cast<uint8_t**>(kCampaign);
    if (!campaign) return;
    int differs = 0;
    for (uint32_t i = 0; i < sizeof h.campaign; ++i) differs += (i < kObjectives || i >= kObjectives + 4) && campaign[i] != h.campaign[i];
    memcpy(campaign, h.campaign, kObjectives), memcpy(campaign + kObjectives + 4, h.campaign + kObjectives + 4, sizeof h.campaign - kObjectives - 4);
    dslog::Write("Join: the level begins as it did for the host (%d bytes of the campaign's were others)", differs);
}
