// What the loader's TrmlHost.hook does (tr-mod-loader, core/hooks.cpp), for the test that runs without it.
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstring>

inline void jump_to(uint8_t* at, const void* to) {   // mov rax, to; jmp rax
    const uint8_t code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(at, code, sizeof code);
    memcpy(at + 2, &to, 8);
}

inline bool patch_entry(uint8_t* fn, const uint8_t* expect, size_t size, const void* hook, void** original) {
    if (size < 5 || size > 16 || memcmp(fn, expect, size) != 0) return false;
    uint8_t* block = nullptr;                        // within reach of a rel32 jump
    for (uintptr_t d = 0x10000; !block && d < 0x70000000; d += 0x10000)
        block = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(fn) - d) & ~uintptr_t(0xFFFF)), 64,
                                                   MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!block) return false;
    memcpy(block, fn, size);                         // the original: its first instructions, then on into the function
    jump_to(block + size, fn + size);
    jump_to(block + 32, hook);
    *original = block;
    uint8_t jump[16];
    memset(jump, 0x90, sizeof jump);
    jump[0] = 0xE9;
    const auto rel = static_cast<int32_t>(block + 32 - (fn + 5));
    memcpy(jump + 1, &rel, 4);
    DWORD old;
    if (!VirtualProtect(fn, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(fn, jump, size);
    return VirtualProtect(fn, size, old, &old) != 0;
}
