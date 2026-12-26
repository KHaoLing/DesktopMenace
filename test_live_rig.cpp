#include <cassert>
#include <cmath>
#include <cstdio>
#include <chrono>
#include "live_rig.h"
static live::Rig rig;
static unsigned pix[112 * 112], prev[112 * 112];
int main(int argc, char** argv) {
    for (int i = 0; i < 3600; i++) {
        float a = i * live::TAU / 3600, h = live::heading(std::cos(a), std::sin(a), 0);
        float err = std::remainder(h - i * 16.f / 3600, 16.f);
        assert(std::abs(err) < .001f);
    }
    assert(std::abs(live::turn(15.9f, .1f, .02f) - .1f) < .001f);
    assert(live::turn(0, 3.3f, .016f) > .4f);
    // No duplicates with eight cats, whichever coat the user selects.
    static_assert(live::Black == 0 && live::Tuxedo == 1 && live::Ginger == 2);
    static_assert(live::CoatCount >= 8);
    static unsigned sample[live::CoatCount][112 * 112];
    for (int first = 0; first < live::CoatCount; ++first) {
        bool seen[live::CoatCount] = {};
        for (int cat = 0; cat < 8; ++cat) {
            int k = live::coatFor(first, cat);
            assert(k >= 0 && k < live::CoatCount && !seen[k]);
            seen[k] = true;
        }
        rig.render(sample[first], first, live::Sit, 0, 3.5f, 56, 70, true);
        for (int earlier = 0; earlier < first; ++earlier) {
            int differences = 0;
            for (int pixel = 0; pixel < 112 * 112; ++pixel)
                differences += sample[first][pixel] != sample[earlier][pixel];
            assert(differences > 150);
        }
    }
    int n = 0;
    auto start = std::chrono::steady_clock::now();
    FILE* f = argc > 1 ? fopen(argv[1], "wb") : nullptr;
    for (int k = 0; k < live::CoatCount; k++)
        for (int i = 0; i < 360; i++) {
            float a = i * 16.f / 360;
            rig.render(pix, k, 2, 3, a, 95, 35, true);
            int opaque = 0, edge = 0;
            for (int j = 0; j < 112 * 112; j++) {
                unsigned v = pix[j], alpha = v >> 24;
                assert((v & 255) <= alpha && ((v >> 8) & 255) <= alpha && ((v >> 16) & 255) <= alpha);
                opaque += alpha == 255;
                if (j % 112 == 0 || j % 112 == 111 || j / 112 == 0 || j / 112 == 111)
                    edge += alpha > 0;
            }
            assert(opaque > 800 && edge == 0);
            if (i > 0) {
                int delta = 0;
                for (int j = 0; j < 112 * 112; j++)
                    delta += pix[j] != prev[j];
                assert(delta > 0 && delta < 1800);
            }
            for (int j = 0; j < 112 * 112; j++)
                prev[j] = pix[j];
            if (f && i % 10 == 0)
                fwrite(pix, 4, 112 * 112, f);
            n++;
        }
    if (f)
        fclose(f);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    printf("%d continuous frames; %.2f ms/frame incl. checks; premultiplied alpha, no clipping, "
           "non-identical adjacent 1-degree views, angular math passed.\n",
           n, ms / n);
    // gaze is painted into the geometry and must not be visible from the rear.
    for (int k = 0; k < live::CoatCount; k++) {
        rig.render(pix, k, 0, 0, 12, 56, 40, true);
        for (unsigned v : pix)
            assert((v & 0xffffff) != live::palettes[k].eye);
        rig.render(pix, k, 0, 0, 4, 10, 60, true);
        for (int j = 0; j < 112 * 112; j++)
            prev[j] = pix[j];
        rig.render(pix, k, 0, 0, 4, 100, 60, true);
        int changed = 0;
        for (int j = 0; j < 112 * 112; j++)
            changed += prev[j] != pix[j];
        assert(changed > 10);
    }
    puts("Rear eye occlusion and gaze response passed.");
}
