#define API extern "C"
#include "win_settings.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>

using Text = std::wstring;
using platform::Preferences;
using platform::Settings;
static const Text portable = L"C:\\Apps\\桌面猫\\DesktopMenace.ini";
static const Text profile = L"C:\\Users\\小张\\AppData\\Local";
static const Text local = profile + L"\\DesktopMenace\\DesktopMenace.ini";
static Text exe = L"C:\\Apps\\桌面猫\\Desktop Menace.exe";
static bool profileReady = true, exists = false, denyRead = false, denyWrite = false;
static int handles = 0, probes = 0, writes = 0;
static D type = 3, bytes = sizeof(Preferences);
static Preferences saved;
static std::map<Text, std::map<Text, int>> files;
static std::map<Text, u32> times;
extern "C" {
D GetModuleFileNameW(H, W* out, D cap) {
    std::wcsncpy(out, exe.c_str(), cap);
    return exe.size() < cap ? exe.size() : cap;
}
HR SHGetFolderPathW(H, I kind, H, D, W* out) {
    assert(kind == 0x1c);
    if (!profileReady)
        return -1;
    std::wcscpy(out, profile.c_str());
    return 0;
}
B GetFileAttributesExW(const W* path, I level, FileAttributes* attrs) {
    assert(level == 0 && (path == portable || path == local));
    ++probes;
    if (!files.count(path))
        return 0;
    attrs->writeLow = times[path];
    return 1;
}
U GetPrivateProfileIntW(const W* section, const W* key, I def, const W* path) {
    assert(Text(section) == L"cat" && files.count(path));
    const auto& values = files.at(path);
    return values.count(key) ? values.at(key) : def;
}
L RegOpenKeyExW(H root, const W* key, D, D access, H* out) {
    assert(root == currentUser() && Text(key) == L"Software\\DesktopMenace" && access == 1);
    if (denyRead)
        return 5;
    *out = &saved;
    ++handles;
    return 0;
}
L RegCreateKeyExW(H root, const W* key, D, W*, D, D access, void*, H* out, D*) {
    assert(access == 2 && root == currentUser() && Text(key) == appKey);
    *out = &saved;
    ++handles;
    return 0;
}
L RegQueryValueExW(H key, const W* name, D*, D* t, unsigned char* buf, D* len) {
    assert(key == &saved && Text(name) == L"PreferencesV1");
    if (!exists)
        return 2;
    if (*len < bytes)
        return 234;
    *t = type;
    *len = bytes;
    std::memcpy(buf, &saved, bytes);
    return 0;
}
L RegSetValueExW(H key, const W* name, D, D t, const unsigned char* buf, D len) {
    assert(key == &saved && Text(name) == L"PreferencesV1" && t == 3 && len == sizeof(saved));
    if (denyWrite)
        return 5;
    ++writes;
    exists = true;
    std::memcpy(&saved, buf, len);
    return 0;
}
L RegCloseKey(H key) {
    assert(key == &saved && handles == 1);
    --handles;
    return 0;
}
}

int main() {
    Settings settings;
    auto p = settings.load();
    assert(p.count == 1 && p.kind == 0 && p.follow && p.social && p.mischief == 30 && p.speed == 1 && p.size == 1);
    assert(files.empty() && !writes);
    files[portable] = {{L"count", 8}, {L"kind", 4}, {L"follow", 0}, {L"social", 0},
                       {L"speed", 2}, {L"size", 0}, {L"mischief", 90}};
    times[portable] = 20;
    assert(settings.load().count == 8);
    files[local] = {{L"count", 2}};
    times[local] = 10;
    assert(settings.load().count == 8);
    times[local] = 30;
    p = settings.load();
    assert(p.count == 2 && p.kind == 4 && settings.save(p) && writes == 1);
    files[portable][L"count"] = 5;
    files.erase(local);
    probes = 0;
    auto q = Settings{}.load();
    assert(!probes && q.count == 2 && q.kind == 4 && !q.follow && !q.social && q.speed == 2 &&
           q.mischief == 90 && q.size == 0);
    denyWrite = true;
    assert(!settings.save({}) && writes == 1 && settings.load().count == 2);
    denyWrite = false;
    denyRead = true;
    assert(settings.load().count == 5 && !settings.save({}) && writes == 1);
    denyRead = false;
    type = 1;
    assert(Settings{}.load().count == 5);
    type = 3;
    bytes = 4;
    assert(Settings{}.load().count == 5);
    bytes = 80;
    assert(Settings{}.load().count == 5);
    exists = false;
    files[local] = {{L"count", 7}};
    exe.assign(1500, L'x');
    assert(Settings{}.load().count == 7);
    profileReady = false;
    assert(Settings{}.load().count == 1 && !handles);
    puts("User registry, legacy migration, restart, Unicode, bad data and access failures passed.");
}
