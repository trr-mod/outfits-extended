// One more outfit in the game's own lists, the one it has where outfits are changed and that of photo mode: the modded one. It is
// number tomb::OUTFITS there, after the last of the game's. That number never stays anywhere: when it is chosen the game keeps
// the outfit it had, which is what it saves, and wear.h puts ours over it. So a saved game is good without the mod too.
#pragma once
#include <string>

#include "../sdk/trml.hpp"

namespace menus {

// changed: the player chose the modded outfit or one of the game's there. lasting: not only until photo mode closes.
// False if the game is not as expected: its lists are left as they are.
bool install(trml::Mod& mod, void (*changed)(bool on, bool lasting));
void name(const std::string& utf8);          // what it is called there
void set(bool on);                           // the player chose it elsewhere
void tick();                                 // on the game's thread, before Lara moves

std::string short_name(const std::string& utf8);     // cut to what has room in a list

}  // namespace menus
