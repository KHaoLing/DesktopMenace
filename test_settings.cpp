#define API extern "C"
#include "win_settings.h"
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <map>
#include <string>

using Text = std::wstring;
static const Text exe = L"C:\\Apps\\桌面猫\\Desktop Menace.exe";
static const Text portable = L"C:\\Apps\\桌面猫\\DesktopMenace.ini";
static const Text profile = L"C:\\Users\\小张\\AppData\\Local";
static const Text localDir = profile + L"\\DesktopMenace";
static const Text local = localDir + L"\\DesktopMenace.ini";
static Text location = exe;
static bool writable = true, profileReady = true, localWritable = true, directoryExists = false;
static int failAt = 0, portableWrites = 0, localWrites = 0, openHandles = 0;
static std::map<Text, std::map<Text, unsigned>> files;

extern "C" {
D GetModuleFileNameW(H, W* out, D cap) {
    std::wcsncpy(out, location.c_str(), cap);
    return location.size() < cap ? location.size() : cap;
}
H CreateFileW(const W* path, D, D, void*, D mode, D, H) {
    assert(path == portable && mode == 4);
    if (!writable)
        return (H)(LP)-1;
    openHandles++;
    return (H)1;
}
B CloseHandle(H h) {
    assert(h == (H)1 && openHandles == 1);
    --openHandles;
    return 1;
}
HR SHGetFolderPathW(H, I type, H, D, W* out) {
    assert(type == 0x1c);
    if (!profileReady)
        return -1;
    std::wcscpy(out, profile.c_str());
    return 0;
}
B CreateDirectoryW(const W* path, void*) {
    assert(path == localDir);
    if (!localWritable || directoryExists)
        return 0;
    directoryExists = true;
    return 1;
}
D GetLastError() {
    return directoryExists ? 183 : 5;
}
U GetPrivateProfileIntW(const W* section, const W* key, I def, const W* path) {
    assert(Text(section) == L"cat" && (path == portable || path == local));
    auto& values = files[path];
    return values.count(key) ? values.at(key) : def;
}
B WritePrivateProfileStringW(const W* section, const W* key, const W* value, const W* path) {
    assert(Text(section) == L"cat");
    if (path == portable) {
        if (++portableWrites == failAt || !writable)
            return 0;
    } else {
        assert(path == local && directoryExists);
        ++localWrites;
        if (!localWritable)
            return 0;
    }
    files[path][key] = std::stoul(value);
    return 1;
}
}

int main() {
    using platform::Settings;
    const Settings::Entry values[] = {{L"count", 8}, {L"kind", 0}, {L"mischief", 90}};
    Settings portableCopy;
    portableCopy.open();
    assert(!openHandles && portableCopy.read(L"count", 1) == 1);
    assert(portableCopy.save(values));
    assert(files[portable][L"count"] == 8 && portableWrites == 3 && !directoryExists);
    // A pre-existing read-only INI seeds the first per-user save.
    writable = false;
    Settings readOnly;
    readOnly.open();
    assert(readOnly.read(L"count", 1) == 8 && directoryExists);
    const Settings::Entry changed[] = {{L"count", 2}, {L"kind", 5}, {L"mischief", 30}};
    assert(readOnly.save(changed) && localWrites == 3 && portableWrites == 3);
    Settings restarted;
    restarted.open();
    assert(restarted.read(L"count", 1) == 2 && restarted.read(L"kind", 0) == 5);
    // A writable portable installation stays independent of the fallback.
    writable = true;
    Settings other;
    other.open();
    assert(other.read(L"count", 1) == 8);
    failAt = portableWrites + 2;
    assert(other.save(values));
    assert(localWrites == 6 && files[local][L"count"] == 8 && files[local][L"mischief"] == 90);
    assert(other.save(changed) && portableWrites == failAt && localWrites == 9);
    // A truncated module name must never produce a write to the wrong file.
    location.assign(1300, L'x');
    Settings longPath;
    longPath.open();
    assert(!*longPath.portable && longPath.read(L"count", 1) == 2);
    localWritable = false;
    assert(!longPath.save(values));
    directoryExists = false;
    Settings denied;
    denied.open();
    assert(!denied.save(values));
    profileReady = false;
    Settings unavailable;
    unavailable.open();
    assert(!unavailable.save(values) && unavailable.read(L"count", 1) == 1);
    assert(!openHandles);
    puts("Portable INI, user fallback on restart, partial write retry, Unicode, long path and failure "
         "passed.");
}
