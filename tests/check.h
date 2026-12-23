#pragma once
#include <cstdio>
#include <functional>
// Just enough of a test framework to read in one sitting.
inline int failures = 0;
inline bool ok = true;
#define CHECK(x) do { if (!(x)) { if (ok) std::printf("FAIL  %s\n", current); std::printf("        line %d: %s\n", __LINE__, #x); ok = false; } } while (0)
inline const char* current = "";
inline void test(const char* title, const std::function<void()>& body) {
    current = title; ok = true; body();
    if (ok) std::printf("pass  %s\n", title); else ++failures;
}
inline int finish() { std::printf("\n%s\n", failures ? "Some tests still fail." : "All tests pass."); return failures ? 1 : 0; }
