#include "saves.h"

#include <fstream>
#include <map>
#include <string>
#include <utility>

#include "games.h"
#include "wear.h"

extern "C" { uint8_t* g_store_rest = nullptr; }      // for store_of_three

namespace saves {
namespace {

const tomb::Game* g_game = nullptr;
uint8_t* g_base = nullptr;
const packs::Library* g_lib = nullptr;
std::filesystem::path g_file;
void (*g_changed)(int, bool) = nullptr;
using Fn = int64_t (*)(int64_t, int64_t, int64_t, int64_t);
Fn g_store = nullptr, g_load = nullptr;

// Only on the game's thread.
bool g_always = false;
int g_own = 0;
int g_pick = 0;
int g_under = 0;                         // what the game has under ours; 0 = still to be put there
int g_before = 0;                        // what it had there before that, for when ours is taken off; 0 = the level's
using Id = std::pair<int, int>;          // the save's number, the level's clock in it (a number can come back once its save is gone)
std::map<Id, std::string> g_kept;        // the key of the outfit; empty: the game's

template <class T> T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> T& field(uint32_t at) { return *reinterpret_cast<T*>(mem<uint8_t*>(g_game->iface) + at); }
uint32_t of_this_game(uint32_t at) { return at + 4u * static_cast<uint32_t>(field<int (*)()>(tomb::IFACE_GET_GAME)()); }
int32_t& outfit() { return field<int32_t>(tomb::IFACE_OUTFIT); }
uint8_t& preferred() { return field<uint8_t>(tomb::IFACE_PREFERRED); }
int level_outfit() { return field<int32_t>(tomb::IFACE_LEVEL_OUTFIT); }

// As its own list of outfits does it.
void put(int n) {
    outfit() = n;
    preferred() = static_cast<uint8_t>(n);
    reinterpret_cast<void (*)()>(g_base + g_game->set_outfit)();
}
bool allowed(int n) {
    if (n >= tomb::FIRST_DLC) return n < tomb::OUTFITS && (field<uint32_t>(tomb::IFACE_OWNED) >> (n - tomb::FIRST_DLC) & 1);
    return n == level_outfit() || field<int32_t>(of_this_game(tomb::IFACE_PLUS)) != 0;
}

// One of the game's that the player chose here. If the game lets her have it, it puts it on her and saves it; else it is worn like ours.
void wear_own(int n) {
    if (allowed(n) && wear::ready(n)) {
        g_under = g_before = 0;
        if (wear::is_on()) g_changed(0, false);
        put(n);
    } else g_changed(g_lib->of_game(n), true);
}

// The game forgets the outfit the player chose, which is number 0 then, as another game begins or a level where she has another one
// of her own; else it goes on from level to level. Ours does the same.
void follow() {
    const int level = level_outfit();
    if (field<int32_t>(tomb::IFACE_PHOTO) || level < 1 || level >= tomb::OUTFITS) return;
    if (const int n = std::exchange(g_pick, 0)) wear_own(n);
    else if (!wear::is_on()) {
        const int before = g_under ? g_before : 0;
        g_under = g_before = 0;
        if (g_always && g_own) {
            if (preferred() != g_own) wear_own(g_own);
        } else if (before && preferred() != before && allowed(before)) put(before);
    }
    if (!wear::is_on()) return;
    // A save or a level begins with one of the game's over hers, and the player has it now.
    if (const int n = g_lib->outfits[static_cast<size_t>(wear::chosen())].game; n && !g_under && allowed(n)) {
        wear_own(n);
        if (!wear::is_on()) return;
    }
    if (g_under && preferred() != g_under) {
        g_before = 0;
        if (!g_always) {
            g_under = 0;
            return g_changed(0, false);
        }
    } else if (g_under == level) return;
    if (!g_under) g_before = outfit() != level ? outfit() : 0;
    put(level);
    g_under = level;
}

// ---- the file: a line for each save made with one of ours on, "<number> <clock> <key>"; the last one of a save counts ----

void read_file() {
    std::ifstream f(g_file, std::ios::binary);
    for (std::string line; std::getline(f, line);) {
        int number = 0, clock = 0, end = 0;
        while (!line.empty() && static_cast<unsigned char>(line.back()) <= ' ') line.pop_back();
        if (sscanf(line.c_str(), "%d %d %n", &number, &clock, &end) == 2 && end) g_kept[{number, clock}] = line.substr(static_cast<size_t>(end));
    }
}

void keep(Id save, const std::string& key) {
    const auto it = g_kept.find(save);
    if (key == (it == g_kept.end() ? std::string() : it->second)) return;
    g_kept[save] = key;
    std::ofstream f(g_file, std::ios::binary | std::ios::app);
    f << save.first << ' ' << save.second << ' ' << key << '\n';
    f.close();
    if (!f) trml::log("%s cannot be written: the outfit does not stay with this saved game", packs::utf8(g_file.wstring()).c_str());
}

// ---- in the place of the game's functions; each runs unchanged ----

// That of III itself. (The way the loader gives to a hooked function goes through rax, which this one still uses after its first bytes.)
__attribute__((naked)) int64_t store_of_three(int64_t, int64_t, int64_t, int64_t) {
    asm("movq %rsp, %rax\n"
        "movl %ecx, 0x8(%rax)\n"
        "subq $0x58, %rsp\n"
        "jmpq *g_store_rest(%rip)\n");
}

// It makes ready what is saved; at once after it the save is written, with the next number.
int64_t store(int64_t what, int64_t b, int64_t c, int64_t d) {
    if (static_cast<int32_t>(what) == tomb::A_SAVE) {
        try {
            follow();                    // (no tick since the player chose, or since the level began)
            keep({field<int32_t>(of_this_game(tomb::IFACE_NEXT_SAVE)), mem<int32_t>(g_game->level_timer)},
                 !g_always && wear::is_on() ? g_lib->outfits[static_cast<size_t>(wear::chosen())].key : std::string());
        } catch (...) {
        }
    }
    return g_store(what, b, c, d);
}

void loaded() {
    g_under = g_before = 0;
    if (g_always) return;
    g_pick = 0;
    const int number = mem<int32_t>(g_game->save_data + tomb::SAVE_NUMBER);
    const auto it = g_kept.find({number, mem<int32_t>(g_game->level_timer)});
    const int which = it == g_kept.end() ? -1 : g_lib->find(it->second);
    if (which < 0 && it != g_kept.end() && !it->second.empty()) trml::log("saved game %d: its outfit is gone, %s", number, it->second.c_str());
    else trml::log("saved game %d: %s", number, which < 0 ? "the game's outfit" : it->second.c_str());
    g_changed(which, which >= 0);
}

int64_t load(int64_t what, int64_t b, int64_t c, int64_t d) {      // it puts everything back; then the game puts the outfit on her
    const int64_t r = g_load(what, b, c, d);
    if (static_cast<int32_t>(what) == tomb::A_SAVE) {
        try {
            loaded();
        } catch (...) {
        }
    }
    return r;
}

}  // namespace

bool install(trml::Mod& mod, const packs::Library* library, const std::filesystem::path& file, void (*changed)(int, bool)) {
    for (const auto& g : tomb::GAMES)
        if (g.bit == trml::game()) g_game = &g;
    if (!g_game) return false;
    g_base = trml::game_base();
    g_lib = library;
    g_file = file;
    g_changed = changed;
    read_file();
    const auto hook = [&](std::initializer_list<uint8_t> store_starts, std::initializer_list<uint8_t> load_starts) {
        return mod.hook(g_game->store, store_starts, store, &g_store) && mod.hook(g_game->load, load_starts, load, &g_load);
    };
    bool ok = false;
    switch (g_game->number) {
        case 1: ok = hook({0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0xC8, 0, 0, 0}, {0x48, 0x81, 0xEC, 0xD8, 0, 0, 0}); break;
        case 2: ok = hook({0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0xC8, 0, 0, 0}, {0x41, 0x55, 0x48, 0x81, 0xEC, 0xC0, 0, 0, 0}); break;
        case 3:
            ok = hook({0x48, 0x8B, 0xC4, 0x89, 0x48, 0x08, 0x48, 0x83, 0xEC, 0x58}, {0x48, 0x81, 0xEC, 0xC8, 0, 0, 0});
            g_store_rest = g_base + g_game->store + 10;
            g_store = store_of_three;
            break;
    }
    return ok;
}

void always(bool on) { g_always = on; }
void tick() { if (g_game && trml::in_level()) follow(); }      // (not in the demos on the title screen)

int own() { return g_own; }
void own(int outfit) { g_own = outfit; }
void own_now() {
    if (g_pick) return;                  // (it is that one already)
    const int over = wear::is_on() ? g_lib->outfits[static_cast<size_t>(wear::chosen())].game : 0;
    const int now = over ? over : wear::is_on() ? g_before : trml::in_level() ? outfit() : 0;
    g_own = now == level_outfit() ? 0 : now;
}
void chosen_in_list() {
    g_pick = 0;
    if (wear::is_on()) return;
    g_under = g_before = 0;
    g_own = outfit();
}
void chosen_in_menu() {                  // on the title screen it is for the game that begins next
    g_pick = 0;
    if (!trml::in_level()) g_under = g_before = 0;
}
void pick(int number) {
    chosen_in_menu();
    g_pick = g_own = number;
}
int picked() { return g_pick; }
int game_outfit() {
    if (!g_game || !mem<uint8_t*>(g_game->iface)) return g_own;
    return g_always && g_own && !trml::in_level() ? g_own : outfit();
}

}  // namespace saves
