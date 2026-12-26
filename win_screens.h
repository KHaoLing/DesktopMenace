#pragma once
// Sparse monitor-clipped surfaces. Simulation and Z-order policy stay shared.
// At most one fragment of each cat per monitor; only occupied fragments have a DIB.
namespace platform {
struct TileSurface {
    Surface surface;
    compositor::Rect box;
    unsigned signature;
    bool cached;
    u64 unusedSince;
};
struct MonitorSurface {
    compositor::Rect monitor;
    TileSurface tile[8];
};
struct ScreenPresenter {
    static constexpr int MAX = 16;
    MonitorSurface screen[MAX];
    int n = 0;
    void clear() {
        for (int i = 0; i < MAX; i++) {
            for (auto& t : screen[i].tile)
                WinDesktop::destroy(t.surface);
            screen[i] = {};
        }
        n = 0;
    }
    // Retain only hidden HWNDs across pause/fullscreen. Rebuild the DIB
    // and validate the desktop reference and Z-order again before showing.
    void suspend() {
        for (int i = 0; i < n; ++i)
            for (auto& t : screen[i].tile) {
                auto& s = t.surface;
                if (!s.dc && !s.shown)
                    continue;
                WinDesktop::hide(s);
                if (s.win && IsWindowVisible(s.win))
                    WinDesktop::closeWindow(s);
                WinDesktop::releaseCanvas(s);
                t.cached = false;
            }
    }
    void configure(const compositor::Rect* r, int count) {
        if (count > MAX)
            count = MAX;
        bool same = n == count;
        for (int i = 0; i < count && same; i++)
            same = compositor::equal(screen[i].monitor, r[i]);
        if (same)
            return;
        clear();
        n = count;
        for (int i = 0; i < n; i++)
            screen[i].monitor = r[i];
    }
    void present(WinDesktop& desk, const compositor::Tile* tiles, int count, H instance, H dc, u64 now,
                 bool active) {
        desk.prepareOcclusion(now, active);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < 8; j++) {
                auto& m = screen[i];
                auto& t = m.tile[j];
                auto& s = t.surface;
                const compositor::Tile* tile = nullptr;
                for (int k = 0; k < count; k++)
                    if (tiles[k].index == j) {
                        tile = tiles + k;
                        break;
                    }
                auto b = tile ? compositor::intersect(m.monitor, tile->r) : compositor::Rect{};
                if (!compositor::valid(b)) {
                    WinDesktop::hide(s);
                    t.cached = false;
                    if (!s.win && !s.dc)
                        continue;
                    if (!t.unusedSince)
                        t.unusedSince = now ? now : 1;
                    if (now >= t.unusedSince && now - t.unusedSince >= 1000) {
                        WinDesktop::destroy(s);
                        t = {};
                    }
                    continue;
                }
                t.unusedSince = 0;
                Frame f = {b.l, b.t, b.r - b.l, b.b - b.t, false};
                if (!desk.choose(f)) {
                    WinDesktop::hide(s);
                    s.stage = 1;
                    s.error = 0;
                    desk.recordFailure(s, now);
                    continue;
                }
                if (!desk.ensure(s, instance, f, now, active)) {
                    desk.recordFailure(s, now);
                    continue;
                }
                // Relative occlusion signature lets pure motion reuse its bitmap; a moved
                // fragment crossing a screen edge or mask still needs a fresh upload.
                unsigned sig = compositor::fragmentSignature(b, *tile, desk.masks, desk.maskCount);
                bool changed = !t.cached || sig != t.signature || !s.uploaded;
                int w = (f.w + 15) & ~15, h = (f.h + 15) & ~15;
                if (changed) {
                    if (!WinDesktop::init(s, dc, w, h, true)) {
                        WinDesktop::hide(s);
                        s.stage = 9;
                        s.error = GetLastError();
                        t.cached = false;
                        desk.recordFailure(s, now);
                        continue;
                    }
                    compositor::compose(s.pixels, s.width, b, tile, 1, desk.masks, desk.maskCount);
                    f.pixelsChanged = true;
                }
                t.box = b;
                // An early rejection can leave the previous bitmap installed
                // even though compose() has written a new one in memory.
                t.cached = desk.present(s, f, dc, active);
                if (t.cached)
                    t.signature = sig;
                else
                    desk.recordFailure(s, now);
            }
    }
};
} // namespace platform
