#pragma once
#include "win_icon_host.h"
#include "desktop_layer.h"
#include "platform_surface.h"
#include "screen_compositor.h"
#include "zorder_policy.h"
// Windows presentation backend. No SetParent or undocumented shell messages.
// The primary path draws in Explorer's desktop subtree. Independent popups
// are reserved for hosts without a usable layered-child implementation.
namespace platform {
constexpr U NOACTIVATE = 0x10, NOSIZE = 1, NOMOVE = 2, NOZORDER = 4, NOOWNERZORDER = 0x200, SHOW = 0x40;
constexpr long long EX_TOPMOST = 8;
inline H notTopmost() {
    return (H)(LP)-2;
}
inline bool catWindow(H h) {
    return sameClass(h, L"DM.Sprite");
}
inline bool topmost(H h) {
    return h && (GetWindowLongPtrW(h, -20) & EX_TOPMOST) != 0;
}
struct Surface {
    H win, dc, bmp, old;
    u32* pixels;
    H reference, parent;
    u64 nextCreate, nextRecover;
    u32 error;
    int stage, shown, positionOp, childFailures;
    unsigned cloaked;
    int presentedX, presentedY;
    bool uploaded;
    int width, height;
};
struct WinDesktop {
    // Hidden HWNDs do not cost a mask. An unstable/cyclic Z-order must
    // still terminate, even if no visible windows are encountered.
    static constexpr int MaxVisits = 16384;
    static constexpr int MaxMasks = 1024;
    H shell = nullptr;
    D shellPid = 0;
    u64 nextScan = 0;
    H prevForeground = nullptr;
    H anchor = nullptr;
    IconHost icons;
    bool childMode = false;
    POINT clientOrigin = {};
    RECT clientBounds = {};
    H failedView = nullptr;
    u64 retryChildAt = 0;
    int lastChildStage = 0;
    u32 lastChildError = 0;
    deskLayer::Rect masks[MaxMasks];
    H maskWindows[MaxMasks];
    int maskCount = 0;
    bool maskComplete = false;
    // Preserve last failure across tray focus changes and successful frames.
    int lastStage = 0, lastMaskCount = 0, lastPositionOp = 0;
    u32 lastError = 0;
    u64 lastFailureAt = 0;
    W lastAnchor[64] = {}, lastBlocker[64] = {};
    H zBlocker = nullptr;
    H positionAfter = nullptr;
    W lastPositionAfter[64] = {};
    void recordFailure(Surface& s, u64 now) {
        if (!s.stage) return;
        // A transient resize / reparent must not disable the desktop path
        // on other displays. Only repeated failures on one tile in a stable
        // desktop can trigger compatibility mode. Retry on a new view.
        if (childMode && (s.stage == 2 || s.stage == 3 || s.stage == 4 || s.stage == 10) &&
            icons.matches(shell, shellPid) && icons.visible()) {
            lastChildStage = s.stage;
            lastChildError = s.error;
            if (++s.childFailures >= 3) {
                failedView = icons.view;
                retryChildAt = now + 30000;
                s.childFailures = 0;
            }
        } else {
            s.childFailures = 0;
        }
        lastStage = s.stage;
        lastError = s.error;
        lastMaskCount = maskCount;
        lastPositionOp = s.stage == 3 ? s.positionOp : 0;
        lastPositionAfter[0] = 0;
        if (lastPositionOp == 2 && positionAfter)
            GetClassNameW(positionAfter, lastPositionAfter, 64);
        lastFailureAt = now;
        lastAnchor[0] = lastBlocker[0] = 0;
        if (anchor) GetClassNameW(anchor, lastAnchor, 64);
        if (s.stage == 5 && zBlocker) GetClassNameW(zBlocker, lastBlocker, 64);
    }
    bool desktop(H h) const {
        if (!h)
            return false;
        return (h == shell || sameClass(h, L"Progman") || sameClass(h, L"WorkerW")) &&
               belongsTo(h, shellPid);
    }
    void refresh(u64 now, H foreground, bool force = false) {
        if (!force && now < nextScan && foreground == prevForeground)
            return;
        nextScan = now + 100;
        prevForeground = foreground;
        maskComplete = false;
        shell = GetShellWindow();
        shellPid = 0;
        if (shell)
            GetWindowThreadProcessId(shell, &shellPid);
        // At logon the view can precede its list, especially with startup
        // enabled. Upgrade a provisional root as soon as that list exists.
        if (!icons.list || !icons.matches(shell, shellPid) || !icons.visible())
            icons = IconHost::find(shell, shellPid);
        if (failedView != icons.view) {
            failedView = nullptr;
            retryChildAt = 0;
        }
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
    H choose(const Frame&) const {
        if (!maskComplete)
            return nullptr;
        if (childMode)
            return anchor;
        return reliable(anchor) ? anchor : nullptr;
    }
    void prepareOcclusion(u64 now = 0, bool active = false) {
        childMode = false;
        anchor = nullptr;
        maskCount = 0;
        maskComplete = false;
        if (!shell || !belongsTo(shell, shellPid))
            return;
        // A DefView handoff can precede the foreground notification.
        // Re-resolve its root now so the same child can remain on-screen.
        if (icons.root && !icons.matches(shell, shellPid))
            refresh(now, prevForeground, true);
        if (!shell || !shellPid)
            return;
        if (icons.root) {
            if (!icons.visible())
                return;
            if (now >= retryChildAt) {
                // Win+D can lift the whole desktop above unminimizable windows.
                // The shell owns clipping here. Never include a top-level app
                // in the child's alpha mask, regardless of current focus.
                clientOrigin = {};
                if (!GetClientRect(icons.parent(), &clientBounds) ||
                    !ScreenToClient(icons.parent(), &clientOrigin)) {
                    nextScan = 0;
                    return;
                }
                childMode = true;
                anchor = icons.root;
                maskComplete = true;
                return;
            }
        }
        // Compatibility path for desktops that cannot host child surfaces.
        // Progman and the icon-host WorkerW are both trusted desktop roots.
        // Select the first (highest in actual Z order) among these roots, not
        // whichever has the icon view. Show Desktop can swap their ordering.
        // A shell-owned auxiliary WorkerW is only a fallback. When a trusted
        // root replaces that fallback, discard masks from above the new root.
        int rank = 0;
        bool masksValid = true;
        H h = GetTopWindow(nullptr);
        int visited = 0;
        for (; h && visited < MaxVisits; visited++) {
            const bool visible = IsWindowVisible(h) != 0;
            if (visible && reliable(h)) {
                RECT r = {};
                if (GetWindowRect(h, &r) && r.right - r.left >= 112 && r.bottom - r.top >= 112) {
                    const bool trusted = h == shell || sameClass(h, L"Progman") ||
                                         FindWindowExW(h, nullptr, L"SHELLDLL_DefView", nullptr);
                    int candidate = trusted ? 2 : 1;
                    if (candidate > rank) {
                        anchor = h;
                        rank = candidate;
                        maskCount = 0;
                        masksValid = true;
                    }
                }
            } else if (visible && anchor && masksValid && !IsIconic(h) && !desktop(h) &&
                       !catWindow(h) && !cloak(h)) {
                RECT r = {};
                if (!GetWindowRect(h, &r)) {
                    masksValid = false;
                } else if (r.right > r.left && r.bottom > r.top) {
                    if (maskCount >= MaxMasks) {
                        masksValid = false;
                    } else {
                        maskWindows[maskCount] = h;
                        masks[maskCount++] = {(int)r.left, (int)r.top, (int)r.right, (int)r.bottom};
                    }
                }
            }
            H next = GetWindow(h, 2);
            if (next == h || (!next && !IsWindow(h)))
                return;
            h = next;
        }
        // A raised foreground desktop can have WS_VISIBLE applications
        // behind it. Keep the foreground race checks in present().
        if (!h && rank == 2 && active && desktopForeground(GetForegroundWindow())) {
            maskCount = 0;
            masksValid = true;
        }
        maskComplete = !h && anchor != nullptr && masksValid;
    }
    void reset() {
        nextScan = 0;
        prevForeground = nullptr;
        shell = nullptr;
        shellPid = 0;
        icons = {};
        childMode = false;
        failedView = nullptr;
        retryChildAt = 0;
        anchor = nullptr;
        maskCount = 0;
        maskComplete = false;
    }
    static bool owned(H h) {
        // A destroyed Explorer child can leave a handle that is later reused.
        return h && IsWindow(h) && belongsTo(h, GetCurrentProcessId()) && catWindow(h);
    }
    static void hide(Surface& s) {
        // IsWindowVisible also checks the ancestors. A hidden desktop can
        // still contain a WS_VISIBLE child that would reappear after pause.
        if (owned(s.win) && (s.shown || (GetWindowLongPtrW(s.win, -16) & 0x10000000))) {
            ShowWindow(s.win, 0);
            if (GetWindowLongPtrW(s.win, -16) & 0x10000000)
                closeWindow(s);
        }
        s.shown = 0;
    }
    static void closeWindow(Surface& s) {
        if (owned(s.win))
            DestroyWindow(s.win);
        s.win = nullptr;
        s.reference = s.parent = nullptr;
        s.childFailures = 0;
        s.shown = 0;
        s.uploaded = false;
        s.nextCreate = 0;
        s.nextRecover = 0;
        s.cloaked = 0;
    }
    static void releaseCanvas(Surface& s) {
        if (s.dc && s.old)
            SelectObject(s.dc, s.old);
        if (s.bmp)
            DeleteObject(s.bmp);
        if (s.dc)
            DeleteDC(s.dc);
        s.dc = s.bmp = s.old = nullptr;
        s.pixels = nullptr;
        s.width = s.height = 0;
        s.uploaded = false;
    }
    static void destroy(Surface& s) {
        closeWindow(s);
        releaseCanvas(s);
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
        H parent = childMode ? icons.parent() : nullptr;
        if (s.win && (!owned(s.win) || s.parent != parent ||
                      (parent && GetAncestor(s.win, 1) != parent)))
            closeWindow(s);
        s.reference = anchor;
        if (childMode) {
            if (!s.win) {
                if (!icons.matches(shell, shellPid)) {
                    nextScan = 0;
                    s.stage = 1;
                    s.error = 0;
                    return false;
                }
                s.win = icons.create(instance, f.w, f.h, s.error);
                if (!s.win) {
                    s.stage = 2;
                    return false;
                }
                s.parent = parent;
                s.shown = 0;
                s.uploaded = false;
            }
            return true;
        }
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
    // A foreground application must never be covered even if a shell surface
    // temporarily rises into an unusual Z-order during a desktop transition.
    // A foreground change or drag can race the snapshot. If it overlaps
    // the tile and lies below the reference, the mask must still cover it.
    bool foregroundSafe(H ref, const Frame& f) const {
        H fg = GetForegroundWindow();
        if (!fg || desktop(fg) || catWindow(fg) || !IsWindowVisible(fg) || IsIconic(fg) || cloak(fg))
            return true;
        RECT r = {};
        if (!GetWindowRect(fg, &r))
            return false;
        auto q = compositor::intersect({(int)r.left, (int)r.top, (int)r.right, (int)r.bottom},
                                       {f.x, f.y, f.x + f.w, f.y + f.h});
        if (!compositor::valid(q))
            return true;
        H h = GetWindow(ref, 2);
        for (int i = 0; h && h != fg && i < MaxVisits; ++i) {
            H next = GetWindow(h, 2);
            if (next == h || (!next && !IsWindow(h)))
                return false;
            h = next;
        }
        if (!h)
            return true;
        if (h != fg)
            return false; // incomplete traversal
        for (int i = 0; i < maskCount; i++)
            if (maskWindows[i] == fg) {
                auto m = masks[i];
                if (m.l <= q.l && m.t <= q.t && m.r >= q.r && m.b >= q.b)
                    return true;
            }
        return false;
    }
    // Only skip proven nonvisual windows, not all shell or layered windows.
    static zorder::Kind visualKind(H h) {
        if (!IsWindow(h)) return zorder::Unknown;
        if (catWindow(h) || !IsWindowVisible(h) || IsIconic(h) || cloak(h))
            return zorder::Skip;
        RECT r = {};
        if (!GetWindowRect(h, &r)) return zorder::Unknown;
        return r.right <= r.left || r.bottom <= r.top ? zorder::Skip : zorder::Barrier;
    }
    static zorder::Result<H> preceding(H reference) {
        return zorder::insertion(reference, MaxVisits, [](H h) { return GetWindow(h, 3); },
                                 visualKind, topmost);
    }
    static bool directlyAbove(H cat, H reference, H* blocker = nullptr) {
        auto r = zorder::above(cat, reference, MaxVisits, [](H h) { return GetWindow(h, 2); },
                               visualKind, topmost);
        if (blocker) *blocker = r.window;
        return r.ok;
    }
    static bool upload(Surface& s, const Frame& f, H screen, const POINT* dst) {
        if (!f.pixelsChanged && s.uploaded)
            return true;
        POINT src = {0, 0};
        SIZE size = {f.w, f.h};
        BLEND blend = {0, 0, 255, 1};
        if (!UpdateLayeredWindow(s.win, screen, dst, &size, s.dc, &src, 0, &blend, 2)) {
            s.stage = 4;
            s.error = GetLastError();
            s.uploaded = false;
            hide(s);
            return false;
        }
        s.uploaded = true;
        return true;
    }
    bool presentChild(Surface& s, const Frame& f, H screen) {
        auto attached = [&] {
            return owned(s.win) && s.parent == icons.parent() && GetAncestor(s.win, 1) == s.parent;
        };
        auto invalid = [&] {
            hide(s);
            s.stage = 10;
            s.error = 0;
            nextScan = 0;
            return false;
        };
        POINT origin = {f.x + clientOrigin.x, f.y + clientOrigin.y};
        if (!attached() || origin.x < clientBounds.left || origin.y < clientBounds.top ||
            origin.x + f.w > clientBounds.right || origin.y + f.h > clientBounds.bottom)
            return invalid();
        // ULW's destination is screen-relative. Move only via SetWindowPos
        // in parent client coordinates, including on negative-origin monitors.
        if (!upload(s, f, screen, nullptr))
            return false;
        bool show = !s.shown || !IsWindowVisible(s.win);
        bool move = show || origin.x != s.presentedX || origin.y != s.presentedY;
        bool raise = !icons.aboveView(s.win);
        if (show || move || raise) {
            U flags = NOACTIVATE | NOOWNERZORDER | NOSIZE;
            if (!raise) flags |= NOZORDER;
            if (!move) flags |= NOMOVE;
            if (show) flags |= SHOW;
            s.positionOp = 5;
            // HWND_TOP affects siblings only. Never raise or alter Explorer.
            if (!SetWindowPos(s.win, nullptr, origin.x, origin.y, 0, 0, flags)) {
                s.stage = 3;
                s.error = GetLastError();
                hide(s);
                return false;
            }
            if (!attached() || !IsWindowVisible(s.win) || (raise && !icons.aboveView(s.win)))
                return invalid();
        }
        s.childFailures = 0;
        s.presentedX = origin.x;
        s.presentedY = origin.y;
        s.shown = 1;
        s.stage = 0;
        s.error = 0;
        return true;
    }
    bool present(Surface& s, const Frame& f, H screen, bool active) {
        H ref = choose(f);
        zBlocker = nullptr;
        positionAfter = nullptr;
        s.positionOp = 0;
        s.reference = ref;
        if (!deskLayer::canPresent(false, ref != nullptr, s.win && IsWindow(s.win))) {
            hide(s);
            s.stage = 1;
            s.error = 0;
            return false;
        }
        if (childMode)
            return presentChild(s, f, screen);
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
            POINT dst = {f.x, f.y};
            if (!upload(s, f, screen, &dst))
                return false;
            move = false;
        }
        // Even if the bitmap and position did not change, recheck native Z order.
        // Apps above the desktop reference stay above the cats; no region estimates.
        if (topmost(s.win)) {
            hide(s);
            s.positionOp = 1; // remove topmost
            if (!SetWindowPos(s.win, notTopmost(), 0, 0, 0, 0,
                              NOACTIVATE | NOOWNERZORDER | NOMOVE | NOSIZE)) {
                s.stage = 3;
                s.error = GetLastError();
                return false;
            }
            shown = false;
        }
        bool order = directlyAbove(s.win, ref, &zBlocker);
        if (!order || !shown || move) {
            // Reposition an unsafe sprite while hidden and verify before showing.
            if (!order && shown) {
                hide(s);
                if (IsWindowVisible(s.win)) {
                    closeWindow(s);
                    s.stage = 5;
                    return false;
                }
                shown = false;
            }
            H after = nullptr;
            if (!order) {
                auto prev = preceding(ref);
                if (!prev.ok) {
                    zBlocker = prev.window;
                    hide(s);
                    s.stage = 5;
                    s.error = 0;
                    return false;
                }
                after = prev.window;
            }
            U flags = NOACTIVATE | NOOWNERZORDER | NOSIZE;
            if (order)
                flags |= NOZORDER;
            s.positionOp = order ? 3 : 2; // move only / insert in Z order
            positionAfter = after;
            if (!SetWindowPos(s.win, after, f.x, f.y, 0, 0, flags)) {
                s.stage = 3;
                s.error = GetLastError();
                hide(s);
                return false;
            }
        }
        // Fail closed if the shell reordered during the operation or placed us in
        // a different band. Never keep an unexpected global overlay on screen.
        if (!reliable(ref) || !directlyAbove(s.win, ref, &zBlocker)) {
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
        if (!shown) {
            s.positionOp = 4; // show without changing Z order
            if (!SetWindowPos(s.win, nullptr, 0, 0, 0, 0,
                              NOACTIVATE | NOOWNERZORDER | NOSIZE | NOMOVE | NOZORDER | SHOW)) {
                s.stage = 3;
                s.error = GetLastError();
                hide(s);
                return false;
            }
        }
        if (!IsWindowVisible(s.win) || !reliable(ref) || !directlyAbove(s.win, ref, &zBlocker)) {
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
