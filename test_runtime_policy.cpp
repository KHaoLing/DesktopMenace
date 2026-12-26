#include <cassert>
#include <cstdio>
#include "runtime_policy.h"
int main() {
    using namespace runtime;
    unsigned current = 0, started = 0, stopped = 0;
    bool fail = false;
    auto stop = [&]() { stopped++; };
    auto start = [&](unsigned p) {
        started++;
        assert(p == 16 || p == 250);
        return !fail;
    };
    changeTimer(current, interval(false, false, false), stop, start);
    assert(current == 16 && started == 1);
    for (int i = 0; i < 100; i++)
        changeTimer(current, interval(false, true, false), stop, start);
    assert(started == 1 && stopped == 0);
    fail = true;
    changeTimer(current, interval(false, true, true), stop, start);
    assert(current == 16 && started == 2 && stopped == 0);
    fail = false;
    changeTimer(current, interval(false, true, true), stop, start);
    assert(current == 250 && started == 3 && stopped == 0);
    fail = true;
    changeTimer(current, interval(false, false, true), stop, start);
    assert(current == 250 && started == 4 && stopped == 0);
    fail = false;
    changeTimer(current, interval(false, false, true), stop, start);
    assert(current == 16 && started == 5 && stopped == 0);
    changeTimer(current, interval(true, false, false), stop, start);
    assert(!current && stopped == 1);
    changeTimer(current, 0, stop, start);
    assert(stopped == 1);
    fail = true;
    changeTimer(current, 16, stop, start);
    assert(!current);
    fail = false;
    changeTimer(current, 16, stop, start);
    assert(current == 16);
    assert(session(0x11, false) == Save && session(0x16, false) == None && session(0x16, true) == Exit);
    assert(interval(false, true, false, Reduced) == ActiveMs);
    assert(interval(false, true, true, Reduced) == RestMs);
    assert(interval(false, true, false, Hidden) == RestMs);
    puts("16/250ms cadence, timer cancellation/retry and shutdown policy passed.");
}
