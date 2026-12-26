// Offline diagnostic: uses the current live renderer and runtime pose blend.
#include <cstdio>
#include "../live_rig.h"
static live::Rig rig;
static unsigned pixels[112 * 112];
int main(int argc, char**) {
    rig.layeredHiss = argc > 1;
    constexpr float headings[] = {0, 4, 8, 12, 2, 6, 10, 14};
    // 0.90 s Hiss, 0.26 s transition in/out, sampled at 60 Hz.
    for (int f = 0; f <= 70; ++f) {
        float t = f / 60.f;
        for (float h : headings) {
            auto prior = live::makePose(live::Stand, 0, h, 0, 0);
            auto target = live::makePose(live::Hiss, 0, h, t < .9f ? t : .9f, 0);
            auto pose = t < .9f ? live::blend(prior, target, t / .26f)
                                : live::blend(target, live::makePose(live::Stand, 0, h, t - .9f, 0), (t - .9f) / .26f);
            rig.renderPose(pixels, live::Ginger, pose, h, 56, 45, false);
            if (fwrite(pixels, sizeof(unsigned), 112 * 112, stdout) != 112 * 112) return 1;
        }
    }
    return 0;
}
