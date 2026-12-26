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
inline int percent(int preset) {
    return preset == 0 ? 75 : preset == 2 ? 125 : preset == 3 ? 150 : 100;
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
} // namespace sizing
