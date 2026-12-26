#pragma once
// Runtime port of our own v0.5 orthographic model. No third-party code or assets.
// Software ray/ellipsoid depth testing, 2x supersampling; same 112px footprint.
namespace live {
constexpr float PI = 3.14159265358979323846f, TAU = 2 * PI;
inline float minf(float a, float b) {
    return a < b ? a : b;
}
inline float maxf(float a, float b) {
    return a > b ? a : b;
}
inline float absf(float a) {
    return a < 0 ? -a : a;
}
inline float sqrtf(float a) {
    return __builtin_sqrtf(a);
}
inline float clampf(float a, float l, float h) {
    return maxf(l, minf(h, a));
}
inline float wrap(float a) {
    while (a >= 16)
        a -= 16;
    while (a < 0)
        a += 16;
    return a;
}
inline float sinf(float x) {
    while (x > PI)
        x -= TAU;
    while (x < -PI)
        x += TAU;
    if (x > PI * .5f)
        x = PI - x;
    else if (x < -PI * .5f)
        x = -PI - x;
    float q = x * x;
    return x * (1 + q * (-.166666667f + q * (.008333333f + q * (-.0001984127f + q * .00000275573f))));
}
inline float cosf(float x) {
    return sinf(x + PI * .5f);
}
inline float heading(float x, float y, float old) {
    if (x * x + y * y < .0001f)
        return old;
    float a = absf(x), b = absf(y), z = minf(a, b) / maxf(a, b); // atan on [0,1], error <0.0003 rad
    float q = z * z;
    float t = z * (.999866f + q * (-.3302995f + q * (.180141f + q * (-.085133f + q * .0208351f))));
    if (b > a)
        t = PI * .5f - t;
    if (x < 0)
        t = PI - t;
    if (y < 0)
        t = -t;
    return wrap(t * 8 / PI);
}
inline float turn(float a, float b, float dt) {
    float d = b - a;
    while (d > 8)
        d -= 16;
    while (d < -8)
        d += 16;
    return wrap(a + clampf(d, -26 * dt, 26 * dt));
}
struct V {
    float x, y, z;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline V unit(V a) {
    return a * (1 / sqrtf(dot(a, a)));
}
#include "pose.h"
// The first three indices are stable settings from v1.5. Keep the ordering
// deterministic so adding/removing a cat never changes its companions.
enum Coat { Black, Tuxedo, Ginger, Calico, Tabby, White, Siamese, Blue, CoatCount };
constexpr int coatFor(int first, int index) {
    return (first + index) % CoatCount;
}
struct Pal {
    unsigned fur, ink, mark, eye, pink, cream;
};
constexpr Pal palettes[] = {
    {0x343036, 0x211e23, 0x4a444a, 0xf4c867, 0xe99ba0, 0xf5ebdb},
    {0x343036, 0x211e23, 0x4a444a, 0xf4c867, 0xe99ba0, 0xfff0df},
    {0xf4a34c, 0x563026, 0xd27a35, 0xe6b56c, 0xef9c99, 0xfff0d3},
    {0xe88d43, 0x422d2c, 0x43383b, 0xa5c77a, 0xe18b87, 0xfff2dc},
    {0xb68b66, 0x392823, 0x684637, 0xc0d472, 0xe99d94, 0xffe9c6},
    {0xfffbf2, 0x574e60, 0xe4dce1, 0x7ac9e6, 0xf09eac, 0xfffbf2},
    {0xf0d7b5, 0x372329, 0x634344, 0x89d7f2, 0xe6a1a0, 0xffefd9},
    {0x8293ab, 0x2b3244, 0x657790, 0xffb956, 0xe7a2a5, 0xd9e3ee},
};
static_assert(sizeof(palettes) / sizeof(Pal) == CoatCount);
struct Rig {
    static constexpr int W = 112, N = 224, SS = 2;
    float depth[N * N];
    unsigned color[N * N];
    unsigned char id[N * N], outlineH[N * N];
    float co, si;
    int kind, outW;
    Pal p;
    V eyeN[2], eyeLat[2], eyeUp[2];
    float pupilU[2], pupilV[2], eyeOpen, mouth, tongue, hissFx;
    V rot(V v) const {
        float x = co * v.x - si * v.y, y = si * v.x + co * v.y;
        return {x, .5f * y - .866025404f * v.z, .866025404f * y + .5f * v.z};
    }
    V project(V v) const { return rot(v) + V{56, 88, 0}; }
    // Patterns are evaluated in the local coordinates of the model, so
    // they stay attached to the fur as the body turns, crouches and stretches.
    unsigned bodyCoat(V q, unsigned base) const {
        switch (kind) {
        case Tuxedo:
            return q.x > .20f && q.z < .45f ? p.cream : base;
        case Ginger:
            return absf(sinf((q.x + .12f) * 8)) < .23f && q.z > -.15f ? p.mark : base;
        case Calico: {
            // Overlapping spherical caps make the saddle and rump patches
            // wrap around the flanks instead of appearing rectangular.
            if (dot(q, {-.83f, .32f, .53f}) > .55f || dot(q, {.5f, -.7f, .48f}) > .84f)
                return p.mark;
            if (dot(q, {.15f, .49f, .92f}) > .23f || dot(q, {.45f, -.76f, .19f}) > .57f)
                return p.fur;
            return p.cream;
        }
        case Tabby: {
            if (q.z < -.48f)
                return p.cream;
            float stripe = q.x + .12f - .18f * q.y * q.y;
            if (q.z > -.10f && (absf(q.y) < .12f || absf(sinf(stripe * 10)) < .19f + .26f * q.z))
                return p.mark;
            break;
        }
        case Blue:
            return q.z < -.38f ? p.mark : base;
        default:
            break;
        }
        return base;
    }
    unsigned faceCoat(V q, unsigned base) const {
        const float side = absf(q.y);
        switch (kind) {
        case Tuxedo:
            return q.x > .05f && q.z < -.10f + .16f * (1 - side) ? p.cream : base;
        case Ginger:
            if ((q.z > .42f && absf(sinf(q.y * 7)) < .28f) || (side > .78f && absf(sinf(q.z * 7)) < .25f))
                return p.mark;
            return q.x > .12f && q.z < -.19f ? p.cream : base;
        case Calico:
            // Split cap with a tapering white blaze and an asymmetric cheek.
            if (q.z < -.14f + .22f * q.y || (q.x > 0 && side < .24f - .29f * q.z))
                return p.cream;
            return q.y < -.12f + .12f * q.x ? p.mark : p.fur;
        case Tabby:
            if (q.z > .32f && (side < .075f || absf(side - .14f - .37f * q.z) < .065f))
                return p.mark;
            if (side > .78f && absf(absf(q.z + .05f - .15f * q.x) - .19f) < .052f)
                return p.mark;
            if (q.x > .12f && q.z < -.16f - side * .24f)
                return p.cream;
            break;
        case Siamese: {
            float brow = side - .43f, chin = q.z + .33f;
            if (q.x > 0 && (brow * brow + q.z * q.z < .25f || side * side + chin * chin < .28f))
                return p.mark;
            break;
        }
        case Blue:
            if (q.x > 0 && q.z < -.33f - .22f * side)
                return p.cream;
            break;
        default:
            break;
        }
        return base;
    }
    unsigned tailColor(int segment) const {
        switch (kind) {
        case Tuxedo:
            return segment == 3 ? p.cream : p.fur;
        case Ginger:
            return segment == 3 ? p.mark : p.fur;
        case Calico:
            return segment < 2 ? p.mark : segment == 2 ? p.fur : p.cream;
        case Tabby:
            return segment % 2 ? p.mark : p.fur;
        case Siamese:
            return p.mark;
        case Blue:
            return segment == 3 ? p.mark : p.fur;
        default:
            return p.fur;
        }
    }
    unsigned earColor(int side) const {
        if (kind == Siamese || kind == Tabby || (kind == Calico && side < 0))
            return p.mark;
        return p.fur;
    }
    unsigned pawColor() const {
        if (kind == Siamese)
            return p.mark;
        if (kind == Black || kind == Blue)
            return p.fur;
        return p.cream;
    }
    unsigned paint(V q, unsigned c, int mode) const {
        if (mode == 1)
            return bodyCoat(q, c);
        if (mode == 2) {
            c = faceCoat(q, c);
            for (int i = 0; i < 2; i++) {
                float d = dot(eyeN[i], q), u = dot(eyeLat[i], q), v = dot(eyeUp[i], q),
                      op = maxf(.045f, eyeOpen);
                float r = u * u / (.355f * .355f) + v * v / (.44f * .44f * op * op);
                if (d > 0 && r < 1.23f)
                    c = eyeOpen < .08f && kind == Black ? 0xbfb2a4 : p.ink;
                if (d > 0 && r < 1 && eyeOpen > .08f) {
                    c = kind == White && i == 1 ? 0xf5b455 : p.eye;
                    float pu = u - pupilU[i], pv = (v / op) - pupilV[i];
                    if (pu * pu / (.125f * .125f) + pv * pv / (.275f * .275f) < 1) {
                        c = 0x211c20;
                        float gu = pu + .034f, gv = pv - .105f;
                        if (gu * gu + gv * gv < .0025f)
                            c = 0xfff4d7;
                    }
                }
            }
            float nz = q.z + .35f;
            if (q.x > 0 && q.y * q.y / (.17f * .17f) + nz * nz / (.13f * .13f) < 1)
                c = p.pink;
            if (absf(q.y) < .24f && absf(q.z + .53f + .15f * absf(q.y)) < .035f && q.x > 0)
                c = p.ink;
            if (q.x > 0 && mouth > .015f) {
                float v = (q.z + .57f) / (.025f + .17f * mouth), u = q.y / (.10f + .21f * mouth);
                if (u * u + v * v < 1) {
                    c = 0x743e44;
                    if (mouth > .35f && absf(u) > .40f && absf(u) < .67f && v > .30f && v < .8f)
                        c = p.cream;
                }
            }
            if (q.x > 0 && tongue > .03f) {
                float u = q.y / .105f, v = (q.z + .61f) / (.055f + .11f * tongue);
                if (u * u + v * v < 1)
                    c = p.pink;
            }
        }
        return c;
    }
    int lo(float a) { return (int)maxf(0, a * SS - 1); }
    int hi(float a) { return (int)minf(N, a * SS + 2); }
    void ell(V center, V r, unsigned c, int part, V bx = {1, 0, 0}, V by = {0, 1, 0}, V bz = {0, 0, 1},
             int mode = 0) {
        V a = rot(bx), b = rot(by), d = rot(bz), q = project(center);
        V ex = {a.x * r.x, b.x * r.y, d.x * r.z}, ey = {a.y * r.x, b.y * r.y, d.y * r.z};
        float rx = sqrtf(dot(ex, ex)), ry = sqrtf(dot(ey, ey));
        V ix = {a.x / r.x, b.x / r.y, d.x / r.z}, iy = {a.y / r.x, b.y / r.y, d.y / r.z},
          v = {a.z / r.x, b.z / r.y, d.z / r.z};
        float aa = dot(v, v), inv = 1 / aa;
        int x0 = lo(q.x - rx), x1 = hi(q.x + rx), y0 = lo(q.y - ry), y1 = hi(q.y + ry);
        for (int y = y0; y < y1; y++) {
            V u = ix * ((x0 + .5f) / SS - q.x) + iy * ((y + .5f) / SS - q.y);
            for (int x = x0; x < x1; x++, u = u + ix * (1.f / SS)) {
                float bb = dot(u, v), cc = dot(u, u) - 1, disc = bb * bb - aa * cc;
                if (disc < 0)
                    continue;
                float t = (-bb + sqrtf(disc)) * inv, z = t + q.z;
                int i = y * N + x;
                if (z > depth[i]) {
                    depth[i] = z;
                    id[i] = (unsigned char)part;
                    color[i] = mode ? paint(u + v * t, c, mode) : c;
                }
            }
        }
    }
    void link(V a, V b, float w, unsigned c, int part) {
        V d = b - a;
        float n = sqrtf(dot(d, d));
        if (n < .001f)
            return;
        V x = d * (1 / n), y = unit(cross(x, absf(x.z) < .95f ? V{0, 0, 1} : V{0, 1, 0})), z = cross(x, y);
        ell((a + b) * .5f, {n * .5f + w * .45f, w, w}, c, part, x, y, z);
    }
    void tri(V a, V b, V c, unsigned col) {
        a = project(a);
        b = project(b);
        c = project(c);
        V d = b - a, e = c - a;
        float det = d.x * e.y - d.y * e.x;
        if (absf(det) < .00001f)
            return;
        float inv = 1 / det;
        int x0 = lo(minf(a.x, minf(b.x, c.x))), x1 = hi(maxf(a.x, maxf(b.x, c.x))),
            y0 = lo(minf(a.y, minf(b.y, c.y))), y1 = hi(maxf(a.y, maxf(b.y, c.y)));
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                float u = (x + .5f) / SS - a.x, v = (y + .5f) / SS - a.y, w1 = (u * e.y - v * e.x) * inv,
                      w2 = (d.x * v - d.y * u) * inv;
                if (w1 < 0 || w2 < 0 || w1 + w2 > 1)
                    continue;
                float z = a.z + w1 * d.z + w2 * e.z;
                int i = y * N + x;
                if (z > depth[i]) {
                    depth[i] = z;
                    id[i] = 3;
                    color[i] = col;
                }
            }
    }
    // Separable 5x5 silhouette dilation: exactly the same outline as the
    // original 25-neighbor search, with much less per-sample work.
    void prepareOutline() {
        for (int y = 0; y < N; y++) {
            int b = y * N;
            for (int x = 0; x < N; x++) {
                unsigned char v = id[b + x];
                if (x > 0)
                    v |= id[b + x - 1];
                if (x > 1)
                    v |= id[b + x - 2];
                if (x + 1 < N)
                    v |= id[b + x + 1];
                if (x + 2 < N)
                    v |= id[b + x + 2];
                outlineH[b + x] = v;
            }
        }
    }
    bool deeper(int i, int j) const { return id[j] && id[j] != id[i] && depth[i] - depth[j] > 3.5f; }
    unsigned sample(int x, int y) const {
        int i = y * N + x;
        if (id[i]) {
            if ((x > 0 && deeper(i, i - 1)) || (x + 1 < N && deeper(i, i + 1)) ||
                (y > 0 && deeper(i, i - N)) || (y + 1 < N && deeper(i, i + N)))
                return 0xff000000u | p.ink;
            return 0xff000000u | color[i];
        }
        if (outlineH[i] || (y > 0 && outlineH[i - N]) || (y > 1 && outlineH[i - 2 * N]) ||
            (y + 1 < N && outlineH[i + N]) || (y + 2 < N && outlineH[i + 2 * N]))
            return 0xff000000u | p.ink;
        float a = (x + .5f) / SS - 56, b = (y + .5f) / SS - 87.5f;
        return a * a / 900 + b * b / 20.25f < 1 ? 0x28040304u : 0;
    }

