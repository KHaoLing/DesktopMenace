#define API extern "C"
#include "win_clock.h"
#include <cassert>
#include <cstdio>

static i64 hz = 10000000, ticks;
static u64 milliseconds;
static bool valid = true;

extern "C" B QueryPerformanceFrequency(i64* f) {
    *f = hz;
    return 1;
}
extern "C" B QueryPerformanceCounter(i64* v) {
    *v = ticks;
    return valid;
}
extern "C" u64 GetTickCount64() {
    return milliseconds;
}

int main() {
    platform::MicroClock clock;
    const i64 initial = 321090123456;
    ticks = initial;
    milliseconds = 777777777;
    clock.init();
    assert(clock() == 0);
    for (i64 d = 9223372036800; d < 9223372037000; ++d) {
        ticks = initial + d;
        assert(clock() == (u64)d / 10);
    }
    ticks = initial + hz * 86400 * 365 * 100 + 123456;
    assert(clock() == 86400ull * 365 * 100 * 1000000 + 12345);
    // Non-integral ticks per microsecond, with a negative counter origin.
    hz = 3579545;
    ticks = -900000;
    clock.init();
    ticks += hz * 86400 * 30 + hz - 1;
    u64 us = 86400ull * 30 * 1000000 + 999999;
    assert(clock() == us);
    valid = false;
    milliseconds += 86400ull * 30 * 1000 + 1001;
    assert(clock() == us + 1001);
    valid = true;
    assert(clock() == us + 1001);
    ticks += hz;
    assert(clock() == us + 1000000);
    // An invalid initial sample or frequency uses the millisecond clock only.
    valid = false;
    clock.init();
    valid = true;
    milliseconds += 16;
    assert(clock() == 16000);
    hz = 0;
    clock.init();
    milliseconds += 250;
    assert(clock() == 250000);
    puts("QPC overflow boundary, 100-year uptime, fractional frequency and fallback passed.");
}
