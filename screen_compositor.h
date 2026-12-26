#pragma once
// OS-neutral, premultiplied BGRA compositor. One bounded canvas per display.
// The simulation keeps owning the 112x112 sprite pixels; the display backend
// owns windows. A sprite crossing a monitor edge contributes to both canvases.
namespace compositor {
using Rect = deskLayer::Rect;
inline int low(int a, int b) {
    return a < b ? a : b;
}
inline int high(int a, int b) {
    return a > b ? a : b;
}
inline bool valid(Rect r) {
    return r.l < r.r && r.t < r.b;
}
inline bool equal(Rect a, Rect b) {
    return a.l == b.l && a.t == b.t && a.r == b.r && a.b == b.b;
}
inline Rect intersect(Rect a, Rect b) {
    return {high(a.l, b.l), high(a.t, b.t), low(a.r, b.r), low(a.b, b.b)};
}
inline Rect unite(Rect a, Rect b) {
    if (!valid(a))
        return b;
    if (!valid(b))
        return a;
    return {low(a.l, b.l), low(a.t, b.t), high(a.r, b.r), high(a.b, b.b)};
}
struct Tile {
    Rect r;
    const unsigned* pixels;
    unsigned revision;
    int index;
    int sourceSize = 0;
};
inline unsigned over(unsigned src, unsigned dst) {
    unsigned a = src >> 24;
    if (!a)
        return dst;
    if (a == 255 || !dst)
        return src;
    unsigned inv = 255 - a;
    unsigned r = (src & 255) + ((dst & 255) * inv + 127) / 255,
             g = ((src >> 8) & 255) + (((dst >> 8) & 255) * inv + 127) / 255,
             b = ((src >> 16) & 255) + (((dst >> 16) & 255) * inv + 127) / 255,
             al = a + ((dst >> 24) * inv + 127) / 255;
    return (al << 24) | (b << 16) | (g << 8) | r;
}
inline Rect bounds(Rect screen, const Tile* t, int n) {
    Rect r = {};
    for (int i = 0; i < n; i++) {
        Rect p = intersect(screen, t[i].r);
        if (valid(p))
            r = unite(r, p);
    }
    return r;
}
// Only the relevant occlusion rectangles affect this monitor's dirty state.
inline unsigned hash(unsigned h, unsigned v) {
    return (h ^ v) * 16777619u;
}
inline unsigned signature(Rect box, const Tile* t, int n, const Rect* masks, int nm) {
    unsigned h = 2166136261u;
    for (int i = 0; i < n; i++)
        if (valid(intersect(box, t[i].r))) {
            h = hash(h, t[i].index);
            h = hash(h, t[i].revision);
            h = hash(h, t[i].r.l);
            h = hash(h, t[i].r.t);
        }
    for (int i = 0; i < nm; i++) {
        Rect r = intersect(box, masks[i]);
        if (valid(r)) {
            h = hash(h, r.l);
            h = hash(h, r.t);
            h = hash(h, r.r);
            h = hash(h, r.b);
        }
    }
    return h;
}
inline unsigned fragmentSignature(Rect b, const Tile& t, const Rect* masks, int nm) {
    unsigned h = 2166136261u;
    h = hash(h, t.revision);
    h = hash(h, t.sourceSize);
    h = hash(h, t.r.r - t.r.l);
    h = hash(h, t.r.b - t.r.t);
    h = hash(h, b.l - t.r.l);
    h = hash(h, b.t - t.r.t);
    h = hash(h, b.r - t.r.l);
    h = hash(h, b.b - t.r.t);
    for (int i = 0; i < nm; i++) {
        auto r = intersect(b, masks[i]);
        if (valid(r)) {
            h = hash(h, r.l - b.l);
            h = hash(h, r.t - b.t);
            h = hash(h, r.r - b.l);
            h = hash(h, r.b - b.t);
        }
    }
    return h;
}
inline unsigned lerpPixel(unsigned a, unsigned b, unsigned f) {
    unsigned o = 0;
    for (int c = 0; c < 32; c += 8)
        o |= (((((a >> c) & 255) * (256 - f) + ((b >> c) & 255) * f + 128) >> 8) << c);
    return o;
}
inline unsigned scaledPixel(const Tile& t, int x, int y) {
    int n = t.sourceSize, w = t.r.r - t.r.l, h = t.r.b - t.r.t;
    if (!n || (w == n && h == n))
        return t.pixels[y * w + x];
    int fx = high(0, low((n - 1) * 256, ((2 * x + 1) * n * 128) / w - 128)),
        fy = high(0, low((n - 1) * 256, ((2 * y + 1) * n * 128) / h - 128));
    int x0 = fx >> 8, y0 = fy >> 8, x1 = low(n - 1, x0 + 1), y1 = low(n - 1, y0 + 1);
    return lerpPixel(lerpPixel(t.pixels[y0 * n + x0], t.pixels[y0 * n + x1], fx & 255),
                     lerpPixel(t.pixels[y1 * n + x0], t.pixels[y1 * n + x1], fx & 255), fy & 255);
}
inline void compose(unsigned* out, int stride, Rect box, const Tile* t, int n, const Rect* masks, int nm) {
    for (int y = 0; y < box.b - box.t; y++)
        for (int x = 0; x < box.r - box.l; x++)
            out[y * stride + x] = 0;
    for (int i = 0; i < n; i++) {
        Rect r = intersect(box, t[i].r);
        if (!valid(r) || !t[i].pixels)
            continue;
        int sw = t[i].r.r - t[i].r.l;
        for (int y = r.t; y < r.b; y++) {
            unsigned* dst = out + (y - box.t) * stride + r.l - box.l;
            if (!t[i].sourceSize || (t[i].sourceSize == sw && t[i].sourceSize == t[i].r.b - t[i].r.t)) {
                const unsigned* src = t[i].pixels + (y - t[i].r.t) * sw + r.l - t[i].r.l;
                for (int x = r.l; x < r.r; x++, src++, dst++)
                    *dst = over(*src, *dst);
            } else
                for (int x = r.l; x < r.r; x++, dst++)
                    *dst = over(scaledPixel(t[i], x - t[i].r.l, y - t[i].r.t), *dst);
        }
    }
    // Conservative rectangular masks are only needed for ordinary windows that
    // are BELOW the selected desktop anchor (otherwise DWM occludes naturally).
    for (int i = 0; i < nm; i++) {
        Rect r = intersect(box, masks[i]);
        if (!valid(r))
            continue;
        for (int y = r.t; y < r.b; y++)
            for (int x = r.l; x < r.r; x++)
                out[(y - box.t) * stride + x - box.l] = 0;
    }
}
} // namespace compositor
