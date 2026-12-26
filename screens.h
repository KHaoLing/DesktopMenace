#pragma once
#include "navigation.h"
// Desktop coordinates are signed virtual-screen pixels; cat position is sprite top left.
struct ScreenRect {
    float l, t, r, b;
};
static inline bool insideScreen(ScreenRect r, Pos p) {
    return p.x >= r.l - .001f && p.x <= r.r + .001f && p.y >= r.t - .001f && p.y <= r.b + .001f;
}
static inline Pos inScreen(ScreenRect r, Pos p) {
    return {mx(r.l, mn(r.r, p.x)), mx(r.t, mn(r.b, p.y))};
}
struct ScreenLayout {
    static constexpr int MAX = 16, MAXR = MAX + MAX * (MAX - 1) / 2, MAXN = MAXR * 4 + 34;
    ScreenRect work[MAX], physical[MAX], area[MAXR];
    int n = 0, m = 0;
    float scale = 1.f;
    void add(ScreenRect w, ScreenRect p) {
        if (n < MAX && w.r - w.l >= 112 && w.b - w.t >= 112) {
            work[n] = w;
            physical[n++] = p;
        }
    }
    void rect(ScreenRect r) {
        if (r.l <= r.r && r.t <= r.b && m < MAXR)
            area[m++] = r;
    }
    void build() {
        m = 0;
        for (int i = 0; i < n; i++) {
            auto w = work[i];
            rect({w.l - 7 * scale, w.t - 18 * scale, w.r - 105 * scale, w.b - 98 * scale});
        }
        // A bridge permits the sprite to straddle a real shared monitor edge.
        // If a taskbar occupies that edge, the desktop-layer cat passes behind it.
        // No bridge across a physical gap, a corner or an undersized shared edge.
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                auto a = work[i], b = work[j], pa = physical[i], pb = physical[j];
                if (pa.l > pb.l) {
                    auto c = a;
                    a = b;
                    b = c;
                    c = pa;
                    pa = pb;
                    pb = c;
                }
                if (magnitude(pa.r - pb.l) < .01f)
                    rect({a.r - 105 * scale, mx(a.t, b.t) - 18 * scale, b.l - 7 * scale,
                          mn(a.b, b.b) - 98 * scale});
                a = work[i];
                b = work[j];
                pa = physical[i];
                pb = physical[j];
                if (pa.t > pb.t) {
                    auto c = a;
                    a = b;
                    b = c;
                    c = pa;
                    pa = pb;
                    pb = c;
                }
                if (magnitude(pa.b - pb.t) < .01f)
                    rect({mx(a.l, b.l) - 7 * scale, a.b - 98 * scale, mn(a.r, b.r) - 105 * scale,
                          b.t - 18 * scale});
            }
    }
    bool valid(Pos p) const {
        for (int i = 0; i < m; i++)
            if (insideScreen(area[i], p))
                return true;
        return false;
    }
    Pos clamp(Pos p) const {
        if (valid(p) || !m)
            return p;
        Pos q = inScreen(area[0], p);
        float best = pd(p, q);
        for (int i = 1; i < m; i++) {
            Pos x = inScreen(area[i], p);
            float d = pd(p, x);
            if (d < best) {
                best = d;
                q = x;
            }
        }
        return q;
    }
    bool segment(Pos a, Pos b) const {
        if (!valid(a) || !valid(b))
            return false;
        // Cover [0,1] by the union of segment/rectangle intervals. Unlike a virtual
        // bounding rectangle, this rejects diagonal shortcuts over missing displays.
        float reach = 0;
        for (int pass = 0; pass < m; pass++) {
            float next = reach;
            for (int i = 0; i < m; i++) {
                auto r = area[i];
                float lo = 0, hi = 1;
                float dx = b.x - a.x, dy = b.y - a.y;
                auto slab = [&](float p, float d, float l, float h) {
                    l -= .001f;
                    h += .001f;
                    if (magnitude(d) < .00001f)
                        return p >= l && p <= h;
                    float s = (l - p) / d, t = (h - p) / d;
                    if (s > t) {
                        float z = s;
                        s = t;
                        t = z;
                    }
                    lo = mx(lo, s);
                    hi = mn(hi, t);
                    return lo <= hi;
                };
                if (slab(a.x, dx, r.l, r.r) && slab(a.y, dy, r.t, r.b) && lo <= reach + .000001f)
                    next = mx(next, hi);
            }
            if (next >= .999999f)
                return true;
            if (next <= reach + .0000001f)
                return false;
            reach = next;
        }
        return false;
    }
    bool route(Pos a, Pos b, const Pos* cats, int count, int self, Pos& next) const {
        if (!valid(a) || !valid(b) || !freePosition(b, cats, count, self))
            return false;
        auto clear = [&](Pos x, Pos y) { return segment(x, y) && clearSegment(x, y, cats, count, self); };
        if (clear(a, b)) {
            next = b;
            return true;
        }
        // Single-threaded simulation; static scratch keeps the freestanding Windows
        // build from needing a large stack probe. Rect corners provide portal bends.
        static Pos nodes[MAXN];
        static float cost[MAXN];
        static int prev[MAXN];
        static bool done[MAXN];
        int n = 2;
        nodes[0] = a;
        nodes[1] = b;
        auto push = [&](Pos p) {
            if (!valid(p) || !freePosition(p, cats, count, self))
                return;
            for (int i = 0; i < n; i++)
                if (pd(p, nodes[i]) < .01f)
                    return;
            if (n < MAXN)
                nodes[n++] = p;
        };
        for (int i = 0; i < m; i++) {
            auto r = area[i];
            push({r.l, r.t});
            push({r.l, r.b});
            push({r.r, r.t});
            push({r.r, r.b});
        }
        for (int i = 0; i < count; i++)
            if (i != self)
                for (int x = -1; x <= 1; x += 2)
                    for (int y = -1; y <= 1; y += 2)
                        push(clamp({cats[i].x + x * (CAT_GAP + 10), cats[i].y + y * (CAT_GAP + 10)}));
        for (int i = 0; i < n; i++) {
            cost[i] = 1e20f;
            prev[i] = -1;
            done[i] = false;
        }
        cost[0] = 0;
        for (int i = 0; i < n; i++) {
            int u = -1;
            for (int j = 0; j < n; j++)
                if (!done[j] && (u < 0 || cost[j] < cost[u]))
                    u = j;
            if (u < 0 || cost[u] >= 1e19f)
                break;
            if (u == 1)
                break;
            done[u] = true;
            for (int j = 1; j < n; j++)
                if (!done[j]) {
                    float d = cost[u] + pd(nodes[u], nodes[j]);
                    if (d < cost[j] && clear(nodes[u], nodes[j])) {
                        cost[j] = d;
                        prev[j] = u;
                    }
                }
        }
        if (prev[1] < 0)
            return false;
        int i = 1;
        while (prev[i] > 0)
            i = prev[i];
        next = nodes[i];
        return true;
    }
    Pos move(Pos a, Pos b, float step, const Pos* cats, int count, int self) const {
        Pos target = along(a, b, step);
        auto safe = [&](Pos p) {
            return segment(a, p) && freePosition(p, cats, count, self) &&
                   clearSegment(a, p, cats, count, self);
        };
        if (safe(target))
            return target;
        float lo = 0, hi = 1;
        for (int i = 0; i < 9; i++) {
            float t = (lo + hi) * .5f;
            Pos p = {a.x + (target.x - a.x) * t, a.y + (target.y - a.y) * t};
            if (safe(p))
                lo = t;
            else
                hi = t;
        }
        return {a.x + (target.x - a.x) * lo, a.y + (target.y - a.y) * lo};
    }
};
