#include "menus.h"

#include <windows.h>

#include <atomic>
#include <cstring>

#include "games.h"
#include "wear.h"

namespace menus {
namespace {

using tomb::Text;
constexpr int OURS = tomb::OUTFITS;
constexpr char RANK[] = "Mod";
constexpr uint32_t OUR_BIT = 1u << (OURS - tomb::FIRST_DLC);     // of the challenge outfits the player has: the game has 30

const tomb::Game* g_game = nullptr;
uint8_t* g_base = nullptr;
void (*g_changed)(bool, bool) = nullptr;
using Fn = int64_t (*)(int64_t, int64_t, int64_t, int64_t);
Fn g_set_outfit = nullptr, g_wardrobe = nullptr, g_photo_frame = nullptr, g_photo_exit = nullptr, g_photo_ui = nullptr;

bool g_ready = false;                    // the lists have it
std::string g_name = "-";
std::atomic<bool> g_sync{false};         // chosen elsewhere: photo mode's list is to show it
// All the rest only on the game's thread.
bool g_in_list = false;                  // one of the lists runs: what it chooses is the player's choice
bool g_photo = false;                    // photo mode is open...
bool g_before = false;                   // ...and this was so before; the game forgets what is chosen there too
int32_t g_keep = tomb::CLASSIC;          // the game's outfit under ours

template <class T> T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> T& field(uint32_t at) { return *reinterpret_cast<T*>(mem<uint8_t*>(g_game->iface) + at); }
int32_t& outfit() { return field<int32_t>(tomb::IFACE_OUTFIT); }
int32_t& row(uint32_t table, uint32_t at) { return mem<int32_t>(table + tomb::PHOTO_OUTFIT_ROW + at); }

// While one of the lists runs: the player has our outfit, and the two texts of the game's that its name is made of are ours. One is
// also in the names of the challenge outfits, so only when it is ours that is shown.
class Offer {
public:
    explicit Offer(bool shown) : had_(field<uint32_t>(tomb::IFACE_OWNED) & OUR_BIT), text_(mem<const char*>(g_game->our_text)),
                                 rank_(mem<const char*>(g_game->our_text + tomb::RANK_TEXT)) {
        field<uint32_t>(tomb::IFACE_OWNED) |= OUR_BIT;
        mem<const char*>(g_game->our_text) = g_name.c_str();
        if (shown) mem<const char*>(g_game->our_text + tomb::RANK_TEXT) = RANK;
    }
    ~Offer() {
        uint32_t& owned = field<uint32_t>(tomb::IFACE_OWNED);
        owned = (owned & ~OUR_BIT) | had_;
        mem<const char*>(g_game->our_text) = text_;
        mem<const char*>(g_game->our_text + tomb::RANK_TEXT) = rank_;
    }
    Offer(const Offer&) = delete;
    Offer& operator=(const Offer&) = delete;

private:
    uint32_t had_;
    const char* text_;
    const char* rank_;
};

bool ours_in_photo() { return row(g_game->photo_rows, tomb::ROW_VALUE) == OURS - 1; }

// The game makes the outfit at IFACE_OUTFIT the one she has; from here on also after a choice in a list.
int64_t set_outfit(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (g_in_list) {
        const bool ours = outfit() == OURS;
        if (ours) outfit() = g_keep;
        wear::put_on(ours);
    }
    return g_set_outfit(a, b, c, d);
}

int64_t wardrobe(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_ready) return g_wardrobe(a, b, c, d);
    const bool was = wear::is_on();
    if (!mem<void*>(g_game->wardrobe_open)) {        // it opens now, on the outfit she has
        g_keep = outfit();
        if (was) outfit() = OURS;
    }
    int64_t r;
    {
        const Offer offer(false);
        g_in_list = true;
        r = g_wardrobe(a, b, c, d);
        g_in_list = false;
    }
    if (outfit() == OURS) outfit() = g_keep;         // (it writes them at every frame)
    if (field<uint8_t>(tomb::IFACE_PREFERRED) == OURS) field<uint8_t>(tomb::IFACE_PREFERRED) = static_cast<uint8_t>(g_keep);
    // Its name. (Only after this frame it is known which one is shown; the texts are drawn later. Each has 512 bytes.)
    if (const Text* t = mem<Text*>(g_game->wardrobe_text); t && (t->flags & 1) && mem<int32_t>(g_game->wardrobe_index) == OURS)
        snprintf(t->string, 512, "%s (%s)", g_name.c_str(), RANK);
    if (wear::is_on() != was) g_changed(!was, true);
    wear::settle();
    return r;
}

int64_t photo_frame(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_ready) return g_photo_frame(a, b, c, d);
    if (!g_photo) {                                  // its first
        g_photo = true;
        g_before = wear::is_on();
        g_keep = outfit();
        if (g_before) row(g_game->photo_defaults, tomb::ROW_VALUE) = OURS - 1;       // (the game has just set it to its own)
        g_sync = true;
    }
    if (g_sync.exchange(false)) row(g_game->photo_rows, tomb::ROW_VALUE) = (wear::is_on() ? OURS : outfit()) - 1;
    const bool was = wear::is_on();
    int64_t r;
    {
        const Offer offer(ours_in_photo());
        g_in_list = true;
        r = g_photo_frame(a, b, c, d);
        g_in_list = false;
    }
    if (g_photo && wear::is_on() != was) g_changed(!was, false);
    wear::settle();
    return r;
}

