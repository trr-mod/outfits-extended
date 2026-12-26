// Outfits: more clothes for Lara. The ones in the folders of mods\outfits stand beside those of the game, in the loader's menu;
// none of the game's files or outfits is replaced. They are also in the game's own lists of outfits, after the last of its own.
// packs.cpp finds them, wear.cpp puts them on her, menus.cpp adds to the game's lists, files.cpp gives the game their files, saves.cpp
// knows which one goes with which saved game.
#include <windows.h>

#include <filesystem>
#include <fstream>

#include "../sdk/trml.hpp"
#include "menus.h"
#include "packs.h"
#include "saves.h"
#include "wear.h"

TRML_MOD("outfits", "Outfits", "0.4", "TR Mod Loader", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3)

namespace fs = std::filesystem;

static packs::Library g_library;
// Which outfit it is, by the names of its folder and file: numbers change; if she wears it; which of the game's the player chose. The last
// two are for when she always has the same; else the saved games say what she wears.
static fs::path g_memo;
static trml::Value g_on, g_outfit, g_always, g_found;
static int g_chosen = 0;
static bool g_wears = false;             // (not what is only for photo mode)

static void remember() {
    if (g_library.outfits.empty()) return;           // (the folders may be back the next time)
    std::ofstream(g_memo, std::ios::binary | std::ios::trunc)
        << g_library.outfits[static_cast<size_t>(g_chosen)].key << (g_wears ? "\non\n" : "\noff\n") << saves::own() << '\n';
}
static void choose(int outfit) {
    g_chosen = outfit;
    menus::choose(outfit);
}
static void put_on(bool on) {
    g_wears = on;
    menus::set(on);
    saves::chosen_in_menu();
    remember();
}
static void chosen_in_game(int outfit, bool on, bool lasting) {
    g_chosen = outfit;
    g_outfit.set(outfit);
    g_on.set(on);
    if (!lasting) return;
    g_wears = on;
    saves::chosen_in_list();
    remember();
}
// Not the player's choice, but that of the saved game just loaded; or she has the game's outfit again in a new one.
static void chosen_by_game(int outfit, bool on) {
    g_wears = on;
    if (on) {
        choose(outfit);
        g_outfit.set(outfit);
    }
    menus::set(on);
    g_on.set(on);
}

// The keys: the game's outfit, then ours from the first to the last, then the game's again; or the other way round.
static void step(bool back) {
    const int last = static_cast<int>(g_library.outfits.size()) - 1;
    if (last < 0) return;
    const bool was_on(g_on), on = !was_on || g_chosen != (back ? 0 : last);
    if (back) choose(!was_on ? last : on ? g_chosen - 1 : 0);
    else if (was_on) choose(on ? g_chosen + 1 : 0);  // (from the game's, the one chosen in the menu)
    g_outfit.set(g_chosen);
    g_on.set(on);
    put_on(on);
}

static void say_state() {
    static int shown = -1;
    const wear::Result r = wear::result();
    if (shown == r) return;
    shown = r;
    char b[128];
    snprintf(b, sizeof b, "%d", static_cast<int>(g_library.outfits.size()));
    g_found.text(r == wear::NO_ROOM ? "No room left in this level" : r == wear::BAD_FILE ? "Its file cannot be used" : b);
}

static void on_tick(int phase) {
    if (phase != TRML_TICK_PRE) return;
    menus::tick();
    saves::tick();
    wear::tick();
    say_state();
}

