#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "crash_test.h"

int main(int argc, char** argv) {
    const int drives = argc > 1 ? std::atoi(argv[1]) : 10000;
    if (drives < 1) { std::puts("usage: crash_tester [number of drives]"); return 2; }
    const auto t0 = std::chrono::steady_clock::now();
    if (const auto crash = crashTest(0, uint32_t(drives))) {
        const Scenario& s = crash->smallest;
        std::printf("BROKEN on drive %u: %s\n", crash->seed, crash->rule.c_str());
        std::printf("Shrunk from %zu events to %zu. Outside %.0f C:\n", crash->eventsBefore, s.events.size(), s.outsideC);
        for (auto& e : s.events) std::printf("   %s\n", describe(e).c_str());
        save(s, "failure.drive");
        std::puts("Saved. Watch it on the screen with: ./build/climate_node --replay failure.drive");
        return 1;
    }
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%d drives, %.0f simulated hours, no safety rule broken. Took %.1f seconds.\n", drives, drives * 120 / 3600.0, sec);
}
