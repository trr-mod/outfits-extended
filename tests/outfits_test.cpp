// The outfits mod on the code of a game's own DLL (a copy, not started): outfits_test <the game: 1, 2, 3> <its DLL> <the games'
// folder, only read> <part> [<a folder of packs>], in an empty folder. The parts: "menus", the game's lists of outfits and its saved
// games; "models", what is loaded and drawn; "alone", the mod without any pack. The game's functions load a level's models, draw Lara and
// free it all again; the exe's part, meshes, textures and the renderer, is played by the test, which checks for each model
// drawn that every texture it uses is the right file. Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../src/files.h"
#include "../src/games.h"
#include "../src/menus.h"
#include "../src/packs.h"
#include "../src/wear.h"
#include "build.h"
#include "check.h"
#include "hook.h"

namespace fs = std::filesystem;
using tomb::Slot;
using Bytes = std::vector<uint8_t>;

extern "C" int trml_mod_init(const TrmlHost*, TrmlMod*);

// ---- a loader of our own ----

struct Row { TrmlRow row; double value; std::string text; std::vector<std::string> options; bool enabled = true; };
static std::map<std::string, Row> g_rows;
static std::map<std::string, double> g_set = {{"always", 1}};     // what the player had set the last time
static TrmlTickFn g_tick = nullptr;
static uint8_t* g_base = nullptr;
static int g_number = 1, g_in_level = 1;
static uint32_t g_build = TRML_BUILD_STEAM;             // Steam's game or GOG's: that of the DLL build.ps1 has found
static bool gog() { return g_build == TRML_BUILD_GOG; }
static std::string g_log, g_about;                      // the page's text
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; },
    [](TrmlMod*, const char*, const char*, int32_t) { return 1; },
    [](TrmlMod*, const TrmlRow* r) {
        Row w = {*r, r->value, r->unit ? r->unit : "", {}};
        for (int i = 0; i < r->option_count; ++i) w.options.push_back(r->options[i]);
        if (g_set.count(r->id)) w.value = g_set.at(r->id);
        g_rows[r->id] = w;
        return 1;
    },
    [](TrmlMod*, const char* id) { return g_rows.at(id).value; },
    [](TrmlMod*, const char* id, double v) { g_rows.at(id).value = v; return 1; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).text = t; return 1; },
    [](TrmlMod*, const char* id, int on) { g_rows.at(id).enabled = on != 0; return 1; },
    [](TrmlMod*, TrmlTickFn f, void*) { g_tick = f; return 1; },
    [] { return g_in_level; },
    [] { return uint32_t(1) << (g_number - 1); },
    [] { return g_base; },
    [] { return "en"; },
    [](TrmlMod*, const TrmlView*) { return 0; },
    [](TrmlMod*, const char*, int) { return 0; },
    [](TrmlMod*, const char*, char*, int) { return 0; },
    nullptr,                                            // (the mod's hooks are ordinary functions: hook_kept)
    [](TrmlMod*, const char* en) { return en; },
    [](TrmlMod*, const char* id, const char* t) { if (!*id) g_about = t; return 1; },
    [] { return 0; },
    [](const TrmlFrame*, const TrmlText*) { return 0; },
    [](const TrmlFrame*, const TrmlRect*, int32_t, int32_t) { return 0; },
    [] { return g_build; },
    [](TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original, int32_t result) {
        return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original, result) ? 1 : 0;
    }};

static void pick(const char* id, double v) {
    Row& r = g_rows.at(id);
    r.value = v;
    r.row.on_change(r.row.user, id, v);
}
// The list in the menu: the game's own, by number from 1 on, then those of the packs.
constexpr int OWN = tomb::OUTFITS - 1;
static int shown() { return static_cast<int>(g_rows.at("outfit").value); }
static bool shows_modded() { return shown() >= OWN; }
static void wear_mod(int k) { pick("outfit", OWN + k); }
static void wear_own(int number) { pick("outfit", number - 1); }
static void off() { pick("modded", 0); pick("modded", 1); }     // the game's again
static void press(const char* id) { const Row& r = g_rows.at(id); r.row.on_press(r.row.user, id); }
static int option(const std::string& label) {                   // of the packs, from 0
    const auto& o = g_rows.at("outfit").options;
    const auto it = std::find(o.begin(), o.end(), label);
    CHECK(it != o.end());
    if (it == o.end()) printf("    no outfit '%s'\n", label.c_str());
    return it == o.end() ? 0 : static_cast<int>(it - o.begin()) - OWN;
}

// ---- the game, and the exe's part ----

// Only for this test: load the models of a level; free them; the renderer of one model; the objects. Steam's, then GOG's.
struct Places { uint32_t load_all, free_all, render, objects; };
static constexpr Places PLACES[2][3] = {
    {{0x0966B0, 0x095050, 0x06C880, 0x420DA0}, {0x0D1EA0, 0x0D0840, 0x09D6F0, 0x45EF00}, {0x118F30, 0x1178D0, 0x0EA6B0, 0x4C0D40}},
    {{0x096510, 0x094EA0, 0x06C400, 0x41FE60}, {0x0D1C00, 0x0D0590, 0x09D730, 0x45DFC0}, {0x117190, 0x115B20, 0x0E86B0, 0x4BDE00}}};
static const Places* P;
static const tomb::Game* G;
static fs::path g_games;
static uint8_t g_table[0x1000];
static int g_folder = 0;                             // which game's files, from 0
static Bytes g_scratch(160u << 20), g_pool(64u << 20);
template <class T> static T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> static T& field(uint32_t at) { return *reinterpret_cast<T*>(g_table + at); }

struct Mesh { std::set<int> layers; };               // the layers of its vertices: from 1, 0 = none
static std::map<void*, std::unique_ptr<Mesh>> g_meshes;
static int g_bad_frees = 0;
static void* make_mesh(void* data, int, int) {
    auto m = std::make_unique<Mesh>();
    const auto* n = static_cast<const int32_t*>(data);
    const uint8_t* v = reinterpret_cast<const uint8_t*>(n + 2) + (n[0] + 1) / 2 * 4;
    for (int i = 0; i < n[1]; ++i) m->layers.insert(*reinterpret_cast<const int16_t*>(v + i * 28 + 0x12));
    void* p = m.get();
    g_meshes[p] = std::move(m);
    return p;
}
static void free_mesh(void* p) { if (p && !g_meshes.erase(p)) ++g_bad_frees; }

static std::map<int, Bytes> g_layers;                // what the exe has in its array of textures
static Bytes open_and_read(const wchar_t* path) {    // through this program's table of imports, as the exe does it
    const HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    Bytes b(GetFileSize(h, nullptr));
    DWORD n = 0;
    CHECK(ReadFile(h, b.data(), static_cast<DWORD>(b.size()), &n, nullptr) && n == b.size());
    CloseHandle(h);
    return b;
}
static void load_textures(const char*, uint16_t* list, uint16_t first, uint16_t count) {
    for (int i = first; i < first + count && i < 0x180; ++i) {
        const int id = list[i], folder = id >= 8000 && id < 9000 ? 0 : g_folder, was = g_folder;
        g_folder = folder;
        g_layers[i + 1] = open_and_read((g_games / std::to_wstring(folder + 1) / L"TEX" / (std::to_wstring(id) + L".DDS")).c_str());
        g_folder = was;
    }
}

struct Drawn { std::string name; void* mesh; bool dlc_textures; };
static std::vector<Drawn> g_drawn;
static int64_t render(uint8_t*, int) {
    const Slot& s = *reinterpret_cast<Slot*>(g_base + P->objects + 0x58);
    g_drawn.push_back({s.name ? s.name : "", s.mesh, field<int32_t>(0xAE0) != 0 || s.dlc});
    CHECK(g_meshes.count(s.mesh) == 1);              // never one that was freed
    return 0;
}

static uint16_t& tex_count() { return mem<uint16_t>(G->tex_count); }
static uint16_t* tex_ids() { return &mem<uint16_t>(G->tex_ids); }
static Slot* outfits() { return &mem<Slot>(G->outfits); }

static void models(int textures = 100) {             // those of a new level, as the game loads them
    reinterpret_cast<void (*)()>(g_base + P->free_all)();
    g_layers.clear();
    mem<uint8_t*>(G->pool_next) = g_pool.data();
    mem<int32_t>(G->pool_left) = static_cast<int32_t>(g_pool.size());
    mem<int32_t>(G->pool_used) = 0;
    for (int i = 0; i < textures; ++i) tex_ids()[i] = static_cast<uint16_t>(20000 + i);
    tex_count() = static_cast<uint16_t>(textures);
    field<int32_t>(0x340) = 2;
    reinterpret_cast<void (*)()>(g_base + P->load_all)();
    CHECK(g_folder == g_number - 1);
    load_textures("", tex_ids(), 0, std::min<uint16_t>(tex_count(), 0x17F));
}
static void level(int outfit, int textures = 100) {  // a new one, that gives her this outfit
    field<int32_t>(tomb::IFACE_LEVEL_OUTFIT) = field<int32_t>(tomb::IFACE_OUTFIT) = outfit;
    models(textures);
    g_tick(nullptr, TRML_TICK_PRE);
}
static void draw() {
    static uint8_t item[0xE50];
    memset(item, 0, sizeof item);
    g_drawn.clear();
    const int32_t outfit = field<int32_t>(tomb::IFACE_OUTFIT);
    const Bytes before(reinterpret_cast<uint8_t*>(outfits()), reinterpret_cast<uint8_t*>(outfits() + tomb::OUTFITS));
    reinterpret_cast<void (*)(void*)>(g_base + G->draw_lara)(item);
    CHECK(field<int32_t>(tomb::IFACE_OUTFIT) == outfit);                                  // the game's choice stays
    CHECK(memcmp(before.data(), outfits(), before.size()) == 0);
}
static void* body() { return g_drawn.empty() ? nullptr : g_drawn[0].mesh; }
static const Drawn* drawn(const std::string& name) {
    for (const Drawn& d : g_drawn) if (d.name == name) return &d;
    return nullptr;
}
static int models_memory() {                         // how many blocks the mod has taken for models: 16 MB of addresses each
    int n = 0;
    size_t size = 0;
    void* of = nullptr;
    MEMORY_BASIC_INFORMATION m;
    for (uint8_t* p = nullptr; VirtualQuery(p, &m, sizeof m); p = static_cast<uint8_t*>(m.BaseAddress) + m.RegionSize) {
        if (m.State == MEM_FREE || m.AllocationBase != of) n += size == 16u << 20, size = 0;
        if (m.State == MEM_FREE) { of = nullptr; continue; }
        of = m.AllocationBase;
        size += m.Type == MEM_PRIVATE ? m.RegionSize : 0;
    }
    return n;
}
static const packs::Library* g_check_lib = nullptr;
static const Bytes& pack_texture(size_t i) {         // (read once: they are looked at again and again)
    static std::map<size_t, Bytes> read;
    const auto it = read.find(i);
    return it != read.end() ? it->second : read[i] = packs::read(g_check_lib->textures.at(i));
}
// Every texture of the model is loaded, and is `file` of the pack where the pack has one of that number.
static bool textures_right(void* mesh, int* of_pack = nullptr) {
    const auto it = g_meshes.find(mesh);
    if (it == g_meshes.end()) return false;
    int ours = 0;
    for (int l : it->second->layers) {
        if (!l) continue;
        if (l > tex_count() || g_layers[l].empty()) { printf("    layer %d has no picture (id %d)\n", l, tex_ids()[l - 1]); return false; }
        const int id = tex_ids()[l - 1];
        if (id >= packs::VIRTUAL && id < packs::VIRTUAL_END) {
            ++ours;
            if (g_layers[l] != pack_texture(static_cast<size_t>(id - packs::VIRTUAL))) return false;
        }
    }
    if (of_pack) *of_pack = ours;
    return true;
}

