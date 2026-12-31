// Which build of the game a test runs on: that of the copy of the game's own DLL that build.ps1 puts beside the test's folder,
// ..\original<n>.dll. Steam's and GOG's are not the same files, and the mod has other addresses for each. No file: Steam's.
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../sdk/trml.h"

inline uint32_t build_of(int number) {
    char path[32];
    snprintf(path, sizeof path, "..\\original%d.dll", number);
    const HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return TRML_BUILD_STEAM;
    uint8_t head[0x400] = {};
    DWORD got = 0;
    ReadFile(f, head, sizeof head, &got, nullptr);
    CloseHandle(f);
    uint32_t pe = 0, built = 0;                             // (when the file was built is in its header)
    memcpy(&pe, head + 0x3C, 4);
    if (pe <= sizeof head - 12) memcpy(&built, head + pe + 8, 4);
    for (const uint32_t gog : {0x6AA15B76u, 0x6AA15B8Du, 0x6AA15B85u})   // tomb1.dll, tomb2.dll, tomb3.dll of GOG build 60089001912254513
        if (built == gog) return TRML_BUILD_GOG;
    return TRML_BUILD_STEAM;
}
