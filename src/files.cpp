#include "files.h"

#include <cstring>
#include <cwctype>
#include <string>

namespace files {
namespace {

using CreateFn = decltype(&CreateFileW);
CreateFn g_next_exe = nullptr, g_next_game = nullptr;        // what was in the tables
const std::vector<std::filesystem::path>* g_textures = nullptr;
int g_first = 0;
bool (*g_ours)() = nullptr;
const std::vector<uint8_t>* g_model = nullptr;               // (only on the game's thread, while it loads a model)

// A file with the model in it, gone when it is closed.
HANDLE model_file(const std::vector<uint8_t>& b) {
    wchar_t dir[MAX_PATH + 1], path[MAX_PATH + 1];
    if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"trm", 0, path)) return INVALID_HANDLE_VALUE;
    const HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return h;
    DWORD done = 0;
    if (WriteFile(h, b.data(), static_cast<DWORD>(b.size()), &done, nullptr) && done == b.size() &&
        SetFilePointer(h, 0, nullptr, FILE_BEGIN) == 0) return h;
    CloseHandle(h);
    return INVALID_HANDLE_VALUE;
}

// The texture this path asks for, or null.
const std::filesystem::path* texture(const wchar_t* path) {
    const size_t n = wcslen(path);
    if (n < 13) return nullptr;                              // TEX\28672.DDS
    const wchar_t* p = path + n - 13;
    if ((p[3] != L'\\' && p[3] != L'/') || _wcsnicmp(p, L"TEX", 3) != 0 || _wcsicmp(p + 9, L".DDS") != 0) return nullptr;
    int id = 0;
    for (int i = 4; i < 9; ++i) {
        if (p[i] < L'0' || p[i] > L'9') return nullptr;
        id = id * 10 + (p[i] - L'0');
    }
    if (id < g_first || id - g_first >= static_cast<int>(g_textures->size()) || !g_ours()) return nullptr;
    return &(*g_textures)[static_cast<size_t>(id - g_first)];
}

HANDLE open(CreateFn next, LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sec, DWORD how, DWORD flags, HANDLE like) {
    if (path && how == OPEN_EXISTING) {
        if (g_model) {
            const wchar_t* name = path + wcslen(path);
            while (name > path && name[-1] != L'\\' && name[-1] != L'/') --name;
            if (_wcsicmp(name, L"TRMLOUT.TRM") == 0) return model_file(*g_model);
        }
        if (const auto* t = texture(path)) return next(t->c_str(), access, share, sec, how, flags, like);
    }
    return next(path, access, share, sec, how, flags, like);
}
HANDLE WINAPI open_exe(LPCWSTR a, DWORD b, DWORD c, LPSECURITY_ATTRIBUTES d, DWORD e, DWORD f, HANDLE g) {
    return open(g_next_exe, a, b, c, d, e, f, g);
}
HANDLE WINAPI open_game(LPCWSTR a, DWORD b, DWORD c, LPSECURITY_ATTRIBUTES d, DWORD e, DWORD f, HANDLE g) {
    return open(g_next_game, a, b, c, d, e, f, g);
}

bool patch(HMODULE module, CreateFn with, CreateFn* before) {
    uint8_t* base = reinterpret_cast<uint8_t*>(module);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const DWORD at = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!at) return false;
    bool done = false;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + at); d->Name; ++d) {
        if (!d->OriginalFirstThunk) continue;
        const auto* name = reinterpret_cast<const IMAGE_THUNK_DATA64*>(base + d->OriginalFirstThunk);
        auto* entry = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + d->FirstThunk);
        for (; name->u1.AddressOfData; ++name, ++entry) {
            if (IMAGE_SNAP_BY_ORDINAL64(name->u1.Ordinal)) continue;
            if (strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData)->Name, "CreateFileW") != 0) continue;
            DWORD old;
            if (!VirtualProtect(entry, sizeof *entry, PAGE_READWRITE, &old)) return false;
            if (!done) *before = reinterpret_cast<CreateFn>(entry->u1.Function);
            entry->u1.Function = reinterpret_cast<ULONGLONG>(with);
            VirtualProtect(entry, sizeof *entry, old, &old);
            done = true;
        }
    }
    return done;
}

}  // namespace

bool install(HMODULE game, const std::vector<std::filesystem::path>* textures, int first, bool (*ours)()) {
    g_textures = textures;
    g_first = first;
    g_ours = ours;
    return patch(game, open_game, &g_next_game) && patch(GetModuleHandleW(nullptr), open_exe, &g_next_exe);
}
void offer(const std::vector<uint8_t>* model) { g_model = model; }

}  // namespace files