// ---- the checks ----

static void put(const fs::path& to, const Bytes& b) {
    fs::create_directories(to.parent_path());
    std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
static Bytes picture(uint8_t fill) {                 // a texture as the game's are
    Bytes b(349672, fill);
    memset(b.data(), 0, 148);
    memcpy(b.data(), "DDS ", 4);
    auto set = [&](int o, uint32_t v) { memcpy(&b[static_cast<size_t>(o)], &v, 4); };
    set(12, 512); set(16, 512); set(28, 6); set(80, 4); set(128, 98);
    memcpy(&b[84], "DX10", 4);
    return b;
}
static Bytes small_model(std::vector<uint16_t> ids, uint8_t layer = 1) {   // a triangle
    Bytes b;
    auto u32 = [&](uint32_t v) { b.insert(b.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4); };
    u32(0x024D5254); u32(0); u32(static_cast<uint32_t>(ids.size()));
    if (ids.size() % 2) ids.push_back(0);
    b.insert(b.end(), reinterpret_cast<uint8_t*>(ids.data()), reinterpret_cast<uint8_t*>(ids.data() + ids.size()));
    u32(0); u32(3); u32(3); u32(0x00010000); u32(2);
    for (int i = 0; i < 3; ++i) {
        b.insert(b.end(), 24, 0);
        b[b.size() - 24 + 15] = layer;
    }
    return b;
}

static void files_and_names() {
    CHECK(packs::clean_name(L"Home Outfit 1159 1 2026-12-19T12-51Z oYQB3wfLj") == L"Home Outfit");
    CHECK(packs::clean_name(L"Tomb Raider - AIO - Underworld-954-1-2-1-1759043090") == L"Tomb Raider - AIO - Underworld");
    CHECK(packs::clean_name(L"Agent 47") == L"Agent 47" && packs::clean_name(L"Dress") == L"Dress" && packs::clean_name(L"12-34") == L"12-34");
    CHECK(packs::nice_name("OUTFIT_TRU_JUNGLE_SHORTS") == "TRU Jungle Shorts" && packs::nice_name("OUTFIT_TR_ASCENSION") == "TR Ascension");
    CHECK(menus::short_name("Home Outfit") == "Home Outfit" && menus::short_name(std::string(26, 'x')) == std::string(26, 'x'));
    CHECK(menus::short_name(std::string(27, 'x')) == std::string(11, 'x') + "..." + std::string(12, 'x'));
    CHECK(menus::short_name("TRU Concept Orange Jungle Pants") == "TRU Concept...Jungle Pants");
    std::string accents;
    for (int i = 0; i < 40; ++i) accents += "\xC3\xA8";
    CHECK(menus::short_name(accents) == accents.substr(0, 22) + "..." + accents.substr(0, 24));
    CHECK(packs::nice_name("Red_Dress") == "Red Dress" && packs::nice_name("OUTFIT_TR2_GYM") == "TR2 Gym");
    CHECK(packs::is_part("HAND_BARE_RUN") && packs::is_part("OUTFIT_HAIR") && packs::is_part("LARA_CUT1_HEAD") && packs::is_part("PLAYER_1_CUT1_HEAD"));
    CHECK(!packs::is_part("THORS_HEAD") && !packs::is_part("MEDI_ITEM") && !packs::is_part("OUTFIT_TR1_CLASSIC"));

    const std::map<int, int> swap = {{8004, 0x7000}};
    std::vector<uint16_t> ids;
    Bytes good = small_model({8004, 8001, 8002});
    CHECK(!packs::prepare(good, swap, &ids) && ids == (std::vector<uint16_t>{0x7000, 8001, 8002}) && good == small_model({0x7000, 8001, 8002}));
    for (size_t n = 0; n < good.size(); ++n) {       // cut anywhere: refused, and nothing past its end is read
        Bytes b(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n));
        CHECK(packs::prepare(b, swap, nullptr) != nullptr);
    }
    Bytes bad = small_model({8004}, 2);
    CHECK(packs::prepare(bad, swap, nullptr) != nullptr);
    bad = small_model(std::vector<uint16_t>(65, 8004));
    CHECK(packs::prepare(bad, swap, nullptr) != nullptr);

    // The bones of a head: as the game's are, and all that its tables have no room for or that would never end.
    struct Head { uint32_t bones = 2; std::vector<uint32_t> numbers = {20, 21, 14}, parents = {1, 2, ~0u}, tracks = {0, 1}; uint32_t frames = 1; };
    const auto head = [](const Head& h) {
        Bytes b;
        auto u32 = [&](uint32_t v) { b.insert(b.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4); };
        u32(0x024D5254); u32(0); u32(0); u32(h.bones);
        b.resize(b.size() + h.bones * size_t(48));
        u32(static_cast<uint32_t>(h.numbers.size()));
        for (const auto* list : {&h.numbers, &h.parents}) for (const uint32_t v : *list) u32(v);
        u32(static_cast<uint32_t>(h.tracks.size()));
        for (const uint32_t v : h.tracks) u32(v);
        u32(h.frames);
        b.resize(b.size() + size_t(48) * h.tracks.size() * h.frames);
        u32(0); u32(0);
        return b;
    };
    const auto refused = [&](const Head& h) { Bytes b = head(h); return packs::prepare(b, {}, nullptr) != nullptr; };
    CHECK(!refused({}) && !refused({.frames = 5}));
    CHECK(!refused({.numbers = {20, 21, 14, ~0u}, .parents = {1, 2, ~0u, 99}}));      // (a node that nothing uses)
    CHECK(refused({.bones = 4}) && refused({.frames = 0}));
    CHECK(refused({.numbers = {20, 0x10000000, 14}}) && refused({.numbers = {20, 128, 14}}) && !refused({.numbers = {20, 127, 14}}));
    CHECK(refused({.parents = {0, 2, ~0u}}) && refused({.parents = {1, 0, ~0u}}));    // its own parent, and a ring
    CHECK(refused({.parents = {1, ~0u, ~0u}}) && refused({.tracks = {0, 3}}));
    Head many = {.bones = 32};
    many.numbers.assign(33, 30); many.parents.assign(33, 32); many.numbers[32] = 0;
    CHECK(!refused(many));
    many.bones = 33;
    CHECK(refused(many));

    // A material that draws more than the model has: only that.
    const auto material = [](int32_t first, int32_t much) {
        Bytes b = small_model({8001});
        int32_t m[11] = {0, 0, 0, 0, 0, first, much, 0, 3, 3, 0};
        const uint32_t one = 1;
        memcpy(&b[4], &one, 4);
        b.insert(b.begin() + 8, reinterpret_cast<uint8_t*>(m), reinterpret_cast<uint8_t*>(m + 11));
        return b;
    };
    struct Draws { int32_t first, much, then, some; };
    for (const auto& [first, much, then, some] : {Draws{0, 3, 0, 3}, {1, 2, 1, 2}, {0, 4, 0, 3}, {2, 0x7FFFFFFF, 2, 1}, {-1, 3, 0, 0}, {0, -3, 0, 0}, {4, 3, 0, 0}}) {
        Bytes b = material(first, much);
        CHECK(!packs::prepare(b, {}, nullptr) && b == material(then, some));
    }

    // Textures that the game would not take, or that are more than it has room for.
    const auto texture = [](const Bytes& b) { const fs::path file = L"textures\\a.dds"; put(file, b); return packs::check_texture(file); };
    Bytes dds = picture(1);
    CHECK(!texture(dds));
    dds.resize(1u << 20);
    CHECK(!texture(dds));
    dds.push_back(0);
    CHECK(texture(dds));
    dds = picture(1);
    dds[80] = 0;
    CHECK(texture(dds));

    // A folder that cannot be read to its end is said, and what is beside it is there.
    const fs::path deep = fs::absolute(L"deep");
    put(deep / L"p" / L"A" / L"z.TRM", small_model({1}));
    std::wstring far_away = L"\\\\?\\" + (deep / L"p" / L"A" / L"n").wstring();
    CreateDirectoryW(far_away.c_str(), nullptr);
    for (int i = 0; i < 2; ++i) CreateDirectoryW((far_away += L"\\" + std::wstring(150, L'x')).c_str(), nullptr);
    const packs::Library near_by = packs::scan({deep / L"p"}, 1, deep / L"none");
    CHECK(near_by.outfits.size() == 1 && near_by.notes.size() == 1 && near_by.notes[0].ends_with("it cannot be read to its end"));

    // A texture that is nowhere: the nearest of the same model, of the pack or of the game.
    const fs::path t = L"missing";
    put(t / L"1" / L"ITEM" / L"OUTFIT_TR1_CLASSIC.TRM", small_model({8004}));
    put(t / L"1" / L"TEX" / L"8001.DDS", picture(1));
    put(t / L"2" / L"TEX" / L"500.DDS", picture(1));
    put(t / L"p" / L"A" / L"OUTFIT_A.TRM", small_model({8001, 8012, 8019, 8018, 500, 501}));
    put(t / L"p" / L"A" / L"8012.DDS", picture(2));
    put(t / L"p" / L"A" / L"8018.DDS", picture(3));
    put(t / L"p" / L"A" / L"HAND_M16.TRM", small_model({8012, 8566, 8567}));      // most of it is missing: not used
    put(t / L"p" / L"A" / L"HOLSTER_M16.TRM", small_model({8566}));
    put(t / L"p" / L"A" / L"HAND_UZI.TRM", small_model({8018, 8012, 8019}));
    const packs::Library mended = packs::scan({t / L"p"}, 2, t / L"1" / L"ITEM");
    CHECK(mended.packs.size() == 1 && mended.notes.size() == 4);
    if (mended.packs.size() == 1) {
        const auto& m = mended.packs[0].textures;
        CHECK(mended.packs[0].parts.size() == 1 && mended.packs[0].parts.count("HAND_UZI") == 1);
        CHECK(m.size() == 4 && m.at(8019) == m.at(8018) && m.at(501) == 500 && !m.count(8001) && !m.count(500));
    }

    // Packs of all shapes.
    const fs::path at = L"scan";
    put(at / L"items" / L"OUTFIT_TR1_CLASSIC.TRM", small_model({8004, 8005, 8001}));
    put(at / L"items" / L"OUTFIT_TR2_GYM.TRM", small_model({8070, 8071, 8001}));
    put(at / L"p" / L"A Replacement 1159 1 2026" / L"1" / L"ITEM" / L"OUTFIT_TR2_GYM.TRM", small_model({7069}));
    put(at / L"p" / L"A Replacement 1159 1 2026" / L"1" / L"TEX" / L"7069.DDS", picture(1));
    put(at / L"p" / L"A Replacement 1159 1 2026" / L"2" / L"TEX" / L"7069.DDS", picture(2));
    put(at / L"p" / L"B Two" / L"OUTFIT_X_ONE.TRM", small_model({7069}));
    put(at / L"p" / L"B Two" / L"My_Dress.TRM", small_model({7069}));
    put(at / L"p" / L"B Two" / L"extra" / L"EVIL_LARA.TRM", small_model({7069}));
    put(at / L"p" / L"B Two" / L"7069.dds", picture(3));
    put(at / L"p" / L"B Two" / L"7070.dds", Bytes(100, 7));
    put(at / L"p" / L"B Two" / L"7069a.dds", picture(9));
    put(at / L"p" / L"B Two" / L"3" / L"ITEM" / L"LARA_CUT1_HEAD.TRM", small_model({8000}));
    put(at / L"p" / L"B Two" / L"1" / L"ITEM" / L"HAND_BARE_RUN.TRM", small_model({8002}));
    put(at / L"p" / L"C Textures" / L"TEX" / L"8004.DDS", picture(4));
    put(at / L"p" / L"C Textures" / L"TEX" / L"8001.DDS", picture(5));
    put(at / L"p" / L"D Broken" / L"OUTFIT_BROKEN.TRM", Bytes(500, 1));
    put(at / L"q" / L"b two" / L"OUTFIT_NOT_THIS.TRM", small_model({1}));
    const packs::Library lib = packs::scan({at / L"p", at / L"q", at / L"none"}, 2, at / L"items");
    std::vector<std::string> labels;
    for (const auto& o : lib.outfits) labels.push_back(o.label);
    CHECK(labels == (std::vector<std::string>{"A Replacement", "My Dress", "X One", "C Textures"}));
    CHECK(lib.packs.size() == 3 && lib.notes.size() == 3);
    if (lib.packs.size() == 3) {
        const int a = lib.packs[0].textures.at(7069), b = lib.packs[1].textures.at(7069);
        CHECK(a != b);                                // the same number twice, and each has its own file
        CHECK(packs::read(lib.textures.at(static_cast<size_t>(a - packs::VIRTUAL))) == picture(2));   // (that of the second game)
        CHECK(packs::read(lib.textures.at(static_cast<size_t>(b - packs::VIRTUAL))) == picture(3));
        CHECK(lib.packs[1].parts.count("HAND_BARE_RUN") == 1 && lib.packs[1].parts.count("LARA_CUT1_HEAD") == 0);
    }
}