void photo_closed() {
    g_photo = false;
    if (wear::is_on() != g_before) {
        wear::put_on(g_before);
        g_changed(g_before, true);
    }
    wear::settle();
}
int64_t photo_exit(int64_t a, int64_t b, int64_t c, int64_t d) {     // the game puts the outfit back that she had
    g_in_list = false;
    const int64_t r = g_photo_exit(a, b, c, d);
    if (g_photo) photo_closed();
    return r;
}

int64_t photo_ui(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_ready) return g_photo_ui(a, b, c, d);
    const Offer offer(ours_in_photo());
    return g_photo_ui(a, b, c, d);                   // (it draws its texts itself)
}

bool patch(uint32_t rva, const void* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(g_base + rva, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(g_base + rva, bytes, n);
    VirtualProtect(g_base + rva, n, old, &old);
    return FlushInstructionCache(GetCurrentProcess(), g_base + rva, n) != 0;
}

}  // namespace

bool install(trml::Mod& mod, void (*changed)(bool, bool)) {
    for (const auto& g : tomb::GAMES)
        if (g.bit == trml::game()) g_game = &g;
    if (!g_game) return false;
    g_base = trml::game_base();
    g_changed = changed;
    // Where the lists end: both are to be as we know them before anything is changed.
    static constexpr uint8_t LAST = OURS - 1, CMP[] = {0x83, 0xF8, LAST}, MOV[] = {0xB8, LAST, 0, 0, 0};
    if (memcmp(g_base + g_game->wardrobe_cmp, CMP, sizeof CMP) != 0 || memcmp(g_base + g_game->wardrobe_mov, MOV, sizeof MOV) != 0) return false;
    for (uint32_t t : {g_game->photo_rows, g_game->photo_defaults})
        if (row(t, tomb::ROW_LABEL) != 77 || row(t, tomb::ROW_MAX) != LAST - 1) return false;
    if (!mod.hook(g_game->set_outfit, {0x4C, 0x8B, 0xDC, 0x57, 0x41, 0x57}, set_outfit, &g_set_outfit) ||
        !mod.hook(g_game->wardrobe, {0x4C, 0x8B, 0xDC, 0x53, 0x41, 0x55}, wardrobe, &g_wardrobe) ||
        !mod.hook(g_game->photo_frame, {0x48, 0x89, 0x5C, 0x24, 0x10}, photo_frame, &g_photo_frame) ||
        !mod.hook(g_game->photo_exit, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20}, photo_exit, &g_photo_exit) ||
        !mod.hook(g_game->photo_ui, {0x40, 0x56, 0x57, 0x41, 0x57}, photo_ui, &g_photo_ui)) return false;
    const uint8_t last = OURS;
    if (!patch(g_game->wardrobe_cmp + 2, &last, 1) || !patch(g_game->wardrobe_mov + 1, &last, 1)) return false;
    for (uint32_t t : {g_game->photo_rows, g_game->photo_defaults}) row(t, tomb::ROW_MAX) = OURS - 1;
    return g_ready = true;
}

std::string short_name(const std::string& s) {
    constexpr int ROOM = 26;
    size_t i = 0, cut = 0;
    for (int n = 0; i < s.size(); ++n) {
        if (n == ROOM - 3) cut = i;
        if (n == ROOM) return s.substr(0, cut) + "...";
        ++i;
        while (i < s.size() && (static_cast<uint8_t>(s[i]) & 0xC0) == 0x80) ++i;
    }
    return s;
}
void name(const std::string& utf8) { g_name = short_name(utf8); }

void set(bool on) {
    wear::put_on(on);
    g_before = on;
    g_sync = true;
}

void tick() {                            // Lara does not move in photo mode: if it is still open here it was left another way
    if (g_photo && !field<int32_t>(tomb::IFACE_PHOTO)) photo_closed();
}

}  // namespace menus
