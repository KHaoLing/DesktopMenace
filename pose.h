#pragma once
// Included inside namespace live after V and the elementary math functions.
// All poses use the same joints and surfaces as locomotion. Coordinates are
// in body space, not screen space; interpolation is performed before projection.
enum PoseMode {
    Stand,
    Walk,
    Run,
    Pounce,
    Sleep,
    Hiss,
    Swat,
    Crouch,
    Groom,
    Stretch,
    Fight,
    Sniff,
    Peek,
    Sit
};
struct Pose {
    V body, bodyR, chest, chestR, head, hip[4], knee[4], paw[4], tail[5];
    float bodyPitch, headPitch, earFold, eyeOpen, mouth, tongue, hissFx;
};
inline float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
inline V mix(V a, V b, float t) {
    return a + (b - a) * t;
}
inline float ease(float t) {
    t = clampf(t, 0, 1);
    return t * t * (3 - 2 * t);
}
inline Pose blend(const Pose& a, const Pose& b, float t) {
    t = ease(t);
    Pose r{};
    r.body = mix(a.body, b.body, t);
    r.bodyR = mix(a.bodyR, b.bodyR, t);
    r.chest = mix(a.chest, b.chest, t);
    r.chestR = mix(a.chestR, b.chestR, t);
    r.head = mix(a.head, b.head, t);
    for (int j = 0; j < 4; j++) {
        r.hip[j] = mix(a.hip[j], b.hip[j], t);
        r.knee[j] = mix(a.knee[j], b.knee[j], t);
        r.paw[j] = mix(a.paw[j], b.paw[j], t);
    }
    for (int j = 0; j < 5; j++)
        r.tail[j] = mix(a.tail[j], b.tail[j], t);
    r.bodyPitch = mix(a.bodyPitch, b.bodyPitch, t);
    r.headPitch = mix(a.headPitch, b.headPitch, t);
    r.earFold = mix(a.earFold, b.earFold, t);
    r.eyeOpen = mix(a.eyeOpen, b.eyeOpen, t);
    r.mouth = mix(a.mouth, b.mouth, t);
    r.tongue = mix(a.tongue, b.tongue, t);
    r.hissFx = mix(a.hissFx, b.hissFx, t);
    return r;
}
inline V pitch(V v, float a) {
    float c = cosf(a), s = sinf(a);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}
