#pragma once
// The mouse in menus (click.cpp): clicks on the "<" and ">" beside a value, and the pointer where the game shows none.
namespace click {
int X();
int Y();                                   // the pointer, in the picture's pixels
bool Pressed();                            // the left button went down
bool In(float x, float y, float w, float h);
// A text with "<" and / or ">" is drawn here (x left, y the letters' lower edge): clicks on them count from the next frame on.
void Note(void* font, const char* text, int x, int y, int id = 0);
int Arrow(int* id = nullptr, const char** text = nullptr);   // -1 / +1: "<" / ">" has just been clicked; 0 = neither. text: how that text begins
void Poll();                               // reads the mouse while the game itself stands still
void DrawPointer(float x = 0, float y = 0, float w = 1e6f, float h = 1e6f);   // right now, over everything, kept inside this
void NextFrame();
void Apply();
}  // namespace click
