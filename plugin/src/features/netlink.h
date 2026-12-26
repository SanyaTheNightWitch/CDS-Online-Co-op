#pragma once
// Between netlink.cpp (the link while playing) and netlobby.cpp (the ONLINE CO-OP screen).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <cstdint>
#include <string>

#include "features/features.h"

namespace net {
constexpr int kMaxPlayers = 4, kNameText = 17;
struct Look { uint32_t v[4]; };       // a player's mouse settings: sensitivity x, y (float), invert, acceleration
extern SOCKET sock;
extern sockaddr_in peer;              // the lobby's: the host, for who joins (sock is also open while others are reached through Steam)
bool OpenSocket(int port, bool thisPcOnly);   // port 0 = any
void CloseSocket();                   // and the Steam lobby
// A packet to or from an address, or a Steam account (steam.h). Get: < 0 = nothing (WSAGetLastError).
void Put(const sockaddr_in& to, const void* p, int size);
int Get(void* p, int size, sockaddr_in& from);
void Idle(int ms);                    // until something may have come in
void SetLine(int roundTrip);          // milliseconds, for tests on one PC
void Pump();                          // window messages, while something waits
Look OwnLook();
Look Choice();                        // this PC's player's, also while a session runs; Choose: from now on
void Choose(const Look& look);
// What the host has set and the game runs by: the same on both PCs for the session (netsame.cpp).
struct Rules { uint16_t tank[kMaxPlayers][8], trooper; uint8_t cheats, enemyZero, time, flow; };
Rules OwnRules();
void UseRules(const Rules* rules, int me = 0, bool host = false);    // null = this PC's own again
// Who plays with whom. A star: everybody talks to the host alone (at[host]), who passes all inputs on (at[] of each guest).
struct Session {
    int players, me, host, delay;     // numbers from 0; the host is player 1
    uint8_t owner[4];                 // whose soldier is Bradley, Foley, Connors, Jones: the host's choice
    uint64_t token;
    Look looks[kMaxPlayers];
    char names[kMaxPlayers][kNameText];   // "" = none; never for the log
    uint8_t here;                     // who is there, a bit each: the other seats are free
    bool open;                        // the host's: they may be taken later (netjoin.cpp)
    uint8_t epoch;                    // a latecomer's: the level that runs is this session's number ...; else 0
    sockaddr_in at[kMaxPlayers];
};
void Begin(const Session& session);
std::string NameOf(int player);       // "PLAYER 3" if there is none
void End();
void Waiting(double ms, bool black);  // a picture while this PC waits for the other one, after ms of it (netlobby.cpp)
bool Active();                        // from Begin to End
bool Started();                       // a level has started since Begin
bool Playing();                       // a level runs in step (or on alone)
void GoAlone(const char* why, bool tell);
bool Alone();
double Ping();                        // milliseconds there and back while playing (the host: the longest line); < 0 = unknown
bool Hosting();                       // this PC is the middle of the star
int Delay();
uint64_t Token();
void SendRaw(int to, const void* p, int size);  // netmend.cpp's packets, to this player's PC
void PutTo(const sockaddr_in& to, const void* p, int size);   // the same to an address (tests imitate a bad line)
bool Linked(int player);              // there is a line to his PC
int Host();
void Poll();                          // what has come in; and a sign of life
bool IsGamePacket(const void* p, int size, uint64_t token);
void OnLobbyPacket(const void* p, int size);   // netlobby.cpp: a packet of the lobby's while playing
void SayGoodbye();                    // netlobby.cpp
void SayGoodbye(int player);
void LinkLost(int player, const char* why);   // the others play on without him; with nobody else: everybody alone
int Lines();                          // to how many PCs (a guest: only the host's)
// netjoin.cpp: joining a game that is already running
struct Head {                         // what a level begins with
    char level[64];
    uint8_t epoch, players, owner[4], delay;
    Look looks[kMaxPlayers];
    Rules rules;
    int32_t fromList, next, loaded;   // the game's own switches
    features::LevelCarry carry;
    uint8_t campaign[0x13D4];
};
void HeadNow(Head& h, const char* level);
void HeadBack(const Head& h);
void TapeStart(const Head& head);     // the host's: a level begins; then each frame
void TapeStop();
bool TapeRuns();
void TapeAdd(const void* p, int size);
double ComerSilence(int seat);        // since a latecomer was last heard, ms
void ComerHere(int seat);
bool OnTapePacket(const void* p, int size, const sockaddr_in& from);   // true = it was one
void TapeFetch(uint64_t token, uint64_t guest, const sockaddr_in& host);   // the latecomer's
void TapePull(uint32_t frame);        // asks for more, now and then; frame: so far he has played
const Head* TapeHead();               // null: not here yet; so is the next frame
const uint8_t* TapeNext(int& size);
double TapeSilence();
bool TapeOver();                      // the host is in another level by now, or in none
uint32_t TapeFrames(), TapeHave();    // how many frames the host has; KB here
void TapeDone();
void Admit(int seat);                 // netlink.cpp: he has nearly caught up
bool OpenGame();                      // the host's: free seats may be taken
void SetName(int player, const char* name);
bool Occupied(int seat);              // somebody plays there
bool CatchingUp();
int SeatOf(uint64_t guest, const sockaddr_in& from);    // netlobby.cpp: of a latecomer who may come in; 0 = nobody
void OnStranger(const void* p, int size, const sockaddr_in& from);   // the lobby's packets from somebody who isn't in the game
void SeatFree(int player);
void Sweep();                         // latecomers who are heard no more
bool ComerAt(int seat, sockaddr_in& at);
void Joining(uint32_t frame, uint32_t of);   // a picture while the game so far is replayed
void ToMenu(const char* why, bool again);   // back to the main menu; again: and from there to the same host once more
extern const char* notice;            // shown for a while (netlobby.cpp draws it)
extern ULONGLONG noticeAt;            // by GetTickCount64: GetTickCount is the game's own time online and begins again with each mission
}  // namespace net
