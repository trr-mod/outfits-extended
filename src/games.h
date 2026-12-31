// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded) and the layout of Lara's remastered
// models. For Steam build 25209630 and GOG build 60089001912254513: the loader starts no mod with any other. TR1's outfit slots,
// texture list and the exe's callbacks are described in Tomb Raider Remastered Remastered (src/game_tr1.h, lara_hd.cpp; linerec,
// MIT); the rest, and TR2 and TR3, were found by comparing the DLLs, which are built from much the same code.
// GOG's game is the same code built into other files: the structures are the same, the addresses are not, and a few functions
// begin with other instructions. Its addresses were found by comparing its DLLs with Steam's, function by function, and checked
// against the names in the PDB files it comes with.
#pragma once
#include <cstdint>

#include "../sdk/trml.h"

namespace tomb {

// A model of Lara's (an outfit, a pair of hands, a holster, a head): its name, a file ITEM\<name>.TRM, and what was made of it.
struct Slot {
    const char* name;
    uint64_t unused;
    void* mesh;                    // 0 = not loaded
    uint8_t rest[0x48];            // counts and pointers into the game's memory for models; for us only to be copied
    uint8_t dlc;                   // 1 = the _HD.TRM of a challenge outfit, drawn with textures of its own
    uint8_t pad[7];
};
static_assert(sizeof(Slot) == 0x68);

constexpr int OUTFITS = 45, FIRST_DLC = 15;   // 0 is her hair, 1-14 the outfits of the games, then those of the challenges
constexpr int CLASSIC = 1, VEGAS = 14;        // with gloves; with bare hands. Both with holsters.
constexpr uint64_t BARE_HANDS = 0x1F8FFC084;  // the outfits that have them, a bit each: from the code that draws her
constexpr int MAX_TEXTURES = 0x17F;           // in a level's list; the exe loads no more

// The exe's table of callbacks and shared fields.
constexpr uint32_t IFACE_LEVEL_OUTFIT = 0x0C; // int32: the outfit this level gives her
constexpr uint32_t IFACE_GET_GAME = 0x18;     // int (): 0 = TR1..., whose folder the files are read from
constexpr uint32_t IFACE_SET_GAME = 0x20;     // void (int)
constexpr uint32_t IFACE_FREE_MESH = 0x188;   // void (void* mesh)
constexpr uint32_t IFACE_LOAD_TEX = 0x248;    // void (const char*, uint16* list, uint16 first, uint16 count): TEX\<id>.DDS each
constexpr uint32_t IFACE_OUTFIT   = 0x348;    // int32: the one she wears; it is saved with the game
constexpr uint32_t IFACE_DLC      = 0xAE4;    // int32: 1 while a challenge outfit is loaded
constexpr uint32_t IFACE_PHOTO    = 0x374;    // int32: photo mode is open
constexpr uint32_t IFACE_NEXT_SAVE = 0x7FC;   // int32[3], by game: the number the next save gets
constexpr uint32_t IFACE_PLUS     = 0x9D8;    // int32[3], by game: New Game+ is there, and with it her outfits can be changed
constexpr uint32_t IFACE_PREFERRED = 0xA90;   // uint8: the outfit the player chose, for the next levels; 0 = none
constexpr uint32_t IFACE_OWNED    = 0xA9C;    // uint32: which challenge outfits the player has, from bit 0 = FIRST_DLC

struct Text {                  // one on the screen
    uint32_t flags;            // 1 = in use
    uint8_t  rest[0x44];
    char*    string;           // UTF-8
};
static_assert(sizeof(Text) == 0x50);

// The rows of photo mode's list: 5 for each of its pages, 7 int32 each. Lara's outfit is the third of the second.
constexpr uint32_t PHOTO_OUTFIT_ROW = 7 * 28, ROW_LABEL = 0, ROW_VALUE = 12, ROW_MAX = 24;       // the value is the outfit's number - 1
constexpr int32_t KEY_LEFT = 0x8000, KEY_RIGHT = 0x10000;     // in the keys of a frame
constexpr uint32_t RANK_TEXT = -0x68u;        // from our_text: char*, that of the first rank, which 45 would have
constexpr uint32_t PHOTO_OUTFIT_TEXT = 0x50;  // of photo_texts: the text of its value
constexpr uint32_t FIRST_FAMILY = -0x50u;     // from our_text: char*, the first of the challenges' outfits, each with three ranks
constexpr uint32_t FIRST_TEXT = -0x878u;      // from our_text: char*, text 0

constexpr uint32_t SAVE_NUMBER = 0x08;        // of save_data: int32
constexpr int      A_SAVE = 0;                // what store and load are for; 1 = a demo

struct Game {
    uint32_t build;                // TRML_BUILD_...: whose game this is
    uint32_t bit;                  // TRML_GAME_TR1...
    int      number;               // its folder
    uint32_t iface;                // the exe's table
    uint32_t load_slot;            // void (Slot*): loads the model its name says; adds its textures to the level's list
    uint32_t draw_lara;            // int64 (ITEM*): draws her, all her models
    uint32_t outfits;              // Slot[OUTFITS]
    uint32_t tex_ids;              // uint16[0x180]: the level's list of remastered textures
    uint32_t tex_count;            // uint16
    uint32_t pool_next;            // uint8*: where the game's memory for models goes on
    uint32_t pool_left;            // int32
    uint32_t pool_used;            // int32
    // The game's lists of outfits (menus.cpp).
    uint32_t set_outfit;           // void (): loads the outfit at IFACE_OUTFIT, if it is not
    uint32_t wardrobe;             // the page where outfits are changed, a frame of it
    uint32_t wardrobe_cmp, wardrobe_mov;   // in it: cmp eax, 44 and mov eax, 44, the last one
    uint32_t wardrobe_index;       // int32: the one shown
    uint32_t wardrobe_open;        // not 0 = its texts are there
    uint32_t wardrobe_text;        // Text*: the outfit's name
    uint32_t wardrobe_keys;        // int32: the keys pressed in this frame
    uint32_t photo_frame, photo_exit, photo_ui;    // photo mode: a frame of it; the end; its list is drawn
    uint32_t photo_apply;          // void (): makes the scene as the list says; the only one that reads the outfit's value there
    uint32_t photo_rows, photo_defaults;   // the list, and what it is set back to
    uint32_t photo_texts;          // Text*[] (for the tests)
    uint32_t our_text;             // char*: what the name of outfit 45 starts with: "<this> (<text of its rank>)", as the challenges'
    uint32_t name_texts;           // int32[14]: which texts are the names of outfits 1-14
    // The saved games (saves.cpp).
    uint32_t store, load;          // void (int what): puts all there is to save into save_data, right before it is saved; puts it back
    uint32_t save_data;            // what is saved
    uint32_t level_timer;          // in it, int32: ticks played in the level
    // The game's outfits that the player does not have yet (wear.cpp).
    uint32_t dlc_loaded;           // int32: the challenge outfit whose textures are loaded, there is room for those of one; -1 = none
    uint32_t hair;                 // void (int): moves her ponytail, that not all outfits have in the same place
};
inline constexpr Game GAMES[] = {
    {TRML_BUILD_STEAM, TRML_GAME_TR1, 1, 0x420D70, 0x096040, 0x06E7C0, 0x3E7AA0, 0x314340, 0x2E1044, 0x37D048, 0x3E9F0C, 0x3C7900,
     0x076040, 0x0A0260, 0x0A0B56, 0x0A0B7B, 0x1C0224, 0x1368C8, 0x136880, 0x420380,
     0x07B120, 0x07ADA0, 0x079520, 0x07C000, 0x11EDC0, 0x11EEE0, 0x127D60, 0x2C55F8, 0x0CF060, 0x03C3C0, 0x03CD30, 0x4F45C0, 0x4F4BD0,
     0x11EDA0, 0x0568D0},
    {TRML_BUILD_STEAM, TRML_GAME_TR2, 2, 0x434EB0, 0x0D1830, 0x09F9A0, 0x427F00, 0x352460, 0x31F164, 0x3B8560, 0x42A36C, 0x402E00,
     0x0BC6C0, 0x0C8DF0, 0x0C96E6, 0x0C970B, 0x1FE420, 0x174E68, 0x174E20, 0x434450,
     0x0B55C0, 0x0B5240, 0x0B39C0, 0x0B6510, 0x15D2B0, 0x15D3D0, 0x1662E0, 0x303758, 0x1026C0, 0x067F00, 0x068A10, 0x532720, 0x532D2C,
     0x15D4F4, 0x087FA0},
    {TRML_BUILD_STEAM, TRML_GAME_TR3, 3, 0x496C58, 0x1188C0, 0x0EC990, 0x47CAA0, 0x398360, 0x365064, 0x412868, 0x47EF0C, 0x45F8B0,
     0x10CDD0, 0x122AC0, 0x1233B6, 0x1233DB, 0x258274, 0x1CE918, 0x1CE8D0, 0x4954B0,
     0x1095C0, 0x109240, 0x1079C0, 0x10A510, 0x1B68C0, 0x1B69E0, 0x1BFD90, 0x35D638, 0x152FD0, 0x0A3EC0, 0x0A4B00, 0x594580, 0x594E28,
     0x1B6B04, 0x0D1DD0},
    {TRML_BUILD_GOG, TRML_GAME_TR1, 1, 0x41FE30, 0x095EA0, 0x06E340, 0x3E6B60, 0x313400, 0x2E0104, 0x37C108, 0x3E8FCC, 0x3C69C0,
     0x075B70, 0x09FE90, 0x0A05D1, 0x0A05F6, 0x1BF2E4, 0x135988, 0x135940, 0x41F440,
     0x07AB00, 0x07A780, 0x0792C0, 0x07B9D0, 0x11DDC0, 0x11DEE0, 0x126E20, 0x2C46B8, 0x0CEF30, 0x03C140, 0x03CA80, 0x4F3680, 0x4F3C90,
     0x11DDA0, 0x056900},
    {TRML_BUILD_GOG, TRML_GAME_TR2, 2, 0x433F70, 0x0D1590, 0x09F9E0, 0x426FC0, 0x351520, 0x31E224, 0x3B7620, 0x42942C, 0x401EC0,
     0x0BC8D0, 0x0C9000, 0x0C9741, 0x0C9766, 0x1FD4E0, 0x173F28, 0x173EE0, 0x433510,
     0x0B57E0, 0x0B5460, 0x0B3FA0, 0x0B6720, 0x15C2B0, 0x15C3D0, 0x1653A0, 0x302818, 0x102590, 0x0684F0, 0x068FD0, 0x5317E0, 0x531DEC,
     0x15C4F4, 0x088490},
    {TRML_BUILD_GOG, TRML_GAME_TR3, 3, 0x493D18, 0x116B20, 0x0EA990, 0x479B60, 0x395420, 0x362124, 0x40F928, 0x47BFCC, 0x45C970,
     0x10AF00, 0x120B00, 0x121241, 0x121266, 0x255334, 0x1CB9D8, 0x1CB990, 0x492570,
     0x1076E0, 0x107360, 0x105EA0, 0x108620, 0x1B38C0, 0x1B39E0, 0x1BCE50, 0x35A6F8, 0x150EA0, 0x0A24C0, 0x0A30D0, 0x591640, 0x591EE8,
     0x1B3B04, 0x0D0210},
};
// The one that runs, as trml::game() and trml::build() say; null if it is none of them.
constexpr const Game* game(uint32_t bit, uint32_t build) {
    for (const Game& g : GAMES)
        if (g.bit == bit && g.build == build) return &g;
    return nullptr;
}
// How load_slot and draw_lara start, in each.
#define LOAD_SLOT_BYTES {0x48, 0x89, 0x5C, 0x24, 0x10}
#define DRAW_LARA_BYTES {0x40, 0x53, 0x41, 0x55, 0x41, 0x57}

}  // namespace tomb