inline float cycle(float t) {
    return t - (int)t;
}
inline void setLeg(Pose& p, int j, V hip, V paw, float bend) {
    p.hip[j] = hip;
    p.paw[j] = paw;
    p.knee[j] = (hip + paw) * .5f;
    p.knee[j].x += bend;
    p.knee[j].z = maxf(4.5f, p.knee[j].z);
}
inline void crouched(Pose& p, float z, float headX, float headZ) {
    p.body = {0, 0, z};
    p.bodyR = {25, 13.4f, 11};
    p.chest = {15, 0, z + 1};
    p.chestR = {12, 12, 10};
    p.head = {headX, 0, headZ};
    for (int j = 0; j < 4; j++) {
        bool fore = j >= 2;
        float s = j % 2 ? 1.f : -1.f, x = fore ? 14.f : -15.f;
        setLeg(p, j, {x, s * 7.2f, z - 2}, {x + (fore ? 7 : 4), s * 9, 3.4f}, fore ? 2 : -5);
    }
}
inline Pose makePose(int mode, float phase, float h, float seconds = 0, float seed = 0) {
    Pose p{};
    p.eyeOpen = 1;
    bool run = mode == Run, moving = mode == Walk || run, jumping = mode == Pounce;
    float t = phase / 8;
    float a = h * PI / 8, fx = cosf(a), fy = sinf(a) * 2, nn = sqrtf(fx * fx + fy * fy), co = fx / nn,
          si = fy / nn;
    float bob = run      ? 1.5f * cosf(t * 4 * PI)
                : moving ? .6f * cosf(t * 4 * PI)
                         : 0,
          leap = jumping ? 9 * sinf(PI * t) : 0, stretch = run ? 2.8f * cosf(t * TAU) : 0,
          bz = 21 + bob + leap;
    p.body = {0, 0, bz};
    p.bodyR = {25 + stretch, 13.4f, 14.1f};
    p.chest = {15, 0, bz + 4};
    p.chestR = {12, 12, 12.5f};
    p.head = {21 + stretch * .4f, 0, 35 + bob + leap};
    V tail[5] = {{-19 - stretch, 0, bz + 1},
                 {-28 - stretch, 0, bz + 4},
                 {-35 - stretch, 2 * sinf(t * TAU), bz + 10},
                 {-35 - stretch, 4 * sinf(t * TAU), bz + 20},
                 {-30 - stretch, 5 * sinf(t * TAU), bz + 25}};
    for (int j = 0; j < 5; j++)
        p.tail[j] = tail[j];
    float proj = sqrtf(co * co + .25f * si * si),
          stride = minf((run ? 80.f : 36.f) / proj, run ? 72.f : 42.f), duty = run ? .39f : .63f;
    const float rp[4] = {.13f, .25f, .65f, .77f}, wp[4] = {0, .5f, .75f, .25f};
    for (int j = 0; j < 4; j++) {
        bool fore = j >= 2;
        float sy = j % 2 ? 9.f : -9.f, anchor = (fore ? 14.f : -15.f) + stretch * (fore ? .5f : -.5f),
              ph = cycle(t + (run ? rp[j] : wp[j])), span = stride * duty, lift = 0, dx = 0;
        if (moving) {
            if (ph < duty)
                dx = span * .5f - stride * ph;
            else {
                float u = (ph - duty) / (1 - duty);
                dx = -span * .5f + span * u * u * (3 - 2 * u);
                lift = (run ? 9.f : 5.f) * sinf(PI * u);
            }
        }
        if (jumping) {
            dx = fore ? 9 : -7;
            lift = leap;
        }
        setLeg(p, j, {anchor, sy * .8f, bz - 2}, {anchor + dx, sy, 3.4f + lift}, fore ? 3 : -5);
        p.knee[j].z = maxf(8, p.knee[j].z);
    }
    if (mode <= Pounce)
        return p;
    float wave = sinf(TAU * cycle(seconds * .65f + seed)),
          breath = sinf(TAU * cycle(seconds * .35f + seed));
    if (mode == Sleep) {
        crouched(p, 10.5f + .45f * breath, 18, 13.8f + .25f * breath);
        p.bodyR = {23, 15.5f, 10.5f + .45f * breath};
        p.chest = {11, 0, 11};
        p.chestR = {13, 13, 10};
        p.headPitch = .23f;
        p.eyeOpen = 0;
        p.earFold = .22f;
        for (int j = 0; j < 4; j++) {
            float s = j % 2 ? 1.f : -1.f;
            bool fore = j >= 2;
            setLeg(p, j, {fore ? 12.f : -13.f, s * 7, 9}, {fore ? 20.f : -5.f, s * 10, 3.4f},
                   fore ? -1 : -5);
        }
        V v[5] = {{-17, 1, 11}, {-26, 9, 6}, {-20, 21, 4}, {-4, 23, 4}, {9, 16, 5}};
        for (int j = 0; j < 5; j++)
            p.tail[j] = v[j];
        return p;
    }
    if (mode == Sit || mode == Groom || mode == Peek) {
        p.body = {-5, 0, 18};
        p.bodyR = {22, 14, 14};
        p.bodyPitch = -.40f;
        p.chest = {9, 0, 27};
        p.chestR = {12, 12, 14};
        p.head = {15, 0, 41};
        p.headPitch = mode == Peek ? -.13f : 0;
        for (int j = 0; j < 4; j++) {
            float s = j % 2 ? 1.f : -1.f;
            bool fore = j >= 2;
            setLeg(p, j, {fore ? 10.f : -15.f, s * 8, fore ? 25.f : 13.f},
                   {fore ? 14.f : -6.f, s * 10, 3.4f}, fore ? 1 : -5);
        }
        V v[5] = {{-20, 0, 15}, {-31, 5, 8}, {-33, 15, 4}, {-23, 24, 4}, {-9, 23 + wave * 2, 4}};
        for (int j = 0; j < 5; j++)
            p.tail[j] = v[j];
        if (mode == Groom) {
            float lick = .5f + .5f * sinf(TAU * cycle(seconds * 2.2f));
            p.head = {18 + lick * 1.8f, -3, 35 - lick * 3};
            p.headPitch = .42f + lick * .22f;
            p.eyeOpen = .16f;
            p.tongue = lick;
            setLeg(p, 2, {10, -8, 25}, {26 + lick * 2, -8, 24 + lick * 2}, -4);
        } else {
            float blink = absf(cycle(seconds * .24f + seed) - .5f);
            p.eyeOpen = clampf(blink * 28, .03f, 1);
        }
        return p;
    }
    if (mode == Crouch || mode == Sniff) {
        crouched(p, mode == Crouch ? 13 : 17, mode == Crouch ? 23 : 26,
                 mode == Crouch ? 25 : 25 + wave * 1.5f);
        p.headPitch = mode == Sniff ? .42f : .08f;
        p.eyeOpen = mode == Crouch ? .66f : .9f;
        V v[5] = {{-20, 0, 13}, {-29, 0, 9}, {-36, 2 * wave, 7}, {-40, 4 * wave, 8}, {-38, 7 * wave, 11}};
        for (int j = 0; j < 5; j++)
            p.tail[j] = v[j];
        return p;
    }
    if (mode == Stretch) {
        float w = sinf(PI * clampf(phase / 8, 0, 1)); // full stretch then release, not cyclic.
        Pose s = p;
        s.body = {-2, 0, 19};
        s.bodyR = {28, 13, 13};
        s.bodyPitch = .22f;
        s.chest = {19, 0, 11};
        s.chestR = {13, 12, 10};
        s.head = {28, 0, 19};
        s.headPitch = .23f;
        s.eyeOpen = .12f;
        for (int j = 0; j < 4; j++) {
            bool fore = j >= 2;
            float side = j % 2 ? 1.f : -1.f;
            setLeg(s, j, {fore ? 16.f : -17.f, side * 7.5f, fore ? 12.f : 22.f},
                   {fore ? 39.f : -22.f, side * 9, 3.4f}, fore ? 1 : -5);
        }
        V v[5] = {{-21, 0, 22}, {-29, 0, 28}, {-32, 0, 36}, {-29, 3, 42}, {-24, 4, 45}};
        for (int j = 0; j < 5; j++)
            s.tail[j] = v[j];
        return blend(p, s, w);
    }
    if (mode == Hiss || mode == Fight || mode == Swat) {
        bool swat = mode == Swat;
        float u = clampf(phase / 8, 0, 1),
              strike = swat ? ease(1 - absf(u - .35f) / .30f) : .5f + .5f * sinf(TAU * cycle(seconds * 3));
        float flare = mode == Hiss    ? 1.f
                      : mode == Fight ? .55f
                                      : .18f,
              pulse = .5f + .5f * sinf(TAU * cycle(seconds * (mode == Hiss ? 4.5f : 2.1f) + seed));
        p.body = {-5, 0, 26.5f + .8f * pulse};
        p.bodyR = {24, 14.6f, 16.9f};
        p.bodyPitch = .18f * flare;
        p.chest = {9.5f, 0, 28.2f};
        p.chestR = {13, 12.4f, 13.5f};
        p.head = {18.8f, 0, 36.6f};
        p.headPitch = -.10f - .08f * flare;
        p.earFold = swat ? .48f : .95f;
        p.eyeOpen = mode == Hiss ? .36f : mode == Fight ? .42f : .56f;
        p.mouth = mode == Hiss ? 1.f : mode == Fight ? .72f : 0.f;
        p.hissFx = flare;
        for (int j = 0; j < 4; j++) {
            bool fore = j >= 2;
            float s = j % 2 ? 1.f : -1.f;
            V hip = fore ? V{9.5f, s * 8.7f, 23.5f} : V{-17.2f, s * 8.6f, 25.5f};
            V paw = fore ? V{11.8f, s * 12.2f, 3.4f} : V{-18.3f, s * 11.5f, 3.4f};
            setLeg(p, j, hip, paw, fore ? 1.5f : -5.5f);
        }
        if (mode != Hiss) {
            for (int j = 2; j < 4; j++) {
                float f = swat ? (j == 3 ? strike : 0)
                               : ease(j == 3 ? maxf(0, 2 * strike - 1) : maxf(0, 1 - 2 * strike));
                setLeg(p, j, p.hip[j], {14 + f * 25, j % 2 ? 12.2f : -12.2f, 3.4f + f * 11.5f}, 2);
            }
        }
        V v[5] = {{-21, 0, 26},
                  {-30, 0, 33},
                  {-36, wave * 4.5f, 43},
                  {-31, wave * 7.f, 53},
                  {-24, wave * 8.5f, 58}};
        for (int j = 0; j < 5; j++)
            p.tail[j] = v[j];
        return p;
    }
    return p;
}
// Every wake event receives a fresh randomized order and spacing. No permanent
// cat rank. Distinct times even when all cats have the same personality.
inline void wakeDelays(unsigned* out, int n, unsigned& rng) {
    auto next = [&]() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    if (!rng)
        rng = 0xa341316cu;
    if (n <= 0)
        return;
    int order[8];
    for (int j = 0; j < n; j++)
        order[j] = j;
    for (int j = n - 1; j > 0; j--) {
        int k = (int)(next() % (j + 1));
        int a = order[j];
        order[j] = order[k];
        order[k] = a;
    }
    unsigned t = 150 + next() % 450;
    for (int j = 0; j < n; j++) {
        out[order[j]] = t;
        t += 350 + next() % 551;
    }
    if (n > 1 && next() % 4 == 0)
        out[order[n - 1]] += 500 + next() % 1201;
}
