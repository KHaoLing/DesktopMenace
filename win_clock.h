#pragma once
#include "winmini.h"

namespace platform {
// Both time sources measure elapsed time since the same initialization.
// Never multiply the entire QPC delta by one million: signed overflow at
// 10 MHz used to occur after just under 11 days.
struct MicroClock {
    static constexpr u64 PerSecond = 1000000;
    u64 frequency = 0, startMs = 0, last = 0;
    i64 startTicks = 0;

    void init() {
        startMs = GetTickCount64();
        last = 0;
        i64 hz = 0;
        frequency = QueryPerformanceFrequency(&hz) && hz > 0 && (u64)hz <= ~0ull / PerSecond &&
                            QueryPerformanceCounter(&startTicks)
                        ? (u64)hz
                        : 0;
    }

    u64 operator()() {
        i64 ticks = 0;
        u64 elapsed;
        if (frequency && QueryPerformanceCounter(&ticks) && ticks >= startTicks) {
            u64 delta = (u64)ticks - (u64)startTicks;
            elapsed = (delta / frequency) * PerSecond + (delta % frequency) * PerSecond / frequency;
        } else {
            elapsed = (GetTickCount64() - startMs) * 1000;
        }
        // A transient QPC failure must not move the clock backwards on recovery.
        if (elapsed > last)
            last = elapsed;
        return last;
    }
};
} // namespace platform
