"""Run on an unlocked, dedicated Windows test desktop. No screenshots are saved.

python tools/check_win_d.py path/to/DesktopMenace.exe --interactive
The test maximizes a normal window, sends Win+D and clicks blank desktop space.
Do not touch the mouse or keyboard during the test. Only GitHub-hosted Windows
jobs may omit --interactive. Exit 77 means no interactive Explorer was available.
"""
import argparse
from collections import Counter
import ctypes as c
import ctypes.wintypes as w
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('exe', type=Path)
parser.add_argument('--interactive', action='store_true')
args = parser.parse_args()
hosted = os.getenv("GITHUB_ACTIONS") == "true" and os.getenv("RUNNER_ENVIRONMENT") == "github-hosted"
if not (hosted or args.interactive):
    parser.error("Use --interactive only on an idle, dedicated Windows desktop.")


def skip(reason):
    print(f"::warning::SKIPPED Win+D. {reason}")
    sys.exit(77)


if sys.platform != 'win32' or c.sizeof(c.c_void_p) != 8:
    skip("Requires 64-bit Windows and 64-bit Python.")
if not args.exe.is_file():
    parser.error("Missing executable")

import winreg
u = c.WinDLL('user32', use_last_error=True)
g = c.WinDLL('gdi32', use_last_error=True)
H, I, P = w.HANDLE, c.c_int, c.POINTER
ENUM = c.WINFUNCTYPE(w.BOOL, H, w.LPARAM)


def bind(dll, name, result, *params):
    fn = getattr(dll, name)
    fn.argtypes, fn.restype = params, result
    return fn


bind(u, "GetShellWindow", H)
bind(u, "OpenInputDesktop", H, I, I, I)
bind(u, "CloseDesktop", I, H)
bind(u, "GetUserObjectInformationW", I, H, I, H, w.DWORD, w.LPDWORD)
bind(u, "FindWindowW", H, w.LPCWSTR, w.LPCWSTR)
bind(u, "EnumWindows", I, ENUM, w.LPARAM)
bind(u, "EnumChildWindows", I, H, ENUM, w.LPARAM)
bind(u, "GetWindowThreadProcessId", I, H, w.LPDWORD)
bind(u, "GetClassNameW", I, H, w.LPWSTR, I)
bind(u, "GetAncestor", H, H, I)
bind(u, "WindowFromPoint", H, w.POINT)
bind(u, "GetWindowRect", I, H, w.LPRECT)
bind(u, "GetParent", H, H)
bind(u, "GetWindowLongPtrW", c.c_ssize_t, H, I)
bind(u, "GetWindow", H, H, I)
bind(u, "IsWindowVisible", I, H)
bind(u, "IsIconic", I, H)
bind(u, "PostMessageW", I, H, I, w.WPARAM, w.LPARAM)
bind(u, "GetDC", H, H)
bind(u, "ReleaseDC", I, H, H)
bind(g, "CreateCompatibleDC", H, H)
bind(g, "CreateDIBSection", H, H, H, I, P(H), H, I)
bind(g, "SelectObject", H, H, H)
bind(g, "BitBlt", I, H, I, I, I, I, H, I, I, w.DWORD)
bind(g, "DeleteDC", I, H)
bind(g, "DeleteObject", I, H)


def pid(hwnd):
    value = w.DWORD()
    u.GetWindowThreadProcessId(hwnd, c.byref(value))
    return value.value


def cls(hwnd):
    name = c.create_unicode_buffer(80)
    u.GetClassNameW(hwnd, name, len(name))
    return name.value


def sprites(app):
    # DM.Sprite may be a top-level window or a descendant of Explorer.
    handles = []
    add = ENUM(lambda h, _: handles.append(h) or True)
    u.EnumWindows(add, 0)
    for h in handles.copy():
        if cls(h) in ('Progman', 'WorkerW') and pid(h) == shell_pid:
            u.EnumChildWindows(h, add, 0)
    return [h for h in dict.fromkeys(handles) if cls(h) == 'DM.Sprite' and pid(h) == app.pid]


# One match per HWND. Black and Tuxedo share their fur and ink, so two
# separate matching windows are required even when the white bib is hidden.
coats = [(0xf4a34c, 0x563026), (0xe88d43, 0x422d2c), (0xb68b66, 0x392823),
         (0xfffbf2, 0x574e60), (0xf0d7b5, 0x372329), (0x8293ab, 0x2b3244),
         (0x343036, 0x211e23), (0x343036, 0x211e23)]


