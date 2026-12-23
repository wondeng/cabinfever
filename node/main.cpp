#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <thread>
#include "virtual_car.h"

// Runs the virtual car as its own program, 20 steps a second.
static void logRow(std::FILE* csv, const Rig& r) {
    std::fprintf(csv, "%.2f,%s,%s,%.2f,", r.time, name(r.out.state), name(r.out.fault), r.cabin.cabinC);
    if (r.front()) std::fprintf(csv, "%.2f", *r.front());
    std::fputc(',', csv);
    if (r.rear()) std::fprintf(csv, "%.2f", *r.rear());
    std::fprintf(csv, ",%.1f,%.3f,%.3f,%.2f\n", r.command.setpointC, r.out.heater, r.out.cooler, r.out.fan);
    std::fflush(csv);
}

int main(int argc, char** argv) try {
    std::string can, replay, log;
    for (int i = 1; i < argc; ++i) {
        const bool more = i + 1 < argc;
        if (!std::strcmp(argv[i], "--can") && more) can = argv[++i];
        else if (!std::strcmp(argv[i], "--replay") && more) replay = argv[++i];
        else if (!std::strcmp(argv[i], "--log") && more) log = argv[++i];
        else { std::puts("usage: climate_node [--replay file] [--log file.csv] [--can vcan0]"); return 2; }
    }
    auto bus = openBus(can, false);
    VirtualCar car = replay.empty() ? VirtualCar(*bus) : VirtualCar(*bus, load(replay));
    std::FILE* csv = log.empty() ? nullptr : std::fopen(log.c_str(), "w");
    if (csv) std::fputs("time,state,fault,cabin_c,front_c,rear_c,setpoint_c,heater,cooler,fan\n", csv);
    std::puts(replay.empty() ? "Virtual car is running. Now open the screen. Ctrl C stops it."
                             : "Replaying a saved drive. The screen can watch but not steer.");

    State shown = State::Off;
    std::string said;
    auto wake = std::chrono::steady_clock::now();
    while (car.tick()) {
        const Rig& r = car.rig();
        if (const auto& p = car.replay()) {
            for (auto& e : p->justHappened) std::printf("   %s\n", describe(e).c_str());
            if (said != p->broken()) std::printf("RULE BROKEN: %s\n", (said = p->broken()).c_str());
        }
        if (r.out.state != shown) {
            std::printf("%7.2fs  %s to %s%s%s\n", r.time, name(shown), name(r.out.state),
                        r.out.fault == Fault::None ? "" : "  cause: ", r.out.fault == Fault::None ? "" : name(r.out.fault));
            shown = r.out.state;
        }
        std::fflush(stdout);
        if (csv) logRow(csv, r);
        wake += std::chrono::milliseconds(50);
        std::this_thread::sleep_until(wake);
    }
    std::puts("Drive finished.");
    if (csv) std::fclose(csv);
} catch (const std::exception& e) {
    std::fprintf(stderr, "Could not start: %s\n", e.what());
    return 1;
}