static std::string memo(const fs::path& file) {
    std::ifstream f(file);
    std::string a, b;
    std::getline(f, a);
    std::getline(f, b);
    return a + " " + b;
}

// ---- the game's own lists of outfits: its code runs, with keys pressed by the test ----

// Only for this test: its texts; Lara's item; the animations; the function that reads the keys;
// photo mode's start; the background's animation of II and III; how wide a text is (the exe has the letters); all texts are drawn;
// the lines of help under the outfits; what has nothing to do with outfits and is left out. Steam's, then GOG's. (The last one that
// Steam's leave out sets the lights of the level back as photo mode opens; in GOG's it is not a function, but part of that.)
struct Lists { uint32_t texts, lara, anims, read_keys, photo_enter, minus1, widths[2], draw_texts, help; std::vector<uint32_t> none; };
static const Lists LISTS[2][3] = {{
    {0x2C4D80, 0x33EA90, 0x420A68, 0x053BC0, 0x07A9A0, 0, {0x08B6E0, 0x08B870}, 0x08BA30, 0x0A00E0,
     {0x053B50, 0x0787F0, 0x055480, 0x0558F0, 0x0806E0, 0x013CE0, 0x055750, 0x0568D0, 0x06F910, 0x07B5D0, 0x020590, 0x064EE0}},
    {0x302EE0, 0x37CBB0, 0x4311D0, 0x085400, 0x0B4E40, 0x13FAA0, {0x0BDF30, 0x0BE0C0}, 0x0BE280, 0x0C8C70,
     {0x085390, 0x0B2C90, 0x086AF0, 0x01CDC0, 0x086F60, 0x0A9C10, 0x0A6DD0, 0x0A7860, 0x086DC0, 0x087FA0, 0x0A0AF0, 0x0B5AE0, 0x0DB810, 0x095830}},
    {0x35CDC0, 0x3D6AD0, 0x4903E0, 0x0CF200, 0x108E40, 0x191AB0, {0x10E6B0, 0x10E840}, 0x10EA00, 0x122940,
     {0x0CF190, 0x106C90, 0x0D0920, 0x031760, 0x0D0D90, 0x0F8AF0, 0x0F2AD0, 0x0F3560, 0x0D0BF0, 0x0D1DD0, 0x0EDAE0, 0x109AE0, 0x01A120, 0x0E2840}}}, {
    {0x2C3E40, 0x33DB50, 0x41FB28, 0x053BD0, 0x07A360, 0, {0x08B660, 0x08B7F0}, 0x08B9B0, 0x09FD10,
     {0x053B60, 0x0785A0, 0x055490, 0x055900, 0x080090, 0x013CC0, 0x055760, 0x056900, 0x06F490, 0x07AFB0, 0x020450}},
    {0x301FA0, 0x37BC70, 0x430290, 0x0858C0, 0x0B5040, 0x13EAA0, {0x0BE360, 0x0BE4F0}, 0x0BE6B0, 0x0C8E80,
     {0x085850, 0x0B3280, 0x086FC0, 0x01CD10, 0x087430, 0x0A9C30, 0x0A6DB0, 0x0A7860, 0x087290, 0x088490, 0x0A0B30, 0x0B5D00, 0x0DC358}},
    {0x359E80, 0x3D3B90, 0x48D4A0, 0x0CD620, 0x106F40, 0x18EAB0, {0x10CA00, 0x10CB90}, 0x10CD50, 0x120980,
     {0x0CD5B0, 0x105180, 0x0CED40, 0x031650, 0x0CF1B0, 0x0F6A10, 0x0F0A60, 0x0F1510, 0x0CF010, 0x0D0210, 0x0EBAE0, 0x107C00, 0x019ED0}}}};
