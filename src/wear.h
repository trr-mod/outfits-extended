// Puts an outfit of a pack on Lara without taking the place of one of the game's: its model is loaded into a slot of our own,
// and takes the place of the outfit she has only while she is drawn. The game's choice, and what it saves, stay as they are.
#pragma once
#include "../sdk/trml.hpp"
#include "packs.h"

namespace wear {

enum Hands { AS_GAME = 0, GLOVES = 1, BARE = 2 };
enum Result { NOTHING, WORN, BAD_FILE, NO_ROOM };            // of the last outfit asked for

bool install(trml::Mod& mod, const packs::Library* library);
// Which the modded outfit is, an index of library->outfits, -1 = none; and whether she wears it or the game's. From the next tick
// on, or settle(), or the next level.
void choose(int outfit);
void put_on(bool on);
int chosen();
bool is_on();
void settle();                                               // on the game's thread: now, if a level is being played
void hands(int kind);
void tick();                                                 // on the game's thread, before Lara moves
Result result();

}  // namespace wear
