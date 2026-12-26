#pragma once
#include "runtime_policy.h"
#include "screens.h"
#include "win_desktop.h"

namespace platform {
// Query the shell on focus changes and at most four times a second otherwise.
// A fullscreen movie need not be an exclusive Direct3D application.
struct Fullscreen {
    H previous = nullptr;
    u64 nextCheck = 0;
    runtime::Rendering mode = runtime::Normal;

    void reset() {
        previous = nullptr;
        nextCheck = 0;
        mode = runtime::Normal;
    }

    static int coveredDisplays(H fg, const ScreenLayout& screens) {
        RECT client = {};
        if (!GetClientRect(fg, &client))
            return 0;
        POINT a = {client.left, client.top}, b = {client.right, client.bottom};
        if (!ClientToScreen(fg, &a) || !ClientToScreen(fg, &b))
            return 0;
        // Test the client area against the physical display, not the work
        // area or outer resize borders of a normal maximized window.
        int covered = 0;
        for (int i = 0; i < screens.n; ++i) {
            auto r = screens.physical[i];
            if (a.x <= r.l && a.y <= r.t && b.x >= r.r && b.y >= r.b)
                ++covered;
        }
        return covered;
    }

    runtime::Rendering update(u64 now, H fg, bool desktopActive, const ScreenLayout& screens) {
        if (desktopActive || !fg || !screens.n) {
            reset();
            return mode;
        }
        if (fg == previous && now < nextCheck)
            return mode;
        previous = fg;
        nextCheck = now + runtime::RestMs;
        mode = runtime::Normal;
        if (!IsWindowVisible(fg) || IsIconic(fg) || cloak(fg))
            return mode;

        // QUERY_USER_NOTIFICATION_STATE. QUNS_BUSY alone can also mean a
        // different application is busy, so it is not a fullscreen signal.
        constexpr int NotPresent = 1, Direct3D = 3, Presentation = 4;
        int state = 0;
        if (SHQueryUserNotificationState(&state) != 0)
            state = 0;
        const int covered = coveredDisplays(fg, screens);
        const bool immersive = state == Direct3D || state == Presentation;
        if (state == NotPresent || covered == screens.n || (immersive && screens.n == 1))
            mode = runtime::Hidden;
        else if (covered || immersive)
            mode = runtime::Reduced; // other monitors may still show cats
        return mode;
    }
};
} // namespace platform