    // Resolve the large raster with a one-pixel cross filter. Filtering all
    // premultiplied channels together preserves RGB <= alpha at the silhouette
    // and softens internal steps (eyes, markings) without changing flat fills.
    static unsigned smoothEdge(const unsigned* src) {
        const unsigned c = src[0], l = src[-1], r = src[1], t = src[-N], b = src[N];
        constexpr unsigned pair = 0x00ff00ff;
        auto filter = [&](int shift) {
            unsigned sum = 4 * ((c >> shift) & pair) + ((l >> shift) & pair) + ((r >> shift) & pair) +
                           ((t >> shift) & pair) + ((b >> shift) & pair);
            return ((sum + 0x00040004) >> 3) & pair;
        };
        return filter(0) | (filter(8) << 8);
    }

    void resolveLarge(unsigned* out, const Pose& pose) {
        // sample() only reads its own color and the separate depth/ID planes.
        // Reuse this scratch plane to avoid both an in-place blur and a 448px buffer.
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                color[y * N + x] = sample(x, y);
        if (hissFx > .05f)
            hissOverlay(color, pose);
        for (int x = 0; x < N; ++x) {
            out[x] = color[x];
            out[N * (N - 1) + x] = color[N * (N - 1) + x];
        }
        for (int y = 1; y < N - 1; ++y) {
            int row = y * N;
            out[row] = color[row];
            for (int x = 1; x < N - 1; ++x)
                out[row + x] = smoothEdge(color + row + x);
            out[row + N - 1] = color[row + N - 1];
        }
    }