static int g_keys = 0;
static std::string g_photo_text;                     // the name of the outfit in photo mode, as it is drawn
enum { LEFT = 0x8000, RIGHT = 0x10000, DOWN = 0x4000, UP = 0x2000, PAGE = 0x40000, LEAVE = 0x200000, RESET = 0x8000000 };
static void left_out(uint32_t rva, const void* with) {
    DWORD old;
    VirtualProtect(g_base + rva, 16, PAGE_EXECUTE_READWRITE, &old);
    jump_to(g_base + rva, with);
}
static void run(uint32_t rva) { reinterpret_cast<void (*)()>(g_base + rva)(); }
static bool nothing_of_ours() {                      // in what the game keeps and saves
    return field<int32_t>(tomb::IFACE_OUTFIT) < tomb::OUTFITS && field<uint8_t>(tomb::IFACE_PREFERRED) < tomb::OUTFITS &&
           !(field<uint32_t>(tomb::IFACE_OWNED) >> 30 & 1);
}
static void lists_ready() {
    const Lists& L = LISTS[gog()][g_number - 1];
    static uint8_t lara[0xE50], zero[0x1000];
    static std::vector<std::string> texts;
    for (int i = 0; i < 400; ++i) texts.push_back("Text " + std::to_string(i));
    for (size_t i = 0; i < texts.size(); ++i) mem<const char*>(L.texts + static_cast<uint32_t>(i) * 8) = texts[i].c_str();
    for (uint32_t f : L.none) left_out(f, reinterpret_cast<const void*>(+[] {}));
    for (uint32_t f : L.widths) left_out(f, reinterpret_cast<const void*>(+[] { return 100; }));
    left_out(L.help, reinterpret_cast<const void*>(+[] {}));
    left_out(L.draw_texts, reinterpret_cast<const void*>(+[] {
        const auto* t = mem<tomb::Text*>(G->photo_texts + tomb::PHOTO_OUTFIT_TEXT);
        g_photo_text = t && (t->flags & 1) ? t->string : "(none)";
    }));
    left_out(L.read_keys, reinterpret_cast<const void*>(+[] { return g_keys; }));
    mem<void*>(L.lara) = lara;
    mem<void*>(L.anims) = zero;
    if (L.minus1) mem<int32_t>(L.minus1) = -1;
    mem<void*>(P->objects + 0x30) = reinterpret_cast<void*>(+[] {});                       // how Lara starts and draws
    field<int (*)()>(0x88) = [] { return 1080; };
    field<int (*)()>(0x90) = [] { return 1920; };
}
static int32_t photo_value() { return mem<int32_t>(G->photo_rows + tomb::PHOTO_OUTFIT_ROW + tomb::ROW_VALUE); }
static void photo_keys(int keys) {
    g_keys = keys;
    run(G->photo_frame);
    CHECK(nothing_of_ours());
    if (field<int32_t>(tomb::IFACE_PHOTO)) run(G->photo_ui);
    CHECK(nothing_of_ours());
}
static void open_photo_mode() {                      // on the line of the outfits
    run(LISTS[gog()][g_number - 1].photo_enter);
    CHECK(field<int32_t>(tomb::IFACE_PHOTO) == 1);
    for (int k : {0, int(PAGE), int(UP), int(UP), int(UP), int(DOWN), int(DOWN)}) photo_keys(k);
}
static void wardrobe_keys(int keys) {
    mem<int32_t>(G->wardrobe_keys) = keys;
    run(G->wardrobe);
    CHECK(nothing_of_ours());
}
static void in_the_games_lists(const fs::path& worn, int alpha, int beta) {
    lists_ready();
    field<int32_t>(tomb::IFACE_PLUS + 4 * static_cast<uint32_t>(g_folder)) = 1;            // New Game+: her outfits can be changed
    const int last = static_cast<int>(g_rows.at("outfit").options.size()) - 1 - OWN;
    CHECK(alpha == 0 && last > 1);
    auto name = [&](int k) { return menus::short_name(g_rows.at("outfit").options[static_cast<size_t>(OWN + k)]) + " (Mod)"; };
    const std::string ours = name(alpha);
    auto value = photo_value;
    auto text = [&](uint32_t at) { const auto* t = mem<tomb::Text*>(at); return std::string(t && (t->flags & 1) ? t->string : "(none)"); };
    int of_pack = 0;
    auto wears_ours = [&] { draw(); return body() != outfits()[field<int32_t>(tomb::IFACE_OUTFIT)].mesh && textures_right(body(), &of_pack) && of_pack == 3; };
    // She wears the one of this number, the menu says so too, and it is the last that was put on her.
    auto wears_mod = [&](int k) {
        draw();
        const packs::Outfit& o = g_check_lib->outfits[static_cast<size_t>(k)];
        const size_t end = g_log.rfind(": worn\n"), start = end == std::string::npos ? end : g_log.rfind('\n', end);
        return body() != outfits()[field<int32_t>(tomb::IFACE_OUTFIT)].mesh && textures_right(body()) && end != std::string::npos &&
               g_log.substr(start + 1, end - start - 1) == o.label && shown() == OWN + k;
    };
    auto wears = [&](int n) { draw(); return field<int32_t>(tomb::IFACE_OUTFIT) == n && outfits()[n].mesh && body() == outfits()[n].mesh; };

    // Where the game changes outfits.
    auto ward = wardrobe_keys;
    level(1);
    ward(0);
    CHECK(text(G->wardrobe_text) != ours && mem<int32_t>(G->wardrobe_index) == 1 && wears(1));
    auto at = [&](int k) { return mem<int32_t>(G->wardrobe_index) == 45 && text(G->wardrobe_text) == name(k) && wears_mod(k); };
    auto kept = [&](int k, bool on) { return memo(worn) == g_check_lib->outfits[static_cast<size_t>(k)].key + (on ? " on" : " off"); };
    ward(LEFT);                                      // before the first: the last, which is the last of ours
    CHECK(at(last) && kept(last, true));
    ward(0);                                         // it stays
    CHECK(at(last));
    for (int k = last - 1; k >= 0; --k) {            // all of ours, back to the first
        ward(LEFT);
        CHECK(at(k) && kept(k, true));
    }
    CHECK(wears_ours());
    wear_mod(beta);                                  // another one meanwhile
    ward(0);
    draw();
    CHECK(text(G->wardrobe_text) == "Beta Coat (Mod)" && textures_right(body(), &of_pack) && of_pack == 7);
    ward(LEAVE);
    CHECK(!mem<void*>(G->wardrobe_open) && wears_mod(beta));
    ward(0);                                         // open again: on the one she has
    CHECK(at(beta));
    ward(DOWN);                                      // on another line of the page the keys are not for the outfit
    for (int k : {RIGHT, LEFT}) {
        ward(k);
        CHECK(at(beta) && kept(beta, true));
    }
    ward(UP);
    ward(LEFT);
    CHECK(at(beta - 1));
    ward(RIGHT);
    CHECK(at(beta));
    wear_mod(alpha);
    ward(0);
    CHECK(at(alpha));
    ward(LEFT);                                      // a challenge outfit the player does not have: she keeps ours
    CHECK(mem<int32_t>(G->wardrobe_index) == 44 && text(G->wardrobe_text) != ours && wears_ours());
    ward(DOWN);
    ward(RIGHT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 44 && wears_ours());
    ward(UP);
    ward(RIGHT);
    CHECK(at(0));
    for (int k = 1; k <= last; ++k) {                // all of ours, on to the last
        ward(RIGHT);
        CHECK(at(k) && kept(k, true));
    }
    ward(RIGHT);                                     // past the last: the first
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && wears(1) && shown() == 0 && kept(last, false));
    ward(DOWN);
    ward(LEFT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && wears(1) && shown() == 0 && kept(last, false));
    ward(UP);
    ward(RIGHT);
    CHECK(wears(2));
    field<uint32_t>(tomb::IFACE_OWNED) = 1u << 29;   // the last challenge outfit
    for (int i = 0; i < 42; ++i) ward(RIGHT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 44 && wears(44));
    ward(RIGHT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 45 && wears_ours());
    ward(LEFT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 44 && wears(44));
    ward(LEAVE);
    CHECK(field<uint32_t>(tomb::IFACE_OWNED) == 1u << 29);
    field<uint32_t>(tomb::IFACE_OWNED) = 0;
    wear_own(1);                                     // (she always has the same one: not that of the challenges any more)

    // Photo mode, from an outfit of the game's.
    auto photo = photo_keys;
    level(1);
    g_tick(nullptr, TRML_TICK_PRE);
    open_photo_mode();
    CHECK(value() == 0 && wears(1) && g_photo_text != ours);
    auto photo_at = [&](int k) { return value() == 44 + k && g_photo_text == name(k) && wears_mod(k); };
    const std::string remembered = memo(worn);
    photo(LEFT);                                     // before the first: the last of ours
    CHECK(photo_at(last));
    for (int k = last - 1; k >= 0; --k) {
        photo(LEFT);
        CHECK(photo_at(k));
    }
    CHECK(wears_ours());
    photo(LEFT);                                     // a challenge outfit the player does not have: the game shows the one of before
    CHECK(value() == 43 && wears(1));
    for (int k = 0; k <= last; ++k) {
        photo(RIGHT);
        CHECK(photo_at(k));
    }
    photo(RIGHT);
    CHECK(value() == 0 && wears(1) && g_photo_text != ours);
    photo(LEFT);
    photo(UP);                                       // another line of the list
    photo(RIGHT);
    CHECK(value() == 44 + last && g_photo_text == name(last));
    photo(LEFT);
    photo(DOWN);
    CHECK(photo_at(last));
    CHECK(memo(worn) == remembered);                 // what is chosen in photo mode is only for it
    wear_mod(alpha);
    photo(0);
    CHECK(photo_at(alpha));
    wear_mod(beta);
    photo(0);
    draw();
    CHECK(g_photo_text == "Beta Coat (Mod)" && textures_right(body(), &of_pack) && of_pack == 7);
    wear_mod(last);
    photo(RIGHT);
    CHECK(value() == 0 && wears(1) && g_photo_text != ours);
    photo(RIGHT);
    CHECK(value() == 1 && wears(2));
    wear_mod(alpha);                                 // from the loader's menu
    photo(0);
    CHECK(value() == 44 && wears_ours() && g_photo_text == ours);
    off();
    photo(0);
    CHECK(value() == 1 && wears(2) && g_photo_text != ours);
    photo(LEFT);
    photo(LEFT);
    CHECK(photo_at(last) && kept(alpha, false));
    photo(LEAVE);
    CHECK(!field<int32_t>(tomb::IFACE_PHOTO) && wears(1) && shown() == 0 && kept(alpha, false));

    // From one of ours: it starts on it, goes back to it, and leaves her in it.
    wear_mod(beta);
    g_tick(nullptr, TRML_TICK_PRE);
    CHECK(wears_mod(beta));
    open_photo_mode();
    CHECK(photo_at(beta));
    photo(LEFT);
    CHECK(photo_at(beta - 1) && kept(beta, true));
    photo(RESET);
    CHECK(photo_at(beta));
    for (int k = beta; k <= last; ++k) photo(RIGHT);
    CHECK(wears(1) && !shows_modded());
    photo(RESET);
    CHECK(photo_at(beta));
    photo(LEFT);
    photo(LEAVE);
    CHECK(wears_mod(beta) && kept(beta, true));
    // One chosen meanwhile in the loader's menu stays after it.
    open_photo_mode();
    wear_mod(last);
    photo(0);
    CHECK(photo_at(last));
    photo(LEFT);
    photo(LEAVE);
    CHECK(wears_mod(last) && kept(last, true));
    off();
    g_tick(nullptr, TRML_TICK_PRE);
    CHECK(wears(1));

    // The modded ones are off: both lists are as the game has them. Turned off while a list shows one of them: it shows hers again.
    ward(0);
    const std::string classic = text(G->wardrobe_text);
    ward(LEFT);
    CHECK(at(last));
    pick("modded", 0);
    ward(0);
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && text(G->wardrobe_text) == classic && wears(1) && shown() == 0);
    field<uint32_t>(tomb::IFACE_OWNED) = 1u << 29;
    ward(LEFT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 44 && wears(44) && shown() == 43);
    ward(RIGHT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && wears(1) && shown() == 0);
    pick("modded", 1);
    ward(0);
    ward(LEFT);
    CHECK(at(last));
    ward(LEAVE);
    field<uint32_t>(tomb::IFACE_OWNED) = 0;
    wear_mod(beta);
    g_tick(nullptr, TRML_TICK_PRE);
    open_photo_mode();
    CHECK(photo_at(beta));
    pick("modded", 0);
    photo(0);
    CHECK(value() == 0 && wears(1) && g_photo_text != name(beta));
    photo(LEFT);
    CHECK(value() == 43);
    photo(RIGHT);
    CHECK(value() == 0 && wears(1));
    photo(LEAVE);
    g_tick(nullptr, TRML_TICK_PRE);
    CHECK(wears(1) && shown() == 0);
    pick("modded", 1);

    // One of the game's that the player does not have, worn all the same: the game's lists open on it, and she keeps it.
    field<int32_t>(tomb::IFACE_PLUS + 4 * static_cast<uint32_t>(g_folder)) = 0;
    auto lent = [&](int n) {
        draw();
        return field<int32_t>(tomb::IFACE_OUTFIT) == 1 && field<uint8_t>(tomb::IFACE_PREFERRED) <= 1 && outfits()[n].mesh && body() == outfits()[n].mesh &&
               g_drawn[0].dlc_textures == (n >= tomb::FIRST_DLC) && shown() == n - 1 && wear::is_on();
    };
    for (int n : {6, 28}) {
        wear_own(n);
        g_tick(nullptr, TRML_TICK_PRE);
        CHECK(lent(n));
        ward(0);
        CHECK(mem<int32_t>(G->wardrobe_index) == n && lent(n));
        ward(0);
        ward(RIGHT);                                 // the next one is not hers either
        CHECK(mem<int32_t>(G->wardrobe_index) == n + 1 && lent(n));
        ward(LEFT);
        ward(LEAVE);
        CHECK(lent(n) && field<uint32_t>(tomb::IFACE_OWNED) == 0);
        open_photo_mode();
        CHECK(value() == n - 1 && lent(n));
        photo(RIGHT);
        photo(LEFT);
        CHECK(value() == n - 1 && wears(n));         // (here the game puts it on her itself)
        photo(RESET);
        CHECK(value() == n - 1 && wears(n));
        photo(LEAVE);
        CHECK(lent(n) && field<uint32_t>(tomb::IFACE_OWNED) == 0);
    }
    open_photo_mode();                              // another one chosen in the loader's menu meanwhile: at once, and it stays
    wear_own(31);
    photo(0);
    CHECK(value() == 30 && wears(31) && shown() == 30);
    photo(LEAVE);
    g_tick(nullptr, TRML_TICK_PRE);
    CHECK(lent(31));
    ward(0);                                         // from there to one she has, in the game's list
    for (int i = 0; i < 14; ++i) ward(RIGHT);
    CHECK(at(0) && wears_ours());
    ward(LEFT);
    for (int i = 0; i < 43; ++i) ward(LEFT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && wears(1) && shown() == 0 && !wear::is_on());
    ward(LEAVE);
}

