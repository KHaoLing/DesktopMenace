#pragma once
#include "winmini.h"

namespace platform {
// Store all seven fields in one versioned REG_BINARY value. Keep the layout
// fixed for V1. A failed save must not leave a mix of old and new fields.
struct Preferences {
    int count = 1, kind = 0, follow = 1, social = 1, mischief = 30, speed = 1, size = 1;
};
static_assert(sizeof(Preferences) == 28, "PreferencesV1 uses seven 32-bit integers");

struct Settings {
    static constexpr W Name[] = L"PreferencesV1";
    bool canSave = true;

    Preferences load() {
        H key = nullptr;
        L status = RegOpenKeyExW(currentUser(), appKey, 0, 1, &key);
        if (status == 0) {
            Preferences values;
            D type = 0, bytes = sizeof(values);
            status = RegQueryValueExW(key, Name, nullptr, &type, (unsigned char*)&values, &bytes);
            RegCloseKey(key);
            if (status == 0 && type == 3 && bytes == sizeof(values))
                return values;
        }
        // Do not overwrite unreadable preferences (for example, access denied).
        canSave = status == 2 || status == 0 || status == 234;
        return legacy();
    }

    bool save(const Preferences& values) const {
        H key = nullptr;
        if (!canSave || RegCreateKeyExW(currentUser(), appKey, 0, nullptr, 0, 2, nullptr, &key, nullptr))
            return false;
        L status = RegSetValueExW(key, Name, 0, 3, (const unsigned char*)&values, sizeof(values));
        RegCloseKey(key);
        return status == 0;
    }

  private:
    static void readIni(const W* path, Preferences& p) {
        auto read = [path](const W* key, int fallback) {
            return (int)GetPrivateProfileIntW(L"cat", key, fallback, path);
        };
        p.count = read(L"count", p.count);
        p.kind = read(L"kind", p.kind);
        p.follow = read(L"follow", p.follow);
        p.social = read(L"social", p.social);
        p.mischief = read(L"mischief", p.mischief);
        p.speed = read(L"speed", p.speed);
        p.size = read(L"size", p.size);
    }

    static u64 modified(const W* path) {
        FileAttributes attrs = {};
        if (!*path || !GetFileAttributesExW(path, 0, &attrs) || (attrs.flags & 16))
            return 0;
        u64 stamp = (u64)attrs.writeHigh << 32 | attrs.writeLow;
        return stamp ? stamp : 1;
    }

    static Preferences legacy() {
        // Never probe by creating files or directories. Old read-only installs
        // could have both copies, with newer overrides in LocalAppData.
        static W portable[1024], local[320];
        constexpr W file[] = L"DesktopMenace.ini";
        D n = GetModuleFileNameW(nullptr, portable, 1024);
        if (n >= 1024)
            n = 0;
        while (n && portable[n - 1] != L'\\')
            --n;
        if (n && n + sizeof(file) / sizeof(W) <= 1024) {
            for (W ch : file)
                portable[n++] = ch;
        } else
            portable[0] = 0;
        // SHGetFolderPathW returns at most MAX_PATH characters.
        if (SHGetFolderPathW(nullptr, 0x1c, nullptr, 0, local) == 0 && *local) {
            unsigned i = 0;
            while (local[i])
                ++i;
            if (local[i - 1] != L'\\')
                local[i++] = L'\\';
            for (W ch : L"DesktopMenace\\DesktopMenace.ini")
                local[i++] = ch;
        } else
            local[0] = 0;
        Preferences p;
        u64 a = modified(portable), b = modified(local);
        if (a && b > a)
            readIni(portable, p);
        if (b)
            readIni(local, p);
        if (a && a >= b)
            readIni(portable, p);
        return p;
    }
};
} // namespace platform
