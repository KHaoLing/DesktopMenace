#define API extern "C"
#include "win_fullscreen.h"
#include <cassert>
#include <cstdio>

static int state = 5, queries = 0;
static bool visible = true, iconic = false, cloaked = false, haveRect = true, haveState = true;
static RECT client = {0, 0, 1920, 1040};
static POINT origin = {0, 0};
extern "C" {
B IsWindowVisible(H) {
    return visible;
}
B IsIconic(H) {
    return iconic;
}
HR DwmGetWindowAttribute(H, D, void* out, D) {
    *(D*)out = cloaked ? 1 : 0;
    return 0;
}
B GetClientRect(H, RECT* r) {
    *r = client;
    return haveRect;
}
B ClientToScreen(H, POINT* p) {
    p->x += origin.x;
    p->y += origin.y;
    return 1;
}
HR SHQueryUserNotificationState(I* out) {
    ++queries;
    *out = state;
    return haveState ? 0 : -1;
}
}
int main() {
    using namespace runtime;
    ScreenLayout screens;
    screens.add({0, 0, 1920, 1040}, {0, 0, 1920, 1080});
    H app = (H)1, desktop = (H)2;
    platform::Fullscreen monitor;
    // A maximized app, Focus Assist and notifications marked busy do not
    // each imply full screen. Same-HWND transitions must still be detected.
    state = 2;
    assert(monitor.update(100, app, false, screens) == Normal);
    client.bottom = 1080;
    assert(monitor.update(349, app, false, screens) == Normal && queries == 1);
    assert(monitor.update(350, app, false, screens) == Hidden && queries == 2);
    assert(monitor.update(351, desktop, true, screens) == Normal && queries == 2);
    assert(monitor.update(352, nullptr, false, screens) == Normal);
    state = 6;
    client.bottom = 1040;
    assert(monitor.update(355, app, false, screens) == Normal);
    u64 t = 400;
    auto check = [&](Rendering expected) {
        t += 250;
        assert(monitor.update(t, app, false, screens) == expected);
        assert(interval(false, true, false, expected) == (expected == Normal ? ActiveMs : RestMs));
        assert(interval(true, true, false, expected) == 0);
    };
    state = 3; // Direct3D
    check(Hidden);
    state = 4; // presentation mode
    check(Hidden);
    haveState = false;
    check(Normal);
    client.bottom = 1080; // fullscreen video still works with no shell hint
    check(Hidden);
    haveRect = false;
    check(Normal);
    haveState = haveRect = true;
    state = 5;
    visible = false;
    check(Normal);
    visible = true;
    iconic = true;
    check(Normal);
    iconic = false;
    cloaked = true;
    check(Normal);
    cloaked = false;
    screens.add({-1920, 0, 0, 1040}, {-1920, 0, 0, 1080});
    check(Reduced);
    origin.x = -1920;
    check(Reduced);
    client.right = 3840;
    check(Hidden);
    client = {0, 0, 1280, 720};
    state = 3;
    check(Reduced);
    state = 1;
    check(Hidden);
    assert(monitor.update(t + 1, desktop, true, screens) == Normal);
    assert(interval(false, false, true, Hidden) == ActiveMs);
    puts("Fullscreen video, presentation, Direct3D, lock, focus changes and multi-display cadence passed.");
}
