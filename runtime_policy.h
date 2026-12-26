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
// Detect a pointer drag that started on the desktop, then rebuild only our own
// presentation windows after Explorer has had a short opportunity to settle.
// No Explorer messages, hooks, reparenting or changes to cat simulation state.
struct DesktopDragRecovery {
    bool down = false, fromDesktop = false, moved = false, pending = false;
    int startX = 0, startY = 0;
    unsigned long long due = 0;
    static constexpr unsigned SettleMs = 150;
    bool update(unsigned long long now, bool pressed, bool desktopStart, int x, int y) {
        if (pressed && !down) {
            fromDesktop = desktopStart;
            moved = false;
            startX = x;
            startY = y;
        }
        if ((down || pressed) && fromDesktop) {
            const long long dx = (long long)x - startX, dy = (long long)y - startY;
            if (dx >= 4 || dx <= -4 || dy >= 4 || dy <= -4)
                moved = true;
        }
        if (!pressed && down && ((fromDesktop && moved) || pending)) {
            pending = true;
            due = now + SettleMs;
        }
        down = pressed;
        if (!down && pending && now >= due) {
            pending = false;
            return true;
        }
        return false;
    }
    void reset() { *this = {}; }
};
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