def sample(rect):
    # Read only this sprite's on-screen rectangle. CAPTUREBLT includes layered HWNDs.
    width, height = rect.right - rect.left, rect.bottom - rect.top
    if not (0 < width <= 768 and 0 < height <= 768):
        raise RuntimeError("Invalid sprite dimensions")
    header = (I * 10)(40, width, -height, 32 << 16 | 1)
    bits = H()
    screen = u.GetDC(None)
    dc = g.CreateCompatibleDC(screen)
    bmp = g.CreateDIBSection(screen, header, 0, c.byref(bits), None, 0)
    old = g.SelectObject(dc, bmp)
    try:
        if not (screen and dc and bmp and bits and old and
                g.BitBlt(dc, 0, 0, width, height, screen, rect.left, rect.top, 0x40CC0020)):
            raise c.WinError(c.get_last_error())
        g.GdiFlush()
        rgb = [p & 0xffffff for p in (w.DWORD * (width * height)).from_address(bits.value)]
        return Counter(rgb), len(rgb)
    finally:
        g.SelectObject(dc, old)
        g.DeleteObject(bmp)
        g.DeleteDC(dc)
        u.ReleaseDC(None, screen)


def desktop_tree():
    # Log shell classes and bounds only. No titles, screenshots or user paths.
    def inspect(h, _):
        if (cls(h) in ('Progman', 'WorkerW', 'SHELLDLL_DefView', 'SysListView32', 'DM.Sprite')
                and (u.IsWindowVisible(h) or cls(h) == 'DM.Sprite')):
            box = w.RECT()
            u.GetWindowRect(h, c.byref(box))
            print('Desktop:', cls(h), h, 'parent', u.GetParent(h), 'prev', cls(u.GetWindow(h, 3)),
                  'visible', u.IsWindowVisible(h), 'ex', hex(u.GetWindowLongPtrW(h, -20)),
                  'bounds', box.left, box.top, box.right, box.bottom, flush=True)
            if cls(h) in ('Progman', 'WorkerW') and pid(h) == shell_pid and h == u.GetAncestor(h, 2):
                u.EnumChildWindows(h, cb, 0)
        return True
    cb = ENUM(inspect)
    u.EnumWindows(cb, 0)


def check(label, desktop):
    # Three consecutive samples exclude a single frame left over from shell animation.
    end, hits, last = time.monotonic() + 6, 0, "no sprite"
    while time.monotonic() < end:
        cover.update()
        if app.poll() is not None:
            raise RuntimeError(f"Desktop Menace exited ({app.returncode})")
        minimized = bool(u.IsIconic(cover_hwnd))
        seen = set()
        covered = 0
        windows = sprites(app)
        last = "no valid sprite rectangle"
        for h in windows:
            r = w.RECT()
            if not u.GetWindowRect(h, c.byref(r)):
                continue
            visible = u.IsWindowVisible(h)
            colors, n = sample(r)
            parent = u.GetParent(h)
            blue = colors[0x13579b]
            last = (f"host={cls(parent) or 'top-level'} visible={visible} "
                    f"cover_minimized={minimized} blue={blue}/{n}")
            if desktop:
                center = w.POINT((r.left + r.right) // 2, (r.top + r.bottom) // 2)
                if not (visible and pid(parent) == shell_pid and cls(parent) == 'SHELLDLL_DefView'
                        and pid(u.WindowFromPoint(center)) != app.pid):
                    continue
                for index, (fur, ink) in enumerate(coats[:count]):
                    if index not in seen and colors[fur] >= 80 and colors[ink] >= 10:
                        seen.add(index)
                        break
            elif (blue > n * .55 and
                  all(colors[fur] < 5 and colors[ink] < 5 for fur, ink in coats[:count])):
                covered += 1
        if windows:
            last = f"{count} expected, {last}, matched={len(seen)}, covered={covered}"
        ok = (len(windows) == count and minimized == desktop and
              (len(seen) == count if desktop else covered == count))
        hits = hits + 1 if ok else 0
        if hits == 3:
            print(f"PASS {label}  {last}", flush=True)
            return
        time.sleep(.12)
    desktop_tree()
    raise RuntimeError(f"{label} failed, check shell shortcut and compositor. {last}")


def send(*events):
    # 64-bit INPUT: type at 0, union at 8. KEYBDINPUT flags at 12, MOUSEINPUT flags at 20.
    data = ((w.DWORD * 10) * len(events))()
    for item, (key, flags) in zip(data, events):
        if key:
            item[0], item[2], item[3] = 1, key, flags
        else:
            item[5] = flags
    if any(u.GetAsyncKeyState(k) & 0x8000 for k in (1, 2, 16, 17, 18, 0x44, 0x5b, 0x5c)):
        raise RuntimeError("Mouse or keyboard in use")
    if u.SendInput(len(data), data, 40) != len(data):
        raise RuntimeError("Windows rejected input")
    for _ in range(15):
        cover.update()
        time.sleep(.04)


def win_d():
    send((0x5b, 0), (0x44, 0), (0x44, 2), (0x5b, 2))


def show_from_taskbar():
    # Click only an identified Show Desktop control. Some builds disable
    # that corner by default. Use Shell.ToggleDesktop in that case.
    x = u.GetSystemMetrics(0) - 2
    y = u.GetSystemMetrics(1) - 12
    at = w.POINT(x, y)
    h = u.WindowFromPoint(at)
    if pid(h) == shell_pid and cls(u.GetAncestor(h, 2)) == 'Shell_TrayWnd':
        verified = cls(h) == 'TrayShowDesktopButtonWClass'
        if not verified:
            probe = """
            $ErrorActionPreference = "Stop"
            Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
            $a = [System.Windows.Automation.AutomationElement]::FromPoint([System.Windows.Point]::new(%d,%d))
            if ($a.Current.AutomationId -ne 'ShowDesktopButton' -and
                $a.Current.Name -ne 'Show desktop') {exit 1}
            """
            verified = subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command',
                                       probe % (x, y)], creationflags=subprocess.CREATE_NO_WINDOW,
                                      timeout=10).returncode == 0
        if verified and u.SetCursorPos(x, y) and u.WindowFromPoint(at) == h:
            send((0, 2), (0, 4))
            return "taskbar Show Desktop click"
    subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command',
                    '(New-Object -ComObject Shell.Application).ToggleDesktop()'],
                   creationflags=subprocess.CREATE_NO_WINDOW, check=True, timeout=10)
    return "Shell.ToggleDesktop (no verified taskbar button)"


