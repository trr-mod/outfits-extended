#include "packs.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <fstream>
#include <set>

namespace packs {
namespace {

std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c -= 32;
    return s;
}
bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
bool ends(const std::string& s, const std::string& with) {
    return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0;
}
std::string stem(const fs::path& p) { return upper(utf8(p.stem().wstring())); }

// The game a file of a pack is for: a folder 1, 2 or 3 it is in, or 0.
int game_of(const fs::path& relative) {
    for (const fs::path& part : relative.parent_path())
        if (part == L"1" || part == L"2" || part == L"3") return part.native()[0] - L'0';
    return 0;
}

bool is_cut_head(const std::string& n) { return (starts(n, "PLAYER_") || starts(n, "LARA_CUT")) && ends(n, "_HEAD"); }

// The textures nearly every outfit has: her face, skin and hair. A pack with only these has no outfit.
bool is_common(int id) { return id == 8001 || id == 8002 || id == 8003; }

struct File {
    fs::path path;
    int game;
    bool at_top;     // right in the pack's folder
};

}  // namespace

std::string utf8(const std::wstring& w) {
    std::string s(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), static_cast<int>(s.size()), nullptr, nullptr);
    return s;
}

bool is_part(const std::string& n) {
    return starts(n, "HAND_") || starts(n, "HOLSTER_") || starts(n, "HEAD_") || n == "OUTFIT_HAIR" || is_cut_head(n);
}

std::vector<uint8_t> read(const fs::path& p) {
    std::error_code ec;
    const auto size = fs::file_size(p, ec);
    if (ec || size > (64u << 20)) return {};
    std::vector<uint8_t> b(static_cast<size_t>(size));
    std::ifstream f(p, std::ios::binary);
    if (!f.read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(b.size()))) return {};
    return b;
}

const char* check_texture(const fs::path& p) {
    uint8_t h[148] = {};
    std::ifstream f(p, std::ios::binary);
    if (!f.read(reinterpret_cast<char*>(h), sizeof h) || memcmp(h, "DDS ", 4) != 0) return "not a DDS picture";
    auto at = [&](int o) { uint32_t v; memcpy(&v, h + o, 4); return v; };
    if (at(16) != 512 || at(12) != 512) return "not 512 x 512";
    if (memcmp(h + 84, "DX10", 4) != 0 || at(128) != 98) return "not BC7 (DX10, format 98)";
    if (at(28) < 6) return "fewer than 6 mipmaps";
    size_t need = 148;
    for (uint32_t s = 512, i = 0; i < 6; ++i, s /= 2) need += static_cast<size_t>(s / 4) * (s / 4) * 16;
    std::error_code ec;
    if (fs::file_size(p, ec) < need || ec) return "cut short";
    return nullptr;
}

// TRM: "TRM\2"; u32 n, n materials of 44 bytes; u32 n, n u16 texture numbers, to a multiple of 4 bytes; u32 bones, and if there
// are any: 48 bytes each, u32 n, 2 * n u32, u32 n, n u32, u16 frame bones, u16, 48 * n * frame bones bytes; u32 indices,
// u32 vertices, u16 indices, to a multiple of 4 bytes; vertices of 24 bytes, whose byte 15 is a texture of the list, from 1.
const char* prepare(std::vector<uint8_t>& b, const std::map<int, int>& textures, std::vector<uint16_t>* ids) {
    static const char kShort[] = "cut short";
    size_t o = 0;
    const size_t size = b.size();
    auto u32 = [&](size_t at) { uint32_t v; memcpy(&v, &b[at], 4); return v; };
    auto count = [&](uint32_t* n) { if (size - o < 4) return false; *n = u32(o); o += 4; return true; };
    auto skip = [&](uint64_t n, uint64_t each) { if (n * each > size - o) return false; o += static_cast<size_t>(n * each); return true; };
    uint32_t materials, ntex, bones, n, indices, vertices;
    if (!count(&n) || n != 0x024D5254) return "not a TRM model";
    if (!count(&materials)) return kShort;
    const size_t at_materials = o;
    if (materials > 4096 || !skip(materials, 44) || !count(&ntex)) return kShort;
    if (ntex > 64) return "over 64 textures";
    const size_t at_ids = o;
    if (!skip((ntex + 1) / 2, 4) || !count(&bones)) return kShort;
    if (bones) {
        uint32_t keys;
        if (!skip(bones, 48) || !count(&n) || !skip(n, 8) || !count(&keys) || !skip(keys, 4) || !count(&n)) return kShort;
        if (!skip(uint64_t(n & 0xFFFF) * keys, 48)) return kShort;
    }
    if (!count(&indices) || !count(&vertices)) return kShort;
    const size_t at_indices = o;
    if (!skip((uint64_t(indices) + 1) / 2, 4)) return kShort;
    const size_t at_vertices = o;
    if (!skip(vertices, 24)) return kShort;
    for (uint32_t i = 0; i < indices; ++i) {
        uint16_t v;
        memcpy(&v, &b[at_indices + i * 2], 2);
        if (v >= vertices) return "a triangle without its vertex";
    }
    for (uint32_t i = 0; i < vertices; ++i)
        if (b[at_vertices + i * 24 + 15] > ntex) return "a vertex without its texture";
    for (uint32_t i = 0; i < materials; ++i) {          // some kinds name textures too: one, two or three
        const size_t m = at_materials + i * 44;
        const uint32_t kind = u32(m);
        const int uses = kind == 13 ? 3 : kind == 20 ? 2
                       : kind == 3 || kind == 10 || kind == 11 || kind == 12 || kind == 14 || kind == 17 || kind == 19 ? 1 : 0;
        for (int k = 0; k < uses; ++k) {
            float f;
            memcpy(&f, &b[m + 4 + k * 4], 4);
            if (!(f >= 0 && f <= static_cast<float>(ntex))) return "a material without its texture";
        }
    }
    for (uint32_t i = 0; i < ntex; ++i) {
        uint16_t id;
        memcpy(&id, &b[at_ids + i * 2], 2);
        if (const auto it = textures.find(id); it != textures.end()) {
            id = static_cast<uint16_t>(it->second);
            memcpy(&b[at_ids + i * 2], &id, 2);
        }
        if (ids) ids->push_back(id);
    }
    return nullptr;
}