// ---- the saved games: the game's code begins a level, makes ready what is saved, saves it and puts it back ----

// Only for this test: a level begins (the objects, and what she wears); its number; the function that saves; the level's items;
// what she has in her hands and on her back, that is left out (0 = it needs nothing that is not there). Steam's, then GOG's.
struct Saving { uint32_t begin, level_number, save_game, items, weapons; };
static constexpr Saving SAVING[2][3] = {
    {{0x0414A0, 0x105AB8, 0x01AAC0, 0x420D78, 0}, {0x06E000, 0x15F208, 0x026720, 0x532700, 0x054B70}, {0x0ABDB0, 0x1B882C, 0x03E540, 0x4C0D28, 0x078290}},
    {{0x0415D0, 0x104AB8, 0x01AA60, 0x41FE38, 0}, {0x06E610, 0x15E2C8, 0x026650, 0x5317C0, 0x054A90}, {0x0AA430, 0x1B58EC, 0x03E3B0, 0x4BDDE8, 0x0780D0}}};
static std::map<int, Bytes> g_slots;                 // the exe's part: the saves
static bool g_disk_full = false;
static constexpr uint32_t SAVED_OUTFIT[2][3] = {{0x4F4C8C, 0x532DB0, 0x594EF0}, {0x4F3D4C, 0x531E70, 0x591FB0}};     // in save_data
static std::vector<std::string> lines_of(const fs::path& file) {
    std::ifstream f(file);
    std::vector<std::string> all;
    for (std::string s; std::getline(f, s);) all.push_back(s);
    return all;
}
struct SavedGames {
    const Saving& S = SAVING[gog()][g_number - 1];
    int32_t& worn = field<int32_t>(tomb::IFACE_OUTFIT);
    uint8_t& preferred = field<uint8_t>(tomb::IFACE_PREFERRED);
    int32_t& own = field<int32_t>(tomb::IFACE_LEVEL_OUTFIT);
    int32_t& next = field<int32_t>(tomb::IFACE_NEXT_SAVE + 4 * static_cast<uint32_t>(g_folder));
    int32_t& clock = mem<int32_t>(G->level_timer);
    int32_t& plus = field<int32_t>(tomb::IFACE_PLUS + 4 * static_cast<uint32_t>(g_folder));
    std::map<int, int> in_level;                     // of each save

    SavedGames() {
        field<int (*)(int, const uint8_t*)>(0xD8) = [](int slot, const uint8_t* data) {
            if (!g_disk_full) g_slots[slot] = Bytes(data, data + 0x6800);
            return 0;                                // (else the game goes on to its list of saves, which is not there)
        };
        static Bytes items(320 * 0xE50);
        mem<void*>(S.items) = items.data();
        if (S.weapons) left_out(S.weapons, reinterpret_cast<const void*>(+[] {}));
        next = 70;
    }
    void tick() { ++clock; g_tick(nullptr, TRML_TICK_PRE); }
    void start(int number) {                         // as the game gets there from anywhere
        mem<int32_t>(S.level_number) = number;
        field<int32_t>(0x344) = 1;
        run(S.begin);
        models();
    }
    void begin(int number) { clock = 0; start(number); tick(); }
    void title() { preferred = 0; own = 0; }         // (what the function of the title screen does with them)
    void play() { for (int i = 0; i < 40; ++i) tick(); }
    int save(int slot) {
        reinterpret_cast<void (*)(int)>(g_base + G->store)(0);
        reinterpret_cast<int (*)(int)>(g_base + S.save_game)(slot);
        in_level[slot] = mem<int32_t>(S.level_number);
        next += !g_disk_full;                        // (it does so when the exe says that it is saved)
        return int(!g_disk_full);
    }
    void load(int slot) {
        const Bytes& b = g_slots.at(slot);
        memcpy(g_base + G->save_data, b.data(), b.size());
        start(in_level[slot]);
        reinterpret_cast<void (*)(int)>(g_base + G->load)(0);
        run(G->set_outfit);
        preferred = static_cast<uint8_t>(worn);
        tick();
    }
    int saved(int slot) const { return *reinterpret_cast<const int32_t*>(&g_slots.at(slot)[SAVED_OUTFIT[gog()][g_number - 1] - G->save_data]); }