def click_desktop():
    # Check both the Explorer PID and UI Automation control type before any click.
    # A desktop icon may launch on a single click. Never target a ListItem.
    script = """
    $ErrorActionPreference = "Stop"
    Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
    $a = [System.Windows.Automation.AutomationElement]::FromPoint([System.Windows.Point]::new(%d,%d))
    if ($a.Current.ControlType.ProgrammaticName -notin 'ControlType.List','ControlType.Pane') {exit 1}
    """
    for pct in (75, 60, 85):
        x, y = u.GetSystemMetrics(0) * pct // 100, u.GetSystemMetrics(1) // 2
        h = u.WindowFromPoint(w.POINT(x, y))
        if pid(h) != shell_pid or cls(h) not in ('SysListView32', 'SHELLDLL_DefView', 'WorkerW', 'Progman'):
            continue
        probe = subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command', script % (x, y)],
                               creationflags=subprocess.CREATE_NO_WINDOW, timeout=10)
        if probe.returncode == 0 and u.SetCursorPos(x, y) and u.WindowFromPoint(w.POINT(x, y)) == h:
            send((0, 2), (0, 4))
            return
    raise RuntimeError("No verified blank desktop point, skipped mouse input")


@contextmanager
def test_account():
    # Pre-seed the app's first-launch marker only when absent. Never touch Run.
    root, path, name = winreg.HKEY_CURRENT_USER, r'Software\DesktopMenace', 'StartupInitialized'
    if (Path(os.environ['LOCALAPPDATA']) / 'DesktopMenace' / 'DesktopMenace.ini').exists():
        sys.exit("Use a test account without legacy preferences.")
    new_key = new_value = False
    try:
        key = winreg.OpenKey(root, path, 0, winreg.KEY_READ | winreg.KEY_SET_VALUE)
    except FileNotFoundError:
        key = winreg.CreateKeyEx(root, path, 0, winreg.KEY_READ | winreg.KEY_SET_VALUE)
        new_key = True
    with key:
        try:
            winreg.QueryValueEx(key, 'PreferencesV1')
        except FileNotFoundError:
            pass
        else:
            sys.exit("Use a test account without saved Desktop Menace preferences.")
        try:
            winreg.QueryValueEx(key, name)
        except FileNotFoundError:
            winreg.SetValueEx(key, name, 0, winreg.REG_DWORD, 1)
            new_value = True
        try:
            yield key
        finally:
            try:
                winreg.DeleteValue(key, 'PreferencesV1')
            except FileNotFoundError:
                pass
            if new_value and winreg.QueryValueEx(key, name) == (1, winreg.REG_DWORD):
                winreg.DeleteValue(key, name)
            if new_key and winreg.QueryInfoKey(key)[:2] == (0, 0):
                winreg.DeleteKey(root, path)


