#pragma once
#include "winmini.h"

namespace platform {
// Keep writable copies portable. A read-only installation may still supply
// initial values, with subsequent edits stored in this Windows user's profile.
struct Settings {
    struct Entry {
        const W* key;
        unsigned value;
    };
    static constexpr unsigned Capacity = 1024;
    static constexpr W FileName[] = L"DesktopMenace.ini";
    W portable[Capacity] = {}, local[Capacity] = {};
    bool useLocal = false;

    void open() {
        const D n = GetModuleFileNameW(nullptr, portable, Capacity);
        D dir = n < Capacity ? n : 0;
        while (dir && portable[dir - 1] != L'\\')
            --dir;
        if (!dir || dir + sizeof(FileName) / sizeof(W) > Capacity) {
            portable[0] = 0; // Never write to a truncated or relative filename.
        } else {
            for (unsigned i = 0; i < sizeof(FileName) / sizeof(W); ++i)
                portable[dir + i] = FileName[i];
            // OPEN_ALWAYS, no truncation. Test actual file access, including ACLs.
            H file = CreateFileW(portable, 0x40000000, 7, nullptr, 4, 0x80, nullptr);
            if (file != (H)(LP)-1) {
                CloseHandle(file);
                return;
            }
        }
        useLocal = true;
        prepareLocal();
    }

    bool prepareLocal() {
        // CSIDL_LOCAL_APPDATA. SHGetFolderPathW returns at most MAX_PATH characters.
        W dir[260] = {};
        if (SHGetFolderPathW(nullptr, 0x1c, nullptr, 0, dir) != 0 || !dir[0])
            return false;
        unsigned i = 0;
        while (dir[i]) {
            local[i] = dir[i];
            ++i;
        }
        if (local[i - 1] != L'\\')
            local[i++] = L'\\';
        for (W ch : L"DesktopMenace")
            local[i++] = ch;
        if (!CreateDirectoryW(local, nullptr) && GetLastError() != 183) {
            local[0] = 0;
            return false;
        }
        local[i - 1] = L'\\';
        for (W ch : FileName)
            local[i++] = ch;
        return true;
    }

    int read(const W* key, int initial) const {
        if (*portable)
            initial = (int)GetPrivateProfileIntW(L"cat", key, initial, portable);
        if (useLocal && *local)
            initial = (int)GetPrivateProfileIntW(L"cat", key, initial, local);
        return initial;
    }

    template <unsigned N> static bool writeAll(const W* path, const Entry (&entries)[N]) {
        for (auto& entry : entries) {
            W number[11] = {};
            unsigned v = entry.value, i = 10;
            do {
                number[--i] = L'0' + v % 10;
                v /= 10;
            } while (v);
            if (!WritePrivateProfileStringW(L"cat", entry.key, number + i, path))
                return false;
        }
        return true;
    }

    template <unsigned N> bool save(const Entry (&entries)[N]) {
        if (!useLocal && *portable && writeAll(portable, entries))
            return true;
        // Access can change after startup, even halfway through a save.
        // Retry the entire set and keep using the selected location.
        useLocal = true;
        return (*local || prepareLocal()) && writeAll(local, entries);
    }
};
} // namespace platform
