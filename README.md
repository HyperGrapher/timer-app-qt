# TimerTool (Qt)

Windows alarm / timer / stopwatch tray app, ported from the FLTK version to Qt Quick.
Portrait, frameless window; closing it hides it to the tray.

Status: **feature complete and tested on Windows.** See [docs/PRD.md](docs/PRD.md) for the plan and
[docs/PROGRESS.md](docs/PROGRESS.md) for what is done and what comes next.

## Screenshots

| Timers | Alarms | Stopwatch | Settings |
|---|---|---|---|
| ![Timers](docs/screenshots/02-timer-list.png) | ![Alarms](docs/screenshots/05-alarm-list.png) | ![Stopwatch](docs/screenshots/07-stopwatch.png) | ![Settings](docs/screenshots/08-settings.png) |

| Timer editor | Alarm editor |
|---|---|
| ![Timer editor](docs/screenshots/03b-timer-editor-command.png) | ![Alarm editor](docs/screenshots/06-alarm-editor.png) |

(Generated with `TimerTool --tour <dir>` on Linux.)

## Download a test build (Windows)

Every push builds a Windows package. Download `TimerTool-windows-x64.zip` from the
**"Latest dev build"** pre-release on the repository's Releases page (or from the
workflow run's artifacts), unzip it and run `TimerTool.exe`. Tagged versions (`v1.0.0`)
publish a normal release.

## Build

Requirements: CMake 3.21+, Ninja, a C++17 compiler, Qt 6.8 (builds with 6.4+) with
Qt Quick, Quick Controls, Widgets, Network and Shader Tools. One `build` folder is used.

```bash
cmake -S . -B build -G Ninja
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/TimerTool
```

On Windows with a MinGW kit, add `-DCMAKE_PREFIX_PATH=<Qt dir>` and the kit's compiler.

## Options

| Option | Effect |
|---|---|
| `--autostart` | Start hidden in the tray |
| `--reduced-motion` | Reduced-motion mode for this session |
| `--no-translucency` | Opaque window (X11 without compositor) |
| `--tour <dir>` | Verification run: visit every tab, save screenshots, run a rapid-switch check, quit |
| `--settings <file>` | Use another settings file |
| `--data-dir <dir>` | Store timers and alarms in `<dir>` (default: app data folder) |

## Headless UI checks (Linux)

```bash
xvfb-run -a -s "-screen 0 1000x900x24" ./build/TimerTool --tour /tmp/tour --settings /tmp/s.ini
```

Use Xvfb (software GL). `QT_QPA_PLATFORM=offscreen` runs but renders shader effects blank.

## Layout

```
src/core/       Qt Core + QtSql logic: domain, recurrence, validation, store, scheduler
src/audio/      miniaudio playback (third_party/miniaudio)
src/app/        QObjects exposed to QML: tray, single instance, settings, window chrome
src/platform/   Windows-specific code (DWM corners) and generic stubs
src/qml/        theme/ shell/ navigation/ pages/ controls/ effects/
src/shaders/    GLSL compiled to .qsb at build time
resources/      fonts, app icon
tests/          Qt Test unit tests
```

Design values live in `src/qml/theme/` (`Theme.qml`, `Motion.qml`, `Palettes.qml`, `Icons.qml`).
