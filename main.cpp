#include "winmini.h"
#include "win_startup.h"
#include "navigation.h"
#include "live_rig.h"
#include "steering.h"
#include "rest_policy.h"
#include "screens.h"
#include "size_policy.h"
#include "runtime_policy.h"
#include "win_desktop.h"
#include "win_screens.h"
static platform::WinDesktop desktop;
static platform::ScreenPresenter presenter;
static ScreenLayout screens;
static H screenHandles[ScreenLayout::MAX];
static u64 nextScreenCheck = 0;
static live::Rig liveRig;
static i64 perfFreq = 0, perfStart = 0;
static u64 microclock() {
    i64 t = 0;
    if (perfFreq > 0 && QueryPerformanceCounter(&t))
        return (u64)((t - perfStart) * 1000000 / perfFreq);
    return GetTickCount64() * 1000;
}
static unsigned nextPixelRevision = 0;
static u64 liveSpent = 0, lastSimUs = 0;
static int drawRound = 0;
#ifdef _WIN32
extern "C" {
int _fltused = 0;
}
extern "C" void* memset(void* p, int c, unsigned long long n) {
    auto q = (unsigned char*)p;
    while (n--)
        *q++ = (unsigned char)c;
    return p;
}
extern "C" void* memcpy(void* p, const void* s, unsigned long long n) {
    auto q = (unsigned char*)p;
    auto r = (const unsigned char*)s;
    while (n--)
        *q++ = *r++;
    return p;
}
#else
// Native regression tests use the host memory routines, including sanitizer hooks.
#include <cstring>
#endif
static constexpr int MAXCAT = 8;
static int S = 112, sizePreset = 1, monitorSize[ScreenLayout::MAX] = {112};
static unsigned monitorDpi[ScreenLayout::MAX] = {96};
static float unit = 1.f;
static bool hotPause = false, hotRestore = false, closing = false, ownedTrayIcon = false;
static unsigned timerPeriod = 0;
enum State { IDLE, WALK, RUN, SLEEP, HISS, SWAT, CROUCH, POUNCE, GROOM, STRETCH, FIGHT, SNIFF, PEEK };
struct Cat {
    u32 pixels[sizing::RasterMax * sizing::RasterMax];
    unsigned pixelRevision;
    int rasterSize;
    float x, y, tx, ty, energy, travel, moved, actualSpeed, visualTravel, blockedFor, headingSmooth,
        driveSpeed, renderHeading, lastRenderHeading;
    u64 lastLiveRender, lastPresent, wakeAt, poseStarted, restAt;
    live::Pose shownPose, fromPose;
    int poseMode;
    bool poseValid;
    float poseSeed, lastBlend;
    Pos waypoint, routeGoal;
    bool routing;
    u64 retryRoute;
    int heading, visualGait, kind, face, state, frame, goal, personality, lastSprite, lastX, lastY, lastGX,
        lastGY;
    u64 until, started, nextThink, nextSocial, nextCursor;
    POINT icon;
};
Cat cats[MAXCAT];
int count = 1, follow = 1, moveIcons = 0, ambush = 0, cursorNudge = 0, social = 1, paused = 0,
    mischief = 30, firstKind = 0, speedMode = 1;
H mainWin, inst, mutex, screenDC, trayIcon;
u32 taskbarMsg;
u32 rng = 0x91af33;
W ini[1024];
u64 now, lastTick, lastMove, lastIconScan, lastIconAct;
POINT cursor, prevCursor;
int cursorSpeed = 0;
bool isDesktop = false, visible = false;
static bool desktopAway = false;
static u64 nextRestAllowed = 0, nextIconTry = 0;
static u64 nextVerify = 0;
H folder = nullptr, viewWindow = nullptr;
struct IconItem {
    void* pidl;
    POINT pos, screen;
};
IconItem icons[512];
int iconCount;
POINT spacing = {76, 80};
struct Undo {
    void* pidl;
    POINT before, after;
};
Undo undo[64];
int undoN = 0;
int iconReady = 0;
static int absI(int x) {
    return x < 0 ? -x : x;
}
static float absF(float x) {
    return x < 0 ? -x : x;
}
static int clamp(int x, int a, int b) {
    return x < a ? a : x > b ? b : x;
}
static float clampF(float x, float a, float b) {
    return x < a ? a : x > b ? b : x;
}
static int maxI(int a, int b) {
    return a > b ? a : b;
}
static u32 rand32() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
static int rnd(int n) {
    return n > 0 ? rand32() % n : 0;
}
static int dist(float x, float y, float a, float b) {
    int dx = absI((int)(x - a)), dy = absI((int)(y - b));
    return maxI(dx, dy) + (dx < dy ? dx : dy) / 2;
}
static void cp(W* d, const W* s, int n) {
    int i = 0;
    for (; i < n - 1 && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}
static bool same(POINT a, POINT b) {
    return absI(a.x - b.x) <= 2 && absI(a.y - b.y) <= 2;
}
static const GUID
    CLS_ShellWindows = {0x9BA05972, 0xF6A8, 0x11CF, {0xA4, 0x42, 0x00, 0xA0, 0xC9, 0x0A, 0x8F, 0x39}},
    IID_ShellWindows = {0x85CB6900, 0x4D95, 0x11CF, {0x96, 0x0C, 0x00, 0x80, 0xC7, 0xF4, 0xEE, 0x85}},
    IID_ServiceProvider = {0x6d5140c1, 0x7436, 0x11ce, {0x80, 0x34, 0x00, 0xaa, 0x00, 0x60, 0x09, 0xfa}},
    SID_Top = {0x4c96be40, 0x915c, 0x11cf, {0x99, 0xd3, 0x00, 0xaa, 0x00, 0x4a, 0xe8, 0x37}},
    IID_Browser = {0x000214E2, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}},
    IID_FolderView = {0xcde725b0, 0xccc9, 0x4519, {0x91, 0x7e, 0x32, 0x5d, 0x72, 0xfa, 0xb4, 0xce}};
