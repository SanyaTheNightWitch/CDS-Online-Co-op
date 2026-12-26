// The menu of the co-op pause (pausemenu.cpp): both games stand still, each player has only their own menu.
#pragma once
namespace pausemenu {
void Begin(int page);        // 0 = the other player paused: nothing open here; 1 = the menu; 2 = the objectives
bool Round(bool otherOpen);  // reads this PC's keys, mouse and pads and draws one picture; is this player's menu open?
void Watch();                // only the picture: the other player's menu is open
bool Shown();                // a picture of it just now
void NoAnswer(bool silent);   // nothing comes from the other PC: the menu says so
bool Released();             // the keys that closed it have been let go
bool Left();                 // "leave the co-op game" was chosen (once)
}  // namespace pausemenu
