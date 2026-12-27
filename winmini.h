#pragma once
using u32 = unsigned;
using u64 = unsigned long long;
using i64 = long long;
using I = int;
using U = unsigned;
using D = unsigned long;
using L = long;
using B = int;
using H = void*;
using WP = unsigned long long;
using LP = long long;
using LR = long long;
using W = wchar_t;
using HR = long;
struct POINT {
    L x, y;
};
struct SIZE {
    L cx, cy;
};
struct RECT {
    L left, top, right, bottom;
};
struct MSG {
    H hwnd;
    U message;
    WP wParam;
    LP lParam;
    D time;
    POINT pt;
    D priv;
};
using PROC = LR (*)(H, U, WP, LP);
struct WC {
    U style;
    PROC proc;
    I cls, win;
    H inst, icon, cursor, bg;
    const W *menu, *name;
};
struct BMI {
    D size;
    L width, height;
    unsigned short planes, bits;
    D compression, sizeImage;
    L xppm, yppm;
    D used, important;
    D colors;
};
struct BLEND {
    unsigned char op, flags, alpha, format;
};
struct MON {
    D cb;
    RECT monitor, work;
    D flags;
};
struct GUID {
    D a;
    unsigned short b, c;
    unsigned char d[8];
};
struct VAR {
    struct Record {
        void *a, *b;
    };
    unsigned short vt, r1, r2, r3;
    union {
        L l;
        void* p;
        Record rec;
    };
};
static_assert(sizeof(VAR) == 24, "Expected the x64 VARIANT layout");
struct NID {
    D cb;
    H hwnd;
    U id, flags, callback;
    H icon;
    W tip[128];
    D state, stateMask;
    W info[256];
    U timeout;
    W title[64];
    D infoFlags;
    GUID guid;
    H balloon;
};
#ifndef API
#define API extern "C" __declspec(dllimport)
#endif
API B QueryPerformanceCounter(i64*);
API B QueryPerformanceFrequency(i64*);
API H GetModuleHandleW(const W*);
API D GetModuleFileNameW(H, W*, D);
API D GetTickCount();
API u64 GetTickCount64();
API void ExitProcess(U);
API H CreateMutexW(void*, B, const W*);
API D GetLastError();
API D GetCurrentProcessId();
API B CloseHandle(H);
struct FileAttributes {
    u32 flags, creationLow, creationHigh, accessLow, accessHigh, writeLow, writeHigh, sizeHigh, sizeLow;
};
API B GetFileAttributesExW(const W*, I, FileAttributes*);
API HR SHGetFolderPathW(H, I, H, D, W*);
API B ILIsEqual(const void*, const void*);
API void Sleep(D);
API U GetPrivateProfileIntW(const W*, const W*, I, const W*);
API L RegOpenKeyExW(H,const W*,D,D,H*);
API L RegCreateKeyExW(H,const W*,D,W*,D,D,void*,H*,D*);
API L RegQueryValueExW(H,const W*,D*,D*,unsigned char*,D*);
API L RegSetValueExW(H,const W*,D,D,const unsigned char*,D);
API L RegDeleteValueW(H,const W*);
API L RegCloseKey(H);
inline H currentUser(){return (H)(LP)-2147483647LL;}
inline constexpr W appKey[] = L"Software\\DesktopMenace";
API H LoadLibraryW(const W*);
API void* GetProcAddress(H, const char*);
API B FreeLibrary(H);
API unsigned short RegisterClassW(const WC*);
API H CreateWindowExW(D, const W*, const W*, D, I, I, I, I, H, H, H, void*);
API LR DefWindowProcW(H, U, WP, LP);
API B DestroyWindow(H);
API B ShowWindow(H, I);
API B GetMessageW(MSG*, H, U, U);
API B TranslateMessage(const MSG*);
API LR DispatchMessageW(const MSG*);
API void PostQuitMessage(I);
API WP SetTimer(H, WP, U, void*);
API B KillTimer(H, WP);
API B GetCursorPos(POINT*);
API B SetCursorPos(I, I);
API short GetAsyncKeyState(I);
API H GetForegroundWindow();
API H GetShellWindow();
API H FindWindowW(const W*, const W*);
API H FindWindowExW(H, H, const W*, const W*);
API I GetClassNameW(H, W*, I);
API H GetAncestor(H, U);
API H WindowFromPoint(POINT);
API B GetWindowRect(H, RECT*);
API B GetClientRect(H, RECT*);
API B ClientToScreen(H, POINT*);
API B ScreenToClient(H, POINT*);
API B EnumDisplayMonitors(H, const RECT*, B (*)(H, H, RECT*, LP), LP);
API H MonitorFromPoint(POINT, D);
API H MonitorFromWindow(H, D);
API B GetMonitorInfoW(H, MON*);
API B SystemParametersInfoW(U, U, void*, U);
API H GetDC(H);
API I ReleaseDC(H, H);
API B UpdateLayeredWindow(H, H, const POINT*, const SIZE*, H, const POINT*, D, const BLEND*, D);
API B SetWindowPos(H, H, I, I, I, I, U);
API B SetForegroundWindow(H);
API H CreatePopupMenu();
API B AppendMenuW(H, U, WP, const W*);
API B DestroyMenu(H);
API U TrackPopupMenu(H, U, I, I, I, H, const RECT*);
API B PostMessageW(H, U, WP, LP);
API H LoadIconW(H, const W*);
API H CreateIcon(H, I, I, unsigned char, unsigned char, const unsigned char*, const unsigned char*);
API B DestroyIcon(H);
API H LoadCursorW(H, const W*);
API B RegisterHotKey(H, I, U, U);
API B UnregisterHotKey(H, I);
API I MessageBoxW(H, const W*, const W*, U);
API U RegisterWindowMessageW(const W*);
API B SetProcessDPIAware();
API B IsWindow(H);
API B IsWindowVisible(H);
API long long GetWindowLongPtrW(H, I);
API H CreateCompatibleDC(H);
API H CreateDIBSection(H, const BMI*, U, void**, H, D);
API H SelectObject(H, H);
API B DeleteObject(H);
API B DeleteDC(H);
API B Shell_NotifyIconW(D, NID*);
API HR SHQueryUserNotificationState(I*);
API HR CoInitializeEx(void*, D);
API void CoUninitialize();
API HR CoCreateInstance(const GUID&, void*, D, const GUID&, void**);
API void CoTaskMemFree(void*);

API H GetTopWindow(H);
API H GetWindow(H, U);
API B IsIconic(H);
API D GetWindowThreadProcessId(H, D*);
API HR DwmGetWindowAttribute(H, D, void*, D);
