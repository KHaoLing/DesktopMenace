import pathlib,subprocess,re
from tools.icon_resource import compile_icon
p=pathlib.Path('.')
# Minimal freestanding Windows x64 build (no runtime DLL beyond system libraries).
libs={
'kernel32':'QueryPerformanceCounter QueryPerformanceFrequency GetModuleHandleW GetModuleFileNameW GetTickCount GetTickCount64 ExitProcess CreateMutexW GetLastError GetCurrentProcessId CloseHandle Sleep GetFileAttributesExW GetPrivateProfileIntW LoadLibraryW GetProcAddress FreeLibrary',
'user32':'RegisterClassW CreateWindowExW DefWindowProcW DestroyWindow ShowWindow GetMessageW TranslateMessage DispatchMessageW PostQuitMessage SetTimer KillTimer GetCursorPos SetCursorPos GetAsyncKeyState GetForegroundWindow GetShellWindow FindWindowW FindWindowExW GetClassNameW GetAncestor WindowFromPoint GetWindowRect GetClientRect ClientToScreen ScreenToClient EnumDisplayMonitors MonitorFromPoint MonitorFromWindow GetMonitorInfoW SystemParametersInfoW GetDC ReleaseDC UpdateLayeredWindow SetWindowPos SetForegroundWindow CreatePopupMenu AppendMenuW DestroyMenu TrackPopupMenu PostMessageW LoadIconW CreateIcon DestroyIcon LoadCursorW RegisterHotKey UnregisterHotKey MessageBoxW RegisterWindowMessageW SetProcessDPIAware IsWindow IsWindowVisible GetWindowLongPtrW GetTopWindow GetWindow IsIconic GetWindowThreadProcessId',
'advapi32':'RegOpenKeyExW RegCreateKeyExW RegQueryValueExW RegSetValueExW RegDeleteValueW RegCloseKey', 'dwmapi':'DwmGetWindowAttribute', 'gdi32':'CreateCompatibleDC CreateDIBSection SelectObject DeleteObject DeleteDC',
'shell32':'Shell_NotifyIconW SHQueryUserNotificationState SHGetFolderPathW ILIsEqual', 'ole32':'CoInitializeEx CoUninitialize CoCreateInstance CoTaskMemFree'}
def run(a):subprocess.run(a,check=True)
for dll,fn in libs.items():
 (p/(dll+'.def')).write_text('LIBRARY '+dll+'.dll\nEXPORTS\n'+'\n'.join(fn.split())+'\n');run(['lld-link','/lib','/def:'+dll+'.def','/machine:x64','/out:'+dll+'.lib'])
run(['clang++','--target=x86_64-pc-windows-msvc','-std=c++17','-O2','-ffreestanding','-fno-math-errno','-fno-exceptions','-fno-rtti','-fno-stack-protector','-c','main.cpp','-o','main.obj'])
compile_icon(p/'app.ico', p/'app.res')
run(['lld-link','/entry:start','/subsystem:windows','/machine:x64','/nodefaultlib','/manifest:embed','/manifestinput:app.manifest','/opt:ref','/opt:icf','/dynamicbase','/nxcompat','/out:../DesktopMenace-v1.7.1-test4.exe','main.obj','app.res']+[d+'.lib' for d in libs])
