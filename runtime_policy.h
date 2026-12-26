#pragma once
namespace runtime {
constexpr unsigned ActiveMs = 16, RestMs = 250;
inline unsigned interval(bool paused, bool away, bool calm) {
    return paused ? 0 : away && calm ? RestMs : ActiveMs;
}
// Change cadence only when needed. Failed registration remains retryable.
template <class Stop, class Start>
inline void changeTimer(unsigned& current, unsigned requested, Stop stop, Start start) {
    if (current == requested)
        return;
    if (current)
        stop();
    current = 0;
    if (requested && start(requested))
        current = requested;
}
enum SessionAction { None, Save, Exit };
inline SessionAction session(unsigned msg, bool confirmed) {
    return msg == 0x11 ? Save : msg == 0x16 && confirmed ? Exit : None;
}
} // namespace runtime
