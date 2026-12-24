#pragma once
// Between netlink.cpp (the link while playing) and netlobby.cpp (the ONLINE CO-OP screen).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <cstdint>

namespace net {
struct Look { uint32_t v[4]; };       // a player's mouse settings: sensitivity x, y (float), invert, acceleration
extern SOCKET sock;
extern sockaddr_in peer;              // (sock is also open while the other player is reached through Steam)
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
struct Rules { uint16_t tank[2][8], trooper; uint8_t cheats, enemyZero, time, flow; };
Rules OwnRules();
void UseRules(const Rules* rules, int me = 0, bool host = false);    // null = this PC's own again
void Begin(int me, int delay, uint64_t token, const Look (&looks)[2]);
void End();
void Waiting(double ms, bool black);  // a picture while this PC waits for the other one, after ms of it (netlobby.cpp)
bool Active();                        // from Begin to End
bool Started();                       // a level has started since Begin
bool Playing();                       // a level runs in step (or on alone)
void GoAlone(const char* why, bool tell);
bool Alone();
double Ping();                        // milliseconds there and back while playing; < 0 = unknown
int Delay();
uint64_t Token();
void SendRaw(const void* p, int size);  // netmend.cpp's packets
void Poll();                          // what has come in; and a sign of life
bool IsGamePacket(const void* p, int size, uint64_t token);
void OnLobbyPacket(const void* p, int size);   // netlobby.cpp: a packet of the lobby's while playing
void SayGoodbye();                    // netlobby.cpp
extern const char* notice;            // shown for a while (netlobby.cpp draws it)
extern ULONGLONG noticeAt;            // by GetTickCount64: GetTickCount is the game's own time online and begins again with each mission
}  // namespace net
