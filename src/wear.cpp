#include "wear.h"

#include <algorithm>
#include <cstring>
#include <set>

#include "files.h"
#include "games.h"

namespace wear {
namespace {

using tomb::Slot;

const tomb::Game* g_game = nullptr;
uint8_t* g_base = nullptr;
const packs::Library* g_lib = nullptr;
void (*g_load_slot)(Slot*) = nullptr;
int64_t (*g_draw_lara)(void*) = nullptr;
int64_t (*g_hair)(int64_t, int64_t, int64_t, int64_t) = nullptr;

int g_chosen = -1, g_hands = AS_GAME;
bool g_on = false;
int wanted() { return g_on ? g_chosen : -1; }
Result g_result = NOTHING;
int g_worn = -1;                         // what the models are of now
Slot g_mine = {};                        // the outfit
bool g_level_loading = false;            // the exe is still to load the whole list of textures
bool g_busy = false;                     // load_slot is called from here

struct Part { Slot* slot; const char* name; };
std::vector<Part> g_parts;               // the models of hers that this level has, by the names the game gave them

template <class T> T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
uint8_t* iface() { return mem<uint8_t*>(g_game->iface); }
Slot* slots() { return &mem<Slot>(g_game->outfits); }
template <class T> T& field(uint32_t at) { return *reinterpret_cast<T*>(iface() + at); }
int game_now() { return field<int (*)()>(tomb::IFACE_GET_GAME)(); }
void set_game(int n) { field<void (*)(int)>(tomb::IFACE_SET_GAME)(n); }

// ---- memory ----

// The game keeps the smaller parts of a model in memory it only gives back all at once, for a new level, and does not check that
// there is enough. So what is loaded from here gets memory of its own, until another model takes its place or the level ends.
constexpr size_t MODEL_MEMORY = 16u << 20;       // twice the largest of the game's files; what is not used is given back at once
struct Memory { void* at; const Slot* of; };
std::vector<Memory> g_memory;                    // of the models there are now
// Those of models that are gone go one change later, and those of the level before one level later: nothing can still use them then.
std::vector<void*> g_gone, g_gone_before, g_level_before;

void give_back(std::vector<void*>& those) {
    for (void* p : those) VirtualFree(p, 0, MEM_RELEASE);
    those.clear();
}
void take_off(Slot& s) {
    if (s.mesh) field<void (*)(void*)>(tomb::IFACE_FREE_MESH)(s.mesh);
    s.mesh = nullptr;
    std::erase_if(g_memory, [&](const Memory& m) {
        if (m.of == &s) g_gone.push_back(m.at);
        return m.of == &s;
    });
}

class OwnMemory {
public:
    explicit OwnMemory(const Slot* of, size_t file = 0)      // (what the game keeps there is less than the whole file)
        : of_(of), size_(std::max(MODEL_MEMORY, (file + 0xFFF) & ~size_t(0xFFF))),
          at_(static_cast<uint8_t*>(VirtualAlloc(nullptr, size_, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))),
          next_(mem<uint8_t*>(g_game->pool_next)), left_(mem<int32_t>(g_game->pool_left)), used_(mem<int32_t>(g_game->pool_used)) {
        if (!at_) return;
        mem<uint8_t*>(g_game->pool_next) = at_;
        mem<int32_t>(g_game->pool_left) = static_cast<int32_t>(size_);
    }
    ~OwnMemory() {
        if (!at_) return;
        const size_t kept = (static_cast<size_t>(mem<uint8_t*>(g_game->pool_next) - at_) + 0xFFF) & ~size_t(0xFFF);
        mem<uint8_t*>(g_game->pool_next) = next_;
        mem<int32_t>(g_game->pool_left) = left_;
        mem<int32_t>(g_game->pool_used) = used_;
        if (!kept) { VirtualFree(at_, 0, MEM_RELEASE); return; }
        if (kept < size_) VirtualFree(at_ + kept, size_ - kept, MEM_DECOMMIT);
        g_memory.push_back({at_, of_});
    }
    OwnMemory(const OwnMemory&) = delete;
    OwnMemory& operator=(const OwnMemory&) = delete;
    explicit operator bool() const { return at_ != nullptr; }

private:
    const Slot* of_;
    size_t size_;
    uint8_t* at_;
    uint8_t* next_;
    int32_t left_, used_;
};

// ---- textures ----

std::vector<int> g_places;               // places in the level's list that are ours to use again
std::set<uint16_t> g_needed;             // the textures of what she wears

void load_textures(int first, int count) {
    if (count > 0 && !g_level_loading)
        field<void (*)(const char*, uint16_t*, uint16_t, uint16_t)>(tomb::IFACE_LOAD_TEX)(
            "", &mem<uint16_t>(g_game->tex_ids), static_cast<uint16_t>(first), static_cast<uint16_t>(count));
}

// Puts those of a pack into the level's list, in places of the outfit before if there are any: the list only ever grows, and
// changing outfits would fill it. False = no room, and nothing was changed.
bool place(const std::vector<uint16_t>& ids) {
    uint16_t* list = &mem<uint16_t>(g_game->tex_ids);
    uint16_t& count = mem<uint16_t>(g_game->tex_count);
    g_needed.insert(ids.begin(), ids.end());
    std::vector<uint16_t> missing;
    int others = 0;                      // the game's own that are not there: its loader adds them
    for (uint16_t id : ids) {
        if (std::find(list, list + count, id) != list + count || std::find(missing.begin(), missing.end(), id) != missing.end()) continue;
        if (id >= packs::VIRTUAL && id < packs::VIRTUAL_END) missing.push_back(id);
        else ++others;
    }
    std::vector<int> free;
    for (int p : g_places)
        if (!g_needed.count(list[p])) free.push_back(p);
    const int more = std::max(0, static_cast<int>(missing.size()) - static_cast<int>(free.size()));
    if (count + more + others > tomb::MAX_TEXTURES) return false;
    for (size_t i = 0; i < missing.size(); ++i) {
        int p;
        if (i < free.size()) p = free[i];
        else {
            p = count++;
            g_places.push_back(p);
        }
        list[p] = missing[i];
        load_textures(p, 1);
    }
    return true;
}

// ---- models ----

void load(Slot* s) {                     // the game's own way
    g_busy = true;
    const uint16_t before = mem<uint16_t>(g_game->tex_count);
    const int32_t dlc = field<int32_t>(tomb::IFACE_DLC);
    field<int32_t>(tomb::IFACE_DLC) = 0;
    g_load_slot(s);
    field<int32_t>(tomb::IFACE_DLC) = dlc;
    load_textures(before, mem<uint16_t>(g_game->tex_count) - before);
    g_busy = false;
}

Result load_file(Slot* s, const packs::fs::path& file, const packs::Pack& pack) {
    std::vector<uint8_t> model = packs::read(file);
    std::vector<uint16_t> ids;
    if (const char* why = packs::prepare(model, pack.textures, &ids)) {
        trml::log("%s: %s", packs::utf8(file.wstring()).c_str(), why);
        return BAD_FILE;
    }
    if (!place(ids)) {
        trml::log("%s: no room for its textures, the level has %d", packs::utf8(file.wstring()).c_str(), mem<uint16_t>(g_game->tex_count));
        return NO_ROOM;
    }
    OwnMemory memory(s, model.size());
    if (!memory) return BAD_FILE;
    const char* name = s->name;
    s->name = files::NAME;
    s->mesh = nullptr;
    files::offer(&model);
    load(s);
    files::offer(nullptr);
    s->name = name;
    if (!s->mesh) trml::log("%s: the game did not load it", packs::utf8(file.wstring()).c_str());
    return s->mesh ? WORN : BAD_FILE;
}

// Is the model of one of the game's there, and its textures?
bool has(int number) {
    return slots()[number].mesh && (number < tomb::FIRST_DLC || mem<int32_t>(g_game->dlc_loaded) == number);
}
// One of the game's own, in its slot and with the function that puts it on: that does nothing any more when the game calls it.
Result load_game(int number) {
    if (has(number)) return WORN;
    Slot& s = slots()[number];
    if (!s.name) return BAD_FILE;
    size_t size = 0;
    if (number < tomb::FIRST_DLC) {                          // its textures go into the level's list; those of a challenge have their own
        std::vector<uint8_t> model = packs::read(g_lib->items / (std::string(s.name) + ".TRM"));
        size = model.size();
        std::vector<uint16_t> ids;
        if (const char* why = packs::prepare(model, {}, &ids)) {
            trml::log("%s: %s", s.name, why);
            return BAD_FILE;
        }
        const uint16_t* list = &mem<uint16_t>(g_game->tex_ids);
        const int count = mem<uint16_t>(g_game->tex_count);
        const std::set<uint16_t> all(ids.begin(), ids.end());
        const auto more = std::count_if(all.begin(), all.end(), [&](uint16_t id) { return std::find(list, list + count, id) == list + count; });
        if (count + more > tomb::MAX_TEXTURES) {
            trml::log("%s: no room for its textures, the level has %d", s.name, count);
            return NO_ROOM;
        }
    } else for (int i = tomb::FIRST_DLC; i < tomb::OUTFITS; ++i)
        if (slots()[i].mesh) take_off(slots()[i]);           // without its textures it is of no use
    OwnMemory memory(&s, size);
    if (!memory) return BAD_FILE;
    int32_t& outfit = field<int32_t>(tomb::IFACE_OUTFIT);
    const int32_t had = outfit;
    outfit = number;
    g_busy = true;
    reinterpret_cast<void (*)()>(g_base + g_game->set_outfit)();
    g_busy = false;
    outfit = had;
    return s.mesh ? WORN : BAD_FILE;
}

const packs::Outfit* worn() { return g_worn < 0 ? nullptr : &g_lib->outfits[static_cast<size_t>(g_worn)]; }
const packs::fs::path* part_of(int outfit, const char* name) {
    if (outfit < 0 || g_lib->outfits[static_cast<size_t>(outfit)].game) return nullptr;
    const auto& parts = g_lib->packs[static_cast<size_t>(g_lib->outfits[static_cast<size_t>(outfit)].pack)].parts;
    const auto it = parts.find(name);
    return it == parts.end() ? nullptr : &it->second;
}
const packs::Pack& pack_of(const packs::Outfit& o) { return g_lib->packs[static_cast<size_t>(o.pack)]; }

void load_mine() {
    take_off(g_mine);
    g_mine = {};
    if (const packs::Outfit* o = worn()) {
        const Result r = o->game ? load_game(o->game) : load_file(&g_mine, o->file, pack_of(*o));
        g_result = r;
        trml::log("%s: %s", o->label.c_str(), r == WORN ? "worn" : "not worn");
    } else g_result = NOTHING;
}

void forget() {                          // what went the time before last
    give_back(g_gone_before);
    g_gone_before.swap(g_gone);
}

// Another outfit in the middle of a level.
void change(int to) {
    const int from = g_worn;
    g_worn = to;
    forget();
    // What it needs, before any is loaded: only what is not needed gives its place.
    g_needed.clear();
    auto need = [&](const packs::fs::path& file) {
        std::vector<uint8_t> b = packs::read(file);
        std::vector<uint16_t> ids;
        if (!packs::prepare(b, pack_of(*worn()).textures, &ids)) g_needed.insert(ids.begin(), ids.end());
    };
    if (worn() && !worn()->game) {
        need(worn()->file);
        for (const Part& p : g_parts)
            if (const auto* f = part_of(to, p.name)) need(*f);
    }
    load_mine();
    if (g_result != WORN) g_worn = -1;   // then her hands and head are the game's too
    const int now = game_now();
    for (const Part& p : g_parts) {
        if (p.slot->name != p.name) continue;                // (the game has used it for something else)
        const auto* f = part_of(g_worn, p.name);
        if (!f && !part_of(from, p.name)) continue;
        take_off(*p.slot);
        if (f && load_file(p.slot, *f, pack_of(*worn())) == WORN) continue;
        // The game's own again. Lara's files are in the first game's folder, but for her heads in the cutscenes.
        OwnMemory memory(p.slot);
        if (!memory) continue;
        if (strncmp(p.name, "PLAYER_", 7) != 0 && strncmp(p.name, "LARA_", 5) != 0) set_game(0);
        load(p.slot);
        set_game(now);
    }
    g_worn = to;                         // (not asked for again if it failed)
}

// ---- in the place of the game's functions ----

void load_slot(Slot* s) {
    if (g_busy) return g_load_slot(s);
    const bool first = s == &mem<Slot>(g_game->outfits);     // her hair: the first model of hers a level loads
    if (first) {
        give_back(g_level_before);
        for (auto* those : {&g_gone, &g_gone_before}) {
            g_level_before.insert(g_level_before.end(), those->begin(), those->end());
            those->clear();
        }
        for (const Memory& m : g_memory) g_level_before.push_back(m.at);
        g_memory.clear();
        g_parts.clear();
        g_places.clear();
        g_needed.clear();
        g_level_loading = true;
        g_worn = wanted();
        if (worn() && worn()->game) g_worn = -1;     // at the first tick: the game's function for it is not for now
        load_mine();
    }
    if (s->name && packs::is_part(s->name)) {
        g_parts.push_back({s, s->name});
        const auto* f = g_result == WORN ? part_of(g_worn, s->name) : nullptr;
        if (f && load_file(s, *f, pack_of(*worn())) == WORN) return;
    }
    g_load_slot(s);
}

// One of the game's outfits whose place ours takes while she is drawn: with the hands wanted, and holsters where she has them.
int stand_in(int outfit) {
    if (outfit < 1 || outfit >= tomb::OUTFITS) outfit = tomb::CLASSIC;
    const bool has = outfit <= 32 && (tomb::BARE_HANDS >> outfit & 1) != 0;
    const bool bare = g_hands == AS_GAME ? has : g_hands == BARE;
    if (outfit < tomb::FIRST_DLC && bare == has) return outfit;
    return bare ? tomb::VEGAS : tomb::CLASSIC;
}

// The outfit of the game's that she wears over the one it knows of; 0 = none. For the game she has it only while it draws her.
int over() { return worn() && worn()->game && g_result == WORN && has(worn()->game) ? worn()->game : 0; }
class As {
public:
    explicit As(int number) : outfit_(field<int32_t>(tomb::IFACE_OUTFIT)), had_(outfit_) { if (number) outfit_ = number; }
    ~As() { outfit_ = had_; }
    As(const As&) = delete;
    As& operator=(const As&) = delete;

private:
    int32_t& outfit_;
    int32_t had_;
};

int64_t hair(int64_t a, int64_t b, int64_t c, int64_t d) {
    const As as(over());
    return g_hair(a, b, c, d);
}

int64_t draw_lara(void* item) {
    if (const int number = over()) {
        const As as(number);
        return g_draw_lara(item);
    }
    if (!g_mine.mesh) return g_draw_lara(item);
    int32_t& outfit = field<int32_t>(tomb::IFACE_OUTFIT);
    const int32_t game_outfit = outfit;
    Slot& slot = slots()[stand_in(game_outfit)];
    const Slot game_slot = slot;
    slot = g_mine;
    outfit = static_cast<int32_t>(&slot - slots());
    const int64_t r = g_draw_lara(item);
    outfit = game_outfit;
    slot = game_slot;
    return r;
}

}  // namespace

bool install(trml::Mod& mod, const packs::Library* library) {
    g_game = tomb::game(trml::game(), trml::build());
    if (!g_game) return false;
    g_base = trml::game_base();
    g_lib = library;
    if (!files::install(reinterpret_cast<HMODULE>(g_base), &library->textures, packs::VIRTUAL,
                        [] { return iface() && game_now() == g_game->number - 1; })) {
        trml::log("the game does not open its files as expected");
        return false;
    }
    // How hair starts: in I; in II and III on GOG, where two registers are saved and the next instruction is whole; and on Steam.
    const bool gog = g_game->build == TRML_BUILD_GOG;
    if (!mod.hook(g_game->load_slot, LOAD_SLOT_BYTES, load_slot, &g_load_slot) ||
        !mod.hook(g_game->draw_lara, DRAW_LARA_BYTES, draw_lara, &g_draw_lara) ||
        !(g_game->number == 1 ? mod.hook(g_game->hair, {0x40, 0x55, 0x53, 0x41, 0x54}, hair, &g_hair)
          : gog ? mod.hook(g_game->hair, {0x40, 0x53, 0x41, 0x55, 0x48, 0x81, 0xEC, 0x58, 0x01, 0, 0}, hair, &g_hair)
                : mod.hook(g_game->hair, {0x40, 0x53, 0x55, 0x41, 0x55}, hair, &g_hair))) {
        trml::log("another mod has already changed how Lara is loaded or drawn");
        return false;
    }
    return true;
}
void choose(int outfit) { g_chosen = outfit; }
int chosen() { return g_chosen; }
void put_on(bool on) { g_on = on; }
bool is_on() { return g_on; }
void hands(int kind) { g_hands = kind; }
Result result() { return g_result; }
bool ready(int number) {
    if (has(number)) return true;
    forget();
    return load_game(number) == WORN;
}
void tick() {
    g_level_loading = false;
    settle();
}
void settle() {
    const int to = wanted();
    if (to != g_worn && !g_level_loading && trml::in_level()) change(to);
}

}  // namespace wear