    static unsigned premul(unsigned rgb, int a) {
        unsigned r = ((rgb >> 16) & 255) * a / 255, g = ((rgb >> 8) & 255) * a / 255,
                 b = (rgb & 255) * a / 255;
        return ((unsigned)a << 24) | (r << 16) | (g << 8) | b;
    }
    static float floorf(float x) {
        int i = (int)x;
        return i > x ? i - 1 : i;
    }
    static float ceilf(float x) {
        int i = (int)x;
        return i < x ? i + 1 : i;
    }
    void over(unsigned* out, int x, int y, unsigned src) {
        if ((unsigned)x >= (unsigned)outW || (unsigned)y >= (unsigned)outW)
            return;
        unsigned& d = out[y * outW + x];
        unsigned sa = src >> 24, sr = (src >> 16) & 255, sg = (src >> 8) & 255, sb = src & 255,
                 inv = 255 - sa;
        unsigned da = d >> 24, dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
        d = ((sa + da * inv / 255) << 24) | ((sr + dr * inv / 255) << 16) | ((sg + dg * inv / 255) << 8) |
            (sb + db * inv / 255);
    }
    void disc(unsigned* out, float cx, float cy, float r, unsigned col) {
        float z = outW / 112.f;
        cx *= z;
        cy *= z;
        r *= z;
        int x0 = (int)floorf(cx - r), x1 = (int)ceilf(cx + r), y0 = (int)floorf(cy - r),
            y1 = (int)ceilf(cy + r);
        float rr = r * r;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float dx = x + .5f - cx, dy = y + .5f - cy;
                if (dx * dx + dy * dy <= rr)
                    over(out, x, y, col);
            }
    }
    void line(unsigned* out, float x0, float y0, float x1, float y1, float r, unsigned col) {
        float dx = x1 - x0, dy = y1 - y0;
        int steps = (int)(maxf(absf(dx), absf(dy)) * 1.35f * outW / 112.f) + 1;
        for (int i = 0; i <= steps; i++) {
            float t = steps ? i / (float)steps : 0;
            disc(out, x0 + dx * t, y0 + dy * t, r, col);
        }
    }
    void tri2(unsigned* out, float ax, float ay, float bx, float by, float cx, float cy, unsigned col) {
        float z = outW / 112.f;
        ax *= z;
        ay *= z;
        bx *= z;
        by *= z;
        cx *= z;
        cy *= z;
        float minx = minf(ax, minf(bx, cx)), maxx = maxf(ax, maxf(bx, cx)), miny = minf(ay, minf(by, cy)),
              maxy = maxf(ay, maxf(by, cy));
        int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx), y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
        float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (absf(area) < 1e-5f)
            return;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float px = x + .5f, py = y + .5f;
                float w0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax),
                      w1 = (cx - bx) * (py - by) - (cy - by) * (px - bx),
                      w2 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
                if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0))
                    over(out, x, y, col);
            }
    }
    void wedge(unsigned* out, float bx, float by, float tx, float ty, float w, unsigned col) {
        float dx = tx - bx, dy = ty - by, n = maxf(.001f, sqrtf(dx * dx + dy * dy));
        float px = -dy / n * (w * .5f), py = dx / n * (w * .5f);
        tri2(out, bx + px, by + py, bx - px, by - py, tx, ty, col);
    }
    void hissOverlay(unsigned* out, const Pose& v) {
        float s = clampf(v.hissFx, 0, 1);
        if (s < .05f)
            return;
        auto hp = [&](V a) { return v.head + pitch(a, v.headPitch); };
        V headC = project(v.head), nose = project(hp({16.7f, 0, -4.7f})),
          mouthP = project(hp({14.5f, 0, -7.6f}));
        float dx = nose.x - headC.x, dy = nose.y - headC.y, n = maxf(.001f, sqrtf(dx * dx + dy * dy));
        dx /= n;
        dy /= n;
        float px = -dy, py = dx;
        unsigned coral = premul(0xee7e6f, (int)(195 + 40 * s)),
                 pink = premul(0xd78b93, (int)(180 + 45 * s)), dark = premul(0x44323d, (int)(165 + 50 * s));
        // mouth burst / hiss stream
        for (int i = 0; i < 3; i++) {
            float off = (i - 1) * 4.6f;
            float x0 = mouthP.x + px * off * .28f, y0 = mouthP.y + py * off * .28f;
            float x1 = x0 + dx * (8.5f + i * 2.5f) + px * off, y1 = y0 + dy * (6.0f + i * 2.0f) + py * off;
            float x2 = x0 + dx * (17.0f + i * 2.0f) - px * off * .55f,
                  y2 = y0 + dy * (10.0f + i * 1.8f) - py * off * .55f;
            line(out, x0, y0, x1, y1, 1.0f + .15f * s, pink);
            line(out, x1, y1, x2, y2, .9f + .12f * s, pink);
        }
        // alert wedges near head
        V crown = project(hp({5, 0, 15.8f}));
        for (int i = 0; i < 3; i++) {
            float off = (i - 1) * 6.5f;
            float bx = crown.x + px * off + dx * (2.5f + i), by = crown.y + py * off - 7.5f - i * 1.6f;
            float tx = bx + px * off * .05f + dx * (4.0f + i * 1.0f), ty = by - 9.5f - i * 2.0f;
            wedge(out, bx, by, tx, ty, 4.5f - i * .5f, coral);
        }
        // hackles over the back
        V back0 = project(v.body + pitch({-8, 0, v.bodyR.z * .92f}, v.bodyPitch)),
          back1 = project(v.chest + V{1, 0, v.chestR.z * .78f});
        for (int i = 0; i < 6; i++) {
            float t = i / 5.f, bx = back0.x + (back1.x - back0.x) * t,
                  by = back0.y + (back1.y - back0.y) * t;
            float rx = (i - 2.5f) * .18f - .15f * dx, ry = -1.0f - .04f * i,
                  ln = maxf(.001f, sqrtf(rx * rx + ry * ry));
            rx /= ln;
            ry /= ln;
            line(out, bx, by, bx + rx * (4.0f + 7.5f * s * (.65f + .35f * t)),
                 by + ry * (4.0f + 7.5f * s * (.65f + .35f * t)), 1.0f, dark);
        }
        // tail bristle / agitation marks
        V tailTop = project(v.tail[3]), tailTip = project(v.tail[4]);
        for (int i = 0; i < 3; i++) {
            float t = i / 2.f, bx = tailTop.x + (tailTip.x - tailTop.x) * t,
                  by = tailTop.y + (tailTip.y - tailTop.y) * t;
            line(out, bx + 5 + 2 * i, by - 8 - 2 * i, bx + 8 + 3 * i, by - 13 - 3 * i, .95f, dark);
        }
        // ear / body tremble marks
        V ear = project(hp({-3, 10, 13}));
        line(out, ear.x - 8, ear.y - 3, ear.x - 4, ear.y - 7, .9f, dark);
        line(out, ear.x - 5, ear.y + 1, ear.x - 1, ear.y - 2, .8f, dark);
        V paw = project(v.paw[2]);
        line(out, paw.x + 1, paw.y + 3, paw.x + 5, paw.y + 6, .85f, dark);
        line(out, paw.x - 3, paw.y + 4, paw.x - 1, paw.y + 7, .75f, dark);
    }

    void render(unsigned* out, int k, int anim, float phase, float h, float lookX, float lookY,
                bool track) {
        renderPose(out, k, makePose(anim, phase, h), h, lookX, lookY, track);
    }
    void renderPose(unsigned* out, int k, const Pose& v, float h, float lookX, float lookY, bool track,
                    int outputSize = 112) {
        outW = outputSize == 224 ? 224 : 112;
        kind = (unsigned)k < CoatCount ? k : Black;
        p = palettes[kind];
        eyeOpen = v.eyeOpen;
        mouth = v.mouth;
        tongue = v.tongue;
        hissFx = v.hissFx;
        float a = h * PI / 8, fx = cosf(a), fy = sinf(a) * 2, nn = sqrtf(fx * fx + fy * fy);
        co = fx / nn;
        si = fy / nn;
        for (int i = 0; i < N * N; i++) {
            depth[i] = -1e6f;
            id[i] = 0;
        }
        for (int i = 0; i < 4; i++)
            link(v.tail[i], v.tail[i + 1], 4.3f - i * .35f + hissFx * (i < 2 ? .85f : .45f), tailColor(i),
                 4);
        for (int j = 0; j < 4; j++) {
            const unsigned leg = kind == Calico ? (j < 2 ? p.mark : p.cream) : p.fur;
            link(v.hip[j], v.knee[j], j >= 2 ? 4.7f : 5.5f, leg, 2);
            link(v.knee[j], v.paw[j], 3.9f, pawColor(), 2);
            ell(v.paw[j], {6.1f, 4.7f, 3.6f}, pawColor(), 2);
        }
        ell(v.body, v.bodyR, p.fur, 1, pitch({1, 0, 0}, v.bodyPitch), {0, 1, 0},
            pitch({0, 0, 1}, v.bodyPitch), 1);
        if (kind == Calico)
            ell(v.chest, v.chestR, p.cream, 1);
        else
            ell(v.chest, v.chestR, p.fur, 1, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 1);
        auto headPoint = [&](V a) { return v.head + pitch(a, v.headPitch); };
        for (int s = -1; s <= 1; s += 2) {
            V a = headPoint({1, s * 6.f, 10}), b = headPoint({1, s * 19.f, 10}),
              tip = headPoint({-1 - 10 * v.earFold, s * (17.f + 5 * v.earFold), 27 - 13 * v.earFold}),
              rear = headPoint({-8, s * 13.f, 9});
            const unsigned ear = earColor(s);
            tri(a, b, tip, ear);
            tri(a, rear, tip, ear);
            tri(b, rear, tip, ear);
            tri(a, b, rear, ear);
            V mid = (a + b + tip) * (1.f / 3), off = pitch({.12f, 0, 0}, v.headPitch);
            tri(mid + (a - mid) * .68f + off, mid + (b - mid) * .68f + off, mid + (tip - mid) * .68f + off,
                p.pink);
        }
        for (int i = 0; i < 2; i++) {
            eyeN[i] = unit({.79f, i ? .62f : -.62f, .07f});
            eyeLat[i] = unit(cross({0, 0, 1}, eyeN[i]));
            eyeUp[i] = cross(eyeN[i], eyeLat[i]);
            V n = eyeN[i], e = project(headPoint({15.8f * n.x, 19.1f * n.y, 17.6f * n.z}));
            float dx = track ? lookX - e.x : co * 100, dy = track ? lookY - e.y : si * 50;
            float len = maxf(18, sqrtf(dx * dx + dy * dy));
            V la = rot(pitch(eyeLat[i], v.headPitch)), up = rot(pitch(eyeUp[i], v.headPitch));
            float ll = maxf(.25f, sqrtf(la.x * la.x + la.y * la.y)),
                  ul = maxf(.25f, sqrtf(up.x * up.x + up.y * up.y));
            pupilU[i] = clampf((dx * la.x + dy * la.y) / (len * ll) * .17f, -.17f, .17f);
            pupilV[i] = clampf((dx * up.x + dy * up.y) / (len * ul) * .13f, -.13f, .13f);
        }
        ell(v.head, {15.8f, 19.1f, 17.6f}, p.fur, 5, pitch({1, 0, 0}, v.headPitch), {0, 1, 0},
            pitch({0, 0, 1}, v.headPitch), 2);
        prepareOutline();
        if (outW == N) {
            resolveLarge(out, v);
            return;
        }
        for (int y = 0; y < W; y++)
            for (int x = 0; x < W; x++) {
                unsigned a = sample(x * 2, y * 2), b = sample(x * 2 + 1, y * 2),
                         c = sample(x * 2, y * 2 + 1), d = sample(x * 2 + 1, y * 2 + 1);
                unsigned rb = ((a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff)) >> 2,
                         ga = (((a >> 8) & 0xff00ff) + ((b >> 8) & 0xff00ff) + ((c >> 8) & 0xff00ff) +
                               ((d >> 8) & 0xff00ff)) >>
                              2;
                out[y * W + x] = (rb & 0xff00ff) | ((ga & 0xff00ff) << 8);
            }
        if (hissFx > .05f)
            hissOverlay(out, v);
    }
};
} // namespace live