std::wstring clean_name(std::wstring s) {
    // From the first run of digits (two or more) after a space or - that is followed by another one: a site's numbers.
    for (size_t i = 1; i + 1 < s.size(); ++i) {
        auto gap = [&](size_t at) { return s[at] == L' ' || s[at] == L'-'; };
        if (!gap(i - 1) || !iswdigit(s[i])) continue;
        size_t e = i;
        while (e < s.size() && iswdigit(s[e])) ++e;
        if (e - i < 2 || e + 1 >= s.size() || !gap(e) || !iswdigit(s[e + 1])) continue;
        s.resize(i - 1);
        break;
    }
    while (!s.empty() && (s.back() == L' ' || s.back() == L'-' || s.back() == L'_')) s.pop_back();
    return s;
}

std::string nice_name(const std::string& file) {
    std::string s = file;
    if (starts(upper(s), "OUTFIT_")) s.erase(0, 7);
    const bool shout = s == upper(s);        // all capitals: make them words
    std::string out;
    for (size_t i = 0; i < s.size();) {
        size_t e = s.find('_', i);
        if (e == std::string::npos) e = s.size();
        std::string w = s.substr(i, e - i);
        if (shout && !(w.size() <= 3 && starts(w, "TR")))
            for (size_t k = 1; k < w.size(); ++k)
                if (w[k] >= 'A' && w[k] <= 'Z') w[k] += 32;
        if (!w.empty()) out += (out.empty() ? "" : " ") + w;
        i = e + 1;
    }
    return out.empty() ? file : out;
}