bool mod_init(trml::Mod& mod) {
    wchar_t dll[MAX_PATH];               // <the games>\<1, 2, 3>\tomb1_orig.dll
    if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(trml::game_base()), dll, MAX_PATH)) return false;
    const fs::path folder = fs::path(dll).parent_path(), first = folder.parent_path() / L"1";
    const fs::path mine = folder / L"mods" / L"outfits";
    std::error_code ec;
    fs::create_directories(mine, ec);    // so that it is clear where they go
    const int number = trml::game() == TRML_GAME_TR1 ? 1 : trml::game() == TRML_GAME_TR2 ? 2 : 3;
    std::vector<fs::path> folders = {mine};
    if (number != 1) folders.push_back(first / L"mods" / L"outfits");
    try {
        g_library = packs::scan(folders, number, first / L"ITEM");
    } catch (const std::exception& e) {
        trml::log("the outfits cannot be read: %s", e.what());
        return false;
    }
    for (const auto& n : g_library.notes) trml::log("note: %s", n.c_str());
    trml::log("%d outfits in %d folders, %d textures", static_cast<int>(g_library.outfits.size()), static_cast<int>(g_library.packs.size()),
              static_cast<int>(g_library.textures.size()));

    g_memo = mine / L"worn.txt";
    std::string key, on, own;
    {
        std::ifstream memo(g_memo, std::ios::binary);
        for (std::string* s : {&key, &on, &own}) {
            std::getline(memo, *s);
            while (!s->empty() && static_cast<unsigned char>(s->back()) <= ' ') s->pop_back();
        }
    }
    const int count = static_cast<int>(g_library.outfits.size());
    if (const int last = g_library.find(key); last >= 0) {
        g_chosen = last;
        g_wears = on != "off";           // (version 0.1 wrote only the outfit, when she wore it)
    }
    saves::own(atoi(own.c_str()));

    mod.page("Outfits", "More outfits for Lara, beside the game's own");
    g_on = mod.toggle("on", "Wear the modded outfit", g_wears, {.desc = "Lara wears the outfit chosen below. The game's own list of outfits and "
                      "photo mode have them all, after the last of theirs.", .session = true, .changed = [](double v) { put_on(v != 0); }});
    std::vector<const char*> names;
    for (const auto& o : g_library.outfits) names.push_back(o.label.c_str());
    if (!count) names.push_back("-");
    TrmlRow r = {};
    r.size = sizeof r;
    r.kind = TRML_CHOICE;
    r.flags = TRML_SESSION;              // (the loader would keep its number)
    r.id = "outfit";
    r.label = "Outfit";
    r.desc = "Which one the modded outfit is; it is seen with the remastered graphics. New ones go in the folder mods\\outfits and are listed when the game starts.";
    r.options = names.data();
    r.option_count = static_cast<int32_t>(names.size());
    r.on_change = [](void*, const char*, double v) {
        if (g_library.outfits.empty()) return;
        choose(static_cast<int>(v));
        saves::chosen_in_menu();
        remember();
    };
    if (!trml::detail::host->row(trml::detail::self, &r)) return false;
    g_outfit = trml::Value("outfit");
    g_outfit.set(g_chosen);
    g_always = mod.toggle("always", "Always the same outfit", false,
                          {.desc = "On: she wears the outfit you chose whatever saved game is loaded. Off: each saved game has its own, the one she wore when it was saved.",
                           .changed = [](double v) {
                               if (g_library.outfits.empty()) return;
                               if (v != 0) saves::own_now();
                               saves::always(v != 0);
                               remember();
                           }});
    if (!count) for (const auto& row : {g_on, g_outfit, g_always}) row.enable(false);
    static trml::Value hands;
    hands = mod.choice("hands", "Hands", {"As in the game", "With gloves", "Bare"}, 0,
                       {.desc = "Gloves or not with these outfits. As in the game: like the outfit she would have on.",
                        .changed = [](double v) { wear::hands(static_cast<int>(v)); }});
    mod.key("next", "Next outfit", 0, {.desc = "Changes her outfit while playing.", .pressed = [] { step(false); }});
    mod.key("previous", "Previous outfit", 0, {.desc = "Changes her outfit while playing.", .pressed = [] { step(true); }});
    g_found = mod.info("found", "Outfits found", "0", {.desc = "loader.log says which files were left out, and why."});
    say_state();
    wear::hands(hands.index());
    mod.on_tick(on_tick);
    if (!wear::install(mod, &g_library)) return false;
    if (!count) return true;
    const bool tied = saves::install(mod, &g_library, mine / L"saves.txt", chosen_by_game);
    if (!tied) trml::log("another mod has already changed how games are saved: the outfit is always the same");
    g_always.enable(tied);
    const bool always = !tied || g_always;
    saves::always(always);
    g_wears = g_wears && always;         // (else what she wears is said by the game that is loaded)
    g_on.set(g_wears);
    choose(g_chosen);
    wear::put_on(g_wears);
    std::vector<std::string> labels;
    for (const auto& o : g_library.outfits) labels.push_back(o.label);
    if (!menus::install(mod, labels, chosen_in_game)) trml::log("the game's own lists of outfits are not as expected: the modded ones are only in this menu");
    return true;
}
