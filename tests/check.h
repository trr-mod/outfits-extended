#pragma once
#include <cstdio>
inline int g_checks = 0, g_failed = 0;
#define CHECK(x) \
    ((x) ? void(++g_checks) : void((++g_checks, ++g_failed, printf("%s:%d: %s\n", __FILE__, __LINE__, #x), fflush(stdout))))
inline int finish() {
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
