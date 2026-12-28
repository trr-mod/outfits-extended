// The outfits in the folders of mods\outfits, as they are on disk. A pack is a folder with models (OUTFIT_....TRM) and textures
// (<number>.DDS), laid out as the player likes, also as mods that replace the game's files are: 1\ITEM, 1\TEX...
//
// Two packs may have a texture of the same number, and the game has one too. So each texture of a pack gets a number of its
// own (VIRTUAL and up, which no file of the games has), and a model is given to the game with those in it.
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace packs {

namespace fs = std::filesystem;
constexpr int VIRTUAL = 0x7000, VIRTUAL_END = 0x8000;   // (the game's loader reads the numbers as signed)

struct Pack {
    std::wstring name;                       // the folder, without what download sites add to it
    std::map<int, int> textures;             // number -> number of our own
    std::map<std::string, fs::path> parts;   // HAND_..., HOLSTER_..., HEAD_...: Lara's other models, worn with its outfits
};
struct Outfit {
    int pack;                                // -1: it is the game's own
    fs::path file;
    std::string key;                         // what is remembered of the choice: pack folder/file name
    std::string label;                       // UTF-8
    int game = 0;                            // the game's number of its own; 0: of a pack
};
struct Library {
    std::vector<Pack> packs;
    std::vector<Outfit> outfits;             // those of the packs; after them the game's own, from its number 1 on, if they were added
    int modded = 0;                          // how many are of packs
    fs::path items;                          // the folder of the game's models
    std::vector<fs::path> textures;          // the file of VIRTUAL + i
    std::vector<std::string> notes;          // what was left out or mended, and why
    int find(const std::string& key) const { // which outfit it is; -1: it is not there
        for (size_t i = 0; i < outfits.size(); ++i)
            if (outfits[i].key == key) return static_cast<int>(i);
        return -1;
    }
    int of_game(int number) const { return modded + number - 1; }
};

// Reads the packs in `folders`. `game`: 1, 2, 3, for packs that have a folder for each. `items`: the ITEM folder with the game's
// own outfits, for packs that only have textures.
Library scan(const std::vector<fs::path>& folders, int game, const fs::path& items);

bool is_part(const std::string& name);       // is this one of Lara's own models, which a pack may have its own of?

std::vector<uint8_t> read(const fs::path&);  // empty if it cannot be
// Checks a model all through (the game's loader checks nothing), mends what can be, and puts the pack's textures in: `ids` gets the
// numbers it uses. Null if it is good, else what is wrong with it.
const char* prepare(std::vector<uint8_t>& trm, const std::map<int, int>& textures, std::vector<uint16_t>* ids);
const char* check_texture(const fs::path&);  // null if the game can load it

std::wstring clean_name(std::wstring folder);           // "Home Outfit 1159 1 2026-12-19T12-51Z oYQB3" -> "Home Outfit"
std::string nice_name(const std::string& file);         // "OUTFIT_TRU_JUNGLE_SHORTS" -> "TRU Jungle Shorts"
std::string utf8(const std::wstring&);

}  // namespace packs
