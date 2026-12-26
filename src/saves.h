// Which outfit goes with which game. The game keeps its own outfits in its saves; one of ours is kept here, in a file of the mod's
// own, by the save's number and by the level's clock in it. The game's saves are never opened, nor changed: under one of ours she
// has the outfit the level gives her, and that is what the game saves. So a saved game is good without the mod too. The same with one
// of the game's that the player does not have yet: the game would not have saved it.
#pragma once
#include <filesystem>

#include "../sdk/trml.hpp"
#include "packs.h"

namespace saves {

// changed: the game that goes on now has another outfit: library->outfits[outfit] over the game's if on, else the game's. (Also tell menus.h.)
// False if another mod is in the way: then only always(true) is of use.
bool install(trml::Mod& mod, const packs::Library* library, const std::filesystem::path& file, void (*changed)(int outfit, bool on));
void always(bool on);          // what the player chose is worn whatever game goes on, and is not kept with the saves
void tick();                   // on the game's thread, before Lara moves

// The game's outfit the player chose, 0 = none: she has the one of the save, or of the level. Only always() makes use of it.
int own();
void own(int outfit);
void own_now();                // it is the one she has now; none, if that is only what the level gives her
void chosen_in_list();         // the player chose in the game's list, one of ours or of the game's...
void chosen_in_menu();         // ...or one of ours elsewhere...
void pick(int number);         // ...or one of the game's there, also one that the game would not let her have yet: from the next tick on
int picked();                  // that one, until then; 0 = none
int game_outfit();             // the one she has of the game's, or will have as she plays: under ours, if she wears one

}  // namespace saves
