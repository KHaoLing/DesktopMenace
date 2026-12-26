// Native test of the real presentation backend against a simulated Win32
// Z-order, NOT a test of Windows Explorer or DWM composition.
#define API extern "C"
#include "win_desktop.h"
#include "win_screens.h"
#include <vector>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <cstring>
struct Win {
    const W* cls;
    RECT rect;
    bool shown = true, minimized = false, top = false, alive = true;
    D cloaked = 0, pid = 1;
    Win* parent = nullptr;
    unsigned opaque = 0;
};
static std::vector<Win*> order;
static std::vector<Win*> children;
static std::vector<Win*> allocated;
static Win shell = {L"Progman", {0, 0, 2560, 1440}},
           app = {L"Application", {100, 100, 1800, 1350}, true, false, false, true, 0, 2},
           task = {L"Shell_TrayWnd", {0, 1400, 2560, 1440}, true, false, true};
static H foreground = &shell, switchTo = nullptr;
static bool failChild = false;
static Win view = {L"SHELLDLL_DefView", {0, 0, 3840, 1080}};
static Win iconList = {L"SysListView32", {0, 0, 3840, 1080}};
static Win otherView = {L"SHELLDLL_DefView", {0, 0, 3840, 1080}};
static H dpiContext = &app;
static H hostContext(H) { return &shell; }
static H setContext(H next) {
    H old = dpiContext;
    dpiContext = next;
    return old;
}
static bool failMove = false, failBitmap = false, failShow = false;
static H failHide = nullptr;
static Win* pinnedGap = nullptr;
static Win* iconHost = nullptr;
static int creates = 0, uploads = 0, placements = 0;
static unsigned liveDibs = 0;
static Win* cycleEnd = nullptr;
static Win* cycleTo = nullptr;
static unsigned nextCalls = 0;
static Win* w(H h) {
    return (Win*)h;
}
static void remove(H h) {
    auto& list = w(h)->parent ? children : order;
    list.erase(std::remove(list.begin(), list.end(), w(h)), list.end());
}
static void firstNormal(Win* a) {
    auto i = std::find_if(order.begin(), order.end(), [](Win* b) { return !b->top; });
    order.insert(i, a);
}
extern "C" {
D GetCurrentProcessId() { return 3; }
H GetModuleHandleW(const W*) { return &app; }
void* GetProcAddress(H, const char* name) {
    if (!std::strcmp(name, "GetWindowDpiAwarenessContext")) return (void*)hostContext;
    if (!std::strcmp(name, "SetThreadDpiAwarenessContext")) return (void*)setContext;
    return nullptr;
}
H GetShellWindow() {
    return shell.alive ? &shell : nullptr;
}
H FindWindowW(const W*, const W*) {
    return GetShellWindow();
}
H FindWindowExW(H parent, H after, const W* cls, const W*) {
    if (!parent && std::wcscmp(cls, L"WorkerW") == 0) {
        for (auto a : order) {
            if (after) {
                if (a == after) after = nullptr;
            } else if (!std::wcscmp(a->cls, cls)) return a;
        }
        return nullptr;
    }
    for (auto child : {&view, &otherView, &iconList})
        if (parent && parent == child->parent && child->alive && !std::wcscmp(cls, child->cls))
            return child;
    return parent == iconHost && std::wcscmp(cls, L"SHELLDLL_DefView") == 0 ? iconHost : nullptr;
}
H GetForegroundWindow() {
    H current = foreground;
    if (switchTo) {
        foreground = switchTo;
        switchTo = nullptr;
    }
    return current;
}
H GetTopWindow(H) {
    return order.empty() ? nullptr : order[0];
}
H GetWindow(H h, U mode) {
    if (w(h)->parent) {
        assert(mode == 2);
        auto it = std::find(children.begin(), children.end(), w(h));
        if (it != children.end())
            for (++it; it != children.end(); ++it)
                if ((*it)->parent == w(h)->parent) return *it;
        return nullptr;
    }
    if (mode == 2) {
        ++nextCalls;
        if (h == cycleEnd)
            return cycleTo;
    }
    auto i = std::find(order.begin(), order.end(), w(h));
    if (i == order.end())
        return nullptr;
    if (mode == 2)
        return ++i == order.end() ? nullptr : *i;
    if (mode == 3)
        return i == order.begin() ? nullptr : *--i;
    return nullptr;
}
B IsWindow(H h) {
    return h && w(h)->alive;
}
B IsWindowVisible(H h) {
    return IsWindow(h) && w(h)->shown && (!w(h)->parent || IsWindowVisible(w(h)->parent));
}
B IsIconic(H h) {
    return IsWindow(h) && w(h)->minimized;
}
long long GetWindowLongPtrW(H h, I i) {
    if (i == -16) return w(h)->shown ? 0x10000000 : 0;
    return i == -20 && h && w(h)->top ? 8 : 0;
}
I GetClassNameW(H h, W* out, I n) {
    if (!IsWindow(h))
        return 0;
    std::wcsncpy(out, w(h)->cls, n - 1);
    out[n - 1] = 0;
    return std::wcslen(out);
}
D GetWindowThreadProcessId(H h, D* p) {
    *p = w(h)->pid;
    return 1;
}
B GetWindowRect(H h, RECT* r) {
    if (!IsWindow(h))
        return 0;
    *r = w(h)->rect;
    return 1;
}
H GetAncestor(H h, U flag) {
    if (!h) return nullptr;
    if (flag == 1) return w(h)->parent;
    while (w(h)->parent) h = w(h)->parent;
    return h;
}
B GetClientRect(H h, RECT* r) {
    auto box = w(h)->rect;
    *r = {0, 0, box.right - box.left, box.bottom - box.top};
    return IsWindow(h);
}
B ScreenToClient(H h, POINT* p) {
    p->x -= w(h)->rect.left;
    p->y -= w(h)->rect.top;
    return IsWindow(h);
}
H WindowFromPoint(POINT) {
    return foreground;
}
HR DwmGetWindowAttribute(H h, D, void* out, D) {
    *(D*)out = w(h)->cloaked;
    return 0;
}
H CreateWindowExW(D ex, const W* cls, const W*, D style, I x, I y, I ww, I hh, H parent, H, H, void*) {
    assert(!(ex & 8));
    if (parent) {
        assert((style & 0xc0000000u) == 0x40000000u);
        assert((ex & 0x08080024) == 0x08080024);
        assert((parent == view.parent || parent == &view || parent == otherView.parent) && dpiContext == &shell);
        if (failChild) return nullptr;
    } else {
        assert(style == 0x80000000u && (ex & 0x080800a0) == 0x080800a0);
        assert(dpiContext == &app);
    }
    auto a = new Win{cls, {x, y, x + ww, y + hh}, false, false, false, true, 0, 3};
    allocated.push_back(a);
    a->parent = w(parent);
    if (parent)
        children.push_back(a); // Explorer's DefView initially covers the child
    else
        firstNormal(a);
    creates++;
    return a;
}
B DestroyWindow(H h) {
    assert(w(h)->pid == 3);
    remove(h);
    w(h)->alive = false;
    return 1;
}
B ShowWindow(H h, I cmd) {
    assert(w(h)->pid == 3);
    if (cmd == 0 && h == failHide)
        return 0;
    w(h)->shown = cmd != 0;
    if (cmd == 4)
        w(h)->minimized = false;
    return 1;
}
struct FakeDC {
    unsigned* pixels = nullptr;
    L stride = 0;
};
static L dibWidth = 0;
B UpdateLayeredWindow(H h, H, const POINT* p, const SIZE* s, H dc, const POINT*, D, const BLEND*, D) {
    if (failBitmap)
        return 0;
    auto a = w(h);
    assert(a->pid == 3 && (p == nullptr) == (a->parent != nullptr));
    if (p) a->rect = {p->x, p->y, p->x + s->cx, p->y + s->cy};
    else {
        a->rect.right = a->rect.left + s->cx;
        a->rect.bottom = a->rect.top + s->cy;
    }
    auto& src = *(FakeDC*)dc;
    a->opaque = 0;
    for (int y = 0; y < s->cy; ++y)
        for (int x = 0; x < s->cx; ++x)
            a->opaque += (src.pixels[y * src.stride + x] >> 24) != 0;
    uploads++;
    return 1;
}
B SetWindowPos(H h, H after, I x, I y, I, I, U flags) {
    if (failMove || (failShow && (flags & platform::SHOW)))
        return 0;
    assert(w(h)->pid == 3 && (flags & platform::NOACTIVATE));
    auto a = w(h);
    if (!(flags & platform::NOMOVE)) {
        auto r = a->rect;
        a->rect = {x, y, x + r.right - r.left, y + r.bottom - r.top};
    }
    if (!(flags & platform::NOZORDER)) {
        remove(h);
        if (a->parent) {
            assert(!after);
            children.insert(children.begin(), a);
        } else if (!after || after == platform::notTopmost()) {
            a->top = false;
            firstNormal(a);
        } else {
            auto it = std::find(order.begin(), order.end(), w(after));
            assert(it != order.end());
            a->top = w(after)->top;
            // Model a native band/owner constraint keeping this helper below the sprite.
            if (after == pinnedGap) order.insert(it, a);
            else order.insert(++it, a);
        }
    }
    if (flags & platform::SHOW)
        a->shown = true;
    placements++;
    return 1;
}
D GetLastError() {
    return 123;
}
H CreateCompatibleDC(H) {
    return new FakeDC;
}
H CreateDIBSection(H, const BMI* b, U, void** p, H, D) {
    auto a = new unsigned[(size_t)b->width * (-b->height)]();
    *p = a;
    dibWidth = b->width;
    liveDibs++;
    return a;
}
H SelectObject(H dc, H bmp) {
    if (bmp != (H)1)
        *(FakeDC*)dc = {(unsigned*)bmp, dibWidth};
    return (H)1;
}
B DeleteObject(H p) {
    delete[] (unsigned*)p;
    liveDibs--;
    return 1;
}
B DeleteDC(H p) {
    delete (FakeDC*)p;
    return 1;
}
}
int main() {
    using namespace platform;
    using compositor::Rect;
    static WinDesktop desk;
    static ScreenPresenter screens;
    order = {&task, &app, &shell};
    Rect monitors[] = {{0, 0, 2560, 1440}, {3200, 0, 4213, 1800}};
    screens.configure(monitors, 2);
    static unsigned p[336 * 336];
    for (auto& v : p)
        v = 0xffbbaa44;
    compositor::Tile tiles[8];
    int x[] = {783, 3440, 1004, 3705, 312, 3920, 1093, 4101},
        y[] = {1045, 1666, 721, 1541, 1015, 1618, 1129, 1594};
    for (int i = 0; i < 8; i++)
        tiles[i] = {{x[i], y[i], x[i] + 112, y[i] + 112}, p, 1, i, 112};
    auto tick = [&](u64 now, bool active, int n = 8) {
        desk.refresh(now, foreground, true);
        screens.present(desk, tiles, n, nullptr, nullptr, now, active);
    };
    tick(100, true);
    assert(creates == 8 && uploads == 8 && liveDibs == 8);
    for (int i = 0; i < 8; i++) {
        auto& a = screens.screen[i % 2].tile[i];
        assert(a.surface.shown && a.surface.reference == &shell);
        assert(desk.directlyAbove(a.surface.win, &shell) && !topmost(a.surface.win));
        assert(a.surface.width == 112 && a.surface.height == 112);
    }
    auto& a = screens.screen[0].tile[0];
    auto& b = screens.screen[1].tile[1];
    foreground = &app;
    tick(200, false);
    assert(uploads == 8 && a.surface.shown && b.surface.shown && desk.maskCount == 0);
    // Pure movement with unchanged pixels/relative clipping is a position-only update.
    tiles[0].r = {793, 1045, 905, 1157};
    tick(220, false);
    assert(uploads == 8 && w(a.surface.win)->rect.left == 793);
    // Move the foreground app BELOW the global anchor: only the covered sprite fragment changes.
    app.rect = {3440, 1666, 3496, 1778};
    remove(&app);
    order.push_back(&app);
    tick(300, false);
    assert(a.surface.shown && b.surface.shown && desk.maskCount == 1);
    assert(uploads == 9);
    assert(b.surface.pixels[0] == 0 && b.surface.pixels[70] == p[0]);
    remove(&app);
    firstNormal(&app);
    tick(400, false);
    assert(desk.maskCount == 0 && b.surface.pixels[0] == p[0]);
    foreground = &shell;
    w(a.surface.win)->minimized = true;
    tick(500, true);
    assert(a.surface.shown && !IsIconic(a.surface.win));
    // Force an application into the sprite band; cached frame must recover its Z order.
    remove(&app);
    auto pos = std::find(order.begin(), order.end(), w(a.surface.win));
    order.insert(pos + 1, &app);
    tick(600, true);
    for (int i = 0; i < 8; i++)
        assert(desk.directlyAbove(screens.screen[i % 2].tile[i].surface.win, &shell));
    shell.cloaked = 2;
    tick(700, true);
    assert(!a.surface.shown && !b.surface.shown && a.surface.stage == 1);
    shell.cloaked = 0;
    tick(800, true);
    assert(a.surface.shown && b.surface.shown);
    // Removing seven cats drops unused backing stores; shrink a formerly large live tile.
    tiles[0].r = {100, 100, 436, 436};
    tick(900, true, 1);
    assert(a.surface.width == 336 && a.surface.height == 336);
    tiles[0].r = {100, 100, 212, 212};
    tick(2000, true, 1);
    assert(a.surface.width == 112 && a.surface.height == 112 && liveDibs == 1);
    // 4K worst-case: two opposite corners still use just two 112px buffers.
    Rect big = {0, 0, 3840, 2160};
    screens.configure(&big, 1);
    assert(liveDibs == 0);
    tiles[0].r = {10, 10, 122, 122};
    tiles[1].r = {3700, 2000, 3812, 2112};
    tick(2100, true, 2);
    assert(liveDibs == 2);
    unsigned long long area = 0;
    for (auto& t : screens.screen[0].tile)
        area += (unsigned long long)t.surface.width * t.surface.height;
    assert(area == 2 * 112 * 112);
    // A cat straddling a monitor edge is split into separate, exact fragments.
    Rect pair[] = {{0, 0, 1920, 1080}, {1920, 0, 3840, 1080}};
    screens.configure(pair, 2);
    tiles[0].r = {1864, 500, 1976, 612};
    tick(2200, true, 1);
    assert(liveDibs == 2);
    assert(screens.screen[0].tile[0].box.r == 1920 && screens.screen[1].tile[0].box.l == 1920);
    assert(screens.screen[0].tile[0].surface.shown && screens.screen[1].tile[0].surface.shown);
    // External-only monitor with negative coordinates, same global reference.
    Rect ext = {-1920, 0, 0, 1080};
    screens.configure(&ext, 1);
    assert(liveDibs == 0);
    for (int i = 0; i < 8; i++)
        tiles[i].r = {-1800 + i * 120, 800, -1688 + i * 120, 912};
    tick(2300, true);
    assert(liveDibs == 8 && screens.screen[0].tile[0].surface.shown &&
           w(screens.screen[0].tile[0].surface.win)->rect.left == -1800);
    auto& neg = screens.screen[0].tile[0].surface;
    failBitmap = true;
    tiles[0].revision++;
    tick(2400, true);
    assert(neg.stage == 4 && !neg.shown);
    failBitmap = false;
    tick(2500, true);
    assert(neg.shown);
    // Pause and full coverage share the same suspension path. Keep no DIB,
    // never present a stale bitmap, and avoid recreating every HWND on resume.
    int priorCreates = creates, priorUploads = uploads;
    H retained = neg.win;
    for (int i = 0; i < 20; ++i) {
        screens.suspend();
        screens.suspend();
        assert(!liveDibs);
        for (const auto& t : screens.screen[0].tile) {
            auto& s = t.surface;
            assert(!t.cached && !s.uploaded && !s.pixels && !s.dc && !s.bmp);
            assert(!s.shown && IsWindow(s.win) && !IsWindowVisible(s.win));
        }
        tick(2501 + i, true);
        assert(liveDibs == 8 && creates == priorCreates && uploads == priorUploads + 8 * (i + 1));
        assert(neg.win == retained && neg.shown && neg.uploaded && desk.directlyAbove(neg.win, &shell));
    }
    // If hiding ever fails, close the affected HWND instead of leaving a ghost.
    failHide = neg.win;
    screens.suspend();
    assert(!IsWindow(failHide) && !neg.win && !liveDibs);
    failHide = nullptr;
    // A stale reference or a failed upload must not reveal the old frame.
    shell.shown = false;
    tick(2530, true);
    assert(!neg.shown && !liveDibs);
    shell.shown = true;
    failBitmap = true;
    tick(2540, true);
    assert(!neg.shown && !neg.uploaded);
    for (const auto& t : screens.screen[0].tile)
        assert(!IsWindowVisible(t.surface.win));
    failBitmap = false;
    tick(2550, true);
    assert(creates == priorCreates + 1 && liveDibs == 8 && neg.shown);
    screens.clear();
    for (Win* h : allocated)
        assert(!IsWindow(h));
    assert(liveDibs == 0);
    // Hidden top-level windows above AND below the desktop can far exceed the
    // mask capacity. Include shell-owned hidden placeholders in the mix.
    std::vector<Win> hidden(3000, Win{L"WorkerW", {0, 0, 100, 100}, false});
    order.clear();
    for (auto& v : hidden)
        order.push_back(&v);
    order.insert(order.begin() + 1500, &shell);
    order.push_back(&app);
    foreground = &app;
    const Frame frame = {3440, 1666, 112, 112, false};
    auto scan = [&]() {
        nextCalls = 0;
        desk.refresh(2600, foreground, true);
        desk.prepareOcclusion();
        return desk.choose(frame);
    };
    assert(scan() == &shell && desk.maskCount == 1 && nextCalls == order.size());
    assert(desk.foregroundSafe(&shell, frame));
    app.rect.right += 8;
    assert(!desk.foregroundSafe(&shell, frame)); // moved since the snapshot
    assert(scan() == &shell && desk.foregroundSafe(&shell, frame));

    // A full mask array may be used, but never silently drop a visible mask.
    order = {&shell};
    std::vector<Win> covered(WinDesktop::MaxMasks + 1, Win{L"App", {0, 0, 16, 16}});
    for (int j = 0; j < WinDesktop::MaxMasks; j++)
        order.push_back(&covered[j]);
    assert(scan() == &shell && desk.maskCount == WinDesktop::MaxMasks);
    order.push_back(&covered.back());
    assert(!scan() && !desk.maskComplete && desk.maskCount == WinDesktop::MaxMasks);
    covered.back().minimized = true;
    assert(scan() == &shell && desk.maskCount == WinDesktop::MaxMasks);

    // Both a self-link and a longer hidden-window loop are bounded. The next
    // stable snapshot must recover without relying on a stale anchor.
    order = {&shell, &hidden[0], &hidden[1]};
    cycleEnd = cycleTo = &hidden[1];
    assert(!scan() && nextCalls == 3);
    cycleTo = &hidden[0];
    assert(!scan() && nextCalls == WinDesktop::MaxVisits);
    cycleEnd = cycleTo = nullptr;
    assert(scan() == &shell && desk.maskCount == 0);
    // A persistent invisible helper can remain between a sprite and its anchor.
    Win dragGap = {L"SysDragImage", {0, 0, 3840, 1080}, false};
    Win cloakGap = {L"Helper", {0, 0, 3840, 1080}, true, false, false, true, 1};
    Win zeroGap = {L"Helper", {0, 0, 0, 0}};
    Win secondary = {L"Application", {1920, 0, 3840, 1080}, true, false, false, true, 0, 2};
    shell.rect = {0, 0, 3840, 1080};
    foreground = &shell;
    order = {&task, &secondary, &dragGap, &cloakGap, &zeroGap, &shell};
    screens.configure(pair, 2);
    tiles[0].r = {100, 100, 212, 212};
    pinnedGap = &dragGap;
    tick(3000, true, 1);
    auto& fixed = screens.screen[0].tile[0].surface;
    H keep = fixed.win;
    assert(fixed.shown && keep && desk.directlyAbove(keep, &shell));
    remove(keep);
    order.insert(order.begin() + 2, w(keep));
    int beforePlaces = placements, beforeCreates = creates;
    tick(3016, true, 1);
    assert(fixed.shown && fixed.win == keep && placements == beforePlaces && creates == beforeCreates);
    // A visible helper must not be ignored, even if placement is constrained.
    dragGap.shown = true;
    tick(3032, true, 1);
    assert(!fixed.shown && fixed.stage == 5 && desk.lastStage == 5);
    assert(std::wcscmp(desk.lastBlocker, L"SysDragImage") == 0);
    dragGap.shown = false;
    tick(3048, true, 1);
    assert(fixed.shown && fixed.win == keep && desk.lastStage == 5);
    screens.clear();
    pinnedGap = nullptr;
    // A large auxiliary WorkerW is not preferred over either trusted root.
    Win aux = {L"WorkerW", {0, 0, 3840, 1080}};
    Win actual = {L"WorkerW", {0, 0, 3840, 1080}};
    iconHost = &actual;
    order = {&task, &aux, &shell, &secondary, &actual};
    assert(scan() == &shell && desk.maskCount == 1);
    // The higher trusted root wins even when the lower root owns the icon view.
    // Show Desktop can reorder Progman and the icon-host WorkerW. Model a
    // native constraint which would place the cat above Progman even when
    // instructed to insert after it (old policy then rejected Progman).
    screens.configure(pair, 2);
    tiles[0].r = {100, 100, 212, 212};
    foreground = &shell;
    order = {&task, &actual, &shell};
    tick(3100, true, 1);
    auto& sd = screens.screen[0].tile[0].surface;
    assert(sd.shown && sd.reference == &actual && desk.directlyAbove(sd.win, &actual));
    H retainedSD = sd.win;
    order = {&task, w(sd.win), &shell, &actual};
    pinnedGap = &shell;
    tick(3116, true, 1);
    assert(sd.shown && sd.win == retainedSD && sd.reference == &shell);
    assert(desk.directlyAbove(sd.win, &shell) && !topmost(sd.win));
    // Ordinary application windows are not treated as desktop roots. A
    // below-anchor application is clipped, not silently ignored.
    secondary.rect = {100, 100, 156, 212};
    order = {&task, w(sd.win), &shell, &secondary, &actual};
    foreground = &secondary;
    tick(3132, false, 1);
    assert(sd.shown && desk.anchor == &shell && desk.maskCount == 1);
    assert(sd.pixels[0] == 0 && sd.pixels[70] == p[0]);
    // A popup-only shell must never reuse an old, transparent upload after
    // foreground changes in the middle of an attempted unmasked frame.
    secondary.rect = {0, 0, 1920, 1080};
    tick(3133, false, 1);
    assert(sd.shown && w(sd.win)->opaque == 0);
    foreground = &shell;
    switchTo = &secondary;
    tick(3134, true, 1);
    assert(!sd.shown && sd.stage == 8 && w(sd.win)->opaque == 0);
    int beforeRetry = uploads;
    foreground = &shell;
    tick(3135, true, 1);
    assert(sd.shown && uploads == beforeRetry + 1 && w(sd.win)->opaque == 112 * 112);
    secondary.rect = {1920, 0, 3840, 1080};
    foreground = &shell;
    pinnedGap = nullptr;
    order = {&task, &secondary, w(sd.win), &actual, &shell};
    tick(3148, true, 1);
    assert(sd.shown && sd.win == retainedSD && sd.reference == &actual && desk.maskCount == 0);
    // Error reports identify the failed positioning operation and target.
    order = {&task, w(sd.win), &secondary, &actual, &shell};
    failMove = true;
    tick(3164, true, 1);
    assert(!sd.shown && desk.lastStage == 3 && desk.lastPositionOp == 2);
    assert(std::wcscmp(desk.lastPositionAfter, L"Application") == 0);
    failMove = false;
    failShow = true;
    tick(3180, true, 1);
    assert(!sd.shown && desk.lastStage == 3 && desk.lastPositionOp == 4);
    failShow = false;
    tick(3196, true, 1);
    assert(sd.shown && sd.win == retainedSD && desk.lastPositionOp == 4);
    screens.clear();
    iconHost = nullptr;
    order = {&task, &aux, &shell, &secondary, &actual};
    assert(scan() == &shell && desk.maskCount == 1);
    desk.reset();
    assert(!desk.choose(frame));
    puts("3,000 hidden HWNDs, foreground mask race, 1,024-mask limit, cycles and recovery passed.");
    // Realistic Explorer trees. Old Windows: WorkerW -> DefView. Show
    // Desktop can raise Progman above that host and leave applications
    // covering the whole monitor farther down in the global stack.
    view.parent = &actual;
    children = {&view};
    Win lookalike = {L"WorkerW", {0, 0, 3840, 1080}, true, false, false, true, 0, 8};
    order = {&task, &lookalike, &aux, &actual, &shell, &secondary};
    screens.configure(pair, 2);
    secondary.rect = {0, 0, 1920, 1080};
    app.rect = {1920, 0, 3840, 1080};
    for (int i = 0; i < 8; ++i) {
        int left = (i % 2) * 1920 + 100 + (i / 2) * 128;
        tiles[i].r = {left, 100, left + 112, 212};
    }
    foreground = &shell;
    tick(4000, true);
    auto& first = screens.screen[0].tile[0].surface;
    auto checkChildren = [&](H host) {
        assert(desk.childMode && desk.icons.root == host && desk.icons.view == &view);
        assert(desk.maskCount == 0 && dpiContext == &app && liveDibs == 8);
        for (int i = 0; i < 8; ++i) {
            auto& surf = screens.screen[i % 2].tile[i].surface;
            assert(surf.shown && !surf.stage && IsWindowVisible(surf.win));
            assert(surf.parent == host && GetAncestor(surf.win, 1) == host);
            assert(!topmost(surf.win) && desk.icons.aboveView(surf.win));
            assert(w(surf.win)->opaque == 112 * 112);
            assert(std::find(order.begin(), order.end(), w(surf.win)) == order.end());
        }
    };
    checkChildren(&actual);
    H original = first.win;
    const int initialUploads = uploads, initialCreates = creates, initialMoves = placements;
    H focus[] = {&shell, &task, nullptr, &app, &actual, &dragGap, &view, &secondary};
    nextCalls = 0;
    for (int i = 0; i < 1024; ++i) {
        shell.top = i % 3 == 0;
        actual.top = i % 5 == 0;
        dragGap.shown = i % 7 == 0;
        order = (i % 2) ? std::vector<Win*>{&task, &app, &dragGap, &actual, &shell, &secondary}
                        : std::vector<Win*>{&task, &shell, &dragGap, &actual, &secondary, &app};
        foreground = focus[(i / 2) % 8];
        tick(4010 + i, desk.desktopForeground(foreground));
        checkChildren(&actual);
        assert(first.win == original);
    }
    assert(uploads == initialUploads && creates == initialCreates && placements == initialMoves);
    assert(nextCalls == 0); // no top-level Z scan in the desktop subtree
    shell.top = actual.top = false;
    foreground = &actual;
    // Clicking the desktop may raise DefView above all children. Repair
    // only sibling order without resetting the animation or cached pixels.
    remove(&view);
    children.insert(children.begin(), &view);
    tick(5100, true);
    checkChildren(&actual);
    assert(placements == initialMoves + 8 && creates == initialCreates && uploads == initialUploads);
    // A one-frame shrink on monitor 2 must not force monitor 1 back into
    // the popup path while the taskbar has focus and an app is behind it.
    actual.rect.right = 1920;
    foreground = &task;
    tick(5101, false);
    assert(first.shown && first.win == original && !screens.screen[1].tile[1].surface.shown);
    actual.rect.right = 3840;
    tick(5102, false);
    checkChildren(&actual);
    assert(first.win == original);
    actual.shown = false;
    screens.suspend();
    actual.shown = true;
    assert(!IsWindowVisible(first.win) && !liveDibs);
    tick(5110, true);
    checkChildren(&actual);
    // Win11: the icon view moves under Progman; the old host is still
    // alive. Rebind each tile and dispose of every previous child.
    view.parent = &shell;
    tick(5120, true);
    assert(!IsWindow(original) && first.win != original && creates == initialCreates + 8);
    checkChildren(&shell);
    // Explorer can recycle a handle. Never hide/destroy the new owner.
    Win* recycled = w(first.win);
    recycled->pid = 8;
    recycled->cls = L"Foreign";
    tick(5130, true);
    assert(first.win != recycled && recycled->alive && recycled->shown);
    checkChildren(&shell);
    remove(recycled);
    recycled->alive = false;
    // Stop drawing when Explorer is gone, then recover without a restart.
    shell.alive = false;
    tick(5140, true);
    assert(!first.shown && !desk.anchor);
    shell.alive = true;
    shell.pid = view.pid = 9;
    for (auto child : children)
        if (child != &view) child->alive = false;
    children = {&view};
    tick(5150, true);
    checkChildren(&shell);
    assert(desk.shellPid == 9);
    screens.clear();
    shell.pid = view.pid = 1;
    Rect extended[] = {{-1920, -100, 0, 980}, {0, 0, 1920, 1080}};
    shell.rect = {-1920, -100, 1920, 1080};
    screens.configure(extended, 2);
    tiles[0].r = {-40, 120, 72, 232};
    tick(5160, true, 1);
    auto& right = screens.screen[1].tile[0].surface;
    assert(first.shown && right.shown && first.parent == &shell && right.parent == &shell);
    assert(w(first.win)->rect.left == 1880 && w(first.win)->rect.top == 220);
    assert(w(first.win)->opaque == 40 * 112 && w(right.win)->opaque == 72 * 112);
    assert(w(right.win)->rect.left == 1920 && w(right.win)->rect.right == 1992);
    int previousUploads = uploads;
    // Origin moved while screen-space pixels stayed identical.
    shell.rect.left -= 100;
    tick(5170, true, 1);
    assert(uploads == previousUploads && w(first.win)->rect.left == 1980);
    screens.clear();
    // A real shell can reject child creation. The next frame uses only
    // non-topmost popups and the native path retries when it is available.
    screens.configure(pair, 2);
    shell.rect = {0, 0, 3840, 1080};
    tiles[0].r = {100, 100, 212, 212};
    foreground = &shell;
    order = {&task, &shell, &secondary};
    failChild = true;
    tick(5200, true, 1);
    assert(dpiContext == &app && !first.shown && first.stage == 2 && desk.lastChildError == 123);
    tick(5201, true, 1);
    tick(5202, true, 1);
    failChild = false;
    tick(5216, true, 1);
    assert(first.shown && !first.parent && !desk.childMode && !topmost(first.win));
    assert(w(first.win)->opaque == 112 * 112 && desk.directlyAbove(first.win, &shell));
    tick(35202, true, 1);
    assert(first.shown && first.parent == &shell && w(first.win)->opaque == 112 * 112);
    screens.clear();
    // A live DefView can be transferred as a unit between shell windows.
    // When possible keep the same child inside that view through Win+D.
    screens.configure(pair, 2);
    order = {&task, &shell, &actual, &secondary};
    desk.reset();
    tick(35500, true, 1);
    assert(first.shown && first.parent == &shell);
    iconList.parent = &view; // logon can create the list after our first scan
    children.push_back(&iconList);
    tick(36000, true, 1);
    assert(first.shown && first.parent == &view && desk.icons.aboveView(first.win));
    original = first.win;
    view.parent = &actual;
    // No foreground event and the normal refresh interval has not elapsed.
    screens.present(desk, tiles, 1, nullptr, nullptr, 36010, true);
    foreground = &actual;
    assert(first.shown && first.win == original && desk.icons.root == &actual);
    iconList.shown = false;
    tick(36020, true, 1);
    assert(first.shown && first.win == original);
    // During a shell handoff the old view may still exist but be hidden.
    actual.shown = false;
    otherView.parent = &shell;
    children.push_back(&otherView);
    tick(36030, true, 1);
    assert(first.shown && first.parent == &shell && !IsWindow(original));
    screens.clear();
    children = {&view};
    otherView.parent = iconList.parent = nullptr;
    actual.shown = true;
    // A view belonging to some other process cannot authorize attachment.
    view.pid = 8;
    assert(!IconHost::find(&shell, 1).root);
    assert(liveDibs == 0 && children.size() == 1);
    puts("Explorer child surfaces: 1024 order/focus changes, 8 cats, 2 layouts, parent change, DPI,"
         " HWND reuse, hidden parent, split negative screens, guarded fallback and recovery passed.");
    for (auto p : allocated)
        delete p;
    printf("Sparse Win32 simulation: %d windows, %d uploads, %d placements. Shared-anchor dual/negative "
           "screens, cached move, partial occlusion, 4K allocation bound, split edge, shrink/release, "
           "suspend/resume and failure recovery passed.\n",
           creates, uploads, placements);
}
