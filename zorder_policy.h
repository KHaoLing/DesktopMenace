#pragma once
// Live Z-order policy. A skipped entry must be a sprite or provably nonvisual.
// Unknown metadata is never interpreted as invisibility.
namespace zorder {
enum Kind { Skip, Barrier, Unknown };
template <class H> struct Result { bool ok; H window; };
// Find the nearest visible normal-band predecessor. A null result is the
// normal-band ceiling (HWND_TOP); invalid/cyclic walks fail closed.
template <class H, class Next, class Classify, class Top>
Result<H> insertion(H ref, int limit, Next prev, Classify kind, Top top) {
    H h = ref;
    for (int i = 0; i < limit; ++i) {
        H n = prev(h);
        if (!n) return {true, H{}};
        if (n == h || n == ref) return {false, n};
        auto k = kind(n);
        if (k == Unknown) return {false, n};
        if (top(n)) return {true, H{}};
        if (k == Barrier) return {true, n};
        h = n;
    }
    return {false, h};
}
// A sprite must reach the real desktop root without passing any potentially
// visible non-sprite window. A different visible desktop root is a barrier too.
template <class H, class Next, class Classify, class Top>
Result<H> above(H cat, H ref, int limit, Next next, Classify kind, Top top) {
    if (!cat || !ref || cat == ref || top(cat)) return {false, cat};
    H h = cat;
    for (int i = 0; i < limit; ++i) {
        H n = next(h);
        if (!n || n == h || n == cat) return {false, n};
        if (n == ref) return {true, H{}};
        if (kind(n) != Skip) return {false, n};
        h = n;
    }
    return {false, h};
}
} // namespace zorder