    void with_packs(const fs::path& mine, int alpha, int beta);
    void without_packs(const fs::path& mine);
};
void SavedGames::with_packs(const fs::path& mine, int alpha, int beta) {
    // What she wears: one of ours, over the outfit of the level; or that one of the game's.
    auto ours = [&](int k) {
        draw();
        const packs::Outfit& o = g_check_lib->outfits[static_cast<size_t>(k)];
        const size_t end = g_log.rfind(": worn\n"), from = end == std::string::npos ? end : g_log.rfind('\n', end);
        return worn == own && preferred == own && body() != outfits()[worn].mesh && textures_right(body()) && end != std::string::npos &&
               g_log.substr(from + 1, end - from - 1) == o.label && shown() == OWN + k;
    };
    auto games = [&](int n) {
        draw();
        return worn == n && outfits()[n].mesh && body() == outfits()[n].mesh && shown() == n - 1 && !wear::is_on();
    };
    // One that the player does not have, over that of the level.
    auto lent = [&](int n) {
        draw();
        return worn == own && preferred == own && outfits()[n].mesh && body() == outfits()[n].mesh &&
               g_drawn[0].dlc_textures == (n >= tomb::FIRST_DLC) && shown() == n - 1 && wear::is_on();
    };
    auto lines = [&] { return lines_of(mine / L"saves.txt"); };
    auto ward = [&](std::initializer_list<int> keys) {
        for (int k : keys) {
            mem<int32_t>(G->wardrobe_keys) = k;
            run(G->wardrobe);
        }
    };

    // Two levels that give her the same outfit, and one that gives her another.
    off();
    pick("always", 0);
    std::map<int, int> gives;
    for (int n = 1; n < 19; ++n) { title(); begin(n); gives[n] = own; CHECK(games(own)); }
    const int one = 1, same = 2;
    int other = 0;
    for (const auto& [n, outfit] : gives) if (outfit != gives[one]) { other = n; break; }
    if (!other) { title(); begin(0); gives[0] = own; }                  // (in I only her home)
    CHECK(gives[one] == gives[same] && gives[other] != gives[one]);

    // Each saved game has its own outfit.
    plus = 1;
    title();
    begin(one);
    CHECK(games(gives[one]) && save(0) == 1);
    CHECK(saved(0) == gives[one] && lines().empty());                   // nothing of ours: nothing to keep
    wear_mod(alpha);
    play();
    CHECK(ours(alpha) && save(1) == 1 && saved(1) == gives[one]);
    wear_mod(beta);
    play();
    CHECK(ours(beta) && save(2) == 1 && saved(2) == gives[one]);
    CHECK(lines().size() == 2 && lines()[0] == "71 41 " + g_check_lib->outfits[static_cast<size_t>(alpha)].key);
    load(1);
    CHECK(ours(alpha));
    load(0);
    CHECK(games(gives[one]));
    load(2);
    CHECK(ours(beta));
    play();
    load(1);                                                            // she died, say
    CHECK(ours(alpha));
    load(1);
    CHECK(ours(alpha) && lines().size() == 2);

    // One of the game's is saved as ever, and comes back; one of ours over it is saved as the level's, also if nothing moved between.
    const int vegas = tomb::VEGAS;
    mem<void*>(G->wardrobe_open) = nullptr;
    ward({0});
    while (shows_modded()) ward({RIGHT});
    while (worn != vegas) ward({RIGHT});
    CHECK(games(vegas) && save(3) == 1 && saved(3) == vegas);
    while (!shows_modded()) ward({LEFT});
    ward({LEAVE});
    const int final = static_cast<int>(g_check_lib->outfits.size()) - 1;
    CHECK(save(4) == 1 && saved(4) == gives[one]);
    tick();
    CHECK(ours(final) && lines().size() == 3);
    load(3);
    CHECK(games(vegas));
    load(4);
    CHECK(ours(final));

    // Taken off in the menu: the one of the game's she had before.
    load(3);
    wear_mod(final);
    tick();
    CHECK(ours(final) && worn == gives[one]);
    off();
    tick();
    CHECK(games(vegas) && preferred == vegas);
    load(1);
    off();
    tick();
    CHECK(games(gives[one]));

    // From level to level it goes on as the game's do: until she has another of her own there, or another game begins.
    load(2);
    begin(same);
    CHECK(ours(beta) && save(5) == 1 && saved(5) == gives[same]);
    begin(other);
    CHECK(games(gives[other]));
    load(3);
    begin(other);                                                       // (the same for the game's own)
    CHECK(games(gives[other]));
    load(2);
    clock = 0;
    start(other);
    CHECK(save(6) == 1 && lines().size() == 4);                         // a save made as the level begins
    tick();
    CHECK(games(gives[other]));
    load(5);
    CHECK(ours(beta));
    load(6);
    CHECK(games(gives[other]));
    load(2);
    title();
    begin(one);
    CHECK(games(gives[one]));
    load(2);
    title();
    g_in_level = 0;
    tick();                                                             // (a demo there)
    CHECK(preferred == 0 && shows_modded());
    wear_mod(alpha);                                                    // chosen on the title screen: for the new game
    g_in_level = 1;
    begin(one);
    CHECK(ours(alpha));

    // The save fails: the next one gets the same number. One with the game's outfit takes the place of one with ours.
    play();
    const int32_t now = clock;
    g_disk_full = true;
    CHECK(save(7) == 0 && !g_slots.count(7));
    g_disk_full = false;
    off();
    g_tick(nullptr, TRML_TICK_PRE);
    CHECK(clock == now && save(7) == 1);
    load(7);
    CHECK(games(gives[one]));

    // Its pack is gone, and the file has lines that are none.
    std::ofstream(mine / L"saves.txt", std::ios::binary | std::ios::app) << "nonsense\r\n\n12\n900 5 Gone/OUTFIT_GONE\r\n";
    load(1);
    CHECK(ours(alpha));

    // Always the same one: whatever is loaded, and nothing is kept.
    const auto before = lines();
    const std::string key = g_check_lib->outfits[static_cast<size_t>(alpha)].key;
    pick("always", 1);
    CHECK(memo(mine / L"worn.txt") == key + " on");
    for (int slot : {0, 2, 3, 6, 1}) {
        load(slot);
        CHECK(ours(alpha));
    }
    begin(other);
    CHECK(ours(alpha) && saved(6) == gives[other]);
    title();
    begin(one);
    play();
    CHECK(ours(alpha) && save(8) == 1 && saved(8) == gives[one] && lines() == before);
    load(3);
    off();                                                              // none chosen: each has the game's own
    tick();
    CHECK(games(vegas));
    load(0);
    CHECK(games(gives[one]));
    // The same for one of the game's, chosen in its own list.
    ward({0});
    while (worn != 2) ward({RIGHT});
    ward({LEAVE});
    CHECK(memo(mine / L"worn.txt").ends_with(" off"));
    for (int slot : {0, 2, 3, 6}) {
        load(slot);
        CHECK(games(2));
    }
    begin(other);
    title();
    begin(one);
    CHECK(games(2) && save(9) == 1 && saved(9) == 2);
    ward({0});                                                          // also if it is the one that the level gives
    while (worn != gives[one]) ward({LEFT});
    ward({LEAVE});
    load(3);
    CHECK(games(gives[one]));
    ward({0});
    while (worn != 2) ward({RIGHT});
    ward({LEAVE});
    plus = 0;                                                           // she cannot have it now
    load(0);
    CHECK(lent(2));
    plus = 1;
    load(0);
    CHECK(games(2));
    wear_mod(alpha);
    tick();
    CHECK(ours(alpha));
    off();
    tick();
    CHECK(games(2));
    // Off again: she keeps what she has on, and the saves say theirs.
    pick("always", 0);
    tick();
    CHECK(games(2) && lines() == before);
    load(8);
    CHECK(games(gives[one]));
    load(2);
    CHECK(ours(beta));
    pick("always", 1);                                                  // what she has on now is the one
    load(0);
    CHECK(ours(beta));
    pick("always", 0);
    plus = 0;

    // One of the game's chosen here. If she can have it, it is as if chosen in the game's list: the game saves it. Else her saved games have that
    // of the level, and here it is kept which one it was.
    const auto lines_before = lines().size();
    title();
    begin(one);
    const int locked = gives[one] == 6 ? 5 : 6;
    int slot = 10;
    for (int n : {locked, 28}) {
        plus = 0;
        load(0);
        wear_own(n);
        play();
        CHECK(lent(n) && save(slot) == 1 && saved(slot) == gives[one]);
        CHECK(lines().back() == std::to_string(next - 1) + " " + std::to_string(clock) + " game:" + std::to_string(n));
        load(0);
        CHECK(games(gives[one]));
        load(slot);
        CHECK(lent(n));
        begin(same);
        CHECK(lent(n));                                                 // from level to level, as the others
        begin(other);
        CHECK(games(gives[other]));
        load(slot);
        wear_mod(beta);
        tick();
        CHECK(ours(beta));
        wear_own(n);
        tick();
        CHECK(lent(n));
        wear_own(gives[one]);                                           // that of the level is hers
        tick();
        CHECK(games(gives[one]));
        // Now she has it: chosen again, and in the save of before.
        if (n < tomb::FIRST_DLC) plus = 1;
        else field<uint32_t>(tomb::IFACE_OWNED) = 1u << (n - tomb::FIRST_DLC);
        wear_own(n);
        play();
        const auto had = lines().size();
        CHECK(games(n) && preferred == n && save(slot + 1) == 1 && saved(slot + 1) == n && lines().size() == had);
        load(slot);
        CHECK(games(n));
        field<uint32_t>(tomb::IFACE_OWNED) = 0;
        slot += 2;
    }
    CHECK(lines().size() == lines_before + 2);
    plus = 0;
    title();
    g_in_level = 0;
    wear_own(locked);                                                   // on the title screen: for the new game...
    CHECK(shown() == locked - 1);
    g_in_level = 1;
    begin(one);
    CHECK(lent(locked));
    g_in_level = 0;
    wear_own(9);
    g_in_level = 1;
    load(2);                                                            // ...not for one that is loaded
    CHECK(ours(beta));
    wear_own(locked);                                                   // and a save made at once has it
    CHECK(save(slot) == 1 && saved(slot) == gives[one] && lines().back().ends_with(" game:" + std::to_string(locked)));
    tick();
    CHECK(lent(locked));
    // The modded ones are off: a save with one of them has the game's.
    pick("modded", 0);
    CHECK(shown() == locked - 1);
    tick();
    CHECK(lent(locked));
    load(2);
    CHECK(games(gives[one]));
    pick("modded", 1);
    load(2);
    CHECK(ours(beta));
    // Always the same, one she does not have.
    wear_own(locked);
    pick("always", 1);
    CHECK(memo(mine / L"worn.txt").ends_with(" off"));
    for (int k : {0, 2, 1}) {
        load(k);
        CHECK(lent(locked));
    }
    begin(other);
    CHECK(lent(locked) || (gives[other] == locked && games(locked)));
    wear_mod(alpha);
    tick();
    CHECK(ours(alpha));
    off();
    tick();
    CHECK(lent(locked) || (gives[other] == locked && games(locked)));   // hers again
    wear_mod(alpha);
    ward({0, LEAVE});
}

