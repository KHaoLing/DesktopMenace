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
    DesktopDragRecovery drag;
    // Ordinary click, including a small amount of pointer jitter.
    assert(!drag.update(100, true, true, 10, 10));
    assert(!drag.update(120, false, false, 11, 11));
    assert(!drag.update(300, false, false, 11, 11));
    // A drag originating on an app never rebuilds the desktop surfaces.
    assert(!drag.update(400, true, false, 10, 10));
    assert(!drag.update(450, true, true, 100, 100));
    assert(!drag.update(500, false, false, 100, 100));
    assert(!drag.update(700, false, false, 100, 100));
    // A desktop drag may end over a different window/monitor.
    assert(!drag.update(800, true, true, 10, 10));
    assert(!drag.update(850, true, false, 100, 100));
    assert(!drag.update(900, false, false, 100, 100));
    assert(!drag.update(1049, false, false, 100, 100));
    assert(drag.update(1050, false, false, 100, 100));
    assert(!drag.update(1100, false, false, 100, 100));
    // Fast drag, observed only at press and release, and another press while pending.
    assert(!drag.update(1200, true, true, 20, 20));
    assert(!drag.update(1250, false, false, -100, 20));
    assert(!drag.update(1300, true, false, -100, 20));
    assert(!drag.update(1450, true, false, -100, 20));
    assert(!drag.update(1500, false, false, -100, 20));
    assert(!drag.update(1649, false, false, -100, 20));
    assert(drag.update(1650, false, false, -100, 20));
    assert(!drag.update(1700, true, true, 0, 0));
    assert(!drag.update(1750, false, false, 10, 0));
    drag.reset();
    assert(!drag.update(2000, false, false, 10, 0));
    puts("16/250ms cadence, desktop drag recovery, timer cancellation/retry and shutdown policy passed.");
}
