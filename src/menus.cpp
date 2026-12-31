#include "menus.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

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
void (*g_changed)(int, bool, bool) = nullptr;
using Fn = int64_t (*)(int64_t, int64_t, int64_t, int64_t);
Fn g_set_outfit = nullptr, g_wardrobe = nullptr, g_photo_frame = nullptr, g_photo_exit = nullptr, g_photo_ui = nullptr,
   g_photo_apply = nullptr;

bool g_ready = false;                    // the lists can have them
bool g_offered = false;                  // the player wants them there
int g_picked = 0;                        // one of the game's chosen elsewhere, while photo mode is open
std::vector<std::string> g_names;        // (not changed any more once the lists have them: the game is given pointers to them)
bool g_sync = false;                     // chosen elsewhere: photo mode's list is to show it
bool g_listed = false;                   // the lists have them now
int g_which = 0;                         // of ours
bool g_in_list = false;                  // one of the lists runs: what it chooses is the player's choice
bool g_photo = false;                    // photo mode is open...
bool g_before = false;                   // ...and this was so before; the game forgets what is chosen there too
int g_which_before = 0, g_chosen_before = 0;     // (the last one of ours; what wear.h had)
int g_lent = 0;                          // the game's number of an outfit that the player does not have, for photo mode
int32_t g_keep = tomb::CLASSIC;          // the game's outfit under ours

template <class T> T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> T& field(uint32_t at) { return *reinterpret_cast<T*>(mem<uint8_t*>(g_game->iface) + at); }
int32_t& outfit() { return field<int32_t>(tomb::IFACE_OUTFIT); }
int32_t& row(uint32_t table, uint32_t at) { return mem<int32_t>(table + tomb::PHOTO_OUTFIT_ROW + at); }
int count() { return static_cast<int>(g_names.size()); }
const char* name() { return g_names[static_cast<size_t>(g_which)].c_str(); }
void take(int which) {
    if (which < count()) g_which = which;
    wear::choose(which);
}
// What she wears over the game's, as its lists count: ours are all one.
int number_over() { return wear::chosen() < count() ? OURS : wear::chosen() - count() + 1; }

// The name the game gives to one of its own.
std::string game_name(int number) {
    const uint32_t ours = g_game->our_text;
    if (number < tomb::FIRST_DLC)
        return mem<const char*>(ours + tomb::FIRST_TEXT + 8 * mem<uint32_t>(g_game->name_texts + 4 * static_cast<uint32_t>(number - 1)));
    const uint32_t i = static_cast<uint32_t>(number - tomb::FIRST_DLC);
    return std::string(mem<const char*>(ours + tomb::FIRST_FAMILY + 8 * (i / 3))) + " (" + mem<const char*>(ours + tomb::RANK_TEXT + 8 * (i % 3)) + ")";
}

