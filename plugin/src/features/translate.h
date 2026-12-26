// The mod's own texts in the game's language (translate.cpp). English is the source: the code keeps its English texts, and
// what is about to be drawn goes through Tr().
#pragma once
#include <string>
namespace lang {
const char* Tr(const char* english);   // stays valid for a good while (thousands of other texts); the text itself if it has no translation
bool On();                             // another language than English
const char* Fill(const char* text);       // a text of the game: its Polish left some in English
std::wstring Wide(const char* english);   // the same for a Windows control, with the Polish letters the game's font lacks
}
