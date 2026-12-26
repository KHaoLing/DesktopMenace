#include <cassert>
#include <cstdio>
#include <cmath>
#include <chrono>
#include "live_rig.h"
static live::Rig rig;
static unsigned pix[112 * 112];
static void check() {
    int solid = 0;
    for (int i = 0; i < 112 * 112; i++) {
        unsigned p = pix[i], a = p >> 24;
        assert((p & 255) <= a && ((p >> 8) & 255) <= a && ((p >> 16) & 255) <= a);
        solid += a == 255;
        if (i % 112 == 0 || i % 112 == 111 || i / 112 == 0 || i / 112 == 111)
            assert(!a);
    }
    assert(solid > 600);
}
int main(int argc, char** argv) {
    using namespace live;
    unsigned rng = 1234, delays[8], previous[8] = {};
    bool different = false;
    unsigned firstMask = 0;
    for (int round = 0; round < 500; round++) {
        int n = round < 200 ? 8 : 1 + round % 8;
        wakeDelays(delays, n, rng);
        int first = 0;
        for (int j = 0; j < n; j++) {
            assert(delays[j] >= 150 && delays[j] < 9000);
            if (delays[j] < delays[first])
                first = j;
            for (int k = 0; k < j; k++)
                assert(std::abs((int)delays[j] - (int)delays[k]) >= 350);
            if (previous[j] != delays[j])
                different = true;
            previous[j] = delays[j];
        }
        if (n == 8)
            firstMask |= 1u << first;
    }
    assert(firstMask == 255 && different);
    FILE* f = argc > 1 ? fopen(argv[1], "wb") : nullptr;
    int count = 0;
    for (int k = 0; k < live::CoatCount; k++)
        for (int mode = 0; mode <= Sit; mode++)
            for (int i = 0; i < 16; i++)
                for (int t = 0; t < 5; t++) {
                    float h = i + .375f, ph = t * 1.6f;
                    auto p = makePose(mode, ph, h, t * .19f, .123f);
                    rig.renderPose(pix, k, p, h, 96, 70, true);
                    check();
                    count++;
                    if (f && i == 0 && t == 2)
                        fwrite(pix, 4, 112 * 112, f);
                }
    if (f)
        fclose(f);
    // Each transition starts at the exact currently visible geometry. No crossfade.
    for (int a = 0; a <= Sit; a++)
        for (int b = 0; b <= Sit; b++) {
            auto p = makePose(a, 2.3f, 1.2f, .33f, .1f), q = makePose(b, 5.6f, 1.2f, .4f, .1f);
            auto s = blend(p, q, 0), e = blend(p, q, 1);
            assert(std::abs(s.head.x - p.head.x) < .0001f && std::abs(e.head.z - q.head.z) < .0001f);
            for (int j = 0; j <= 4; j++) {
                auto v = blend(p, q, j / 4.f);
                rig.renderPose(pix, 2, v, 1.2f, 100, 60, true);
                check();
                count++;
            }
        }
    printf("%d pose/transition frames; all 196 ordered pose pairs; 500 wake schedules passed.\n", count);
}
