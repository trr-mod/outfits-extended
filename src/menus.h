// The modded outfits in the game's own lists, the one it has where outfits are changed and that of photo mode, one after the other
// after the last of the game's. For the game they are all one outfit, number tomb::OUTFITS. That number never stays anywhere: when
// it is chosen the game keeps the outfit it had, and wear.h puts ours over it.
#pragma once
#include <string>
#include <vector>

#include "../sdk/trml.hpp"

namespace menus {

// labels: what ours are called, at least one. changed: the player chose one of ours there, or one of the game's (on is false then).
// lasting: in the list where outfits are changed; not in photo mode, or as it closes and she has again what she had before. False if
// the game is not as expected: its lists are left as they are.
bool install(trml::Mod& mod, const std::vector<std::string>& labels, void (*changed)(int outfit, bool on, bool lasting));
void choose(int outfit);                     // the player chose which of ours elsewhere...
void set(bool on);                           // ...or whether she wears it. Both also tell wear.h
void tick();                                 // on the game's thread, before Lara moves

std::string short_name(const std::string& utf8);     // what has room in a list: cut in the middle, as those of a pack often differ only at the end

}  // namespace menus