// While one of the lists runs: the player has our outfit, and the two texts of the game's that its name is made of are ours. One is
// also in the names of the challenge outfits, so only when it is ours that is shown.
class Offer {
public:
    explicit Offer(bool shown) : had_(field<uint32_t>(tomb::IFACE_OWNED) & OUR_BIT), text_(mem<const char*>(g_game->our_text)),
                                 rank_(mem<const char*>(g_game->our_text + tomb::RANK_TEXT)) {
        field<uint32_t>(tomb::IFACE_OWNED) |= OUR_BIT;
        mem<const char*>(g_game->our_text) = name();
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

// While photo mode runs the player has the challenge outfit she wears without: the game would put another one on her.
class Lend {
public:
    Lend() : bit_(g_lent < tomb::FIRST_DLC ? 0 : 1u << (g_lent - tomb::FIRST_DLC) & ~field<uint32_t>(tomb::IFACE_OWNED)) {
        field<uint32_t>(tomb::IFACE_OWNED) |= bit_;
    }
    ~Lend() { field<uint32_t>(tomb::IFACE_OWNED) &= ~bit_; }
    Lend(const Lend&) = delete;
    Lend& operator=(const Lend&) = delete;

private:
    uint32_t bit_;
};

// Photo mode's list is as long as ours need: from this value on, one each. Only while the game looks up what it says are they all this one.
constexpr int32_t PHOTO_OURS = OURS - 1;
bool ours_in_photo() { return row(g_game->photo_rows, tomb::ROW_VALUE) >= PHOTO_OURS; }
class AsOne {
public:
    AsOne() : value_(row(g_game->photo_rows, tomb::ROW_VALUE)), had_(value_) { value_ = std::min(value_, PHOTO_OURS); }
    ~AsOne() { value_ = had_; }
    AsOne(const AsOne&) = delete;
    AsOne& operator=(const AsOne&) = delete;

private:
    int32_t& value_;
    int32_t had_;
};

// The game makes the outfit at IFACE_OUTFIT the one she has; from here on also after a choice in a list.
int64_t set_outfit(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (g_in_list) {
        const bool ours = outfit() == OURS;
        if (ours) outfit() = g_keep;
        wear::put_on(ours);
    }
    return g_set_outfit(a, b, c, d);
}

bool patch(uint32_t rva, const void* bytes, size_t n) {
    DWORD old;
    if (!VirtualProtect(g_base + rva, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(g_base + rva, bytes, n);
    VirtualProtect(g_base + rva, n, old, &old);
    return FlushInstructionCache(GetCurrentProcess(), g_base + rva, n) != 0;
}

// Where the lists end: after ours, or after the last of the game's.
bool list() {
    const bool on = g_offered && count() > 0;
    if (on == g_listed) return true;
    const uint8_t last = on ? OURS : OURS - 1;
    if (!patch(g_game->wardrobe_cmp + 2, &last, 1) || !patch(g_game->wardrobe_mov + 1, &last, 1)) return false;
    for (uint32_t t : {g_game->photo_rows, g_game->photo_defaults}) row(t, tomb::ROW_MAX) = on ? PHOTO_OURS + count() - 1 : PHOTO_OURS - 1;
    g_listed = on;
    return true;
}

int64_t wardrobe(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_ready) return g_wardrobe(a, b, c, d);
    list();
    const bool was = wear::is_on();
    const int which = g_which, chosen = wear::chosen();
    const int32_t had = outfit();
    int opens_on = 0;
    // All of ours have one place in this list. To step from one to the next, the game is told that it is at the place before, and steps
    // onto ours again: so it does all it does for another outfit.
    int32_t& place = mem<int32_t>(g_game->wardrobe_index);
    const bool gone = place == OURS && !g_listed;    // taken out of the list while it shows one of them
    if (gone) place = std::clamp(outfit(), 1, OURS - 1);
    const int32_t was_at = place;
    if (!mem<void*>(g_game->wardrobe_open)) {        // it opens now, on the outfit she has
        g_keep = outfit();
        if (was) outfit() = opens_on = number_over();
    } else if (g_listed) {
        const int32_t keys = mem<int32_t>(g_game->wardrobe_keys);
        const int step = keys & tomb::KEY_RIGHT ? 1 : keys & tomb::KEY_LEFT ? -1 : 0;
        if (step && place == OURS && which + step >= 0 && which + step < count()) {
            take(which + step);
            place -= step;
        } else if (step > 0 && place == OURS - 1) take(0);
        else if (step < 0 && place == 1) take(count() - 1);
    }
    const int32_t from = place;
    int64_t r;
    {
        std::optional<Offer> offer;
        if (g_listed) offer.emplace(false);
        g_in_list = true;
        r = g_wardrobe(a, b, c, d);
        g_in_list = false;
    }
    if (place == from) {                             // no step: the key was for another line of the page
        place = was_at;
        g_which = which;
        wear::choose(chosen);
    }
    for (int not_his : {OURS, opens_on}) {           // (it writes them at every frame)
        if (!not_his) continue;
        if (outfit() == not_his) outfit() = g_keep;
        if (field<uint8_t>(tomb::IFACE_PREFERRED) == not_his) field<uint8_t>(tomb::IFACE_PREFERRED) = static_cast<uint8_t>(g_keep);
    }
    // Its name. (Only after this frame it is known which one is shown; the texts are drawn later. Each has 512 bytes.)
    if (const Text* t = mem<Text*>(g_game->wardrobe_text); t && (t->flags & 1)) {
        if (place == OURS) snprintf(t->string, 512, "%s (%s)", name(), RANK);
        else if (gone && place == from) snprintf(t->string, 512, "%s", game_name(place).c_str());
    }
    if (wear::is_on() != was || wear::chosen() != chosen || (!was && outfit() != had)) g_changed(wear::chosen(), wear::is_on(), true);
    wear::settle();
    return r;
}

// Where she is in photo mode's list.
int photo_value() { return !wear::is_on() ? outfit() - 1 : number_over() == OURS ? PHOTO_OURS + g_which : number_over() - 1; }

int64_t photo_frame(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_ready) return g_photo_frame(a, b, c, d);
    list();
    if (!g_photo) {                                  // its first
        g_photo = true;
        g_before = wear::is_on();
        g_which_before = g_which;
        g_chosen_before = wear::chosen();
        g_lent = g_before && number_over() != OURS ? number_over() : 0;
        g_picked = 0;
        g_keep = outfit();
        if (g_before) row(g_game->photo_defaults, tomb::ROW_VALUE) = photo_value();      // (the game has just set it to its own)
        g_sync = true;
    }
    if (const int n = std::exchange(g_picked, 0); n && wear::ready(n)) {      // as the game does it here
        g_lent = n;
        wear::put_on(false);
        outfit() = n;
        g_set_outfit(0, 0, 0, 0);
    }
    if (std::exchange(g_sync, false)) row(g_game->photo_rows, tomb::ROW_VALUE) = photo_value();
    const bool was = wear::is_on();
    const int chosen = wear::chosen();
    int64_t r;
    {
        const Lend lend;
        std::optional<Offer> offer;
        if (g_listed) offer.emplace(ours_in_photo());
        g_in_list = true;
        r = g_photo_frame(a, b, c, d);
        g_in_list = false;
    }
    if (g_photo && (wear::is_on() != was || wear::chosen() != chosen)) g_changed(wear::chosen(), wear::is_on(), false);
    wear::settle();
    return r;
}

int64_t photo_apply(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (!g_in_list || !ours_in_photo()) return g_photo_apply(a, b, c, d);
    take(row(g_game->photo_rows, tomb::ROW_VALUE) - PHOTO_OURS);
    const AsOne one;
    return g_photo_apply(a, b, c, d);
}

void photo_closed() {
    g_photo = false;
    g_lent = 0;
    if (wear::is_on() != g_before || wear::chosen() != g_chosen_before) {
        g_which = g_which_before;
        wear::choose(g_chosen_before);
        wear::put_on(g_before);
        g_changed(g_chosen_before, g_before, false);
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
    const Lend lend;
    std::optional<Offer> offer;
    if (g_listed) offer.emplace(ours_in_photo());
    const AsOne one;
    return g_photo_ui(a, b, c, d);                   // (it draws its texts itself)
}

}  // namespace

bool install(trml::Mod& mod, const std::vector<std::string>& labels, void (*changed)(int, bool, bool)) {
    g_game = tomb::game(trml::game(), trml::build());
    if (!g_game) return false;
    g_base = trml::game_base();
    g_changed = changed;
    const bool gog = g_game->build == TRML_BUILD_GOG;      // (two of these begin with other instructions there)
    for (const auto& l : labels) g_names.push_back(short_name(l));
    // Where the lists end: both are to be as we know them before anything is changed.
    static constexpr uint8_t LAST = OURS - 1, CMP[] = {0x83, 0xF8, LAST}, MOV[] = {0xB8, LAST, 0, 0, 0};
    if (memcmp(g_base + g_game->wardrobe_cmp, CMP, sizeof CMP) != 0 || memcmp(g_base + g_game->wardrobe_mov, MOV, sizeof MOV) != 0) return false;
    for (uint32_t t : {g_game->photo_rows, g_game->photo_defaults})
        if (row(t, tomb::ROW_LABEL) != 77 || row(t, tomb::ROW_MAX) != LAST - 1) return false;
    if (!mod.hook(g_game->set_outfit, {0x4C, 0x8B, 0xDC, 0x57, 0x41, 0x57}, set_outfit, &g_set_outfit) ||
        !mod.hook(g_game->wardrobe, {0x4C, 0x8B, 0xDC, uint8_t(gog ? 0x56 : 0x53), 0x41, 0x55}, wardrobe, &g_wardrobe) ||
        !mod.hook(g_game->photo_frame, {0x48, 0x89, 0x5C, 0x24, 0x10}, photo_frame, &g_photo_frame) ||
        !mod.hook(g_game->photo_exit, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20}, photo_exit, &g_photo_exit) ||
        !(gog ? mod.hook(g_game->photo_ui, {0x40, 0x57, 0x41, 0x55, 0x41, 0x57}, photo_ui, &g_photo_ui)
              : mod.hook(g_game->photo_ui, {0x40, 0x56, 0x57, 0x41, 0x57}, photo_ui, &g_photo_ui)) ||
        !mod.hook(g_game->photo_apply, {0x40, 0x55, 0x56, 0x48, 0x83, 0xEC, 0x28}, photo_apply, &g_photo_apply)) return false;
    return g_ready = list();
}

std::string short_name(const std::string& s) {
    constexpr size_t ROOM = 26, HEAD = 11, TAIL = ROOM - 3 - HEAD;
    std::vector<size_t> letters;             // where each begins
    for (size_t i = 0; i < s.size(); ++i)
        if ((static_cast<uint8_t>(s[i]) & 0xC0) != 0x80) letters.push_back(i);
    if (letters.size() <= ROOM) return s;
    std::string head = s.substr(0, letters[HEAD]), tail = s.substr(letters[letters.size() - TAIL]);
    while (!head.empty() && head.back() == ' ') head.pop_back();
    tail.erase(0, tail.find_first_not_of(' '));
    return head + "..." + tail;
}

void offer(bool on) { g_offered = on; }

void choose(int which) {
    g_picked = 0;
    take(which);
    g_which_before = g_which;
    g_chosen_before = which;
    g_sync = true;
}

void set(bool on) {
    wear::put_on(on);
    g_before = on;
    g_which_before = g_which;
    g_chosen_before = wear::chosen();
    g_sync = true;
}

void pick(int number) {
    if (g_photo) g_picked = number;
}

void tick() {                            // Lara does not move in photo mode: if it is still open here it was left another way
    if (g_photo && !field<int32_t>(tomb::IFACE_PHOTO)) photo_closed();
}

}  // namespace menus
