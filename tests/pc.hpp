#pragma once
// Included in front of everything (/FI): what the sources of the SDK need from the console's compiler. A test runs on one thread, so plain reads and writes do.
#include <cstdint>
#include <cstdio>
#include <cstring>

#define __builtin_memcpy memcpy
#define __builtin_memcmp memcmp
#define __builtin_strlen strlen
enum { __ATOMIC_RELAXED, __ATOMIC_ACQUIRE, __ATOMIC_RELEASE, __ATOMIC_ACQ_REL };
template <class T> T __atomic_load_n(const T* at, int) { return *at; }
template <class T, class V> void __atomic_store_n(T* at, V value, int) { *at = static_cast<T>(value); }
template <class T, class V> T __atomic_fetch_add(T* at, V value, int) { const T was = *at; *at = static_cast<T>(was + value); return was; }
template <class T, class V> T __atomic_fetch_sub(T* at, V value, int) { const T was = *at; *at = static_cast<T>(was - value); return was; }
template <class T, class V> bool __atomic_compare_exchange_n(T* at, T* expected, V value, bool, int, int) {
    if (*at != *expected) {
        *expected = *at;
        return false;
    }
    *at = static_cast<T>(value);
    return true;
}

inline int g_Fails = 0;
inline void Check(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_Fails;
}
