// Exercise actual behavior functions (not just timing policy), without Windows.
#define API extern "C"
#include <cassert>
#include <cstdio>
#include "main.cpp"
static i64 renderTicks;
extern "C" {
u64 GetTickCount64() {
    return now;
}
B QueryPerformanceFrequency(i64* rate) {
    *rate = 10000000;
    return 1;
}
B QueryPerformanceCounter(i64* ticks) {
    *ticks = renderTicks;
    return 1;
}
B SetCursorPos(I, I) {
    assert(false && "Unexpected cursor mutation");
    return 0;
}
H MonitorFromPoint(POINT, D) {
    return nullptr;
}
B GetMonitorInfoW(H, MON*) {
    return 0;
}
B SystemParametersInfoW(U, U, void* p, U) {
    *(RECT*)p = {0, 0, 2560, 1440};
    return 1;
}
H WindowFromPoint(POINT) {
    return nullptr;
}
H GetAncestor(H h, U) {
    return h;
}
I GetClassNameW(H, W*, I) {
    return 0;
}
H GetForegroundWindow() {
    return nullptr;
}
short GetAsyncKeyState(I) {
    return 0;
}
void CoTaskMemFree(void*) {
}
B ClientToScreen(H, POINT*) {
    return 0;
}
B GetClientRect(H, RECT*) {
    return 0;
}
B IsWindow(H) {
    return 0;
}
D GetWindowThreadProcessId(H, D*) {
    return 0;
}
HR CoCreateInstance(const GUID&, void*, D, const GUID&, void**) {
    assert(false && "Unexpected icon COM operation");
    return -1;
}
H FindWindowExW(H, H, const W*, const W*) {
    return nullptr;
}
}
int main() {
    rng = 0x1234;
    now = 100000;
    count = 8;
    isDesktop = true;
    desktopAway = false;
    moveIcons = 0;
    cursorNudge = 0;
    follow = 1;
    social = 1;
    for (int j = 0; j < count; j++) {
        auto& c = cats[j];
        c = {};
        c.x = 100 + j * 150;
        c.y = 100;
        c.energy = 85;
        c.nextSocial = now + 100000;
        state(c, j == 0 ? SLEEP : j == 1 ? GROOM : j == 2 ? HISS : IDLE, 5000);
    }
    u64 original = cats[1].until, start = cats[1].started;
    isDesktop = false;
    leaveDesktop();
    assert(cats[0].state == SLEEP && !cats[0].restAt);
    for (int j = 1; j < count; j++) {
        assert(cats[j].restAt >= now + 2400);
        assert(cats[j].state != SLEEP);
    }
    for (int k = 0; k < 100; k++) {
        now += 16;
        for (int j = 0; j < count; j++)
            logic(cats[j], j, .016f);
    }
    assert(cats[1].state == GROOM && cats[1].until == original && cats[1].started == start);
    assert(cats[2].state == HISS);
    isDesktop = true;
    returnDesktop();
    for (int j = 1; j < count; j++) {
        assert(cats[j].state != SLEEP && !cats[j].wakeAt && !cats[j].restAt);
    }
    assert(cats[0].wakeAt > now);
    // Rapid focus switching never resets an ongoing non-interactive animation.
    for (int k = 0; k < 10; k++) {
        now += 20;
        isDesktop = false;
        leaveDesktop();
        now += 20;
        isDesktop = true;
        returnDesktop();
        assert(cats[1].started == start && cats[1].until == original && cats[1].state == GROOM);
    }
    // All cats reach rest, independently, with a global minimum onset spacing.
    now += 10000;
    isDesktop = false;
    for (int j = 0; j < count; j++) {
        state(cats[j], IDLE, 60000);
        cats[j].nextSocial = now + 100000;
    }
    leaveDesktop();
    u64 last = 0;
    int slept = 0;
    for (int k = 0; k < 2200; k++) {
        now += 16;
        for (int j = 0; j < count; j++) {
            bool was = cats[j].state == SLEEP;
            logic(cats[j], j, .016f);
            if (!was && cats[j].state == SLEEP) {
                assert(!last || now - last >= 450);
                last = now;
                slept++;
            }
        }
    }
    assert(slept == 8);
    for (int j = 0; j < count; j++)
        assert(cats[j].state == SLEEP);
    isDesktop = true;
    returnDesktop();
    for (int j = 0; j < count; j++) {
        assert(cats[j].wakeAt > now);
        for (int k = 0; k < j; k++)
            assert(cats[j].wakeAt != cats[k].wakeAt);
    }
    // A chase relinquishes cursor control, but retains heading/pose/phase.
    now += 1000;
    state(cats[1], RUN, 6500, 1);
    cats[1].wakeAt = 0;
    cats[1].visualTravel = 13.7f;
    cats[1].driveSpeed = 300;
    cats[1].tx = 800;
    cats[1].ty = 200;
    isDesktop = false;
    leaveDesktop();
    assert(cats[1].state == RUN && cats[1].goal == 0 && cats[1].visualTravel == 13.7f &&
           cats[1].driveSpeed == 300);
    assert(cats[1].tx == 800);
    // A pending swipe cannot move icons after focus is lost.
    isDesktop = true;
    returnDesktop();
    state(cats[1], SWAT, 950, 2);
    isDesktop = false;
    leaveDesktop();
    assert(cats[1].state == SWAT && cats[1].goal == 0);
    // Background autonomous movement and social behavior use the real logic.
    // Even with desktop-mischief options enabled, no COM/cursor mutation is permitted.
    count = 3;
    now += 10000;
    isDesktop = true;
    desktopAway = false;
    moveIcons = 1;
    cursorNudge = 1;
    ambush = 1;
    desktopIcons.count = 1;
    screens = {};
    screens.add({0, 0, 2560, 1440}, {0, 0, 2560, 1440});
    screens.build();
    for (int j = 0; j < count; j++) {
        auto& c = cats[j];
        c = {};
        c.x = j == 0 ? 100 : j == 1 ? 230 : 600;
        c.y = 100;
        c.energy = 90;
        c.nextSocial = 0;
        state(c, IDLE, 500);
    }
    cats[2].tx = 1000;
    cats[2].ty = 100;
    state(cats[2], WALK, 6000, 0);
    isDesktop = false;
    leaveDesktop();
    float initial = cats[2].x;
    now += 16;
    for (int j = 0; j < count; j++)
        logic(cats[j], j, .016f);
    assert((cats[0].state == HISS || cats[0].state == FIGHT) && cats[0].state == cats[1].state);
    for (int k = 0; k < 65; k++) {
        now += 16;
        for (int j = 0; j < count; j++)
            logic(cats[j], j, .016f);
    }
    assert(cats[2].x > initial + 20 && cats[2].state == WALK);
    for (int k = 0; k < 3000; k++) {
        now += 16;
        for (int j = 0; j < count; j++)
            logic(cats[j], j, .016f);
    }
    for (int j = 0; j < count; j++)
        assert(cats[j].state == SLEEP);
    moveIcons = cursorNudge = ambush = 0;
    desktopIcons.count = 0;
    unsigned d[8], first = 0;
    for (int r = 0; r < 1000; r++) {
        rest::delays(d, 8, rng);
        int f = 0;
        for (int j = 0; j < 8; j++) {
            assert(d[j] >= 2400 && d[j] <= 26200);
            if (d[j] < d[f])
                f = j;
            for (int i = 0; i < j; i++)
                assert(absI((int)d[j] - (int)d[i]) >= 850);
        }
        first |= 1u << f;
    }
    assert(first == 255);
    // Physical monitor selection uses the fixed cat anchor, independent of visual scale.
    screens = {};
    screens.add({-1920, 0, 0, 1040}, {-1920, 0, 0, 1080});
    screens.add({0, 0, 2560, 1400}, {0, 0, 2560, 1440});
    monitorDpi[0] = 96;
    monitorDpi[1] = 144;
    count = 1;
    updateSizes();
    Cat& cat = cats[0];
    cat.display = {};
    cat.x = -S * .5f - 1;
    cat.y = 100;
    updateDisplaySize(cat);
    assert(S == 168 && actualSize(cat) == 112);
    cat.x += 2;
    updateDisplaySize(cat);
    assert(targetSize(cat) == 168 && actualSize(cat) == 112);
    now += 75;
    updateDisplaySize(cat);
    assert(actualSize(cat) == 140 && sizing::offsetX(S, actualSize(cat)) == 14);
    now += 75;
    updateDisplaySize(cat);
    assert(actualSize(cat) == 168 && CAT_GAP > S);
    // Newly added cats start their first idle animation at their own creation
    // time, even on a PC that has been up for weeks. Drive the actual draw
    // budget and cached frame across the former signed QPC multiply boundary.
    screens = {};
    screens.add({0, 0, 2560, 1440}, {0, 0, 2560, 1440});
    monitorDpi[0] = 96;
    count = 0;
    updateSizes();
    desktopAway = false;
    now = 42ull * 86400 * 1000;
    microclock.init();
    renderTicks = 9223372036840;
    now += renderTicks / 10000;
    assert(makeCat(0) && cat.started == now);
    count = 1;
    draw(cat);
    assert(cat.poseValid && cat.frame == 0 && cat.rasterSize == 112);
    const u64 firstRender = cat.lastLiveRender;
    const u32 revision = cat.pixelRevision;
    renderTicks += 160000;
    now += 16;
    draw(cat);
    assert(cat.lastLiveRender == firstRender + 16000 && cat.pixelRevision == revision + 1);
    renderTicks += 160000;
    now += 16;
    draw(cat);
    assert(cat.lastLiveRender == firstRender + 32000 && cat.frame == 2);
    puts("Long computer uptime, new cat animation and real frame timing across the QPC boundary passed.");
    puts("Actual behavior: short/repeated focus switches, preserved grooming and hiss, staggered sleep for "
         "8 cats, wake only sleepers, chase handoff, swipe cancellation, background walking/social "
         "behavior, 1000 random schedules passed.");
}