template <class R, class... A> static R call(void* p, int n, A... a) {
    return ((R(*)(void*, A...))(*(void***)p)[n])(p, a...);
}
static void release(void* p) {
    if (p)
        call<U>(p, 2);
}
static bool ok(HR h) {
    return h >= 0;
}
static void freeIcons() {
    for (int i = 0; i < iconCount; i++)
        CoTaskMemFree(icons[i].pidl);
    iconCount = 0;
}
static bool connectFolder() {
    if (folder && viewWindow && IsWindow(viewWindow))
        return true;
    freeIcons();
    release(folder);
    folder = nullptr;
    viewWindow = nullptr;
    void *sw = nullptr, *disp = nullptr, *sp = nullptr, *browser = nullptr, *sv = nullptr;
    VAR a = {}, b = {};
    a.vt = 3;
    a.l = 0;
    L hwnd = 0;
    if (ok(CoCreateInstance(CLS_ShellWindows, nullptr, 23, IID_ShellWindows, &sw)) && sw &&
        ok(call<HR>(sw, 15, &a, &b, 8, &hwnd, 1, &disp)) && disp &&
        ok(call<HR>(disp, 0, &IID_ServiceProvider, &sp)) && sp &&
        ok(call<HR>(sp, 3, &SID_Top, &IID_Browser, &browser)) && browser &&
        ok(call<HR>(browser, 15, &sv)) && sv) {
        H shellview = nullptr;
        call<HR>(sv, 3, &shellview);
        if (shellview) {
            viewWindow = FindWindowExW(shellview, nullptr, L"SysListView32", nullptr);
            if (!viewWindow)
                viewWindow = shellview;
        }
        call<HR>(sv, 0, &IID_FolderView, &folder);
    }
    release(sv);
    release(browser);
    release(sp);
    release(disp);
    release(sw);
    return folder && viewWindow;
}
static bool refreshIcons() {
    freeIcons();
    iconReady = 0;
    if (!connectFolder())
        return false;
    I n = 0;
    if (!ok(call<HR>(folder, 7, 2, &n))) {
        release(folder);
        folder = nullptr;
        return false;
    }
    POINT p = {};
    if (ok(call<HR>(folder, 12, &p)) && p.x >= 24 && p.y >= 24)
        spacing = p;
    for (int i = 0; i < n && iconCount < 512; i++) {
        void* id = nullptr;
        if (ok(call<HR>(folder, 6, i, &id)) && id) {
            POINT pos;
            if (ok(call<HR>(folder, 11, id, &pos))) {
                POINT sc = pos;
                ClientToScreen(viewWindow, &sc);
                sc.x += spacing.x / 2;
                sc.y += spacing.y / 2;
                icons[iconCount++] = {id, pos, sc};
            } else
                CoTaskMemFree(id);
        }
    }
    iconReady = 1;
    return true;
}
static bool buttons() {
    return (GetAsyncKeyState(1) & 0x8000) || (GetAsyncKeyState(2) & 0x8000) ||
           (GetAsyncKeyState(4) & 0x8000);
}
static void invalidateDesktop() {
    nextScreenCheck = 0;
    desktop.reset();
    presenter.clear();
}
static bool onDesktop(POINT p) {
    return desktop.desktopAt(p);
}
static bool freeSpot(POINT p, int ignore) {
    for (int j = 0; j < iconCount; j++)
        if (j != ignore && absI(icons[j].pos.x - p.x) < spacing.x * 3 / 4 &&
            absI(icons[j].pos.y - p.y) < spacing.y * 3 / 4)
            return false;
    return true;
}
// Never move the wrong item if Explorer changed its layout after the cat approached.
static void* pendingIcon = nullptr;
static POINT pendingOld = {}, pendingTarget = {};
static u64 pendingAt = 0;
static void verifyIconMove(bool force = false) {
    if (!pendingIcon || (!force && now - pendingAt < 200))
        return;
    POINT actual = {};
    if (connectFolder() && ok(call<HR>(folder, 11, pendingIcon, &actual)) && !same(actual, pendingOld) &&
        dist(actual.x, actual.y, pendingTarget.x, pendingTarget.y) < maxI(12, spacing.x / 2)) {
        if (undoN < 64) {
            undo[undoN++] = {pendingIcon, pendingOld, actual};
            pendingIcon = nullptr;
            lastIconAct = now;
            lastIconScan = 0;
        }
    }
    if (pendingIcon && (force || now - pendingAt >= 1500)) {
        CoTaskMemFree(pendingIcon);
        pendingIcon = nullptr;
    }
}
static bool iconDestination(int best, int facing, POINT& target) {
    auto& item = icons[best];
    RECT rc = {};
    if (!GetClientRect(viewWindow, &rc))
        return false;
    int dx[8] = {facing, -facing, 0, 0, facing, -facing, facing, -facing},
        dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    for (int j = 0; j < 8; j++) {
        POINT q = {item.pos.x + dx[j] * spacing.x, item.pos.y + dy[j] * spacing.y};
        if (q.x >= rc.left && q.y >= rc.top && q.x + spacing.x / 2 < rc.right &&
            q.y + spacing.y / 2 < rc.bottom && freeSpot(q, best)) {
            POINT sc = q;
            ClientToScreen(viewWindow, &sc);
            sc.x += spacing.x / 2;
            sc.y += spacing.y / 2;
            if (!MonitorFromPoint(sc, 0))
                continue;
            target = q;
            return true;
        }
    }
    return false;
}
static bool moveIcon(POINT screen, int facing) {
    if (!isDesktop || buttons() || !moveIcons || pendingIcon || now < nextIconTry ||
        now - lastIconAct < 6500 || undoN >= 64) {
        return false;
    }
    // Failed attempts only impose a short backoff. Successful changes keep the longer global cooldown.
    nextIconTry = now + 1500;
    if (!refreshIcons()) {
        return false;
    }
    if (call<HR>(folder, 14) != 1) {
        return false;
    }
    int best = -1, bd = 36;
    for (int i = 0; i < iconCount; i++) {
        int d = dist(screen.x, screen.y, icons[i].screen.x, icons[i].screen.y);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    if (best < 0) {
        return false;
    }
    auto& item = icons[best];
    POINT old = item.pos, target = {};
    if (!iconDestination(best, facing, target)) {
        return false;
    }
    void* ids[1] = {item.pidl};
    if (!ok(call<HR>(folder, 16, 1u, ids, &target, 0x80u | 0x80000000u))) {
        return false;
    }
    POINT actual = {};
    if (!ok(call<HR>(folder, 11, item.pidl, &actual)) ||
        same(actual, old)) { // Retain original PIDL until Explorer settles; do not claim success yet.
        pendingIcon = item.pidl;
        pendingOld = old;
        pendingTarget = target;
        pendingAt = now;
        item.pidl = nullptr;
        lastIconScan = now;
        return false;
    }
    undo[undoN++] = {item.pidl, old, actual};
    item.pidl = nullptr;
    lastIconAct = now;
    lastIconScan = now;
    return true;
}
static int restore() {
    now = GetTickCount64();
    verifyIconMove(true);
    int done = 0;
    if (!connectFolder())
        return 0;
    if (call<HR>(folder, 14) != 1)
        return 0;
    for (int j = undoN - 1; j >= 0; j--) {
        auto& u = undo[j];
        if (!u.pidl)
            continue;
        POINT p;
        if (ok(call<HR>(folder, 11, u.pidl, &p)) && same(p, u.after)) {
            void* ids[1] = {u.pidl};
            if (!refreshIcons())
                continue;
            bool occupied = false;
            for (int k = 0; k < iconCount; k++) {
                if (!same(icons[k].pos, p) && absI(icons[k].pos.x - u.before.x) < spacing.x * 3 / 4 &&
                    absI(icons[k].pos.y - u.before.y) < spacing.y * 3 / 4) {
                    occupied = true;
                    break;
                }
            }
            if (occupied)
                continue;
            if (!ok(call<HR>(folder, 16, 1u, ids, &u.before, 0x80u | 0x80000000u)))
                continue;
            POINT actual;
            if (!ok(call<HR>(folder, 11, u.pidl, &actual)) || !same(actual, u.before))
                continue;
            done++;
        }
        CoTaskMemFree(u.pidl);
        u.pidl = nullptr;
    }
    int keep = 0;
    for (int j = 0; j < undoN; j++)
        if (undo[j].pidl)
            undo[keep++] = undo[j];
    undoN = keep;
    lastIconScan = 0;
    return done;
}
static void cfgpath() {
    GetModuleFileNameW(nullptr, ini, 1000);
    int n = 0, last = 0;
    while (ini[n] && n < 1000) {
        if (ini[n] == L'\\')
            last = n + 1;
        n++;
    }
    cp(ini + last, L"DesktopMenace.ini", 1000 - last);
}
static int read(const W* k, int v) {
    return (int)GetPrivateProfileIntW(L"cat", k, v, ini);
}
static void saveval(const W* k, int v) {
    W s[16];
    int a = 0;
    do {
        s[a++] = L'0' + v % 10;
        v /= 10;
    } while (v && a < 12);
    for (int j = 0; j < a / 2; j++) {
        W t = s[j];
        s[j] = s[a - 1 - j];
        s[a - 1 - j] = t;
    }
    s[a] = 0;
    WritePrivateProfileStringW(L"cat", k, s, ini);
}
static void save() {
    saveval(L"count", count);
    saveval(L"kind", firstKind);
    saveval(L"follow", follow);
    saveval(L"social", social);
    saveval(L"mischief", mischief);
    saveval(L"speed", speedMode);
    saveval(L"size", sizePreset); /* disruptive switches intentionally reset on restart */
}
static void state(Cat& c, int s, int ms, int goal = 0) {
    if (c.state != s) {
        c.started = now;
        if (s != RUN && s != WALK) {
            c.travel = 0;
            c.visualTravel = 0;
            c.visualGait = 0;
            c.actualSpeed = 0;
            c.driveSpeed = 0;
            c.routing = false;
            c.blockedFor = 0;
            c.retryRoute = 0;
        }
    }
    c.state = s;
    c.until = now + ms;
    c.goal = goal;
}
static RECT work(POINT p) {
    MON m = {};
    m.cb = sizeof(m);
    H h = MonitorFromPoint(p, 2);
    if (GetMonitorInfoW(h, &m))
        return m.work;
    RECT r = {0, 0, 1920, 1080};
    SystemParametersInfoW(48, 0, &r, 0);
    return r;
}
// Effective DPI in the same physical-pixel coordinate system as PerMonitorV2.
using MonitorDpiFn = HR (*)(H, int, U*, U*);
static MonitorDpiFn monitorDpiFn = nullptr;
static unsigned dpiFor(H h) {
    U x = 96, y = 96;
    if (monitorDpiFn && monitorDpiFn(h, 0, &x, &y) >= 0 && x >= 48 && x <= 768)
        return x;
    return 96;
}
static B enumScreen(H h, H, RECT*, LP) {
    MON m = {};
    m.cb = sizeof(m);
    if (GetMonitorInfoW(h, &m)) {
        int i = screens.n;
        screens.add(
            {(float)m.work.left, (float)m.work.top, (float)m.work.right, (float)m.work.bottom},
            {(float)m.monitor.left, (float)m.monitor.top, (float)m.monitor.right, (float)m.monitor.bottom});
        if (screens.n > i) {
            screenHandles[i] = h;
            monitorDpi[i] = dpiFor(h);
        }
    }
    return 1;
}
static void updateSizes() {
    int largest = 48, cap = sizing::Max;
    for (int i = 0; i < screens.n; i++) {
        auto w = screens.work[i];
        cap = sizing::min(cap, sizing::fit((int)(w.r - w.l), (int)(w.b - w.t)));
    }
    for (int i = 0; i < screens.n; i++) {
        monitorSize[i] = sizing::pixels(monitorDpi[i], sizePreset, cap);
        largest = sizing::max(largest, monitorSize[i]);
    }
    if (!screens.n)
        largest = 112;
    if (largest != S) {
        float dx = (S - largest) * .5f, dy = (S - largest) * 70.f / 112.f;
        for (int j = 0; j < count; j++) {
            auto& c = cats[j];
            c.x += dx;
            c.y += dy;
            c.tx += dx;
            c.ty += dy;
            c.routing = false;
            c.driveSpeed = 0;
            c.lastSprite = -1;
        }
        S = largest;
    }
    unit = S / 112.f;
    CAT_GAP = S + 2 * unit;
    screens.scale = unit;
    screens.build();
}
static void refreshScreens() {
    screens.n = 0;
    EnumDisplayMonitors(nullptr, nullptr, enumScreen, 0);
    if (!screens.n) {
        RECT r = work(cursor);
        screens.add({(float)r.left, (float)r.top, (float)r.right, (float)r.bottom},
                    {(float)r.left, (float)r.top, (float)r.right, (float)r.bottom});
        monitorDpi[0] = 96;
        screenHandles[0] = nullptr;
    }
    updateSizes();
    nextScreenCheck = now + 1500;
}
static int actualSize(const Cat& c) {
    Pos p = {c.x + S * .5f, c.y + 70 * unit};
    float best = 1e30f;
    int k = 0;
    for (int i = 0; i < screens.n; i++) {
        float d = pd(p, inScreen(screens.physical[i], p));
        if (d < best) {
            best = d;
            k = i;
        }
    }
    return screens.n ? monitorSize[k] : 112;
}
static Pos clampPos(Pos p) {
    return screens.clamp(p);
}
// Refit reserved footprints after display or size changes, including overlaps.
static void relocate(Cat& c, Pos q) {
    float dx = q.x - c.x, dy = q.y - c.y;
    c.x = q.x;
    c.y = q.y;
    c.tx += dx;
    c.ty += dy;
    c.routing = false;
    c.driveSpeed = 0;
    c.lastX = -9999;
    c.lastSprite = -1;
}
static void repairScreens() {
    bool needPack = false;
    for (int j = 0; j < count; j++) {
        Cat& c = cats[j];
        Pos p = {c.x, c.y};
        Pos ps[MAXCAT];
        for (int k = 0; k < count; k++)
            ps[k] = {cats[k].x, cats[k].y};
        if (screens.valid(p) && freePosition(p, ps, count, j))
            continue;
        Pos q = screens.clamp(p);
        bool found = freePosition(q, ps, count, j);
        for (int i = 0; i < screens.n && !found; i++) {
            auto r = screens.area[i];
            for (float y = r.b; y >= r.t && !found; y -= CAT_GAP + 1)
                for (float x = r.l; x <= r.r; x += CAT_GAP + 1)
                    if (freePosition({x, y}, ps, count, j)) {
                        q = {x, y};
                        found = true;
                        break;
                    }
        }
        if (found)
            relocate(c, q);
        else
            needPack = true;
    }
    if (needPack) {
        Pos p[MAXCAT];
        int n = 0;
        for (int i = 0; i < screens.n && n < count; i++) {
            auto r = screens.area[i];
            for (float y = r.b; y >= r.t && n < count; y -= CAT_GAP + 1)
                for (float x = r.l; x <= r.r && n < count; x += CAT_GAP + 1)
                    if (freePosition({x, y}, p, n, -1))
                        p[n++] = {x, y};
        }
        if (n == count)
            for (int j = 0; j < count; j++)
                relocate(cats[j], p[j]);
    }
}
static void positions(Pos* p) {
    for (int k = 0; k < count; k++)
        p[k] = {cats[k].x, cats[k].y};
}
static Pos huntSlot[MAXCAT];
static u64 lastSlots;
static POINT slotCursor;
static int slotCount;
static void assignHuntSlots() {
    if (count < 2) {
        slotCount = 0;
        return;
    }
    // Throttle reassignment and preserve each cat's previous flank preference.
    bool stable = slotCount == count;
    float shift = norm((float)(cursor.x - slotCursor.x), (float)(cursor.y - slotCursor.y));
    if (stable && now - lastSlots < (shift > 90 ? 120u : 220u))
        return;
    if (stable && shift < 35 && now - lastSlots < 1100)
        return;
    Pos prior[MAXCAT];
    for (int j = 0; j < count; j++)
        prior[j] = huntSlot[j];
    POINT oldCursor = slotCursor;
    slotCursor = cursor;
    slotCount = count;
    lastSlots = now;
    // Build distinct positions on a grid around the real pointer, including at screen edges.
    RECT r = work(cursor);
    Pos options[81];
    int n = 0;
    float cx = clampF(cursor.x - 56 * unit, r.left - 7 * unit, r.right - S + 7 * unit),
          cy = clampF(cursor.y - 70 * unit, r.top - 18 * unit, r.bottom - S + 14 * unit);
    // Keep one nearer hunting spot (the rest take separate flanks).
    int lead = -1;
    float ld = 1e30f;
    for (int j = 0; j < count; j++)
        if (cats[j].state != SLEEP && cats[j].state != HISS && cats[j].state != FIGHT) {
            float d = norm(cats[j].x + 56 * unit - cursor.x, cats[j].y + 70 * unit - cursor.y);
            if (d < ld) {
                ld = d;
                lead = j;
            }
        }
    if (lead >= 0) {
        float dx = cats[lead].x + 56 * unit - cursor.x, dy = cats[lead].y + 70 * unit - cursor.y,
              normd = norm(dx, dy);
        if (normd < 1) {
            dx = -1;
            dy = 0;
            normd = 1;
        }
        Pos p = {clampF(cursor.x - 56 * unit + dx * 67 * unit / normd, r.left - 7 * unit,
                        r.right - S + 7 * unit),
                 clampF(cursor.y - 70 * unit + dy * 67 * unit / normd, r.top - 18 * unit,
                        r.bottom - S + 14 * unit)};
        if (norm(p.x + 56 * unit - cursor.x, p.y + 70 * unit - cursor.y) >= 50 * unit)
            options[n++] = p;
    }
    for (int ring = 1; ring <= 4; ring++)
        for (int y = -ring; y <= ring; y++)
            for (int x = -ring; x <= ring; x++) {
                if (maxI(absI(x), absI(y)) != ring)
                    continue;
                Pos p = {clampF(cx + x * 120.f * unit, r.left - 7 * unit, r.right - S + 7 * unit),
                         clampF(cy + y * 120.f * unit, r.top - 18 * unit, r.bottom - S + 14 * unit)};
                if (n < 81 && norm(p.x + 56 * unit - cursor.x, p.y + 70 * unit - cursor.y) >= 65 * unit &&
                    freePosition(p, options, n, -1))
                    options[n++] = p;
            }
    // Assign nearest available spot, prioritizing inner rings and keeping non-hunters as obstacles.
    bool used[81] = {}, assigned[MAXCAT] = {};
    Pos reserved[MAXCAT];
    int rn = 0;
    for (int j = 0; j < count; j++) {
        huntSlot[j] = {cats[j].x, cats[j].y};
        if (cats[j].state == SLEEP || cats[j].state == HISS || cats[j].state == FIGHT) {
            assigned[j] = true;
            reserved[rn++] = huntSlot[j];
        }
    }
    for (int pass = 0; pass < count; pass++) {
        float best = 1e30f;
        int bi = -1, bj = -1;
        for (int k = 0; k < n; k++)
            if (!used[k] && freePosition(options[k], reserved, rn, -1))
                for (int j = 0; j < count; j++)
                    if (!assigned[j]) {
                        float cost = norm(options[k].x - cats[j].x, options[k].y - cats[j].y) +
                                     2.5f * norm(options[k].x - cx, options[k].y - cy);
                        if (stable && shift < 240)
                            cost += 1.6f * norm(options[k].x - prior[j].x - (cursor.x - oldCursor.x),
                                                options[k].y - prior[j].y - (cursor.y - oldCursor.y));
                        if (cost < best) {
                            best = cost;
                            bi = k;
                            bj = j;
                        }
                    }
        if (bj < 0)
            break;
        assigned[bj] = true;
        used[bi] = true;
        huntSlot[bj] = options[bi];
        reserved[rn++] = options[bi];
    }
}
static void choose(Cat& c) {
    RECT r = work({(L)(c.x + 56 * unit), (L)(c.y + 56 * unit)});
    if (screens.n > 1 && rnd(4) == 0) {
        auto w = screens.work[rnd(screens.n)];
        r = {(L)w.l, (L)w.t, (L)w.r, (L)w.b};
    }
    c.tx = r.left + rnd(maxI(1, r.right - r.left - S));
    c.ty = r.top + rnd(maxI(1, r.bottom - r.top - S));
}
static void draw(Cat& c, bool show) {
    if (!show)
        return;

    int x = (int)c.x, y = (int)c.y;
    bool motion = c.state == WALK || c.state == RUN;
    int mode = live::Sit;
    switch (c.state) {
    case WALK:
    case RUN:
        mode = c.visualGait == 2 ? live::Run : c.visualGait == 1 ? live::Walk : live::Stand;
        break;
    case POUNCE:
        mode = c.blockedFor > .04f ? live::Stand : live::Pounce;
        break;
    case SLEEP:
        mode = live::Sleep;
        break;
    case HISS:
        mode = live::Hiss;
        break;
    case SWAT:
        mode = live::Swat;
        break;
    case CROUCH:
        mode = live::Crouch;
        break;
    case GROOM:
        mode = live::Groom;
        break;
    case STRETCH:
        mode = live::Stretch;
        break;
    case FIGHT:
        mode = live::Fight;
        break;
    case SNIFF:
        mode = live::Sniff;
        break;
    case PEEK:
        mode = live::Peek;
        break;
    default:
        break;
    }
    if (c.poseMode != mode || !c.poseValid) {
        c.fromPose = c.shownPose;
        c.poseMode = mode;
        c.poseStarted = now;
    }
    bool track = isDesktop && follow &&
                 (c.state == IDLE || c.state == PEEK || c.state == CROUCH || c.state == POUNCE ||
                  (motion && c.goal == 1));
    float tx = (float)cursor.x, ty = (float)cursor.y;
    if ((motion && c.goal == 2) || c.state == SWAT || c.state == SNIFF) {
        tx = (float)c.icon.x;
        ty = (float)c.icon.y;
        track = true;
    }
    int sz = actualSize(c), raster = sizing::raster(sz);
    float ox = c.x + sizing::offsetX(S, sz), oy = c.y + sizing::offsetY(S, sz);
    int gx = track ? ((int)((tx - ox) * 112 / sz) / 4) * 4 : 0,
        gy = track ? ((int)((ty - oy) * 112 / sz) / 4) * 4 : 0;
    float seconds = (float)(now - c.started) / 1000.f;
    float phase = motion ? c.visualTravel - (int)(c.visualTravel / 8) * 8.f
                  : c.state == POUNCE
                      ? clampF(seconds * 8 / .42f, 0, 7.99f)
                      : clampF((float)(now - c.started) * 8 / mx(1.f, (float)(c.until - c.started)), 0, 8);
    int phaseKey = clamp((int)(phase * 16), 0, 128);
    if (mode != live::Walk && mode != live::Run && mode != live::Pounce && mode != live::Stretch &&
        mode != live::Swat)
        phaseKey = 0;
    bool gait = mode == live::Walk || mode == live::Run || mode == live::Stand;
    u64 duration = mode == live::Sleep                       ? 460
                   : mode == live::Walk || mode == live::Run ? 100
                   : mode == live::Pounce                    ? 95
                   : mode == live::Swat                      ? 130
                                                             : 260;
    float transition = c.poseValid ? clampF((float)(now - c.poseStarted) / (float)duration, 0, 1) : 1;
    bool calmSleep = mode == live::Sleep && transition >= 1;
    // Keep the 0.8 frame budget; only stable sleep is sampled at 4Hz.
    u64 stamp = microclock(), interval = calmSleep    ? 250000
                                         : count <= 3 ? 14000
                                         : count <= 5 ? 22000
                                                      : 30000;
    int timeKey = gait ? 0 : (int)((now - c.started) / (calmSleep ? 250 : 16));
    int key = 10000 + mode * 2048 + c.kind * 512 + phaseKey + int(track) * 256;
    bool changed = raster != c.rasterSize || key != c.lastSprite || timeKey != c.frame ||
                   c.renderHeading != c.lastRenderHeading || gx != c.lastGX || gy != c.lastGY ||
                   transition != c.lastBlend;
    if (c.poseValid && c.lastSprite >= 10000 &&
        ((stamp - c.lastLiveRender < interval) || liveSpent >= 8000))
        changed = false;
    // Presentation remains independent of animation updates (including sleep).
    if (changed) {
        live::Pose target = live::makePose(mode, phaseKey / 16.f, c.renderHeading, seconds, c.poseSeed);
        c.shownPose = c.poseValid && transition < 1 ? live::blend(c.fromPose, target, transition) : target;
        c.lastBlend = transition;
        c.poseValid = true;
        liveRig.renderPose(c.pixels, c.kind, c.shownPose, c.renderHeading, (float)gx, (float)gy, track,
                           raster);
        c.rasterSize = raster;
        c.lastLiveRender = microclock();
        liveSpent += c.lastLiveRender - stamp;
        c.lastSprite = key;
        c.frame = timeKey;
        c.lastRenderHeading = c.renderHeading;
        c.lastGX = gx;
        c.lastGY = gy;
        c.pixelRevision = ++nextPixelRevision;
    }
    c.lastX = x;
    c.lastY = y;
    c.lastPresent = now;
}
static void presentScreens() {
    compositor::Rect r[ScreenLayout::MAX];
    for (int i = 0; i < screens.n; i++) {
        auto p = screens.physical[i];
        r[i] = {(int)p.l, (int)p.t, (int)p.r, (int)p.b};
    }
    presenter.configure(r, screens.n);
    compositor::Tile tiles[MAXCAT];
    int n = 0;
    for (int j = 0; j < count; j++) {
        auto& c = cats[j];
        if (c.poseValid) {
            int sz = actualSize(c), x = (int)c.x + sizing::offsetX(S, sz),
                y = (int)c.y + sizing::offsetY(S, sz);
            tiles[n++] = {{x, y, x + sz, y + sz}, c.pixels, c.pixelRevision, j, c.rasterSize};
        }
    }
    presenter.present(desktop, tiles, n, inst, screenDC, now, isDesktop);
}
static bool makeCat(int j) {
    Cat& c = cats[j];
    memset(&c, 0, sizeof(c));
    c.kind = (firstKind + j) % 3;
    c.face = 1;
    c.heading = 0;
    c.headingSmooth = 0;
    c.personality = rnd(4);
    c.poseSeed = rnd(10000) / 10000.f;
    c.poseMode = -1;
    c.energy = 65 + rnd(35);
    c.lastSprite = -1;
    c.lastX = -9999;
    RECT r = work(cursor);
    if (screens.n > 1 && j > 0) {
        int base = 0;
        H h = MonitorFromPoint(cursor, 2);
        for (int i = 0; i < screens.n; i++)
            if (screenHandles[i] == h)
                base = i;
        auto w = screens.work[(base + j) % screens.n];
        r = {(L)w.l, (L)w.t, (L)w.r, (L)w.b};
    }
    c.x = (float)(r.left + clamp((int)((120 + j * 120) * unit), 0, maxI(0, r.right - r.left - S)));
    c.y = (float)(r.bottom - S - (int)((10 + j * 12) * unit));
    Pos ps[MAXCAT];
    positions(ps);
    Pos start = clampPos({c.x, c.y});
    bool found = freePosition(start, ps, count, -1);
    if (!found)
        for (int i = 0; i < screens.n && !found; i++) {
            auto a = screens.area[i];
            for (float yy = a.b; yy >= a.t && !found; yy -= CAT_GAP)
                for (float xx = a.l; xx <= a.r; xx += CAT_GAP) {
                    Pos p = {xx, yy};
                    if (freePosition(p, ps, count, -1)) {
                        start = p;
                        found = true;
                        break;
                    }
                }
        }
    if (!found) {
        memset(&c, 0, sizeof(c));
        return false;
    }
    c.x = start.x;
    c.y = start.y;
    state(c, IDLE, 1500 + rnd(1200));
    c.nextSocial = now + 3000 + rnd(4000);
    if (desktopAway)
        c.restAt = now + 2400 + rnd(6500);
    return true;
}
static void killCat(int j) {
    auto& c = cats[j];
    memset(&c, 0, sizeof(c));
}
static bool advance(Cat& c, float tx, float ty, float speed, float dt) {
    Pos old = {c.x, c.y}, ps[MAXCAT];
    positions(ps);
    int self = (int)(&c - cats);
    auto limit = [&](Pos q) { return screens.clamp(q); };
    Pos goal = limit({tx, ty}), dest = goal, p = old;
    float scale = actualSize(c) / 112.f;
    float d = pd(old, goal);
    bool motion = c.state == WALK || c.state == RUN;
    float intended = 0;
    bool noRoute = false;
    if (c.routing && (pd(old, c.waypoint) < 2.5f || pd(goal, c.routeGoal) > 220)) {
        c.routing = false;
    }
    if (motion && d >= 2) {
        if (c.routing) {
            // Keep going around the same side until the waypoint is reached.
            if (screens.segment(old, c.waypoint) && clearSegment(old, c.waypoint, ps, count, self) &&
                freePosition(c.waypoint, ps, count, self))
                dest = c.waypoint;
            else {
                c.routing = false;
                c.retryRoute = now + 240;
                dest = old;
            }
        } else if (screens.segment(old, goal) && clearSegment(old, goal, ps, count, self) &&
                   freePosition(goal, ps, count, self)) {
            dest = goal;
            c.retryRoute = 0;
        } else if (now >= c.retryRoute) {
            Pos waypoint;
            if ((screens.n == 1 ? routeWaypoint(old, goal, ps, count, self, limit, waypoint)
                                : screens.route(old, goal, ps, count, self, waypoint))) {
                c.waypoint = waypoint;
                c.routeGoal = goal;
                c.routing = true;
                dest = waypoint;
            } else {
                dest = old;
                c.retryRoute = now + 280;
            }
        } else
            dest = old;
        float remain = pd(old, dest);
        if (remain > .1f) {
            float target = live::heading(dest.x - old.x, dest.y - old.y, c.renderHeading);
            auto steering = steer(c.renderHeading, target, c.driveSpeed, speed, remain / scale, dt);
            c.renderHeading = c.headingSmooth = steering.heading;
            c.heading = pose16(c.renderHeading);
            c.driveSpeed = steering.speed;
            intended = steering.step * scale;
            p = screens.move(old, dest, intended, ps, count, self);
        } else {
            c.driveSpeed = 0;
            noRoute = true;
        }
    } else if (!motion && d >= 2) {
        intended = mn(speed * scale * dt, d);
        p = screens.move(old, goal, intended, ps, count, self);
    }
    c.x = p.x;
    c.y = p.y;
    c.moved = pd(old, p);
    c.actualSpeed = dt > 0 ? c.moved / dt : 0;
    // No motion animation when a collision prevented displacement. Retain phase
    // across speed changes, so an interrupted step does not restart every tick.
    if (c.moved > .35f) {
        if (!motion) {
            c.heading = heading16(p.x - old.x, p.y - old.y, c.heading);
            c.headingSmooth = (float)c.heading;
            c.renderHeading = live::heading(p.x - old.x, p.y - old.y, c.renderHeading);
        }
        int f;
        rigDir(c.heading, f);
        c.face = f;
    }
    if (motion) {
        int gait = locomotion(c.actualSpeed / scale, c.visualGait);
        c.visualGait = gait;
        if (gait)
            c.visualTravel += c.moved * 8.f / scale / continuousStride(c.renderHeading, gait == 2);
        if (c.visualTravel >= 8000.f)
            c.visualTravel -= 8000.f;
    }
    c.blockedFor = d >= 2 ? blockDuration(c.blockedFor, c.moved, intended, noRoute, dt) : 0.f;
    if (c.blockedFor > .25f)
        c.driveSpeed = 0;
    return d < 2 || pd(goal, p) < 2;
}
static void chase(Cat& c) {
    if (count > 1) {
        Pos p = huntSlot[&c - cats];
        c.tx = p.x;
        c.ty = p.y;
        return;
    }
    float dx = cursor.x - (c.x + 56 * unit), dy = cursor.y - (c.y + 70 * unit);
    float n = norm(dx, dy);
    float u = actualSize(c) / 112.f;
    float f = n > 63 * u ? (n - 63 * u) / n : 0;
    c.tx = c.x + dx * f;
    c.ty = c.y + dy * f;
}
// Wake only cats that really fell asleep. No change to awake cats or their
// current action, pose, target, travel phase, or action deadline.
static void scheduleWake() {
    unsigned delays[MAXCAT];
    int ids[MAXCAT], n = 0;
    for (int j = 0; j < count; j++)
        if (rest::wakeOnReturn(cats[j].state == SLEEP))
            ids[n++] = j;
    if (!n)
        return;
    live::wakeDelays(delays, n, rng);
    for (int i = 0; i < n; i++) {
        Cat& c = cats[ids[i]];
        c.wakeAt = now + delays[i];
        c.until = c.wakeAt;
        c.nextCursor = c.wakeAt + 1100;
        c.nextSocial = c.wakeAt + 1800;
    }
}
static void leaveDesktop() {
    desktopAway = true;
    nextRestAllowed = 0;
    lastMove = 0;
    slotCount = 0;
    int ids[MAXCAT], n = 0;
    unsigned delays[MAXCAT];
    for (int j = 0; j < count; j++) {
        Cat& c = cats[j];
        c.wakeAt = 0;
        c.restAt = 0;
        if (c.state == SLEEP)
            continue;
        ids[n++] = j;
        // Finish the current motion as autonomous movement, not a chase of the
        // pointer over an application. Existing noninteractive actions continue.
        if ((c.state == WALK || c.state == RUN) && (c.goal == 1 || c.goal == 2)) {
            c.goal = 0;
            c.until = now + 700 + rnd(1000);
        } else if ((c.state == SWAT || c.state == POUNCE) && c.goal) {
            c.goal = 0;
        }
    }
    rest::delays(delays, n, rng);
    for (int i = 0; i < n; i++)
        cats[ids[i]].restAt = now + delays[i];
}
static void returnDesktop() {
    desktopAway = false;
    nextRestAllowed = 0;
    lastMove = cursorSpeed > 1 ? now : 0;
    slotCount = 0;
    for (int j = 0; j < count; j++)
        cats[j].restAt = 0;
    scheduleWake();
}
static void logic(Cat& c, int j, float dt) {
    // Background sleep is held until a return, but awake cats retain autonomy.
    if (rest::keepSleeping(desktopAway, c.state == SLEEP)) {
        c.energy = clampF(c.energy + dt * 6, 0, 100);
        return;
    }
    if (rest::canRest(desktopAway, c.state == IDLE, now, c.restAt, nextRestAllowed)) {
        state(c, SLEEP, 60000);
        c.restAt = 0;
        nextRestAllowed = now + rest::gap(rng);
        return;
    }
    if (desktopAway && c.state == IDLE && rest::due(now, c.restAt))
        return; // wait for stagger gate, not a new action
    if (c.wakeAt) {
        if (now < c.wakeAt) {
            c.energy = clampF(c.energy + dt * 6, 0, 100);
            return;
        }
        c.wakeAt = 0;
        state(c, STRETCH, 850 + rnd(500));
        c.nextCursor = c.until + 150 + rnd(350);
        c.nextSocial = c.until + 700 + rnd(700);
        return;
    }
    float local = actualSize(c) / 112.f;
    int d = (int)(dist(c.x + 56 * unit, c.y + 70 * unit, cursor.x, cursor.y) / local);
    bool hunting = isDesktop && follow && now - lastMove < 1800 && c.energy > 14 && now >= c.nextCursor;
    int nearby = -1, nd = (int)(168 * unit);
    if (social && now > c.nextSocial) {
        for (int i = 0; i < count; i++)
            if (i != j && (!desktopAway || (cats[i].state != SLEEP && !rest::due(now, cats[i].restAt)))) {
                int dis = dist(c.x, c.y, cats[i].x, cats[i].y);
                if (dis < nd) {
                    nd = dis;
                    nearby = i;
                }
            }
    }
    if (c.state == SLEEP) {
        c.energy = clampF(c.energy + dt * 6, 0, 100);
        if (d < 45 && cursorSpeed > 8 && rnd(100) < 4) {
            c.face = cursor.x > c.x + 56 * unit ? 1 : -1;
            state(c, HISS, 900);
            c.nextCursor = now + 3500;
        } else if (now >= c.until)
            state(c, STRETCH, 950);
        return;
    }
    if (c.state == SWAT || c.state == POUNCE || c.state == FIGHT || c.state == HISS || c.state == GROOM ||
        c.state == STRETCH || c.state == SNIFF || c.state == PEEK) {
        if (c.state == POUNCE && now - c.started < 260) {
            advance(c, c.tx, c.ty, 175, dt);
            if (c.blockedFor > .06f)
                c.goal = 0;
        }
        if ((c.state == SWAT || c.state == POUNCE) && now - c.started >= 330 && c.goal) {
            int g = c.goal;
            c.goal = 0;
            if (g == 2)
                moveIcon(c.icon, c.face);
            if (g == 3 && cursorNudge && isDesktop && onDesktop(cursor) && !buttons() && d < 105 &&
                now - lastMove > 80 && now - lastIconAct > 12000) {
                lastIconAct = now;
                RECT r = work(cursor);
                SetCursorPos(clamp(cursor.x + c.face * 32, r.left, r.right - 1),
                             clamp(cursor.y + 14, r.top, r.bottom - 1));
            }
        }
        if (now >= c.until)
            state(c, IDLE, 600 + rnd(1100));
        return;
    }
    if (c.state == CROUCH) {
        if (desktopAway) {
            if (now >= c.until)
                state(c, IDLE, 300 + rnd(300));
            return;
        }
        if (!follow) {
            state(c, IDLE, 300);
            return;
        }
        if (d > 110 && hunting && count == 1) {
            state(c, RUN, 6500, 1);
            chase(c);
            return;
        }
        if (absF(cursor.x - c.x - 56 * unit) > 7 * unit)
            c.face = cursor.x > c.x + 56 * unit ? 1 : -1;
        if (now >= c.until) {
            if (d < 145) {
                float dx = cursor.x - c.x - 56 * unit, dy = cursor.y - c.y - 70 * unit, n = norm(dx, dy);
                float f = n > 34 * local ? mn(40.f * local, n - 34 * local) / n : 0;
                c.tx = c.x + dx * f;
                c.ty = c.y + dy * f;
                c.heading = heading16(dx, dy, c.heading);
                c.headingSmooth = (float)c.heading;
                c.renderHeading = live::heading(dx, dy, c.renderHeading);
                state(c, POUNCE, 420, cursorNudge && rnd(100) < mischief ? 3 : 0);
                c.nextCursor = now + 1000;
            } else
                state(c, IDLE, 200);
        }
        return;
    }
    if (c.state == WALK || c.state == RUN) {
        if (c.goal == 1) {
            if (!follow || c.energy <= 14) {
                state(c, IDLE, 400);
                return;
            }
            chase(c);
            float n = norm(cursor.x - c.x - 56 * unit, cursor.y - c.y - 70 * unit) / local,
                  to = norm(c.tx - c.x, c.ty - c.y) / local;
            if ((count == 1 && n <= 65) || (count > 1 && to < 5)) {
                if (n < 145) {
                    if (absF(cursor.x - c.x - 56 * unit) > 7 * unit)
                        c.face = cursor.x > c.x + 56 * unit ? 1 : -1;
                    state(c, CROUCH, 220 + rnd(250));
                } else {
                    state(c, IDLE, 500);
                    c.nextThink = now + 300;
                }
                return;
            }
            float pace = count > 1 ? to : n;
            int next = pace > 115 || (c.state == RUN && pace > 100) ? RUN : WALK;
            if (c.state != next)
                state(c, next, 6500, 1);
            advance(c, c.tx, c.ty,
                    c.state == WALK ? mn(160.f, pursuitSpeed(pace, speedMode))
                                    : pursuitSpeed(pace, speedMode),
                    dt);
            if (c.blockedFor > .75f) {
                state(c, IDLE, 200);
                c.nextCursor = now + 250;
                c.nextThink = now + 200;
                slotCount = 0;
                return;
            }
            c.energy = clampF(c.energy - dt * 3.1f, 0, 100);
            if (now >= c.until && now - lastMove > 1800)
                state(c, IDLE, 400);
            return;
        }
        if (hunting && c.goal == 0) {
            state(c, RUN, 6500, 1);
            chase(c);
            return;
        }
        bool reached = advance(c, c.tx, c.ty, c.state == RUN ? 310 : 95, dt);
        if (c.blockedFor > .75f) {
            state(c, IDLE, 550);
            c.nextThink = now + 500;
            return;
        }
        c.energy = clampF(c.energy - dt * (c.state == RUN ? 3.1f : 1.0f), 0, 100);
        if (reached || now >= c.until) {
            int g = c.goal;
            if (g == 2 && dist(c.x + 56 * unit, c.y + 70 * unit, c.icon.x, c.icon.y) < 52 * local) {
                c.face = c.icon.x > c.x + 56 * unit ? 1 : -1;
                if (moveIcons && isDesktop && !buttons() && !pendingIcon && now >= nextIconTry &&
                    now - lastIconAct >= 6500 && mischief > 0) {
                    state(c, SWAT, 950, 2);
                } else
                    state(c, SNIFF, 800);
                return;
            }
            if (g == 4 && !desktopAway) {
                state(c, SLEEP, 12000 + rnd(20000));
                return;
            }
            state(c, IDLE, 400 + rnd(1300));
        }
        return;
    }
    if (nearby >= 0) {
        Cat& o = cats[nearby];
        if (o.state == SLEEP && rnd(3) == 0) {
            c.face = o.x > c.x ? 1 : -1;
            state(c, SLEEP, 8000 + rnd(10000));
            c.nextSocial = now + 18000;
            return;
        }
        if (o.state == IDLE || o.state == WALK) {
            c.face = o.x > c.x ? 1 : -1;
            o.face = -c.face;
            state(c, HISS, 900);
            state(o, HISS, 900);
            if (rnd(2)) {
                state(c, FIGHT, 850);
                state(o, FIGHT, 850);
            }
            c.nextSocial = o.nextSocial = now + 14000 + rnd(12000);
            c.nextCursor = o.nextCursor = now + 3000;
            return;
        }
    }
    if (ambush && moveIcons && isDesktop && onDesktop(cursor) && !buttons() && cursorSpeed > 1 &&
        now - lastIconAct > 12000 && iconCount && c.energy > 20 && now > c.nextCursor) {
        int best = -1, bd = 115;
        for (int k = 0; k < iconCount; k++) {
            int dd = dist(cursor.x, cursor.y, icons[k].screen.x, icons[k].screen.y);
            if (dd < bd &&
                dist(c.x + 56 * unit, c.y + 70 * unit, icons[k].screen.x, icons[k].screen.y) < 235) {
                bd = dd;
                best = k;
            }
        }
        if (best >= 0 && rnd(100) < mischief / 8) {
            c.icon = icons[best].screen;
            c.face = c.icon.x > c.x + 56 * unit ? 1 : -1;
            c.tx = (float)c.icon.x - 56 * unit - c.face * 36 * local;
            c.ty = (float)c.icon.y - 70 * unit + 16 * local;
            c.nextCursor = now + 5000;
            state(c, RUN, 2300, 2);
            return;
        }
    }
    if (now < c.until && !(hunting && c.state == IDLE && now - c.started > 130 && now >= c.nextThink))
        return;
    c.energy = clampF(c.energy + dt * .35f, 0, 100);
    if (isDesktop && moveIcons && mischief > 0 && c.energy > 20 && iconCount && now >= nextIconTry &&
        now - lastIconAct >= 6500 && !pendingIcon && !buttons() && now >= c.nextThink) {
        c.nextThink = now + 1800;
        bool busy = false;
        for (int k = 0; k < count; k++)
            if (k != j && cats[k].goal == 2)
                busy = true;
        if (!busy && rnd(100) < mischief / 2) {
            int best = -1, bd = 1000000;
            POINT target;
            for (int i = 0; i < iconCount; i++) {
                int f = icons[i].screen.x > c.x + 56 * unit ? 1 : -1;
                int dd = dist(c.x + 56 * unit, c.y + 70 * unit, icons[i].screen.x, icons[i].screen.y);
                if (dd < bd && iconDestination(i, f, target)) {
                    best = i;
                    bd = dd;
                }
            }
            if (best >= 0) {
                c.icon = icons[best].screen;
                c.face = c.icon.x > c.x + 56 * unit ? 1 : -1;
                c.tx = c.icon.x - 56 * unit - c.face * 36 * local;
                c.ty = c.icon.y - 70 * unit + 16 * local;
                state(c, RUN, 12000, 2);
                return;
            }
        }
    }
    if (hunting) {
        c.nextThink = now + 550;
        if (rnd(100) < (c.personality == 1 ? 55 : 90)) {
            c.face = cursor.x > c.x + 56 * unit ? 1 : -1;
            if (count == 1 && norm(cursor.x - c.x - 56 * unit, cursor.y - c.y - 70 * unit) < 65 * local)
                state(c, CROUCH, 220 + rnd(250));
            else {
                state(c, d > 115 || cursorSpeed > 5 ? RUN : WALK, 6500, 1);
                chase(c);
            }
            return;
        }
        if (now < c.until)
            return;
    }
    int r = rnd(100);
    if (c.energy < 22 || r < 15 + (c.personality == 1 ? 15 : 0)) {
        if (desktopAway) {
            state(c, rnd(2) ? GROOM : IDLE, 1200 + rnd(1800));
            return;
        }
        if (rnd(3) == 0) {
            RECT a = work({(L)(c.x + 56 * unit), (L)(c.y + 56 * unit)});
            c.tx = (float)c.x;
            c.ty = (float)(a.bottom - S + 13 * unit);
            state(c, WALK, 6000, 4);
        } else
            state(c, SLEEP, 10000 + rnd(23000));
        return;
    }
    if (isDesktop && iconCount && r < (moveIcons && mischief > 0 ? 55 : 40)) {
        int i = rnd(iconCount);
        if (ambush && moveIcons && now - lastMove < 500 && !buttons()) {
            int best = 150;
            for (int k = 0; k < iconCount; k++) {
                int dd = dist(cursor.x, cursor.y, icons[k].screen.x, icons[k].screen.y);
                if (dd < best) {
                    best = dd;
                    i = k;
                }
            }
        }
        c.icon = icons[i].screen;
        c.face = c.icon.x > c.x + 56 * unit ? 1 : -1;
        c.tx = (float)c.icon.x - 56 * unit - c.face * 36 * local;
        c.ty = (float)c.icon.y - 70 * unit + 16 * local;
        state(c, WALK, 8000, 2);
        return;
    }
    if (r < 55) {
        state(c, GROOM, 1400 + rnd(1600));
        return;
    }
    if (r < 63) {
        state(c, STRETCH, 900);
        return;
    }
    if (r < 72) {
        state(c, IDLE, 2000 + rnd(3000));
        return;
    }
    choose(c);
    state(c, r > 94 ? RUN : WALK, 2500 + rnd(5500));
}
static void setLoop(unsigned period) {
    runtime::changeTimer(
        timerPeriod, period, [] { KillTimer(mainWin, 1); },
        [](unsigned p) { return SetTimer(mainWin, 1, p, nullptr) != 0; });
}
static bool allCalmAsleep() {
    if (!count)
        return false;
    for (int j = 0; j < count; j++) {
        auto& c = cats[j];
        if (c.state != SLEEP || c.wakeAt || !c.poseValid || c.poseMode != live::Sleep || c.lastBlend < 1)
            return false;
    }
    return true;
}
static void tick() {
    if (paused || closing)
        return;
    now = GetTickCount64();
    u64 simUs = microclock();
    float dt =
        clampF((float)(simUs - lastSimUs) / 1000000.f, 0, desktopAway && allCalmAsleep() ? .25f : .04f);
    lastSimUs = simUs;
    lastTick = now;
    GetCursorPos(&cursor);
    cursorSpeed = (int)(dist(cursor.x, cursor.y, prevCursor.x, prevCursor.y) * .04f / mx(dt, .008f));
    if (cursorSpeed > 1)
        lastMove = now;
    prevCursor = cursor;
    if (now >= nextScreenCheck) {
        refreshScreens();
        repairScreens();
    }
    H fg = GetForegroundWindow();
    desktop.refresh(now, fg);
    isDesktop = desktop.desktopForeground(fg) || (!fg && desktop.desktopAt(cursor));
    visible = !paused;
    if (pendingIcon && now >= nextVerify) {
        nextVerify = now + 200;
        verifyIconMove();
    }
    if (!visible) {
        presenter.hide();
        return;
    }
    if (!isDesktop && !desktopAway)
        leaveDesktop();
    else if (isDesktop && desktopAway) {
        returnDesktop();
        dt = mn(dt, .04f);
    }
    if (isDesktop && now - lastIconScan > 10000 && !buttons() && cursorSpeed < 3 && now - lastMove > 300) {
        bool busy = false;
        for (int j = 0; j < count; j++)
            if (cats[j].state == RUN || cats[j].state == POUNCE || cats[j].state == SWAT)
                busy = true;
        if (!busy) {
            lastIconScan = now;
            refreshIcons();
        }
    }
    if (isDesktop)
        assignHuntSlots();
    for (int j = 0; j < count; j++) {
        Cat& c = cats[j];
        c.moved = 0;
        logic(c, j, dt);
        if ((c.state == WALK || c.state == RUN) && c.moved < .01f)
            c.visualGait = 0;
        if (c.state == SWAT || c.state == SNIFF || c.state == CROUCH || c.state == HISS ||
            c.state == FIGHT) {
            float dx = 0, dy = 0;
            if (c.state == SWAT || c.state == SNIFF) {
                dx = c.icon.x - c.x - 56 * unit;
                dy = c.icon.y - c.y - 70 * unit;
            } else if (c.state == CROUCH) {
                if (isDesktop) {
                    dx = cursor.x - c.x - 56 * unit;
                    dy = cursor.y - c.y - 70 * unit;
                }
            } else {
                float best = 200 * 200 * unit * unit;
                for (int i = 0; i < count; i++)
                    if (i != j) {
                        float ax = cats[i].x - c.x, ay = cats[i].y - c.y, d = ax * ax + ay * ay;
                        if (d < best) {
                            best = d;
                            dx = ax;
                            dy = ay;
                        }
                    }
                if (best == 200 * 200 * unit * unit && isDesktop) {
                    dx = cursor.x - c.x - 56 * unit;
                    dy = cursor.y - c.y - 70 * unit;
                }
            }
            c.renderHeading = live::turn(c.renderHeading, live::heading(dx, dy, c.renderHeading), dt);
        }
    }
    liveSpent = 0;
    for (int j = 0; j < count; j++)
        draw(cats[(j + drawRound) % count], true);
    if (count)
        drawRound = (drawRound + 1) % count;
    presentScreens();
    setLoop(runtime::interval(paused, desktopAway, allCalmAsleep()));
}
static H makeTrayIcon() {
    static unsigned char color[32 * 32 * 4], mask[32 * 4];
    static u32 decoded[112 * 112];
    liveRig.render(decoded, 0, live::Sit, 0, 2, 56, 45, false);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            unsigned sum[4] = {};
            for (int dy = 0; dy < 3; dy++)
                for (int dx = 0; dx < 3; dx++) {
                    u32 p = decoded[(8 + y * 3 + dy) * 112 + 8 + x * 3 + dx];
                    for (int c = 0; c < 4; c++)
                        sum[c] += (p >> (c * 8)) & 255;
                }
            int pos = ((31 - y) * 32 + x) * 4;
            for (int c = 0; c < 4; c++)
                color[pos + c] = (unsigned char)((sum[c] + 4) / 9);
            if (color[pos + 3] < 32)
                mask[(31 - y) * 4 + x / 8] |= 0x80 >> (x % 8);
        }
    return CreateIcon(inst, 32, 32, 1, 32, mask, color);
}
static void tray(D op) {
    NID n = {};
    n.cb = sizeof(n);
    n.hwnd = mainWin;
    n.id = 1;
    n.flags = 1 | 2 | 4;
    n.callback = 0x8001;
    n.icon = trayIcon;
    cp(n.tip, L"桌面小恶霸 Desktop Menace · 右键设置", 128);
    Shell_NotifyIconW(op, &n);
}
static void balloon(const W* msg) {
    NID n = {};
    n.cb = sizeof(n);
    n.hwnd = mainWin;
    n.id = 1;
    n.flags = 16;
    n.infoFlags = 1;
    cp(n.title, L"桌面小恶霸", 64);
    cp(n.info, msg, 256);
    Shell_NotifyIconW(1, &n);
}
static void menuItem(H m, int id, const W* s, bool check = false, bool disabled = false) {
    AppendMenuW(m, (check ? 8 : 0) | (disabled ? 1 : 0), id, s);
}
static void sep(H m) {
    AppendMenuW(m, 0x800, 0, nullptr);
}
static void setCount(int n) {
    n = clamp(n, 1, MAXCAT);
    while (count < n) {
        if (!makeCat(count))
            break;
        count++;
    }
    while (count > n)
        killCat(--count);
    save();
}
static void pause() {
    paused = !paused;
    if (paused) {
        setLoop(0);
        presenter.clear();
        now = GetTickCount64();
        if (pendingIcon)
            verifyIconMove();
    } else {
        lastSimUs = microclock();
        nextScreenCheck = 0;
        desktop.reset();
        setLoop(16);
        tick();
    }
}
static void action(int cmd) {
    switch (cmd) {
    case 1:
        pause();
        break;
    case 2:
        setCount(count + 1);
        break;
    case 3:
        setCount(count - 1);
        break;
    case 4:
        follow = !follow;
        break;
    case 5:
        if (!moveIcons) {
            if (MessageBoxW(mainWin,
                            L"让猫咪偶尔挪动桌面图标？\n仅改变图标位置，不会移动或删除文件。关闭自动排列后"
                            L"才会生效。\n可通过托盘菜单恢复图标；异常退出后可能需要手动调整。",
                            L"桌面图标互动", 0x24) != 6)
                break;
            moveIcons = 1;
            lastIconScan = 0;
        } else {
            moveIcons = 0;
            ambush = 0;
            restore();
        }
        break;
    case 6:
        if (moveIcons)
            ambush = !ambush;
        break;
    case 7:
        if (!cursorNudge &&
            MessageBoxW(mainWin,
                        L"让猫咪偶尔轻拍鼠标光标？\n仅在桌面且未按下鼠标按键时生效。可通过托盘菜单暂停。",
                        L"鼠标互动", 0x24) != 6)
            break;
        cursorNudge = !cursorNudge;
        break;
    case 8:
        social = !social;
        break;
    case 11: {
        int n = restore();
        balloon(n ? L"已恢复可还原的桌面图标。" : L"目前没有可还原的桌面图标。");
        break;
    }
    case 12:
        DestroyWindow(mainWin);
        return;
    case 13:
        for (int j = 0; j < count; j++) {
            cats[j].wakeAt = 0;
            state(cats[j], SLEEP, 12000 + rnd(10000));
        }
        break;
    case 14:
        for (int j = 0; j < count; j++)
            cats[j].energy = 95;
        scheduleWake();
        break;
    case 18:
        invalidateDesktop();
        break;
    case 19: {
        int status = startup::registered();
        if (status < 0 || !startup::set(status == 0))
            MessageBoxW(
                mainWin,
                L"无法更改开机自启动。请检查 Windows 启动应用设置，或将程序移至路径较短的本地文件夹。",
                L"开机自启动", 0x30);
        break;
    }
    case 50:
        MessageBoxW(mainWin, L"桌面小恶霸 · Desktop Menace\nv1.5\n\n几只生活在你电脑里的猫。",
                    L"关于桌面小恶霸", 0x40);
        break;
    default:
        if (cmd >= 20 && cmd <= 22) {
            firstKind = cmd - 20;
            for (int j = 0; j < count; j++) {
                cats[j].kind = (firstKind + j) % 3;
                cats[j].lastSprite = -1;
            }
        } else if (cmd >= 30 && cmd <= 33)
            mischief = (cmd - 30) * 30;
        else if (cmd >= 40 && cmd <= 42)
            speedMode = cmd - 40;
        else if (cmd >= 60 && cmd <= 63) {
            sizePreset = cmd - 60;
            updateSizes();
            repairScreens();
            slotCount = 0;
            for (int j = 0; j < count; j++) {
                cats[j].lastSprite = -1;
                cats[j].routing = false;
            }
            presenter.clear();
        }
    }
    save();
}
static void popup() {
    H m = CreatePopupMenu(), skins = CreatePopupMenu(), trouble = CreatePopupMenu(),
      speedMenu = CreatePopupMenu(), interaction = CreatePopupMenu(), sizeMenu = CreatePopupMenu();
    menuItem(m, 1,
             paused ? (hotPause ? L"恢复活动 (Ctrl+Alt+P)" : L"恢复活动")
                    : (hotPause ? L"暂停活动 (Ctrl+Alt+P)" : L"暂停活动"));
    sep(m);
    menuItem(m, 2, L"增加一只猫", false, count >= MAXCAT);
    menuItem(m, 3, L"减少一只猫", false, count <= 1);
    menuItem(skins, 20, L"小黑猫", firstKind == 0);
    menuItem(skins, 21, L"奶牛猫", firstKind == 1);
    menuItem(skins, 22, L"橘猫", firstKind == 2);
    AppendMenuW(m, 0x10, (WP)skins, L"猫咪花色");
    menuItem(sizeMenu, 60, L"小巧 (75%)", sizePreset == 0);
    menuItem(sizeMenu, 61, L"标准 (100%)", sizePreset == 1);
    menuItem(sizeMenu, 62, L"大只 (125%)", sizePreset == 2);
    menuItem(sizeMenu, 63, L"超大 (150%)", sizePreset == 3);
    AppendMenuW(m, 0x10, (WP)sizeMenu, L"猫咪尺寸");
    sep(m);
    menuItem(m, 4, L"追逐鼠标", follow);
    menuItem(speedMenu, 40, L"慢悠悠", speedMode == 0);
    menuItem(speedMenu, 41, L"标准", speedMode == 1);
    menuItem(speedMenu, 42, L"飞奔", speedMode == 2);
    AppendMenuW(m, 0x10, (WP)speedMenu, L"追逐速度");
    menuItem(m, 8, L"多猫互动", social);
    menuItem(m, 13, L"全部睡觉");
    menuItem(m, 14, L"叫醒猫咪");
    menuItem(trouble, 30, L"乖巧", mischief == 0);
    menuItem(trouble, 31, L"偶尔手欠", mischief == 30);
    menuItem(trouble, 32, L"桌面恶霸", mischief == 60);
    menuItem(trouble, 33, L"无法无天", mischief == 90);
    AppendMenuW(m, 0x10, (WP)trouble, L"调皮程度");
    menuItem(interaction, 5, L"扒拉桌面图标", moveIcons);
    menuItem(interaction, 6, L"偷袭鼠标附近的图标", ambush, !moveIcons);
    menuItem(interaction, 7, L"轻拍鼠标光标", cursorNudge);
    sep(interaction);
    menuItem(interaction, 11, hotRestore ? L"恢复桌面图标 (Ctrl+Alt+R)" : L"恢复桌面图标");
    AppendMenuW(m, 0x10, (WP)interaction, L"桌面互动");
    sep(m);
    int status = startup::registered();
    menuItem(m, 19, L"开机自启动", status == 1, status < 0);
    menuItem(m, 18, L"刷新桌面显示");
    menuItem(m, 50, L"关于桌面小恶霸");
    sep(m);
    menuItem(m, 12, L"退出");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(mainWin);
    U cmd = TrackPopupMenu(m, 0x100 | 2, p.x, p.y, 0, mainWin, nullptr);
    PostMessageW(mainWin, 0, 0, 0);
    DestroyMenu(m);
    if (cmd)
        action(cmd);
}
static LR catProc(H w, U msg, WP wp, LP lp) {
    if (msg == 0x02e0) {
        nextScreenCheck = 0;
        return 0;
    }
    if (msg == 0x84)
        return -1;
    if (msg == 0x21)
        return 3;
    return DefWindowProcW(w, msg, wp, lp);
}
static LR mainProc(H w, U msg, WP wp, LP lp) {
    if (msg == taskbarMsg && taskbarMsg) {
        tray(0);
        invalidateDesktop();
        lastIconScan = 0;
        return 0;
    }
    switch (msg) {
    case 0x7e:
        invalidateDesktop();
        return 0;
    case 0x1a:
        nextScreenCheck = 0;
        desktop.reset();
        return 0;
    case 0x113:
        if (wp == 1)
            tick();
        return 0;
    case 0x8001:
        if (lp == 0x205 || lp == 0x202 || lp == 0x206)
            popup();
        return 0;
    case 0x312:
        if (wp == 1 && hotPause)
            pause();
        else if (wp == 2 && hotRestore)
            action(11);
        return 0;
    case 0x11:
    case 0x16: {
        auto a = runtime::session(msg, wp != 0);
        if (a == runtime::Save) {
            save();
            return 1;
        }
        if (a == runtime::Exit)
            DestroyWindow(w);
        return 0;
    }
    case 0x10:
        DestroyWindow(w);
        return 0;
    case 2:
        if (closing)
            return 0;
        closing = true;
        setLoop(0);
        if (hotPause)
            UnregisterHotKey(w, 1);
        if (hotRestore)
            UnregisterHotKey(w, 2);
        if (pendingIcon || undoN)
            restore();
        for (int j = 0; j < undoN; j++)
            if (undo[j].pidl)
                CoTaskMemFree(undo[j].pidl);
        undoN = 0;
        save();
        presenter.clear();
        for (int j = 0; j < count; j++)
            killCat(j);
        freeIcons();
        release(folder);
        folder = nullptr;
        tray(2);
        if (trayIcon && ownedTrayIcon)
            DestroyIcon(trayIcon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
extern "C" void start() {
    inst = GetModuleHandleW(nullptr);
    mutex = CreateMutexW(nullptr, 0, L"Local\\DesktopMenace_Prototype_01");
    if (!mutex || GetLastError() == 183) {
        MessageBoxW(nullptr, L"猫咪已经在运行，请查看右下角系统托盘。", L"桌面小恶霸", 0x40);
        ExitProcess(0);
    }
    CoInitializeEx(nullptr, 2);
    cfgpath();
    int want = clamp(read(L"count", 1), 1, MAXCAT);
    firstKind = clamp(read(L"kind", 0), 0, 2);
    follow = read(L"follow", 1) != 0;
    social = read(L"social", 1) != 0;
    mischief = clamp(read(L"mischief", 30), 0, 90);
    speedMode = clamp(read(L"speed", 1), 0, 2);
    sizePreset = clamp(read(L"size", 1), 0, 3);
    H shcore = LoadLibraryW(L"shcore.dll");
    if (shcore)
        monitorDpiFn = (MonitorDpiFn)GetProcAddress(shcore, "GetDpiForMonitor");
    now = lastTick = GetTickCount64();
    QueryPerformanceFrequency(&perfFreq);
    QueryPerformanceCounter(&perfStart);
    lastSimUs = microclock();
    rng ^= (u32)now;
    GetCursorPos(&cursor);
    prevCursor = cursor;
    count = 0;
    refreshScreens();
    screenDC = GetDC(nullptr);
    WC wc = {};
    wc.proc = mainProc;
    wc.inst = inst;
    wc.name = L"DM.Control";
    RegisterClassW(&wc);
    wc.proc = catProc;
    wc.name = L"DM.Sprite";
    RegisterClassW(&wc);
    mainWin = CreateWindowExW(0x80, L"DM.Control", L"Desktop Menace", 0, 0, 0, 0, 0, nullptr, nullptr, inst,
                              nullptr);
    if (!mainWin || !screenDC) {
        MessageBoxW(nullptr, L"无法启动桌面小恶霸，请重新打开程序。", L"Desktop Menace", 0x10);
        ExitProcess(1);
    }
    taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    trayIcon = makeTrayIcon();
    ownedTrayIcon = trayIcon != nullptr;
    if (!trayIcon)
        trayIcon = LoadIconW(nullptr, (const W*)32512);
    tray(0);
    hotPause = RegisterHotKey(mainWin, 1, 1 | 2 | 0x4000, 'P') != 0;
    hotRestore = RegisterHotKey(mainWin, 2, 1 | 2 | 0x4000, 'R') != 0;
    count = 0;
    setCount(want);
    if (!count) {
        MessageBoxW(nullptr, L"猫咪暂时无法入住，请重新打开程序。", L"Desktop Menace", 0x10);
        DestroyWindow(mainWin);
    } else {
        setLoop(16);
        int first = startup::firstLaunch();
        if (first == 1)
            balloon(L"猫咪已入住。已开启开机自启动，可在托盘菜单随时关闭。");
        else if (first < 0)
            balloon(L"未能开启开机自启动，可在托盘菜单手动设置。");
    }
    if (!hotPause || !hotRestore)
        MessageBoxW(mainWin,
                    !hotPause && !hotRestore ? L"暂停与恢复图标快捷键已被占用，仍可使用托盘菜单。"
                    : !hotPause              ? L"Ctrl+Alt+P 已被占用，请通过托盘菜单暂停。"
                                             : L"Ctrl+Alt+R 已被占用，请通过托盘菜单恢复图标。",
                    L"快捷键提示", 0x40);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ReleaseDC(nullptr, screenDC);
    CoUninitialize();
    if (shcore)
        FreeLibrary(shcore);
    CloseHandle(mutex);
    ExitProcess(0);
}
