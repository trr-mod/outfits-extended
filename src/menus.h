// The modded outfits in the game's own lists, the one it has where outfits are changed and that of photo mode, one after the other
// after the last of the game's. For the game they are all one outfit, number tomb::OUTFITS. That number never stays anywhere: when
// it is chosen the game keeps the outfit it had, and wear.h puts ours over it.
#pragma once
#include <string>
#include <vector>

#include "../sdk/trml.hpp"

namespace menus {

// An outfit that the player does not have yet, worn over the game's (wear.h), is not one of ours for them: the lists have it, but for them
// she does not wear it. So they are told of it only while they open, and in photo mode, where the game puts it on her itself.

// labels: what ours are called; all numbers of outfits here are those of wear.h, first ours, then the game's. changed: the player chose one
// of ours there, or one of the game's (on is false then). lasting: in the list where outfits are changed; not in photo mode, or as it closes
// and she has again what she had before. False if the game is not as expected: its lists are left as they are.
bool install(trml::Mod& mod, const std::vector<std::string>& labels, void (*changed)(int outfit, bool on, bool lasting));
void offer(bool);                            // ours are to be in the lists, or only the game's own
void choose(int outfit);                     // which one was chosen elsewhere...
void set(bool on);                           // ...or whether she wears it. Both also tell wear.h
void pick(int number);                       // the player chose one of the game's elsewhere, by its number: photo mode is to show it
void tick();                                 // on the game's thread, before Lara moves

std::string short_name(const std::string& utf8);     // what has room in a list: cut in the middle, as those of a pack often differ only at the end

}  // namespace menus
