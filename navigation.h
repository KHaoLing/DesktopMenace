#pragma once
#include "collision.h"
// Exact segment vs open exclusion rectangle. A small safety margin keeps
// rendered integer window coordinates apart as well as float coordinates.
static inline bool axisSlab(float p, float d, float lo, float hi, float& a, float& b) {
    if (magnitude(d) < .0001f)
        return p > lo && p < hi;
    float l = (lo - p) / d, h = (hi - p) / d;
    if (l > h) {
        float t = l;
        l = h;
        h = t;
    }
    a = mx(a, l);
    b = mn(b, h);
    return a < b;
}
static inline bool clearSegment(Pos a, Pos b, const Pos* others, int n, int self) {
    for (int j = 0; j < n; j++)
        if (j != self) {
            float lo = 0, hi = 1;
            Pos p = others[j];
            if (axisSlab(a.x, b.x - a.x, p.x - CAT_GAP, p.x + CAT_GAP, lo, hi) &&
                axisSlab(a.y, b.y - a.y, p.y - CAT_GAP, p.y + CAT_GAP, lo, hi) && lo < hi)
                return false;
        }
    return true;
}
static inline float pd(Pos a, Pos b) {
    return norm(a.x - b.x, a.y - b.y);
}
static inline Pos along(Pos a, Pos b, float step) {
    float d = pd(a, b);
    if (d <= step || d < .0001f)
        return b;
    return {a.x + (b.x - a.x) * step / d, a.y + (b.y - a.y) * step / d};
}
// Visibility graph through expanded obstacle corners. No arbitrary sideways
// step: choose a real route to the destination, then keep the first waypoint.
template <class Clamp>
static inline bool routeWaypoint(Pos start, Pos goal, const Pos* others, int n, int self, Clamp clamp,
                                 Pos& next) {
    if (pd(start, goal) < 1)
        return false;
    if (!freePosition(goal, others, n, self))
        return false;
    if (clearSegment(start, goal, others, n, self)) {
        next = goal;
        return true;
    }
    Pos nodes[34];
    nodes[0] = start;
    nodes[1] = goal;
    int m = 2;
    for (int j = 0; j < n; j++)
        if (j != self)
            for (int x = -1; x <= 1; x += 2)
                for (int y = -1; y <= 1; y += 2) {
                    Pos p = clamp({others[j].x + x * (CAT_GAP + 10), others[j].y + y * (CAT_GAP + 10)});
                    if (freePosition(p, others, n, self) && pd(start, p) > 2) {
                        bool duplicate = false;
                        for (int k = 0; k < m; k++)
                            if (pd(nodes[k], p) < 1)
                                duplicate = true;
                        if (!duplicate && m < 34)
                            nodes[m++] = p;
                    }
                }
    float costs[34];
    int prev[34];
    bool done[34] = {};
    for (int k = 0; k < m; k++) {
        costs[k] = 1e20f;
        prev[k] = -1;
    }
    costs[0] = 0;
    for (int i = 0; i < m; i++) {
        int u = -1;
        for (int k = 0; k < m; k++)
            if (!done[k] && (u < 0 || costs[k] < costs[u]))
                u = k;
        if (u < 0 || costs[u] >= 1e19f)
            break;
        if (u == 1)
            break;
        done[u] = true;
        for (int v = 1; v < m; v++)
            if (!done[v] && clearSegment(nodes[u], nodes[v], others, n, self)) {
                float c = costs[u] + pd(nodes[u], nodes[v]);
                if (c < costs[v]) {
                    costs[v] = c;
                    prev[v] = u;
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
// Move directly along intended line, never substitute a lateral step. Binary
// search when blocked, so no tunnelling or movement into another cat.
template <class Clamp>
static inline Pos directMove(Pos a, Pos goal, float step, const Pos* others, int n, int self, Clamp clamp) {
    Pos b = clamp(along(a, goal, step));
    if (freePosition(b, others, n, self) && clearSegment(a, b, others, n, self))
        return b;
    float lo = 0, hi = 1;
    for (int j = 0; j < 9; j++) {
        float t = (lo + hi) * .5f;
        Pos q = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
        if (freePosition(q, others, n, self) && clearSegment(a, q, others, n, self))
            lo = t;
        else
            hi = t;
    }
    if (lo < .001f)
        return a;
    return {a.x + (b.x - a.x) * lo, a.y + (b.y - a.y) * lo};
}
// 0 right, 1 down-right, 2 down, 3 down-left, 4 left, 5 up-left, 6 up, 7 up-right.
static inline int heading(float x, float y, int old) {
    if (norm(x, y) < .01f)
        return old;
    const float v = .70710678f;
    const float xx[8] = {1, v, 0, -v, -1, -v, 0, v}, yy[8] = {0, v, 1, v, 0, -v, -1, -v};
    int b = old;
    float best = x * xx[old] + y * yy[old];
    for (int j = 0; j < 8; j++) {
        float p = x * xx[j] + y * yy[j];
        if (p > best) {
            best = p;
            b = j;
        }
    }
    // angular hysteresis: retain old pose near sector boundaries.
    if (best - (x * xx[old] + y * yy[old]) < norm(x, y) * .065f)
        return old;
    return b;
}
static inline int locomotion(float actualSpeed, int previous) {
    if (actualSpeed < 24)
        return 0;
    if (previous == 2 ? actualSpeed >= 155 : actualSpeed >= 205)
        return 2;
    return 1;
}
// Screen-space heading with 22.5-degree sectors. The renderer uses the same
// projected angle; all 16 poses come from one shared depth-buffered rig.
static inline int heading16(float x, float y, int old) {
    const float a = .92387953f, b = .70710678f, c = .38268343f;
    const float xx[16] = {1, a, b, c, 0, -c, -b, -a, -1, -a, -b, -c, 0, c, b, a},
                yy[16] = {0, c, b, a, 1, a, b, c, 0, -c, -b, -a, -1, -a, -b, -c};
    float n = norm(x, y);
    if (n < .01f)
        return old;
    int best = old;
    float dot = x * xx[old] + y * yy[old], v = dot;
    for (int i = 0; i < 16; i++) {
        float q = x * xx[i] + y * yy[i];
        if (q > v) {
            v = q;
            best = i;
        }
    }
    return v - dot < n * .012f ? old : best;
}
static inline float angleDelta16(float a, float b) {
    float d = b - a;
    while (d > 8)
        d -= 16;
    while (d < -8)
        d += 16;
    return d;
}
static inline float turn16(float a, int target, float dt) {
    float d = angleDelta16(a, (float)target);
    float m = dt * 26.f;
    a += mx(-m, mn(m, d));
    while (a >= 16)
        a -= 16;
    while (a < 0)
        a += 16;
    return a;
}
static inline int pose16(float a) {
    return ((int)(a + .5f)) & 15;
}
static inline int rigDir(int h, int& face) {
    face = h > 4 && h < 12 ? -1 : 1;
    int x = face < 0 ? 8 - h : h;
    if (x > 8)
        x -= 16;
    return x + 4;
}
static inline float strideLength16(int h, bool run) {
    int face;
    int d = rigDir(h, face);
    const float proj[9] = {.5f, .529950f, .632456f, .833524f, 1, .833524f, .632456f, .529950f, .5f};
    return mn(run ? 80.f : 36.f, (run ? 72.f : 42.f) * proj[d]);
}
static inline float approachSpeed(float old, float target, float dt) {
    float rate = target > old ? 1550.f : 2400.f;
    return old + mx(-rate * dt, mn(rate * dt, target - old));
}
