// The finished mod in the finished loader, beside a copy of a game's own DLL that is not started (its exports are replaced in
// memory): loaded_test <the game: 1, 2, 3> <the loader's dist folder> <the mod's DLL> <the game's DLL>, in an empty folder.
#include <windows.h>

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "check.h"

static void* replace(void* fn, void* with) {
    uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(jump + 2, &with, 8);
    DWORD old;
    VirtualProtect(fn, sizeof jump, PAGE_EXECUTE_READWRITE, &old);
    return memcpy(fn, jump, sizeof jump);
}

// The mod looks for this function among those the exe imports, as the games' own does.
extern "C" __declspec(dllexport) const auto opens_files = &CreateFileW;

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return 2;
    const std::wstring n = argv[1], dist = std::wstring(argv[2]) + L"\\" + n + L"\\", file = wcsrchr(argv[3], L'\\') + 1;
    const std::wstring tomb = L"tomb" + n + L".dll", orig = L"tomb" + n + L"_orig.dll";
    CreateDirectoryW(L"mods", nullptr);
    CHECK(CopyFileW((dist + tomb).c_str(), tomb.c_str(), TRUE) && CopyFileW((dist + L"trml.dll").c_str(), L"trml.dll", TRUE));
    CHECK(CopyFileW(argv[3], (L"mods\\" + file).c_str(), TRUE) && CopyFileW(argv[4], orig.c_str(), TRUE));
    const std::string name(file.begin(), file.end());
    std::ofstream("loader.ini") << "[mods]\n" << name << "=1\n";

    // An outfit (one triangle, no texture), so that the mod changes all it can in the game.
    CreateDirectoryW(L"mods\\outfits", nullptr);
    CreateDirectoryW(L"mods\\outfits\\Triangle", nullptr);
    {
        const uint32_t head[] = {0x024D5254, 0, 0, 0, 3, 3, 0x00010000, 2};
        std::ofstream trm("mods\\outfits\\Triangle\\OUTFIT_TRIANGLE.TRM", std::ios::binary);
        trm.write(reinterpret_cast<const char*>(head), sizeof head).write(std::string(72, '\0').data(), 72);
    }

    wchar_t path[MAX_PATH];
    GetFullPathNameW(tomb.c_str(), MAX_PATH, path, nullptr);
    HMODULE loader = LoadLibraryW(path), game = GetModuleHandleW(orig.c_str());
    CHECK(loader && game);
    if (!loader || !game) return finish();
    static bool reached = false;
    replace(reinterpret_cast<void*>(GetProcAddress(game, "run")), reinterpret_cast<void*>(+[] { reached = true; }));
    static uint8_t shared[0x1000] = {};   // what the exe gives to `run`; its language is English
    reinterpret_cast<void (*)(void*)>(reinterpret_cast<void*>(GetProcAddress(loader, "run")))(shared);
    CHECK(reached);

    std::stringstream text;
    text << std::ifstream("loader.log").rdbuf();
    const std::string log = text.str();
    CHECK(log.find("(" + name + "): running") != std::string::npos);
    for (const char* bad : {"refused", "cannot", "crashed", "switched off", "another version", "expected", "already changed"}) CHECK(log.find(bad) == std::string::npos);
    CHECK(log.find("1 outfits in 1 folders") != std::string::npos);
    if (g_failed) printf("%s\n", log.c_str());
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
