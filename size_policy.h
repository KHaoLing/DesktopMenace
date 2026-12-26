#pragma once
// Per-monitor effective DPI and user size preset. World collision reservation
// uses the largest active tile, so mixed-DPI boundary crossings stay disjoint.
namespace sizing {
constexpr int Base = 112, Max = 336, RasterMax = 224;
inline int min(int a, int b) {
    return a < b ? a : b;
}
inline int max(int a, int b) {
    return a > b ? a : b;
}
// Legacy 125%/150% and invalid values migrate to Standard.
inline int normalizePreset(int preset) {
    return preset == 0 ? 0 : 1;
}
inline int percent(int preset) {
    return normalizePreset(preset) == 0 ? 75 : 100;
}
inline int pixels(unsigned dpi, int preset, int limit = Max) {
    if (dpi < 48 || dpi > 768)
        dpi = 96;
    return max(48, min(limit, (int)((Base * dpi * percent(preset) + 4800) / 9600)));
}
// Keep room for eight cats even on a single ordinary small screen. A square
// exclusion box includes a few pixels of safety margin.
inline int fit(int w, int h) {
    return max(48, min(Max, max(min(w / 4, h / 2), min(w / 2, h / 4)) - 4));
}
inline int offsetX(int reserved, int actual) {
    return (reserved - actual) / 2;
}
inline int offsetY(int reserved, int actual) {
    return (reserved - actual) * 70 / 112;
}
inline int raster(int actual) {
    return actual > 112 ? 224 : 112;
}

// Visual size stays inside the fixed collision reservation. Interpolate once
// per simulation step so a split sprite has one scale on both screens.
struct DisplaySize {
    static constexpr unsigned DurationMs = 150;
    int value, from, target;
    unsigned long long started;

    void update(int desired, int reserved, unsigned long long now) {
        desired = min(desired, reserved);
        if (!value || value > reserved) {
            value = from = target = desired;
            started = now;
            return;
        }
        if (desired != target) {
            from = value;
            target = desired;
            started = now;
        }
        if (value == target)
            return;
        auto elapsed = now - started;
        if (elapsed >= DurationMs) {
            value = target;
            return;
        }
        float t = (float)elapsed / DurationMs;
        t = t * t * (3 - 2 * t);
        value = min(reserved, (int)(from + (target - from) * t + .5f));
    }
};
} // namespace sizing
