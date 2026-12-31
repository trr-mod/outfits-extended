// Outfits Extended: more clothes for Lara. The ones in the folders of mods\outfits stand beside those of the game, in the loader's menu;
// none of the game's files or outfits is replaced. They are also in the game's own lists of outfits, after the last of its own.
// In the loader's menu and with the keys she can also have those of the game that the player does not have yet.
// packs.cpp finds them, wear.cpp puts them on her, menus.cpp adds to the game's lists, files.cpp gives the game their files, saves.cpp
// knows which one goes with which saved game.
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "../sdk/trml.hpp"
#include "games.h"
#include "menus.h"
#include "packs.h"
#include "saves.h"
#include "wear.h"

TRML_MOD("outfits_extended", "Outfits Extended", "1.1.1", "TRR Mod", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3,
         TRML_BUILD_STEAM | TRML_BUILD_GOG)

namespace fs = std::filesystem;

// The names of the game's own, from its number 1 on. Those of the challenges have three ranks each.
constexpr const char* STOCK[] = {
    "Classic 1", "Training 1", "Classic 2", "Training 2", "Wetsuit", "Bomber", "Bathrobe", "Training 3", "Nevada", "Pacific", "Catsuit",
    "Antarctica", "Bloody Classic", "Vegas",
    "Paragon of Peace (Bronze)", "Paragon of Peace (Silver)", "Paragon of Peace (Gold)",
    "Established Explorer (Bronze)", "Established Explorer (Silver)", "Established Explorer (Gold)",
    "Atlantean Bio-Armour (Bronze)", "Atlantean Bio-Armour (Silver)", "Atlantean Bio-Armour (Gold)",
    "Master Mobster (Bronze)", "Master Mobster (Silver)", "Master Mobster (Gold)",
    "Ahab Approved (Bronze)", "Ahab Approved (Silver)", "Ahab Approved (Gold)",
    "Dragon Warrior (Bronze)", "Dragon Warrior (Silver)", "Dragon Warrior (Gold)",
    "Speed Demon (Bronze)", "Speed Demon (Silver)", "Speed Demon (Gold)",
    "Flying High (Bronze)", "Flying High (Silver)", "Flying High (Gold)",
    "Honorary Damned (Bronze)", "Honorary Damned (Silver)", "Honorary Damned (Gold)",
    "Cooler than Cool (Bronze)", "Cooler than Cool (Silver)", "Cooler than Cool (Gold)"};
constexpr int OWN = tomb::OUTFITS - 1;
static_assert(std::size(STOCK) == OWN);

static packs::Library g_library;         // (the game's own after those of the packs)
// What the player chose: the last one of the packs, by the names of its folder and file as numbers change; if it is that one; the number of
// the game's (saves::own). The last two are for when she always has the same; else the saved games say what she wears.
static fs::path g_memo;
static trml::Value g_modded, g_outfit, g_always;
static int g_chosen = 0;
static std::string g_gone;              // the last one of the packs, while there are none
static bool g_wears = false;             // (not what is only for photo mode)

static void remember() {                 // (in a new file first: the one there is stays good if that cannot be written)
    const fs::path fresh = fs::path(g_memo) += L".new";
    std::ofstream f(fresh, std::ios::binary | std::ios::trunc);
    f << (g_library.modded ? g_library.outfits[static_cast<size_t>(g_chosen)].key : g_gone) << (g_wears ? "\non\n" : "\noff\n") << saves::own() << '\n';
    f.close();
    std::error_code ec;
    if (f) fs::rename(fresh, g_memo, ec);
    if (f && !ec) return;
    trml::log("worn.txt cannot be written: the outfit chosen now is not remembered");
    fs::remove(fresh, ec);
}

// ---- the list in the loader's menu, which the keys go through too: all of the game's, then those of the packs ----

static int g_shown = 0;                  // where it is
static int listed() { return OWN + (g_modded ? g_library.modded : 0); }
static int now() {                       // where it should be
    if (const int n = saves::picked()) return n - 1;
    if (!wear::is_on()) return std::clamp(saves::game_outfit(), 1, OWN) - 1;
    const int n = g_library.outfits[static_cast<size_t>(wear::chosen())].game;
    return n ? n - 1 : OWN + wear::chosen();
}
static void show() {
    if (const int i = now(); i != g_shown) g_outfit.set(g_shown = i);
}
static void choose(int i) {              // the player did, there
    g_wears = i >= OWN;
    if (g_wears) {
        g_chosen = i - OWN;
        saves::chosen_in_menu();
        menus::choose(g_chosen);
    } else {
        saves::pick(i + 1);
        menus::pick(i + 1);
    }
    menus::set(g_wears);
    remember();
    show();
}
static void step(int by) { choose((now() + by + listed()) % listed()); }

static void chosen_in_game(int outfit, bool on, bool lasting) {
    if (lasting) {
        g_wears = on;
        if (on) g_chosen = outfit;
        saves::chosen_in_list();
        remember();
    }
    show();
}
// Not the player's choice, but that of the saved game just loaded; or she has the game's outfit again in a new one.
static void chosen_by_game(int outfit, bool on) {
    const bool modded = on && outfit < g_library.modded;
    if (modded && !g_modded) {
        trml::log("the modded outfits are off: she has the game's");
        on = false;
    }
    g_wears = modded && on;
    if (g_wears) g_chosen = outfit;
    if (on) menus::choose(outfit);
    menus::set(on);
    show();
}

constexpr const char* ABOUT = "More outfits for Lara, beside the game's own";

