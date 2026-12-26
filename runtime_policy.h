#pragma once
namespace runtime {
constexpr unsigned ActiveMs = 16, RestMs = 250;
enum Rendering { Normal, Reduced, Hidden };
inline unsigned interval(bool paused, bool away, bool calm, Rendering mode = Normal) {
    // A fullscreen app on another monitor must not slow down visible, awake cats.
    // Full coverage is handled separately by tick(); keep the normal cadence until
    // every cat has finished its sleep transition.
    return paused ? 0 : away && (calm || mode == Hidden) ? RestMs : ActiveMs;
}
// On an HWND, SetTimer with the same ID replaces the existing timer. Keep
// the old tick source until replacement succeeds, so a failed 16/250 ms
// change can be retried without the user having to pause and resume.
template <class Stop, class Start>
inline void changeTimer(unsigned& current, unsigned requested, Stop stop, Start start) {
    if (current == requested)
        return;
    if (!requested) {
        stop();
        current = 0;
    } else if (start(requested)) {
        current = requested;
    }
}
enum SessionAction { None, Save, Exit };
inline SessionAction session(unsigned msg, bool confirmed) {
    return msg == 0x11 ? Save : msg == 0x16 && confirmed ? Exit : None;
}
} // namespace runtime
