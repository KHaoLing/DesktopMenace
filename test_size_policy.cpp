#include <cassert>
#include <cstdio>
#include <vector>
#include "size_policy.h"
#include "screens.h"
#include "desktop_layer.h"
#include "screen_compositor.h"
#include "live_rig.h"
static live::Rig rig;
static unsigned px[224 * 224];
int main() {
    using namespace sizing;
    assert(sizing::pixels(96, 1) == 112 && sizing::pixels(144, 1) == 168 && sizing::pixels(192, 1) == 224 &&
           sizing::pixels(240, 1) == 280);
    assert(sizing::pixels(96, 0) == 84 && sizing::pixels(96, 2) == 112 && sizing::pixels(96, 3) == 112 &&
           sizing::pixels(384, 3) == 336);
    assert(normalizePreset(0) == 0 && normalizePreset(1) == 1 && normalizePreset(2) == 1 &&
           normalizePreset(3) == 1 && normalizePreset(-1) == 1 && normalizePreset(99) == 1);
    assert(sizing::pixels(144, 0) == 126 && sizing::pixels(192, 0) == 168);
    assert(sizing::pixels(0, 1) == 112 && fit(800, 600) < 224);
    for (int size : {84, 112, 168, 224, 280, 336}) {
        int reserved = 336;
        assert(offsetX(reserved, size) >= 0 && offsetX(reserved, size) + size <= reserved &&
               offsetY(reserved, size) >= 0 && offsetY(reserved, size) + size <= reserved);
    }
    // Exact end sizes, monotone interpolation and a reversal mid-transition.
    DisplaySize display{};
    display.update(112, 168, 1000);
    display.update(168, 168, 1010);
    assert(display.value == 112);
    for (int i = 1; i <= 150; ++i) {
        const int previous = display.value;
        display.update(168, 168, 1010 + i);
        assert(display.value >= previous && display.value <= previous + 1 && display.value <= 168);
        if (i == 75)
            assert(display.value == 140);
    }
    assert(display.value == 168);
    display.update(112, 168, 1200);
    display.update(112, 168, 1275);
    assert(display.value == 140);
    display.update(168, 168, 1275);
    assert(display.value == 140);
    display.update(168, 168, 1350);
    assert(display.value == 154);
    display.update(112, 112, 1351); // monitor unplugged while scaling
    assert(display.value == 112);
    display.update(336, 336, 1500);
    display.update(336, 336, 5000);
    assert(display.value == 336);
    ScreenLayout layout;
    layout.add({0, 0, 1920, 1040}, {0, 0, 1920, 1080});
    layout.add({1920, 0, 4480, 1400}, {1920, 0, 4480, 1440});
    layout.scale = 2;
    CAT_GAP = 228;
    layout.build();
    assert(layout.segment({1500, 400}, {2100, 400}));
    const Pos origin[] = {{0, 0}};
    assert(!freePosition({200, 0}, origin, 1, -1));
    assert(freePosition({228, 0}, origin, 1, -1));
    int frames = 0;
    for (int k = 0; k < live::CoatCount; k++)
        for (int m = 0; m <= live::Sit; m++)
            for (int i = 0; i < 16; i++) {
                auto p = live::makePose(m, 4, i + .2f, .5f, .2f);
                rig.renderPose(px, k, p, i + .2f, 96, 60, true, 224);
                unsigned antialiased = 0;
                for (auto v : px) {
                    unsigned a = v >> 24;
                    assert((v & 255) <= a && ((v >> 8) & 255) <= a && ((v >> 16) & 255) <= a);
                    // Ignore the uniform 40/255 ground shadow.
                    antialiased += (a > 40 && a < 255);
                }
                assert(antialiased > 200);
                frames++;
            }
    // Constant areas stay exact; a single opaque neighbor on transparent
    // background contributes its premultiplied color as well as its alpha.
    static unsigned patch[live::Rig::N * 2 + 3] = {};
    unsigned* mid = patch + live::Rig::N + 1;
    assert(live::Rig::smoothEdge(mid) == 0);
    mid[-1] = 0xffff8040;
    assert(live::Rig::smoothEdge(mid) == 0x20201008);
    for (auto& v : patch)
        v = 0xff347a80;
    assert(live::Rig::smoothEdge(mid) == 0xff347a80);
    // Resampling is premultiplied-alpha safe and clips correctly across screens.
    using namespace compositor;
    for (int sz : {84, 112, 168, 224, 280, 336}) {
        Tile t = {{-sz / 2, 0, sz - sz / 2, sz}, px, 1, 0, 224};
        Rect l = {-sz / 2, 0, 0, sz}, r = {0, 0, sz - sz / 2, sz};
        std::vector<unsigned> full(sz * sz), a((l.r - l.l) * sz), b((r.r - r.l) * sz);
        compose(full.data(), sz, t.r, &t, 1, nullptr, 0);
        compose(a.data(), l.r - l.l, l, &t, 1, nullptr, 0);
        compose(b.data(), r.r - r.l, r, &t, 1, nullptr, 0);
        for (int y = 0; y < sz; y++)
            for (int x = 0; x < sz; x++) {
                auto v = full[y * sz + x];
                assert(v == (x < sz / 2 ? a[y * (sz / 2) + x] : b[y * (sz - sz / 2) + x - sz / 2]));
                unsigned alpha = v >> 24;
                assert((v & 255) <= alpha && ((v >> 8) & 255) <= alpha && ((v >> 16) & 255) <= alpha);
            }
    }
    printf("%d high-resolution poses; DPI presets, bounded reservation, scaled collision and split "
           "resampling passed.\n",
           frames);
}