Library scan(const std::vector<fs::path>& folders, int game, const fs::path& items) {
    Library lib;
    std::error_code ec;
    auto note = [&](const fs::path& p, const char* why) { lib.notes.push_back(utf8(p.wstring()) + ": " + why); };
    // Does the game have this texture? (Yes if its folder is not there to look in.)
    auto game_has = [&](int id) {
        const fs::path tex = (id >= 8000 && id < 9000 ? items.parent_path() : items.parent_path().parent_path() / std::to_wstring(game)) / L"TEX";
        std::error_code e;
        return !fs::is_directory(tex, e) || fs::exists(tex / (std::to_wstring(id) + L".DDS"), e);
    };
    // The game's own outfits: what they are called, and their textures.
    std::map<std::string, std::pair<fs::path, std::vector<uint16_t>>> stock;
    for (const auto& e : fs::directory_iterator(items, ec)) {
        const std::string n = stem(e.path());
        if (upper(utf8(e.path().extension().wstring())) != ".TRM" || !starts(n, "OUTFIT_TR") || ends(n, "_HD")) continue;
        auto b = read(e.path());
        std::vector<uint16_t> ids;
        if (!prepare(b, {}, &ids)) stock[n] = {e.path(), ids};
    }

    std::vector<fs::path> dirs;
    std::set<std::wstring> seen;             // a pack in two of the folders: the first one
    for (const fs::path& folder : folders) {
        std::vector<fs::path> here;
        for (const auto& e : fs::directory_iterator(folder, ec))
            if (e.is_directory(ec)) here.push_back(e.path());
        std::sort(here.begin(), here.end());
        for (const auto& d : here) {
            std::wstring low = d.filename().wstring();
            CharLowerW(low.data());
            if (seen.insert(low).second) dirs.push_back(d);
        }
    }
    for (const fs::path& dir : dirs) {
        std::map<int, std::vector<File>> textures;
        std::map<std::string, std::vector<File>> models;
        auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
        for (const auto end = fs::recursive_directory_iterator(); !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const fs::path p = it->path();
            const std::string ext = upper(utf8(p.extension().wstring())), n = stem(p);
            const File f = {p, game_of(p.lexically_relative(dir)), it.depth() == 0};
            if (ext == ".TRM") models[n].push_back(f);
            else if (ext == ".DDS" && n.size() <= 5 && n.find_first_not_of("0123456789") == std::string::npos && !n.empty())
                textures[std::stoi(n)].push_back(f);
        }
        // Of files with the same name in the folders of the games: this game's, else the first's, else any.
        auto best = [&](std::vector<File>& v, int first) -> const File& {
            auto rank = [&](const File& f) { return f.game == first ? 0 : f.game == game ? 1 : f.game == 0 ? 2 : 3; };
            return *std::min_element(v.begin(), v.end(), [&](const File& a, const File& b) {
                return rank(a) != rank(b) ? rank(a) < rank(b) : a.path < b.path; });
        };

        Pack pack;
        pack.name = clean_name(dir.filename().wstring());
        const size_t textures_before = lib.textures.size();
        for (auto& [id, files] : textures) {
            const fs::path& p = best(files, id >= 8000 && id < 9000 ? 1 : game).path;   // (8000-8999: always the first game's folder)
            if (const char* why = check_texture(p)) { note(p, why); continue; }
            if (VIRTUAL + lib.textures.size() >= VIRTUAL_END) { note(p, "too many textures in all the packs"); continue; }
            pack.textures[id] = VIRTUAL + static_cast<int>(lib.textures.size());
            lib.textures.push_back(p);
        }
        const size_t before = lib.outfits.size();
        const int index = static_cast<int>(lib.packs.size());
        const std::string folder = utf8(dir.filename().wstring()), title = utf8(pack.name);
        auto good = [&](const fs::path& p) {
            auto b = read(p);
            std::vector<uint16_t> ids;
            const char* why = prepare(b, {}, &ids);
            if (why) { note(p, why); return false; }
            // Textures that are nowhere: the game would show whatever was in their place before. If they are half of the model's it
            // is not used; else the nearest one it has takes their place.
            std::vector<int> there, missing;
            for (int id : ids) ((textures.count(id) && pack.textures.count(id)) || game_has(id) ? there : missing).push_back(id);
            if (!missing.empty() && missing.size() >= there.size()) { note(p, "most of its textures are neither in the pack nor in the game"); return false; }
            for (int id : missing) {
                if (pack.textures.count(id)) continue;       // (mended for another model)
                const int with = *std::min_element(there.begin(), there.end(), [&](int x, int y) { return std::abs(x - id) < std::abs(y - id); });
                const auto file = pack.textures.find(with);
                pack.textures[id] = file == pack.textures.end() ? with : file->second;
                lib.notes.push_back(folder + ": texture " + std::to_string(id) + " is neither in it nor in the game, " + std::to_string(with) + " is used");
            }
            return true;
        };
        std::vector<std::string> own;        // those called as one of the game's
        for (auto& [n, files] : models) {
            const File& f = best(files, game);
            if (is_part(n)) {
                // Those in a folder of another game are not for this one, but for Lara's own, which are all in the first's.
                const bool shared = f.game == 1 && !is_cut_head(n);
                if ((f.game == 0 || f.game == game || shared) && good(f.path)) pack.parts[n] = f.path;
            } else if ((starts(n, "OUTFIT_") && !starts(n, "OUTFIT_HANDS_") && !ends(n, "_HD")) || f.at_top) {
                if (!good(f.path)) continue;
                if (stock.count(n)) own.push_back(n);
                lib.outfits.push_back({index, f.path, folder + "/" + n, nice_name(utf8(f.path.stem().wstring()))});
            }
        }
        if (lib.outfits.size() == before && !pack.textures.empty()) {     // only textures: the game's outfits that have most of them
            double most = 0.5;
            std::vector<std::string> those;
            for (const auto& [n, s] : stock) {
                int of = 0, has = 0;
                for (uint16_t id : s.second)
                    if (!is_common(id)) ++of, has += static_cast<int>(pack.textures.count(id));
                const double part = of ? static_cast<double>(has) / of : 0;
                if (part < most) continue;
                if (part > most) those.clear();
                most = part;
                those.push_back(n);
            }
            for (const auto& n : those) {
                own.push_back(n);
                lib.outfits.push_back({index, stock[n].first, folder + "/" + n, nice_name(n)});
            }
        }
        // A name of the game's says nothing about whose it is: the pack's does.
        for (size_t i = before; i < lib.outfits.size(); ++i) {
            Outfit& o = lib.outfits[i];
            const std::string n = o.key.substr(folder.size() + 1);
            if (std::find(own.begin(), own.end(), n) != own.end())
                o.label = lib.outfits.size() - before == 1 ? title : title + ": " + nice_name(n);
        }
        if (lib.outfits.size() == before) {
            note(dir, "no outfit in it");
            lib.textures.resize(textures_before);
            continue;
        }
        lib.packs.push_back(std::move(pack));
    }
    // Two of the same name: say whose they are.
    std::map<std::string, int> names;
    for (const Outfit& o : lib.outfits) ++names[o.label];
    for (Outfit& o : lib.outfits)
        if (names[o.label] > 1) o.label += " (" + utf8(lib.packs[static_cast<size_t>(o.pack)].name) + ")";
    lib.modded = static_cast<int>(lib.outfits.size());
    lib.items = items;
    return lib;
}

}  // namespace packs
