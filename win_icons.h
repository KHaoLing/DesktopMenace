#pragma once
#include "winmini.h"

namespace platform {
// All PIDLs are owned by exactly one snapshot, in-flight request or undo entry.
// Explorer can acknowledge SelectAndPositionItems before positions are visible.
struct DesktopIcons {
    static constexpr int MaxItems = 512, MaxUndo = 64;
    static constexpr u64 CheckMs = 100, TimeoutMs = 1500;
    static constexpr U PositionOnly = 0x80u | 0x80000000u; // SVSI_POSITIONITEM | SVSI_NOSTATECHANGE

    struct Item {
        void* pidl;
        POINT pos, screen;
    };
    struct Move {
        void* pidl;
        POINT before, after;
        bool submitted = false;
    };

    H folder = nullptr, viewWindow = nullptr;
    Item items[MaxItems] = {};
    int count = 0;
    POINT spacing = {};
    Move history[MaxUndo] = {}, pending = {};
    int saved = 0, restored = 0;
    bool restoring = false, verifying = false;
    u64 sentAt = 0, nextCheck = 0;

    bool busy() const { return pending.pidl || restoring; }
    static int absI(int v) { return v < 0 ? -v : v; }
    static int distance(POINT a, POINT b) {
        int dx = absI(a.x - b.x), dy = absI(a.y - b.y);
        return dx < dy ? dy + dx / 2 : dx + dy / 2;
    }
    static bool same(POINT a, POINT b) { return absI(a.x - b.x) <= 2 && absI(a.y - b.y) <= 2; }
    static constexpr GUID
        CLS_ShellWindows = {0x9BA05972, 0xF6A8, 0x11CF, {0xA4, 0x42, 0x00, 0xA0, 0xC9, 0x0A, 0x8F, 0x39}},
        IID_ShellWindows = {0x85CB6900, 0x4D95, 0x11CF, {0x96, 0x0C, 0x00, 0x80, 0xC7, 0xF4, 0xEE, 0x85}},
        IID_ServiceProvider = {0x6d5140c1,
                               0x7436,
                               0x11ce,
                               {0x80, 0x34, 0x00, 0xaa, 0x00, 0x60, 0x09, 0xfa}},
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
    static bool ok(HR h) { return h >= 0; }
    void freeIcons() {
        for (int i = 0; i < count; i++)
            CoTaskMemFree(items[i].pidl);
        count = 0;
    }
    bool connectFolder() {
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
    bool refresh() {
        freeIcons();
        if (!connectFolder())
            return false;
        I n = 0;
        if (call<HR>(folder, 7, 2, &n) != 0 || n < 0) {
            release(folder);
            folder = nullptr;
            return false;
        }
        POINT p = {};
        if (ok(call<HR>(folder, 12, &p)) && p.x >= 24 && p.y >= 24)
            spacing = p;
        else
            spacing = {76, 80};
        for (int i = 0; i < n && count < MaxItems; i++) {
            void* id = nullptr;
            if (ok(call<HR>(folder, 6, i, &id)) && id) {
                POINT pos;
                if (position(id, pos)) {
                    POINT sc = pos;
                    ClientToScreen(viewWindow, &sc);
                    sc.x += spacing.x / 2;
                    sc.y += spacing.y / 2;
                    items[count++] = {id, pos, sc};
                } else
                    CoTaskMemFree(id);
            }
        }
        // Partial snapshots are fine for looking at icons, never for changing them.
        return count == n;
    }

    bool position(void* id, POINT& result) const {
        return call<HR>(folder, 11, id, &result) == 0; // IFolderView::GetItemPosition
    }
    bool manualLayout() const {
        // GetAutoArrange returns S_FALSE only when auto-arrange is disabled.
        return call<HR>(folder, 14) == 1;
    }
    bool overlaps(POINT a, POINT b) const {
        return absI(a.x - b.x) < spacing.x * 3 / 4 && absI(a.y - b.y) < spacing.y * 3 / 4;
    }
    bool freeSpot(POINT target, int ignore = -1) const {
        for (int j = 0; j < count; ++j)
            if (j != ignore && overlaps(target, items[j].pos))
                return false;
        return true;
    }
    bool reserved(POINT target) const {
        for (int i = 0; i < saved; ++i)
            if (overlaps(target, history[i].before))
                return true;
        return false;
    }
    bool destination(int best, int facing, POINT& target) {
        auto& item = items[best];
        RECT rc = {};
        if (!GetClientRect(viewWindow, &rc))
            return false;
        int dx[8] = {facing, -facing, 0, 0, facing, -facing, facing, -facing},
            dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        for (int j = 0; j < 8; j++) {
            POINT q = {item.pos.x + dx[j] * spacing.x, item.pos.y + dy[j] * spacing.y};
            if (q.x >= rc.left && q.y >= rc.top && q.x + spacing.x / 2 < rc.right &&
                q.y + spacing.y / 2 < rc.bottom && freeSpot(q, best) && !reserved(q)) {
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
    bool move(POINT screen, int facing, u64 now) {
        if (busy() || saved >= MaxUndo || !refresh() || !manualLayout())
            return false;
        int best = -1, bd = 36;
        for (int i = 0; i < count; i++) {
            int d = distance(screen, items[i].screen);
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
        if (best < 0) {
            return false;
        }
        auto& item = items[best];
        POINT old = item.pos, target = {};
        if (!destination(best, facing, target)) {
            return false;
        }
        void* ids[1] = {item.pidl};
        if (!ok(call<HR>(folder, 16, 1u, ids, &target, PositionOnly))) {
            return false;
        }
        pending = {item.pidl, old, target};
        item.pidl = nullptr;
        sentAt = now;
        nextCheck = now + CheckMs;
        return true;
    }

    void remember(POINT actual) {
        // A second move of the same item should undo back to its original
        // location, unless the user moved it in between.
        for (int i = 0; i < saved; ++i) {
            auto& prev = history[i];
            if (!ILIsEqual(prev.pidl, pending.pidl))
                continue;
            if (same(prev.after, pending.before))
                pending.before = prev.before;
            CoTaskMemFree(prev.pidl);
            history[i] = history[--saved];
            break;
        }
        pending.after = actual;
        history[saved++] = pending;
        pending = {};
    }

    void compact() {
        int n = 0;
        for (int i = 0; i < saved; ++i)
            if (history[i].pidl)
                history[n++] = history[i];
        saved = n;
    }

    void requestRestore() {
        if (restoring)
            return;
        restored = 0;
        restoring = true;
        nextCheck = 0;
    }

    void submitRestore(u64 now) {
        if (!saved || !refresh() || !manualLayout()) {
            restoring = false;
            return;
        }
        // One complete snapshot, one batch. Reserve destinations even if
        // Explorer hasn't applied any of the position changes yet.
        void* ids[MaxUndo];
        POINT targets[MaxUndo];
        U n = 0;
        for (int i = saved - 1; i >= 0; --i) {
            auto& m = history[i];
            POINT current = {};
            if (!position(m.pidl, current))
                continue;
            if (!same(current, m.after)) {
                // Already back, or moved independently. Never fight a user edit.
                CoTaskMemFree(m.pidl);
                m.pidl = nullptr;
                continue;
            }
            if (!freeSpot(m.before))
                continue;
            bool taken = false;
            for (U j = 0; j < n; ++j)
                if (overlaps(m.before, targets[j]))
                    taken = true;
            if (taken)
                continue;
            ids[n] = m.pidl;
            targets[n++] = m.before;
            m.submitted = true;
        }
        compact();
        if (!n || !ok(call<HR>(folder, 16, n, ids, targets, PositionOnly))) {
            for (int i = 0; i < saved; ++i)
                history[i].submitted = false;
            restoring = false;
            return;
        }
        verifying = true;
        sentAt = now;
        nextCheck = now + CheckMs;
    }

    void verifyRestore(u64 now, bool expire) {
        bool connected = connectFolder(), waiting = false;
        for (int i = 0; i < saved; ++i) {
            auto& m = history[i];
            if (!m.submitted)
                continue;
            POINT current = {};
            if (connected && position(m.pidl, current) && same(current, m.before)) {
                ++restored;
                CoTaskMemFree(m.pidl);
                m.pidl = nullptr;
            } else if (expire || now - sentAt >= TimeoutMs) {
                m.submitted = false; // keep unconfirmed entries for a later manual retry
            } else {
                waiting = true;
            }
        }
        compact();
        restoring = verifying = waiting;
    }

    // Called from the UI timer. A restore requested during a pending move
    // waits for that move first. Return true only for a confirmed cat move.
    bool poll(u64 now, bool expire = false) {
        if (!busy() || (!expire && now < nextCheck))
            return false;
        nextCheck = now + CheckMs;
        bool moved = false;
        if (pending.pidl) {
            POINT pos = {};
            if (connectFolder() && position(pending.pidl, pos) && !same(pos, pending.before) &&
                distance(pos, pending.after) < spacing.x / 2) {
                remember(pos);
                moved = true;
            } else if (expire || now - sentAt >= TimeoutMs) {
                CoTaskMemFree(pending.pidl);
                pending = {};
            } else {
                return false;
            }
        }
        if (restoring) {
            if (!verifying)
                submitRestore(now);
            else
                verifyRestore(now, expire);
        }
        return moved;
    }

    void close() {
        freeIcons();
        if (pending.pidl)
            CoTaskMemFree(pending.pidl);
        for (int i = 0; i < saved; ++i)
            CoTaskMemFree(history[i].pidl);
        saved = 0;
        pending = {};
        restoring = verifying = false;
        release(folder);
        folder = viewWindow = nullptr;
    }
};
} // namespace platform
