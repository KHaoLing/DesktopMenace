#pragma once
// Focus changes alter permission and rest intent, not the current pose.
namespace rest {
using Time = unsigned long long;
inline unsigned next(unsigned& rng) {
    if (!rng)
        rng = 0xa341316cu;
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
// Fresh permutation and jitter at each departure. Earliest voluntary rest
// is 2.4-4.2s away; the last can take longer. Existing sleepers are excluded.
inline void delays(unsigned* out, int n, unsigned& rng) {
    if (n <= 0)
        return;
    int order[8];
    for (int i = 0; i < n; i++)
        order[i] = i;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(next(rng) % (i + 1)), t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
    unsigned t = 2400 + next(rng) % 1801;
    for (int i = 0; i < n; i++) {
        out[order[i]] = t;
        t += 850 + next(rng) % 1651;
    }
    if (n > 1 && next(rng) % 3 == 0)
        out[order[n - 1]] += 1500 + next(rng) % 3001;
}
inline bool due(Time now, Time deadline) {
    return deadline && now >= deadline;
}
inline bool canRest(bool away, bool idle, Time now, Time deadline, Time nextAllowed) {
    return away && idle && due(now, deadline) && now >= nextAllowed;
}
inline bool keepSleeping(bool away, bool asleep) {
    return away && asleep;
}
inline bool wakeOnReturn(bool asleep) {
    return asleep;
}
inline unsigned gap(unsigned& rng) {
    return 450 + next(rng) % 501;
}
} // namespace rest
