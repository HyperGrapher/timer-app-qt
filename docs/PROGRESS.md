# Implementation progress / handoff notes

Read [PRD.md](PRD.md) first (sections 6 architecture, 8 milestones, 9 testing). This file
says where the work stands so a new session can continue. Update it at the end of every
session.

Working branch: `claude/exciting-dirac-uyhogg`. `timer-toolkit-fltk` is read-only: never modify it.
Rules: `AGENTS.md` (small concrete classes, one `build/` folder, no overengineering).

## Decisions taken (open questions not yet answered by the user: PRD defaults used)

Window fixed 400x660 (`Theme.windowWidth/windowHeight`, shrinks only on small screens); **never resizes on tab switch** (user request) (Q1), separate data folder / Run-key value `TimerToolQt` (Q2), miniaudio vendored +
QtSql + no vcpkg (Q3), follow the FLTK *spec* where code differs, Undo toast deferred (Q4),
`QSystemTrayIcon` + Widgets (Q5), `QLocalServer` single instance (Q6), Hide button only, no
minimize/maximize (Q7), **window opens centered on the screen under the cursor** (user request; no tray-relative placement) (Q8), tab moods = Palettes order (Q9),
Windows-only release (Q10). **Tabs are at the bottom** (user requirement).

## Milestone status

| Milestone | Status |
|---|---|
| M0 rename/strip/restructure | Done |
| M1 domain + recurrence | Done (`src/core/Domain.h`, `Recurrence.*`, `tst_recurrence`) |
| M2 Store (QtSql, schema v1) | Done (`src/core/Store.*`, `tst_store`) |
| M3 Scheduler + recovery | Done (`src/core/Scheduler.*`, `tst_scheduler`, fake clock) |
| M4 portrait shell, tray, single instance, bottom nav | Done (needs Windows manual test) |
| M5 Timer tab | Done (`TimerPage`, `TimerCard`, `TimerModel`) |
| M6 Alarm tab | Done (`AlarmPage`, `AlarmCard`, `AlarmModel`) |
| M7 Audio + completion window | Done in code (`AudioPlayer`, `SoundService`, `CompletionController`, `CompletionWindow.qml`); **audio untested here (no sound device), needs Windows test** |
| M8 Completion commands | Done in code (`platform/CommandLauncherWin.cpp`, validation in `core/Validation.*`); compiled in Windows CI, **needs Windows test** |
| M9 Stopwatch | Done (`StopwatchController`, `StopwatchPage`) |
| M10 Settings + lifecycle | Done in code (autostart, volume, default sound, typed RESET, exit confirmation, `SystemEvents` for clock change / resume); **needs Windows test** |
| M11 Polish / a11y | Partly: tooltips on icon buttons, focus rings, accessible names. Not done: Esc/Alt+F4 on completion window, full keyboard pass, reduced-motion toggle (not in spec) |
| M12 Release v1.0.0 | Not started (workflow exists: tag `v*.*.*`) |

## Architecture as built

- `src/core` (Qt Core + QtSql, static lib `timertool_core`): `Domain`, `Recurrence`, `Validation`, `Store`, `Scheduler`.
  The scheduler arms one single-shot timer (max 30 s), measures running timers on the monotonic clock,
  persists the wall deadline for restart/resume, queues completions, emits `commandRequested` once per completion.
- `src/audio` (`timertool_audio`): miniaudio wrapper; vendored header in `third_party/miniaudio`.
- `src/platform`: `CommandLauncher`, `AutoStart`, `SystemEvents`, `PlatformWindow` each with `*Win.cpp` and `*Generic.cpp`.
- `src/app`: QObjects exposed to QML (`TimerModel`, `AlarmModel`, `StopwatchController`, `CompletionController`,
  `SoundService`, `SettingsController`, `TrayController`, `AppSettings`, ...). `main.cpp` wires everything.
  Models take drafts as `QVariantMap` and validate in C++ (`validate`, `save` return an error string).
- QML: `Main.qml` creates pages as components; `PageHost` loads all pages and reports the tallest `implicitHeight`;
  the window height follows it (min 660, max screen) so no tab scrolls and switching tabs never resizes.
  Pages with a list/editor use two `SlidePane`s; the editor keeps its draft when you press Back, Cancel discards it.