// No packs at all: all of the game's own, those she does not have too, and its lists as they were.
void SavedGames::without_packs(const fs::path& mine) {
    CHECK(!g_rows.at("modded").enabled && g_rows.at("outfit").options.size() == OWN && shown() == 0);
    CHECK(g_about == "More outfits for Lara, beside the game's own\nOutfits found: 0");
    const fs::path memory = mine / L"worn.txt";
    auto wears = [&](int n) { draw(); return body() && body() == outfits()[n].mesh && shown() == n - 1; };
    level(1);
    CHECK(wears(1) && !wear::is_on());
    for (const auto& [key, by] : {std::pair("next", 1), std::pair("previous", -1)}) {
        wear_own(1);
        for (int i = 1; i <= OWN + 1; ++i) {
            press(key);
            g_tick(nullptr, TRML_TICK_PRE);
            CHECK(wears((by * i % OWN + OWN) % OWN + 1) && worn == 1);
        }
    }
    wear_own(6);
    CHECK(memo(memory) == "Beta/OUTFIT_BETA_COAT off");         // (for when its folder is back)

    // Her clothes in the passport and photo mode: they end where the game has them end, and show the one she wears.
    lists_ready();
    CHECK(mem<uint8_t>(G->wardrobe_cmp + 2) == OWN && mem<uint8_t>(G->wardrobe_mov + 1) == OWN);
    CHECK(mem<int32_t>(G->photo_rows + tomb::PHOTO_OUTFIT_ROW + tomb::ROW_MAX) == OWN - 1);
    g_tick(nullptr, TRML_TICK_PRE);
    wardrobe_keys(0);
    CHECK(mem<int32_t>(G->wardrobe_index) == 6 && wears(6) && worn == 1);
    wardrobe_keys(LEAVE);
    open_photo_mode();
    CHECK(photo_value() == 5 && wears(6));
    photo_keys(LEAVE);
    CHECK(wears(6) && worn == 1);
    wear_own(1);
    g_tick(nullptr, TRML_TICK_PRE);
    wardrobe_keys(0);
    wardrobe_keys(LEFT);
    CHECK(mem<int32_t>(G->wardrobe_index) == OWN && wears(1));  // (not hers: she keeps what she has)
    wardrobe_keys(RIGHT);
    CHECK(mem<int32_t>(G->wardrobe_index) == 1 && wears(1));
    wardrobe_keys(LEAVE);
    open_photo_mode();
    CHECK(photo_value() == 0 && wears(1));
    photo_keys(LEFT);
    CHECK(photo_value() == OWN - 1);
    photo_keys(RIGHT);
    CHECK(photo_value() == 0 && wears(1));
    photo_keys(LEAVE);

    // The saved games: one she does not have is kept here, and the save has the level's; one she has is in the save.
    pick("always", 0);
    plus = 0;
    title();
    begin(1);
    const int hers = own, other = hers == 6 ? 5 : 6;
    CHECK(wears(hers) && save(0) == 1 && saved(0) == hers);
    wear_own(other);
    play();
    CHECK(wears(other) && save(1) == 1 && saved(1) == hers && lines_of(mine / L"saves.txt").size() == 1);
    load(0);
    CHECK(wears(hers));
    load(1);
    CHECK(wears(other) && worn == hers);
    plus = 1;
    wear_own(other);
    play();
    CHECK(wears(other) && worn == other && save(2) == 1 && saved(2) == other && lines_of(mine / L"saves.txt").size() == 1);
    load(0);
    CHECK(wears(hers));
    load(2);
    CHECK(wears(other) && worn == other);
    pick("always", 1);
    load(0);
    CHECK(wears(other) && memo(memory) == "Beta/OUTFIT_BETA_COAT off");
}

// Her ponytail moves as the outfit wants that she is seen in, also when the game does not know of it.
static int g_hair_outfit = 0;
extern "C" void hair_moves() { g_hair_outfit = field<int32_t>(tomb::IFACE_OUTFIT); }
__attribute__((naked)) static void rest_of_hair() {  // after its first three pushes
    asm("subq $0x20, %rsp\n"
        "callq hair_moves\n"
        "addq $0x38, %rsp\n"
        "retq\n");
}
__attribute__((naked)) static void rest_of_hair_with_room() {    // II and III of GOG: after two pushes and 0x158 bytes of room
    asm("callq hair_moves\n"
        "addq $0x168, %rsp\n"
        "retq\n");
}
static void ponytail() {
    if (gog() && g_number != 1) left_out(G->hair + 11, reinterpret_cast<const void*>(rest_of_hair_with_room));
    else left_out(G->hair + 5, reinterpret_cast<const void*>(rest_of_hair));
    for (int n : {1, 6, 28, 2}) {
        wear_own(n);
        g_tick(nullptr, TRML_TICK_PRE);
        g_hair_outfit = 0;
        run(G->hair);
        CHECK(g_hair_outfit == n && field<int32_t>(tomb::IFACE_OUTFIT) == 1);
    }
    wear_mod(0);
    g_tick(nullptr, TRML_TICK_PRE);
    run(G->hair);
    CHECK(g_hair_outfit == 1);
    wear_own(1);
    g_tick(nullptr, TRML_TICK_PRE);
}

