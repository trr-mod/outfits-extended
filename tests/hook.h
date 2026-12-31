// What the loader's TrmlHost.hook and hook_kept do (tr-mod-loader, core/hooks.cpp), for the test that runs without it.
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <initializer_list>

inline void jump_to(uint8_t* at, const void* to) {   // jmp [rip]; then the address: no register is changed
    const uint8_t code[6] = {0xFF, 0x25, 0, 0, 0, 0};
    memcpy(at, code, sizeof code);
    memcpy(at + 6, &to, 8);
}

// Calls hook as the game called the function (four arguments in registers, eight more from the stack) and gives the registers
// back as they were: rcx, rdx, r8 to r11, xmm0 to xmm5, and rax unless the result is there (kept 1; in xmm0: kept 2).
inline void keeper(uint8_t* p, const void* hook, int kept) {
    const auto put = [&](std::initializer_list<uint8_t> bytes) { for (const uint8_t b : bytes) *p++ = b; };
    const auto put32 = [&](uint32_t v) { memcpy(p, &v, 4); p += 4; };
    put({0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53});   // push rax, rcx, rdx, r8, r9, r10, r11
    put({0x48, 0x81, 0xEC}), put32(0xC0);                                        // sub rsp, 0xC0
    for (uint8_t i = 0; i < 6; ++i) put({0x0F, 0x11, static_cast<uint8_t>(0x84 | i << 3), 0x24}), put32(0x60 + 16u * i);   // movups [rsp + ...], xmm
    for (uint32_t k = 0; k < 8; ++k) {
        put({0x48, 0x8B, 0x84, 0x24}), put32(0xC0 + 56 + 0x28 + 8 * k);          // mov rax, [rsp + ...]: the fifth argument and on
        put({0x48, 0x89, 0x84, 0x24}), put32(0x20 + 8 * k);                      // mov [rsp + ...], rax
    }
    put({0x48, 0xB8}), memcpy(p, &hook, 8), p += 8;                              // mov rax, hook
    put({0xFF, 0xD0});                                                           // call rax
    for (uint8_t i = kept == 2 ? 1 : 0; i < 6; ++i) put({0x0F, 0x10, static_cast<uint8_t>(0x84 | i << 3), 0x24}), put32(0x60 + 16u * i);
    put({0x48, 0x81, 0xC4}), put32(0xC0);                                        // add rsp, 0xC0
    put({0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59});           // pop r11, r10, r9, r8, rdx, rcx
    if (kept == 1) put({0x48, 0x8D, 0x64, 0x24, 0x08});                          // lea rsp, [rsp + 8]: rax is the result
    else put({0x58});                                                            // pop rax
    put({0xC3});
}

// kept -1: hook is jumped to (TrmlHost.hook); 0, 1, 2: it is called, and the registers are kept (TrmlHost.hook_kept's result).
inline bool patch_entry(uint8_t* fn, const uint8_t* expect, size_t size, const void* hook, void** original, int kept = -1) {
    if (size < 5 || size > 16 || kept > 2 || memcmp(fn, expect, size) != 0) return false;
    uint8_t* block = nullptr;                        // within reach of a rel32 jump
    for (uintptr_t d = 0x10000; !block && d < 0x70000000; d += 0x10000)
        block = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(fn) - d) & ~uintptr_t(0xFFFF)), 512,
                                                   MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!block) return false;
    memcpy(block, fn, size);                         // the original: its first instructions, then on into the function
    // (the first one may read through rip, a mov or lea of a 64-bit register: its copy is made to read the same place)
    if (size >= 7 && (fn[0] == 0x48 || fn[0] == 0x4C) && (fn[1] == 0x8B || fn[1] == 0x8D) && (fn[2] & 0xC7) == 0x05) {
        int32_t far_;
        memcpy(&far_, fn + 3, 4);
        far_ += static_cast<int32_t>(fn - block);
        memcpy(block + 3, &far_, 4);
    }
    jump_to(block + size, fn + size);
    if (kept < 0) jump_to(block + 32, hook);
    else keeper(block + 32, hook, kept);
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