def run(folder):
    global cover, cover_hwnd, app
    exe = shutil.copy2(args.exe, folder)
    cover = tk.Tk()
    cover.title('Win+D test cover')
    cover.configure(background='#13579b')
    cover.state('zoomed')
    cover.update()
    cover_hwnd = u.GetAncestor(cover.winfo_id(), 2)
    cursor = w.POINT()
    if not u.GetCursorPos(c.byref(cursor)):
        raise RuntimeError("No accessible cursor")
    try:
        u.SetCursorPos(u.GetSystemMetrics(0) // 2, u.GetSystemMetrics(1) // 2)
        with subprocess.Popen([exe], cwd=folder) as app:
            try:
                check("ordinary window", False)
                win_d()
                check("first Win+D", True)
                win_d()
                check("restore", False)
                win_d()
                check("repeat Win+D", True)
                if count == 1:
                    click_desktop()
                    check("desktop click", True)
                else:
                    # Lose one of our own presentation windows while the
                    # desktop is raised. No Explorer window is modified.
                    sprite = sprites(app)[0]
                    if pid(sprite) != app.pid or not u.PostMessageW(sprite, 0x10, 0, 0):
                        raise RuntimeError("Could not close the test sprite")
                    check("rebuild lost child", True)
                    if sprite in sprites(app):
                        raise RuntimeError("Lost child was not replaced")
                win_d()
                check("second restore", False)
                if count == 1:
                    entry = show_from_taskbar()
                    check(entry, True)
                    win_d()
                    check("restore from shell", False)
            finally:
                try:
                    if u.IsIconic(cover_hwnd):
                        win_d()
                finally:
                    ctrl = u.FindWindowW('DM.Control', None)
                    if ctrl and pid(ctrl) == app.pid:
                        u.PostMessageW(ctrl, 0x10, 0, 0)
                    try:
                        app.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        app.kill()
    finally:
        u.SetCursorPos(cursor.x, cursor.y)
        cover.destroy()


def check_icon(exe):
    extract = c.WinDLL('shell32').ExtractIconExW
    extract.argtypes = [w.LPCWSTR, I, c.POINTER(H), c.POINTER(H), w.UINT]
    extract.restype = w.UINT
    u.DestroyIcon.argtypes = [H]
    for label in ('large', 'small'):
        handle = H()
        output = c.byref(handle)
        try:
            n = extract(str(exe.resolve()), 0, output if label == 'large' else None,
                        output if label == 'small' else None, 1)
            if n != 1 or not handle:
                raise RuntimeError(f"Cannot extract {label} icon: count={n}, handle={handle.value}")
        finally:
            if handle:
                u.DestroyIcon(handle)
    print("PASS Windows shell icon extraction", flush=True)


check_icon(args.exe)
shell_pid = pid(u.GetShellWindow())
if not shell_pid or not u.FindWindowW("Shell_TrayWnd", None):
    skip("No Explorer shell or taskbar in this session.")
desktop_handle = u.OpenInputDesktop(0, False, 1)
if not desktop_handle:
    skip("No accessible input desktop.")
name, size = c.create_unicode_buffer(64), w.DWORD()
accessible = u.GetUserObjectInformationW(desktop_handle, 2, name, c.sizeof(name), c.byref(size))
u.CloseDesktop(desktop_handle)
if not accessible or name.value.lower() != "default":
    skip("The default desktop is not active.")
if u.FindWindowW("DM.Control", None):
    sys.exit("Desktop Menace is already running. Test aborted.")
import tkinter as tk
u.SetThreadDpiAwarenessContext(H(-4))
print("Windows build", sys.getwindowsversion().build, flush=True)
with tempfile.TemporaryDirectory() as tmp, test_account() as key:
    ini = Path(tmp) / 'DesktopMenace.ini'
    legacy = b'[cat]\r\nkind=2\r\ncount=1\r\nfollow=0\r\nspeed=0\r\nmischief=0\r\n'
    ini.write_bytes(legacy)
    for count in (1, 8):
        expected = struct.pack('<7i', count, 2, 0, 1, 0, 0, 1)
        if count == 8:
            # Only change count in the migrated record, then relaunch without an INI.
            ini.unlink()
            winreg.SetValueEx(key, 'PreferencesV1', 0, winreg.REG_BINARY, expected)
        run(tmp)
        if winreg.QueryValueEx(key, 'PreferencesV1') != (expected, winreg.REG_BINARY):
            raise RuntimeError("Unexpected registry preferences")
        if (count == 1 and ini.read_bytes() != legacy) or (count == 8 and ini.exists()):
            raise RuntimeError("INI was changed or created")
        if (Path(os.environ['LOCALAPPDATA']) / 'DesktopMenace' / 'DesktopMenace.ini').exists():
            raise RuntimeError("Fallback INI was created")
print("PASS Win+D desktop integration and registry migration")
