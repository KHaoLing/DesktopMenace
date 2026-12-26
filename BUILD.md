# Build and tests

Desktop Menace is a freestanding Windows x64 application written in C++17. Run the commands from this source directory with Python 3, LLVM Clang and LLD on PATH. No extra Python packages or sprite data are needed.

## Build the Windows application

~~~sh
python3 build.py
~~~

On Windows, use `python build.py` if the Python launcher is named `python`. The script invokes `clang++` and `lld-link`, creates import libraries in this directory and writes `../DesktopMenace-v1.6.1.exe`. The tray icon and the cats come from the same software renderer. The application needs no Python installation, external assets or non-system runtime DLLs.

## Run native regression tests on Linux

~~~sh
python3 test.py
python3 test.py --cxx clang++ g++
python3 test.py --sanitize
~~~

The first command runs every `test_*.cpp` with Clang. The second runs the same suite with both compilers. The third enables AddressSanitizer and UndefinedBehaviorSanitizer and requires the corresponding compiler runtimes. The compiler option also works with sanitizers. Tests compile in strict C++17 mode with warnings treated as errors. The runner builds in a temporary directory.

The 20 test programs cover the eight coats, poses, gaze, movement and collision, sleep and wake schedules, DPI transitions, premultiplied alpha, split-screen rendering, desktop window ordering, fullscreen policy, long-running clocks, startup settings, read-only storage, delayed icon placement and shutdown. Windows APIs and Explorer interfaces in the native tests are simulated.

## Continuous integration

GitHub Actions runs native tests with Clang and GCC and cross-compiles the Windows x64 executable on pull requests and pushes to main. Download the resulting EXE and checksum from the successful workflow run's Artifacts section. CI artifacts are temporary, not permanent releases; publish stable binaries under GitHub Releases after real Windows acceptance testing.

## Check on Windows 10 or 11

1. Start with a copy of an older INI. Confirm the cat count, size and the first three coat choices survive the upgrade. Test a read-only copy separately, change a setting, restart and check the user profile INI.
2. Add eight cats, change the leading coat and use the pause command. Check that clicks pass through the sprites and ordinary windows stay above them. Repeat after Win+D and after restarting Explorer.
3. Move a cat between 100% and 150% monitors. Watch the scale change while the cat straddles both screens. Try Standard on a 200% DPI screen to see the 224-pixel output at native scale. Verify legacy size=2 or size=3 loads as Standard, and the tray icon is upright with both horizontal and vertical taskbars.
4. Compare an ordinary maximized window with a fullscreen video. Check the return to the desktop and the visible secondary monitor. Measure CPU and power use on the target hardware.
5. Drag a disposable desktop file to another position and then to the Recycle Bin, including with a maximized application on a secondary monitor. Confirm that cats remain visible on exposed desktop space, animate smoothly while awake, and do not overlay normal application windows. If not, capture the tray display diagnostics before exiting.
6. In a disposable profile with automatic icon arrangement off, enable icon interaction. Test restoring during a pending move and after a manual rearrangement. Also test an occupied original location, a retry after clearing it, pause, normal exit and a cancelled session shutdown.

Native tests and Wine smoke checks cannot establish real Explorer timing, DWM composition, hardware DPI reporting, exclusive fullscreen behavior, hotkey availability or energy use on a particular PC.