- Data: `AppLocalDataLocation/data/scheduling.db` (`--data-dir` overrides; `--tour` uses a temp folder).
  Settings INI: `AppConfigLocation/settings.ini`. Autostart Run value name `TimerToolQt`.

## Not verified / known gaps

- Everything Windows-specific at runtime (tray, hide/show, completion window focus behavior, sound, commands, autostart,
  time-change/resume events, DWM corners). CI proves it compiles and unit tests pass.
- Completion window uses `Qt.WindowDoesNotAcceptFocus` (no focus steal, mouse works, but no keyboard: no Esc dismiss; Alt+F4/close dismisses).
- Undo toast after deleting an inactive item (spec-only) is not implemented (deferred, PRD Q4).
- Missing default sound now shows a warning band in Settings.
- `TrayController` has no unit test (needs a display).

## Next steps

1. Test the "Latest dev build" on Windows (list below) and report problems.
2. Fix issues found; then M11 leftovers (completion window Esc, keyboard pass) and tag `v1.0.0` (M12).
3. Optional: Undo toast, warning for missing default sound.

## Manual Windows test of the current build (PRD 9.3 items 1-7)

Download `TimerTool-windows-x64.zip` from the "Latest dev build" pre-release. Check: tray icon, left-click
shows centered, menu, Exit (confirms when something is active); X button/Esc hide, clicking elsewhere does NOT hide;
second launch shows the window; no taskbar/Alt-Tab entry; `--autostart` starts hidden; rounded corners on Windows 11;
create a 10 s timer, hide the window, wait: completion window appears on top with looping sound, Silence, Dismiss;
alarm + weekdays; stopwatch laps; sound Browse/Preview/Stop; program on completion (`.bat` hidden/visible, nonzero exit
shows an error); Settings: startup toggle (check regedit `HKCU\...\Run\TimerToolQt`), volume, reset (type RESET);
sleep/resume and clock changes with a running timer and alarm.
Report anything off.

## Environment notes

- Local Qt is 6.4.2 (CI uses 6.8.3). Needed apt packages for running QML here:
  `qml6-module-qtqml-workerscript qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtquick`.
- Visual headless check: `xvfb-run -a -s "-screen 0 1000x900x24" ./build/TimerTool --tour <dir> --settings <ini>`.
  `QT_QPA_PLATFORM=offscreen` renders shaders blank.

## UI pass: editors (after first Windows test)
- Timer/Alarm editors use `pages/EditorPane.qml`: fixed header and footer (Cancel + Start/Add/Save) above the tab bar, scrollable form in between. The window height ignores the optional "Run a program" fields (`optionalHeight`), so enabling it scrolls instead of resizing.
- `CommandSection` shows its fields only while "Run a program when done" is on (animated).
- `--tour` captures `03b`/`06b` editor screenshots with the program fields open.
- Completion popup is a top-level window (`transientParent: null`) so it shows centered even while the main window is hidden in the tray.
- Browse buttons use `SoundService::browseFile` (native `QFileDialog` from C++) instead of QML `FileDialog`, which did not open on Windows.

## Startup resilience (user report: app sometimes won't start until AppData\Local\TimerTool is deleted)
- Root cause not reproduced (suspects: bad saved data, e.g. database/settings state). `timertool.log` was truncated on every start, which destroyed the evidence; it is now appended (rotated at 256 KB to `.old`) and logs the exit code.
- `starting.marker` exists from start until the window is up. If it is found at the next start, `scheduling.db*` and `settings.ini` are renamed to `*.bak` and the app starts clean, with an info box. If it still fails to start, ask for `timertool.log` (and the `.bak` files).
- Windows crash found from the log (`FATAL … 0xC0000005 at 00007ff6500add8f`, after "store opened"): matched to `ma_context_get_MMDevice__wasapi` (miniaudio WASAPI default-device lookup) by `addr2line`/`objdump` on the CI exe (symbols are not stripped; assume module base ends in 0000, check which offset lands on an instruction). It happens when a pending completion plays at startup (inside `scheduler.start()`, before the event loop). Completion sound now starts 300 ms after the completion is raised, from the event loop. Log breadcrumbs "opening audio device" / "audio device result N" were added; the crash line now includes the module base and offset.