static std::vector<fs::path> g_links;                // to the packs given: none is left behind, for who deletes build with all in it
static void on_the_game(const wchar_t* dll, const std::wstring& part, const wchar_t* packs_folder) {
    const bool alone = part == L"alone";
    CHECK(alone || part == L"menus" || part == L"models");
    g_build = build_of(g_number);
    P = &PLACES[gog()][g_number - 1];
    G = tomb::game(uint32_t(1) << (g_number - 1), g_build);
    const std::wstring n = std::to_wstring(g_number);
    const fs::path here = fs::current_path(), mine = here / n / L"mods" / L"outfits";
    fs::create_directories(mine);
    fs::create_directories(here / L"1" / L"ITEM");
    const fs::path items = g_games / L"1" / L"ITEM";
    for (const wchar_t* f : {L"OUTFIT_TR1_CLASSIC.TRM", L"OUTFIT_TR2_GYM.TRM", L"OUTFIT_TR3_COAST.TRM"})
        fs::copy_file(items / f, here / L"1" / L"ITEM" / f);
    if (!alone) {
        // Two packs with textures of the same numbers, which are also the game's; the second also with hands and a head.
        const Bytes classic = packs::read(items / L"OUTFIT_TR1_CLASSIC.TRM");
        put(mine / L"Alpha Dress 1159 1 2026-12-19" / L"1" / L"ITEM" / L"OUTFIT_TR1_CLASSIC.TRM", classic);
        for (int id : {8001, 8004, 8005}) put(mine / L"Alpha Dress 1159 1 2026-12-19" / L"1" / L"TEX" / (std::to_wstring(id) + L".DDS"), picture(0x11));
        put(here / L"1" / L"mods" / L"outfits" / L"Beta" / L"OUTFIT_BETA_COAT.TRM", classic);      // (in the first game's folder)
        for (const wchar_t* f : {L"HEAD_IDLE.TRM", L"HAND_GLOVES_REST.TRM", L"HAND_BARE_REST.TRM", L"OUTFIT_HAIR.TRM"})
            put(here / L"1" / L"mods" / L"outfits" / L"Beta" / L"1" / L"ITEM" / f, packs::read(items / f));
        for (int id : {8000, 8001, 8002, 8003, 8004, 8005, 8010, 8011})
            put(here / L"1" / L"mods" / L"outfits" / L"Beta" / L"TEX" / (std::to_wstring(id) + L".DDS"), picture(0x22));
        put(mine / L"Gamma" / L"8004.DDS", picture(0x33));
        put(mine / L"Gamma" / L"8005.DDS", picture(0x33));
        put(mine / L"Gamma" / L"8011.DDS", picture(0x33));
    }
    std::ofstream(mine / L"worn.txt") << "Beta/OUTFIT_BETA_COAT\r\non\r\n";
    // Which textures the game has: only their names.
    for (int g : {1, g_number})
        if (!fs::exists(here / std::to_wstring(g) / L"TEX"))
            for (const auto& e : fs::directory_iterator(g_games / std::to_wstring(g) / L"TEX"))
                put(here / std::to_wstring(g) / L"TEX" / e.path().filename(), {});
    int real = 0;
    if (packs_folder && !alone)
        for (const auto& e : fs::directory_iterator(packs_folder)) {
            if (!e.is_directory()) continue;         // (worn.txt, if it is the folder of an installed game)
            const std::wstring cmd = L"cmd /c mklink /J \"" + (mine / e.path().filename()).wstring() + L"\" \"" + e.path().wstring() + L"\" >nul";
            CHECK(_wsystem(cmd.c_str()) == 0);
            g_links.push_back(mine / e.path().filename());
            ++real;
        }

    const fs::path copy = here / n / (L"tomb" + n + L"_orig.dll");
    fs::copy_file(dll, copy);
    g_base = reinterpret_cast<uint8_t*>(LoadLibraryW(copy.c_str()));
    CHECK(g_base);
    if (!g_base) return;
    mem<uint8_t*>(G->iface) = g_table;
    for (uint32_t i = 0; i < 0x340; i += 8) field<void*>(i) = reinterpret_cast<void*>(+[] {});
    field<void (*)(const char*, char*)>(0x10) = [](const char* name, char* out) {
        strcpy(out, (g_games / std::to_wstring(g_folder + 1)).string().c_str());
        strcat(strcat(out, "\\"), name);
    };
    field<int (*)()>(0x18) = [] { return g_folder; };
    field<void (*)(int)>(0x20) = [](int g) { g_folder = g; };
    field<void* (*)()>(0x30) = []() -> void* { return g_scratch.data(); };
    field<void* (*)(void*, int, int)>(0x180) = make_mesh;
    field<void (*)(void*)>(0x188) = free_mesh;
    field<void (*)(const char*, uint16_t*, uint16_t, uint16_t)>(0x248) = load_textures;
    field<uint8_t>(0x854) = 1;                       // the remastered graphics
    field<uint32_t>(0x6BC) = 0;
    g_folder = g_number - 1;
    DWORD old;
    VirtualProtect(g_base + P->render, 16, PAGE_EXECUTE_READWRITE, &old);
    jump_to(g_base + P->render, reinterpret_cast<const void*>(render));

    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    CHECK(g_tick != nullptr);
    if (!g_tick) { printf("%s\n", g_log.c_str()); return; }
    std::vector<fs::path> folders = {mine};
    if (g_number != 1) folders.push_back(here / L"1" / L"mods" / L"outfits");
    const packs::Library lib = packs::scan(folders, g_number, here / L"1" / L"ITEM");
    g_check_lib = &lib;
    // (All of the game's own only now: with them there would be more variants of the pack that has only textures.)
    for (const auto& e : fs::directory_iterator(items))
        if (e.path().filename().wstring().starts_with(L"OUTFIT_TR") && !e.path().stem().wstring().starts_with(L"OUTFIT_TRX"))
            fs::copy_file(e.path(), here / L"1" / L"ITEM" / e.path().filename(), fs::copy_options::skip_existing);

    if (alone) {
        SavedGames().without_packs(mine);
        CHECK(g_bad_frees == 0);
        if (g_failed) printf("%s\n", g_log.c_str());
        return;
    }

    // The one of the last time is on from the first level.
    const int alpha = option("Alpha Dress"), beta = option("Beta Coat"), gamma = option("Gamma");
    CHECK(shown() == OWN + beta);
    level(1);
    int ours = 0;
    draw();
    CHECK(body() && body() != outfits()[1].mesh && textures_right(body(), &ours) && ours == 7);
    CHECK(textures_right(outfits()[1].mesh, &ours) && ours == 0);                          // the game's own is there, untouched
    CHECK(drawn("HEAD_IDLE") && textures_right(drawn("HEAD_IDLE")->mesh, &ours) && ours > 0);
    CHECK(drawn("HAND_GLOVES_REST") && textures_right(drawn("HAND_GLOVES_REST")->mesh, &ours) && ours == 2);
    CHECK(textures_right(outfits()[0].mesh, &ours) && ours == 1);                          // her hair
    CHECK(reinterpret_cast<Slot*>(g_base + P->objects + 0x58)->mesh == nullptr);           // nothing of it is kept to be freed twice

    // Another one while playing, and the game's again.
    wear_mod(alpha);
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(textures_right(body(), &ours) && ours == 3);
    for (const char* part : {"HEAD_IDLE", "HAND_GLOVES_REST"}) CHECK(drawn(part) && textures_right(drawn(part)->mesh, &ours) && ours == 0);
    CHECK(textures_right(outfits()[0].mesh, &ours) && ours == 0);
    wear_mod(gamma);
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(textures_right(body(), &ours) && ours == 3);
    off();
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(body() == outfits()[1].mesh && shown() == 0);
    CHECK(textures_right(body(), &ours) && ours == 0);
    if (part == L"menus") {
        ponytail();
        in_the_games_lists(mine / L"worn.txt", alpha, beta);
        SavedGames().with_packs(mine, alpha, beta);
        CHECK(g_bad_frees == 0);
        if (g_failed || real) printf("%s\n", g_log.c_str());
        return;
    }

    // Hands. 1 has gloves, 2 has none; and a challenge outfit's textures are its own, not those of ours.
    wear_mod(alpha);
    pick("hands", wear::BARE);
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(drawn("HAND_BARE_REST") && !drawn("HAND_GLOVES_REST"));
    pick("hands", wear::AS_GAME);
    draw();
    CHECK(!drawn("HAND_BARE_REST") && drawn("HAND_GLOVES_REST"));
    for (int outfit : {2, 15, 28, 44}) {
        level(outfit);
        CHECK(outfits()[outfit].mesh != nullptr);
        for (int hands : {wear::AS_GAME, wear::GLOVES, wear::BARE}) {
            pick("hands", hands);
            draw();
            const bool bare = hands == wear::BARE || (hands == wear::AS_GAME && outfit <= 32 && (tomb::BARE_HANDS >> outfit & 1));
            CHECK(body() != outfits()[outfit].mesh && !g_drawn[0].dlc_textures && textures_right(body(), &ours) && ours == 3);
            CHECK(drawn(bare ? "HAND_BARE_REST" : "HAND_GLOVES_REST") != nullptr);
        }
    }
    pick("hands", wear::AS_GAME);

    // Again and again: the list of textures, the models and the game's memory do not grow. First all of the game's, none of them hers.
    level(1);
    auto round = [&] {
        for (int n = 1; n <= OWN; ++n) {
            wear_own(n);
            g_tick(nullptr, TRML_TICK_PRE);
            draw();
            CHECK(body() && body() == outfits()[n].mesh && g_drawn[0].name == outfits()[n].name && g_drawn[0].dlc_textures == (n >= tomb::FIRST_DLC));
            if (n < tomb::FIRST_DLC) CHECK(textures_right(body()));
            CHECK(field<int32_t>(tomb::IFACE_OUTFIT) == 1 && drawn(n <= 32 && (tomb::BARE_HANDS >> n & 1) ? "HAND_BARE_REST" : "HAND_GLOVES_REST"));
        }
        for (int i = 0; i <= lib.modded; ++i) {
            if (i) wear_mod(i - 1);
            else wear_own(1);
            g_tick(nullptr, TRML_TICK_PRE);
            draw();
            CHECK(body() && textures_right(body()));
            for (const Drawn& d : g_drawn) CHECK(textures_right(d.mesh));
            CHECK((body() == outfits()[1].mesh) == (i == 0));
        }
    };
    round();
    round();                                         // (in the first her hands and head are still in the game's own memory)
    const int blocks = models_memory();
    const size_t meshes = g_meshes.size();
    const int textures = tex_count(), left = mem<int32_t>(G->pool_left);
    for (int i = 0; i < 5; ++i) round();
    CHECK(tex_count() == textures && mem<int32_t>(G->pool_left) == left && g_meshes.size() == meshes);
    CHECK(models_memory() == blocks);
    CHECK(textures < 0x17F);
    printf("%d outfits, %d textures in the level's list of which 100 are the level's\n", static_cast<int>(lib.outfits.size()), textures);

    // No room: she keeps the game's, and it says so.
    const std::string all_well = "More outfits for Lara, beside the game's own\nOutfits found: " + std::to_string(lib.outfits.size()) +
                                 (lib.notes.empty() ? "" : "\nloader.log says which files were left out, and why.");
    CHECK(g_about == all_well);
    wear_mod(alpha);
    level(1, 0x17F - 1);
    draw();
    CHECK(body() == outfits()[1].mesh);
    CHECK(g_about == all_well.substr(0, all_well.find('\n', all_well.find('\n') + 1)) + "\nAlpha Dress: No room left in this level" +
                         (lib.notes.empty() ? "" : "\nloader.log says which files were left out, and why."));
    const int full = tex_count();
    for (int plus : {0, 1}) {                        // the same for one of the game's, hers or not
        field<int32_t>(tomb::IFACE_PLUS + 4 * static_cast<uint32_t>(g_folder)) = plus;
        wear_own(6);
        g_tick(nullptr, TRML_TICK_PRE);
        draw();
        CHECK(body() == outfits()[1].mesh && !outfits()[6].mesh && tex_count() == full && field<int32_t>(tomb::IFACE_OUTFIT) == 1);
        CHECK(g_about.find("\nBomber: No room left in this level") != std::string::npos && shown() == 5);
    }
    field<int32_t>(tomb::IFACE_PLUS + 4 * static_cast<uint32_t>(g_folder)) = 0;
    wear_own(20);                                    // (those of the challenges have a list of their own)
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(body() == outfits()[20].mesh && g_about == all_well);
    wear_mod(alpha);
    level(1);
    CHECK(g_about == all_well);
    draw();
    CHECK(body() != outfits()[1].mesh && textures_right(body()));

    // The keys: through all of the game's, those she does not have too, and all of the packs', round and round, either way.
    const int all = OWN + lib.modded;
    level(1);
    wear_own(1);
    for (const auto& [key, by] : {std::pair("next", 1), std::pair("previous", -1)})
        for (int i = 1; i <= 2 * all; ++i) {
            press(key);
            const int at = ((by * i) % all + all) % all;
            CHECK(shown() == at);
            if (i > all) continue;                   // (once pressed while she plays, once all in a row)
            g_tick(nullptr, TRML_TICK_PRE);
            draw();
            CHECK(shown() == at && body() && (at < OWN ? body() == outfits()[at + 1].mesh : body() != outfits()[1].mesh && textures_right(body())));
        }
    wear_mod(gamma);
    CHECK(memo(mine / L"worn.txt") == "Gamma/OUTFIT_TR1_CLASSIC on");
    press("next");
    press("previous");
    CHECK(memo(mine / L"worn.txt") == "Gamma/OUTFIT_TR1_CLASSIC on" && shown() == OWN + gamma);

    // The modded ones are off: the game's own, round and round; the menu's list, that still has the names, does too.
    pick("modded", 0);
    CHECK(shown() == 0 && memo(mine / L"worn.txt") == "Gamma/OUTFIT_TR1_CLASSIC off");
    press("previous");
    CHECK(shown() == OWN - 1);
    press("next");
    CHECK(shown() == 0);
    pick("outfit", all - 1);                         // (left of the first)
    CHECK(shown() == OWN - 1);
    pick("outfit", OWN);                             // (right of the last)
    CHECK(shown() == 0);
    g_tick(nullptr, TRML_TICK_PRE);
    draw();
    CHECK(body() == outfits()[1].mesh);
    pick("modded", 1);
    CHECK(shown() == 0);
    press("previous");
    CHECK(shown() == all - 1);

    // Another game runs in the same exe: its numbers are not ours.
    g_folder = g_number % 3;
    CHECK(open_and_read(L"TEX\\28672.DDS").empty());
    g_folder = g_number - 1;
    CHECK(!open_and_read(L"TEX\\28672.DDS").empty());
    CHECK(g_bad_frees == 0);
    if (real) for (const auto& o : lib.outfits) printf("    %s\n", o.label.c_str());
    if (g_failed || real) printf("%s\n", g_log.c_str());
}

static LONG WINAPI crashed(EXCEPTION_POINTERS* e) {    // where, as an offset in the game's DLL if it is there
    const auto* r = e->ExceptionRecord;
    printf("CRASHED at %p = game + %llx, address %llx; %d checks before\n", r->ExceptionAddress,
           static_cast<unsigned long long>(static_cast<uint8_t*>(r->ExceptionAddress) - g_base),
           static_cast<unsigned long long>(r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0), g_checks);
    const auto* sp = reinterpret_cast<uint8_t* const*>(e->ContextRecord->Rsp);
    for (int i = 0; i < 200; ++i)
        if (g_base && sp[i] > g_base + 0x1000 && sp[i] < g_base + 0x140000) printf("  stack: game + %llx\n", static_cast<unsigned long long>(sp[i] - g_base));
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    SetUnhandledExceptionFilter(crashed);
    files_and_names();
    if (argc >= 5) {
        g_number = argv[1][0] - L'0';
        g_games = argv[3];
        on_the_game(argv[2], argv[4], argc > 5 ? argv[5] : nullptr);
    }
    for (const auto& l : g_links) CHECK(RemoveDirectoryW(l.c_str()));    // (the link, never what is in it)
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
