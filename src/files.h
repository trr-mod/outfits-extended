// Files of our own under names the game asks for: ITEM\TRMLOUT.TRM, a model from memory, and TEX\<number>.DDS for the numbers
// given to the packs' textures. The game's DLL and the exe open files with CreateFileW, which each finds in its table of
// imports; that entry leads here, and on to where it led before for any other file. Nothing on disk is changed.
#pragma once
#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace files {

inline constexpr char NAME[] = "TRMLOUT";                    // as a model's name
// ours(): is this game the one that runs? (The exe is the same for the three, and each has its own numbers.)
bool install(HMODULE game, const std::vector<std::filesystem::path>* textures, int first, bool (*ours)());
void offer(const std::vector<uint8_t>* model);               // what TRMLOUT.TRM is now; null = it is not there

}  // namespace files
