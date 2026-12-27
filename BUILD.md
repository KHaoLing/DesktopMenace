# Build & test

Desktop Menace is a freestanding Windows x64 application written in C++17. It uses procedural geometry and software rendering, with no external sprite assets or non-system runtime DLLs.

## Requirements

- Python 3
- LLVM Clang and LLD on PATH

## Build

Run from the source directory:

~~~sh
python3 build.py
~~~

On Windows, use `python build.py` if the launcher is named `python`. The script creates the Windows import libraries and writes `../DesktopMenace-v1.8.exe`.

The build packs the pre-sized images in `app.ico` into a Win32 icon group
(resource 101). No external resource compiler or loose runtime assets are needed.

## Tests

Run the native regression suite on Linux:

~~~sh
python3 test.py
python3 test.py --cxx clang++ g++
python3 test.py --sanitize
~~~

The first command uses Clang, the second runs both Clang and GCC, and the third enables AddressSanitizer and UndefinedBehaviorSanitizer. Tests use strict C++17 mode with warnings treated as errors and compile in a temporary directory.

Coverage includes coat rendering, poses, gaze, movement, collision, sleep and wake schedules, DPI transitions, alpha compositing, multi-monitor rendering, desktop window ordering, fullscreen policy, clocks, startup, settings, icon restoration and shutdown. Windows API and Explorer interfaces are simulated in the native tests.

## Continuous integration

GitHub Actions runs the native regression suite and cross-compiles the Windows x64 executable on pull requests and pushes to main. Workflow artifacts include the executable, a ZIP containing the same executable and checksums for both. Stable downloads are available from [GitHub Releases](https://github.com/KHaoLing/DesktopMenace/releases).

## Windows integration checklist

1. Upgrade from an older INI and verify saved preferences, including read-only folders. Restart without the INI, check for no new files and inspect the EXE icon at different Explorer sizes.
2. Check eight cats, coat selection, pause, click-through behavior and desktop layering, including Win+D and Explorer restart.
3. Verify size transitions between mixed-DPI displays and tray icon orientation.
4. Check maximized windows, fullscreen applications, multi-monitor visibility and idle resource use.
5. Move a disposable desktop file, then drag it to the Recycle Bin; verify desktop visibility and animation.
6. With automatic icon arrangement disabled, test icon restoration, occupied positions, manual rearrangement, pause, exit and session shutdown.

Use the tray display diagnostics when investigating desktop integration issues.


## Show Desktop regression

The normal rendering target is the Explorer desktop's `SHELLDLL_DefView`, above its
`SysListView32`. Only accept an icon view under the shell's own Progman or top-level
WorkerW. Explorer may move the view between these roots during Win+D. The program
creates its own click-through layered child inside the view and leaves Explorer's
styles, focus, parenting and global window order alone. The hidden controller stays
independent. A missing list during logon is probed again. Repeated child API failures
can temporarily select the guarded popup compatibility path.

The native suite simulates root changes, delayed list creation, occlusion, lost and
recycled handles, monitor offsets and cache recovery. A separate Windows test runs
after the Linux build on pull requests and manual workflow runs. It uses the exact
built EXE on disposable Windows Server 2022 and 2025 runners. An unavailable
interactive Explorer session is reported as a skip, not desktop evidence.

To repeat on an idle, unlocked Windows test desktop with 64-bit Python and Tk:

~~~powershell
python tools/check_win_d.py ..\DesktopMenace-v1.8.exe --interactive
~~~

Use one display with the default desktop and no other Desktop Menace instance.
The test sends Win+D, clicks a verified blank desktop location and uses the taskbar
button if identified, otherwise the shell toggle. It checks the actual screen pixels
for the one- and eight-cat cases and discards the samples. No screenshots are saved.
Use a dedicated account with no prior preferences. The first run imports a temporary
INI. The second runs with eight cats using registry settings alone. The test checks
that no INI is written or created, removes its preference value and restores
the first-run marker on normal teardown. Exit 77 means the
interactive test could not run. Mixed DPI, multiple displays and Explorer restarts
still warrant separate testing on client Windows.