// Under the page's title: how many there are, and what is wrong with the one she is to wear or with the files, if anything is.
static void say_state() {
    static int shown = -1, of = -1;
    static std::string language;                     // of the text there: none yet
    const wear::Result r = wear::result();
    if (shown == r && of == wear::chosen() && language == trml::language()) return;
    shown = r;
    of = wear::chosen();
    language = trml::language();
    std::string text = std::string(trml::tr(ABOUT)) + "\n" + trml::tr("Outfits found:") + " " + std::to_string(g_library.modded);
    if (r == wear::NO_ROOM || r == wear::BAD_FILE) {
        const char* why = r == wear::NO_ROOM ? "No room left in this level" : "Its file cannot be used";
        text += std::string("\n") + trml::tr(g_library.outfits[static_cast<size_t>(of)].label.c_str()) + ": " + trml::tr(why);
    }
    if (!g_library.notes.empty()) text += std::string("\n") + trml::tr("loader.log says which files were left out, and why.");
    trml::page_desc(text.c_str());
}

static void on_tick(int phase) {
    if (phase != TRML_TICK_PRE) return;
    menus::tick();
    saves::tick();
    wear::tick();
    show();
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
    trml::log("%d outfits in %d folders, %d textures", g_library.modded, static_cast<int>(g_library.packs.size()),
              static_cast<int>(g_library.textures.size()));

    for (int n = 1; n <= OWN; ++n) g_library.outfits.push_back({-1, {}, "game:" + std::to_string(n), STOCK[n - 1], n});  // (no folder has a ':')

    g_memo = mine / L"worn.txt";
    std::string key, on, own;
    {
        std::ifstream memo(g_memo, std::ios::binary);
        for (std::string* s : {&key, &on, &own}) {
            std::getline(memo, *s);
            while (!s->empty() && static_cast<unsigned char>(s->back()) <= ' ') s->pop_back();
        }
    }
    const int count = g_library.modded;
    if (const int last = g_library.find(key); last >= 0 && last < count) {
        g_chosen = last;
        g_wears = on == "on";
    } else if (!count) g_gone = key;     // (the folders may be back the next time)
    const int own_number = atoi(own.c_str());
    saves::own(own_number > 0 && own_number <= OWN ? own_number : 0);

    mod.page("Outfits Extended", ABOUT);
    g_modded = mod.toggle("modded", "Modded outfits", true,
                          {.desc = "On: the outfits in mods\\outfits can be worn too; they are in the list below, where the game changes outfits and in photo mode, "
                                   "after the game's own. Off: only the game's own.",
                           .changed = [](double v) {
                               menus::offer(v != 0);
                               if (v == 0 && g_library.outfits[static_cast<size_t>(wear::chosen())].game == 0) {
                                   g_wears = false;
                                   menus::set(false);
                                   remember();
                               }
                               show();
                           }});
    if (!count) g_modded.enable(false);
    std::vector<const char*> names(std::begin(STOCK), std::end(STOCK));
    for (int i = 0; i < count; ++i) names.push_back(g_library.outfits[static_cast<size_t>(i)].label.c_str());
    TrmlRow r = {};
    r.size = sizeof r;
    r.kind = TRML_CHOICE;
    r.flags = TRML_SESSION;              // (the loader would keep its number)
    r.id = "outfit";
    r.label = "Outfit";
    r.desc = "What she wears: any of the game's outfits, including those you have not unlocked yet, or a modded one. Outfits are shown only with the remastered graphics. "
             "New ones go in the folder mods\\outfits and are listed when the game starts.";
    r.options = names.data();
    r.option_count = static_cast<int32_t>(names.size());
    r.on_change = [](void*, const char*, double v) {
        const int from = g_shown, last = listed() - 1;
        g_shown = static_cast<int>(v);
        choose(g_shown <= last ? g_shown : from == last ? 0 : last);     // (the modded ones are off: past the last there is the first)
    };
    if (!trml::detail::host->row(trml::detail::self, &r)) return false;
    g_outfit = trml::Value("outfit");
    g_always = mod.toggle("always", "Always the same outfit", false,
                          {.desc = "On: she wears the outfit you chose whatever saved game is loaded. Off: each saved game has its own, the one she wore when it was saved.",
                           .changed = [](double v) {
                               if (v != 0) saves::own_now();
                               saves::always(v != 0);
                               remember();
                           }});
    static trml::Value hands;
    hands = mod.choice("hands", "Hands", {"As in the game", "With gloves", "Bare"}, 0,
                       {.desc = "Gloves or not with the modded outfits. As in the game: like the outfit she would have on.",
                        .changed = [](double v) { wear::hands(static_cast<int>(v)); }});
    mod.key("next", "Next outfit", 0, {.desc = "Changes her outfit while playing, through the whole list and round again.", .pressed = [] { step(1); }});
    mod.key("previous", "Previous outfit", 0, {.desc = "Changes her outfit while playing, through the whole list and round again.", .pressed = [] { step(-1); }});
    say_state();
    wear::hands(hands.index());
    mod.on_tick(on_tick);
    if (!wear::install(mod, &g_library)) return false;
    const bool tied = saves::install(mod, &g_library, mine / L"saves.txt", chosen_by_game);
    if (!tied) trml::log("another mod has already changed how games are saved: the outfit is always the same");
    g_always.enable(tied);
    const bool always = !tied || g_always;
    saves::always(always);
    g_wears = g_wears && always && g_modded;         // (else what she wears is said by the game that is loaded)
    std::vector<std::string> labels;
    for (int i = 0; i < count; ++i) labels.push_back(g_library.outfits[static_cast<size_t>(i)].label);
    menus::offer(bool(g_modded));
    if (!menus::install(mod, labels, chosen_in_game)) trml::log("the game's own lists of outfits are not as expected: the modded ones are only in this menu");
    menus::choose(g_chosen);
    menus::set(g_wears);
    show();
    return true;
}
