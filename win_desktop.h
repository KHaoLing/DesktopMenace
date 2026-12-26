#pragma once
#include "winmini.h"
#include "desktop_layer.h"
#include "platform_surface.h"
#include "screen_compositor.h"
// Windows presentation backend. No SetParent, Explorer child HWNDs, or
// undocumented shell messages. Shell handles are read-only Z-order references.
namespace platform {
constexpr U NOACTIVATE = 0x10, NOSIZE = 1, NOMOVE = 2, NOZORDER = 4, NOOWNERZORDER = 0x200, SHOW = 0x40;
constexpr long long EX_TOPMOST = 8;
inline H notTopmost() {
    return (H)(LP)-2;
}
inline bool sameClass(H h, const W* target) {
    if (!h)
        return false;
    W name[64] = {};
    if (!GetClassNameW(h, name, 64))
        return false;
    int i = 0;
    while (name[i] && name[i] == target[i])
        i++;
    return name[i] == target[i];
}
inline bool catWindow(H h) {
    return sameClass(h, L"DM.Sprite");
}
inline unsigned cloak(H h) {
    D d = 0;
    return h && DwmGetWindowAttribute(h, 14, &d, sizeof(d)) >= 0 ? (unsigned)d : 0;
}
inline bool topmost(H h) {
    return h && (GetWindowLongPtrW(h, -20) & EX_TOPMOST) != 0;
}
struct Surface {
    H win, dc, bmp, old;
    u32* pixels;
    H reference;
    u64 nextCreate, nextRecover;
    u32 error;
    int stage, shown;
    unsigned cloaked;
    int presentedX, presentedY;
    bool uploaded;
    int width, height;
};
struct WinDesktop {
    static constexpr int MAX = 1024;
    deskLayer::Candidate candidates[MAX];
    H handles[MAX];
    int n = 0;
    H shell = nullptr;
    D shellPid = 0;
    u64 nextScan = 0;
    H prevForeground = nullptr;
    bool complete = false;
    H anchor = nullptr;
    deskLayer::Rect masks[MAX];
    H maskWindows[MAX];
    int maskCount = 0;
    bool maskComplete = false;
    bool desktop(H h) const {
        if (!h)
            return false;
        if (h == shell && IsWindow(h))
            return true;
        if (!sameClass(h, L"Progman") && !sameClass(h, L"WorkerW"))
            return false;
        D pid = 0;
        GetWindowThreadProcessId(h, &pid);
        return shellPid && pid == shellPid;
    }
    void refresh(u64 now, H foreground, bool force = false) {
        if (!force && now < nextScan && foreground == prevForeground)
            return;
        nextScan = now + 100;
        prevForeground = foreground;
        n = 0;
        complete = false;
        shell = GetShellWindow();
        if (!shell)
            shell = FindWindowW(L"Progman", nullptr);
        shellPid = 0;
        if (shell)
            GetWindowThreadProcessId(shell, &shellPid);
        // Bounded traversal: GetWindow(GW_HWNDNEXT) gives actual sibling order.
        // Abort on invalid/cyclic snapshots, then retry on next update.
        H h = GetTopWindow(nullptr);
        int visited = 0;
        for (; h && visited < MAX; visited++) {
            if (desktop(h)) {
                RECT r = {};
                if (GetWindowRect(h, &r) && r.right > r.left && r.bottom > r.top) {
                    handles[n] = h;
                    candidates[n++] = {{(int)r.left, (int)r.top, (int)r.right, (int)r.bottom},
                                       true,
                                       IsWindowVisible(h) != 0,
                                       topmost(h),
                                       cloak(h) != 0,
                                       IsIconic(h) != 0};
                }
            }
            H next = GetWindow(h, 2);
            if (next == h)
                return;
            h = next;
        }
        complete = h == nullptr;
    }
    bool desktopForeground(H fg) const {
        if (!fg)
            return false;
        return desktop(fg) || desktop(GetAncestor(fg, 2));
    }
    bool desktopAt(POINT p) const {
        H h = WindowFromPoint(p);
        return desktop(h) || desktop(GetAncestor(h, 2)) ||
               (catWindow(h) && desktopForeground(GetForegroundWindow()));
    }
    // Top-level Z-order is global; the anchor need not cover the target monitor.
    bool reliable(H h) const {
        return h && IsWindow(h) && desktop(h) && IsWindowVisible(h) && !topmost(h) && !IsIconic(h) &&
               !cloak(h);
    }
    H choose(const Frame&) const { return maskComplete && reliable(anchor) ? anchor : nullptr; }
    void prepareOcclusion() {
        anchor = nullptr;
        maskCount = 0;
        maskComplete = false;
        if (!complete)
            return;
        // Find the highest usable desktop root in the live global Z-order. Tiny
        // placeholder WorkerWs do not qualify. No per-monitor rectangle matching.
        H h = GetTopWindow(nullptr);
        int visited = 0;
        for (; h && visited < MAX; visited++) {
            if (!anchor && reliable(h)) {
                RECT r = {};
                if (GetWindowRect(h, &r) && r.right - r.left >= 112 && r.bottom - r.top >= 112)
                    anchor = h;
            } else if (anchor && !desktop(h) && !catWindow(h) && IsWindowVisible(h) && !IsIconic(h) &&
                       !cloak(h)) {
                RECT r = {};
                if (!GetWindowRect(h, &r)) {
                    return;
                }
                if (r.right > r.left && r.bottom > r.top) {
                    if (maskCount >= MAX)
                        return;
                    maskWindows[maskCount] = h;
                    masks[maskCount++] = {(int)r.left, (int)r.top, (int)r.right, (int)r.bottom};
                }
            }
            H next = GetWindow(h, 2);
            if (next == h)
                return;
            h = next;
        }
        maskComplete = !h && anchor != nullptr;
    }
    void reset() {
        nextScan = 0;
        prevForeground = nullptr;
        n = 0;
        complete = false;
        anchor = nullptr;
        maskCount = 0;
        maskComplete = false;
    }
    static void hide(Surface& s) {
        if (s.win && IsWindow(s.win) && IsWindowVisible(s.win))
            ShowWindow(s.win, 0);
        s.shown = 0;
    }
    static void closeWindow(Surface& s) {
        if (s.win && IsWindow(s.win))
            DestroyWindow(s.win);
        s.win = nullptr;
        s.reference = nullptr;
        s.shown = 0;
        s.uploaded = false;
        s.nextCreate = 0;
        s.nextRecover = 0;
        s.cloaked = 0;
    }
    static void destroy(Surface& s) {
        closeWindow(s);
        if (s.dc && s.old)
            SelectObject(s.dc, s.old);
        if (s.bmp)
            DeleteObject(s.bmp);
        if (s.dc)
            DeleteDC(s.dc);
        s.dc = s.bmp = s.old = nullptr;
        s.pixels = nullptr;
        s.width = s.height = 0;
    }
    static bool init(Surface& s, H screen, int w, int h, bool trim = false) {
        if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || (unsigned long long)w * h > 48000000ull)
            return false;
        if (s.dc && s.pixels && w <= s.width && h <= s.height &&
            (!trim || (s.width <= 2 * w && s.height <= 2 * h)))
            return true;
        // New allocation first; keep the HWND independent of the canvas lifetime.
        H dc = CreateCompatibleDC(screen);
        u32* pixels = nullptr;
        BMI bi = {40, w, -h, 1, 32, 0, 0, 0, 0, 0, 0, 0};
        H bmp = CreateDIBSection(screen, &bi, 0, (void**)&pixels, nullptr, 0);
        if (!dc || !bmp || !pixels) {
            if (bmp)
                DeleteObject(bmp);
            if (dc)
                DeleteDC(dc);
            return false;
        }
        H old = SelectObject(dc, bmp);
        if (!old || old == (H)(LP)-1) {
            DeleteObject(bmp);
            DeleteDC(dc);
            return false;
        }
        if (s.dc && s.old)
            SelectObject(s.dc, s.old);
        if (s.bmp)
            DeleteObject(s.bmp);
        if (s.dc)
            DeleteDC(s.dc);
        s.dc = dc;
        s.bmp = bmp;
        s.old = old;
        s.pixels = pixels;
        s.width = w;
        s.height = h;
        s.uploaded = false;
        return true;
    }
    bool ensure(Surface& s, H instance, const Frame& f, u64 now, bool active) {
        if (s.win && !IsWindow(s.win))
            closeWindow(s);
        if (s.win) {
            s.cloaked = cloak(s.win);
            if (s.cloaked) {
                // Do not forcibly uncloak another virtual desktop. Recreate our own
                // surface only after the current desktop actually gets foreground.
                if (active && now >= s.nextRecover) {
                    closeWindow(s);
                    s.nextRecover = now + 1500;
                } else {
                    hide(s);
                    s.stage = 6;
                    return false;
                }
            }
        }
        if (s.win)
            return true;
        if (now < s.nextCreate)
            return false;
        s.nextCreate = now + 300;
        // WS_POPUP, WS_EX_LAYERED | TRANSPARENT | TOOLWINDOW | NOACTIVATE.
        // No owner, no parent, no TOPMOST flag; screen-space coordinates.
        s.win = CreateWindowExW(0x80000 | 0x20 | 0x80 | 0x08000000, L"DM.Sprite", L"Desktop Menace Screen",
                                0x80000000u, f.x, f.y, f.w, f.h, nullptr, nullptr, instance, nullptr);
        if (!s.win) {
            s.stage = 2;
            s.error = GetLastError();
            return false;
        }
        s.shown = 0;
        s.uploaded = false;
        s.stage = 0;
        s.error = 0;
        s.cloaked = 0;
        s.nextRecover = now + 1500;
        return true;
    }
    // Find the live window immediately above the reference, skipping only our
    // own sprites. Never insert after a topmost window (which can promote us).
    // A foreground application must never be covered even if a shell surface
    // temporarily rises into an unusual Z-order during a desktop transition.
    static bool foregroundBelowReference(H fg, H reference, const Frame& f) {
        if (!fg || !reference || fg == reference || !IsWindowVisible(fg) || IsIconic(fg) || cloak(fg))
            return false;
        RECT r = {};
        if (!GetWindowRect(fg, &r) ||
            !deskLayer::overlaps({(int)r.left, (int)r.top, (int)r.right, (int)r.bottom},
                                 {f.x, f.y, f.x + f.w, f.y + f.h}))
            return false;
        H h = GetWindow(reference, 2);
        for (int i = 0; h && i < MAX; i++) {
            if (h == fg)
                return true;
            H next = GetWindow(h, 2);
            if (next == h)
                break;
            h = next;
        }
        return false;
    }
    // A foreground change or drag can race the snapshot; do not display an
    // unmasked foreground window while waiting for the next compositor tick.
    bool foregroundSafe(H ref, const Frame& f) const {
        H fg = GetForegroundWindow();
        if (!fg || desktop(fg) || catWindow(fg) || !foregroundBelowReference(fg, ref, f))
            return true;
        RECT r = {};
        if (!GetWindowRect(fg, &r))
            return false;
        auto q = compositor::intersect({(int)r.left, (int)r.top, (int)r.right, (int)r.bottom},
                                       {f.x, f.y, f.x + f.w, f.y + f.h});
        for (int i = 0; i < maskCount; i++)
            if (maskWindows[i] == fg) {
                auto m = masks[i];
                if (m.l <= q.l && m.t <= q.t && m.r >= q.r && m.b >= q.b)
                    return true;
            }
        return false;
    }
    static H preceding(H reference) {
        H h = GetWindow(reference, 3);
        for (int i = 0; h && catWindow(h) && i < 128; i++)
            h = GetWindow(h, 3);
        return h;
    }
    static bool directlyAbove(H cat, H reference) {
        H h = GetWindow(cat, 2);
        for (int i = 0; h && catWindow(h) && i < 128; i++)
            h = GetWindow(h, 2);
        return h == reference && !topmost(cat);
    }
    bool present(Surface& s, const Frame& f, H screen, u64 now, bool active) {
        H ref = choose(f);
        s.reference = ref;
        if (!deskLayer::canPresent(false, ref != nullptr, s.win && IsWindow(s.win))) {
            hide(s);
            s.stage = 1;
            s.error = 0;
            return false;
        }
        // Below-anchor windows are masked by the shared compositor.
        if (!foregroundSafe(ref, f)) {
            hide(s);
            s.stage = 8;
            s.error = 0;
            return false;
        }
        // Show Desktop may minimize an ordinary top-level window. Restore without
        // activation only once the desktop is active; no forced restore over apps.
        if (IsIconic(s.win)) {
            if (!active) {
                hide(s);
                s.stage = 7;
                return false;
            }
            ShowWindow(s.win, 4);
            s.shown = 0;
        }
        if (s.cloaked) {
            hide(s);
            s.stage = 6;
            return false;
        }
        bool shown = s.shown && IsWindowVisible(s.win);
        bool move = !shown || f.x != s.presentedX || f.y != s.presentedY;
        if (f.pixelsChanged || !s.uploaded) {
            POINT dst = {f.x, f.y}, src = {0, 0};
            SIZE size = {f.w, f.h};
            BLEND b = {0, 0, 255, 1};
            if (!UpdateLayeredWindow(s.win, screen, &dst, &size, s.dc, &src, 0, &b, 2)) {
                s.stage = 4;
                s.error = GetLastError();
                s.uploaded = false;
                hide(s);
                return false;
            }
            s.uploaded = true;
            move = false;
        }
        // Even if the bitmap and position did not change, recheck native Z order.
        // Apps above the desktop reference stay above the cats; no region estimates.
        if (topmost(s.win)) {
            hide(s);
            if (!SetWindowPos(s.win, notTopmost(), 0, 0, 0, 0,
                              NOACTIVATE | NOOWNERZORDER | NOMOVE | NOSIZE)) {
                s.stage = 3;
                s.error = GetLastError();
                return false;
            }
            shown = false;
        }
        bool order = directlyAbove(s.win, ref);
        if (!order || !shown || move) {
            H prev = preceding(ref);
            H after = (!prev || topmost(prev)) ? (topmost(s.win) ? notTopmost() : nullptr) : prev;
            U flags = NOACTIVATE | NOOWNERZORDER | NOSIZE;
            if (order)
                flags |= NOZORDER;
            if (!shown)
                flags |= SHOW;
            if (!SetWindowPos(s.win, after, f.x, f.y, 0, 0, flags)) {
                s.stage = 3;
                s.error = GetLastError();
                hide(s);
                return false;
            }
        }
        // Fail closed if the shell reordered during the operation or placed us in
        // a different band. Never keep an unexpected global overlay on screen.
        if (!reliable(ref) || !directlyAbove(s.win, ref) || !IsWindowVisible(s.win)) {
            hide(s);
            s.stage = 5;
            s.error = 0;
            nextScan = 0;
            return false;
        }
        if (!foregroundSafe(ref, f)) {
            hide(s);
            s.stage = 8;
            s.error = 0;
            return false;
        }
        s.shown = 1;
        s.stage = 0;
        s.error = 0;
        s.presentedX = f.x;
        s.presentedY = f.y;
        return true;
    }
};
} // namespace platform
