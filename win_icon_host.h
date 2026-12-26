#pragma once
#include "winmini.h"

namespace platform {
inline bool sameClass(H h, const W* target) {
    W name[64] = {};
    if (!h || !GetClassNameW(h, name, 64))
        return false;
    int i = 0;
    while (name[i] && name[i] == target[i])
        ++i;
    return name[i] == target[i];
}
inline bool belongsTo(H h, D pid) {
    D actual = 0;
    return h && pid && GetWindowThreadProcessId(h, &actual) && actual == pid;
}
inline unsigned cloak(H h) {
    D d = 0;
    return h && DwmGetWindowAttribute(h, 14, &d, sizeof(d)) >= 0 ? (unsigned)d : 0;
}

// Explorer has used both Progman -> DefView and WorkerW -> DefView.
// An empty wallpaper WorkerW, a folder view and a lookalike from another
// process are not desktop hosts. Never send Explorer a private message.
struct IconHost {
    H root = nullptr, view = nullptr;
    D pid = 0;
    // Some shell builds composite the icon view separately. When its list
    // is present, render inside that view and travel with it across roots.
    H list = nullptr;
    H parent() const { return list ? view : root; }
    bool matches(H shell, D shellPid) const {
        return root && view && pid == shellPid && belongsTo(root, pid) && belongsTo(view, pid) &&
               (root == shell || sameClass(root, L"WorkerW")) && GetAncestor(root, 2) == root &&
               GetAncestor(view, 1) == root && sameClass(view, L"SHELLDLL_DefView") &&
               (!list || (belongsTo(list, pid) && GetAncestor(list, 1) == view &&
                          sameClass(list, L"SysListView32")));
    }
    bool visible() const {
        return root && IsWindowVisible(parent()) && !IsIconic(root) && !cloak(root);
    }
    static IconHost find(H shell, D shellPid) {
        if (!shell || !shellPid || !belongsTo(shell, shellPid) || !sameClass(shell, L"Progman"))
            return {};
        IconHost hidden;
        H worker = nullptr;
        for (int i = 0; i < 256; ++i) {
            H candidate = i == 0 ? shell : worker;
            if (belongsTo(candidate, shellPid)) {
                H icons = FindWindowExW(candidate, nullptr, L"SHELLDLL_DefView", nullptr);
                IconHost host{candidate, icons, shellPid};
                if (host.matches(shell, shellPid)) {
                    H list = FindWindowExW(icons, nullptr, L"SysListView32", nullptr);
                    if (list && belongsTo(list, shellPid) && IsWindowVisible(icons))
                        host.list = list;
                    if (host.visible())
                        return host;
                    hidden = host;
                }
            }
            H next = FindWindowExW(nullptr, worker, L"WorkerW", nullptr);
            if (!next || next == worker)
                break;
            worker = next;
        }
        return hidden;
    }
    // A child inherits the input and stacking domain of the desktop. It can
    // only move ahead of its siblings. Leave other cats in their current order.
    bool aboveView(H sprite) const {
        H h = sprite;
        for (int i = 0; i < 256; ++i) {
            H next = GetWindow(h, 2); // GW_HWNDNEXT within this parent
            if (next == (list ? list : view))
                return true;
            if (!next || next == h || next == sprite)
                return false;
            h = next;
        }
        return false;
    }
    bool position(int x, int y, int w, int h, POINT& origin) const {
        origin = {x, y};
        RECT client = {};
        return ScreenToClient(parent(), &origin) && GetClientRect(parent(), &client) &&
               origin.x >= client.left && origin.y >= client.top &&
               origin.x + w <= client.right && origin.y + h <= client.bottom;
    }
    H create(H instance, int w, int h, u32& error) const {
        // Different DPI contexts on a cross-process CreateWindow can reset
        // DPI awareness for the whole process. Match Explorer only for this call.
        using ContextFn = H (*)(H);
        H user = GetModuleHandleW(L"user32.dll");
        auto context = (ContextFn)GetProcAddress(user, "GetWindowDpiAwarenessContext");
        auto set = (ContextFn)GetProcAddress(user, "SetThreadDpiAwarenessContext");
        H prior = nullptr;
        if (context || set) {
            H target = context ? context(parent()) : nullptr;
            if (!target || !set || !(prior = set(target))) {
                error = (u32)GetLastError();
                return nullptr;
            }
        }
        constexpr D child = 0x40000000u, clipSiblings = 0x04000000u;
        constexpr D layered = 0x80000, transparent = 0x20, noNotify = 4, noActivate = 0x08000000;
        H result = CreateWindowExW(layered | transparent | noNotify | noActivate, L"DM.Sprite",
                                   L"Desktop Menace Screen", child | clipSiblings, 0, 0, w, h,
                                   parent(), nullptr, instance, nullptr);
        error = result ? 0 : (u32)GetLastError();
        if (prior)
            set(prior);
        return result;
    }
};
} // namespace platform
