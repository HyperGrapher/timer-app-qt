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
| M0 rename/strip/restructure | **Done** (Lumina -> TimerTool, demo content removed, `src/app`, `src/platform`) |
| M4 portrait shell + tray + single instance + bottom nav | **Done, needs Windows manual test** (see below) |
| CI: Windows build published | **Done and verified** (run on 01f91c3 green, `dev-latest` pre-release has the zip) (artifact + rolling `dev-latest` pre-release; tag `v*.*.*` -> release) |
| M1 domain + recurrence (Qt Core, tests) | **Done** (`src/core/Domain.h`, `Recurrence.*`, `tests/tst_recurrence.cpp`, static lib `timertool_core`). DST tests run on Linux only (TZ switching) |
| M2 Store (QtSql, schema v1) | **Done** (`src/core/Store.*`, `tests/tst_store.cpp`) |
| M3 Scheduler + recovery | **Done** (`src/core/Scheduler.*`, 18 tests with a fake clock). Timers run on the monotonic clock; wall deadline only for restart/resume |
| M5 Timer tab | Not started |
| M6 Alarm tab | Not started |
| M7 Audio + completion window | Not started |
| M8 Completion commands (Win32) | Not started |
| M9 Stopwatch | Not started |
| M10 Settings tab + lifecycle events | Not started (Settings page only has Exit) |
| M11 Polish / a11y / README | Not started |
| M12 Release v1.0.0 | Not started |

## What exists now

- `src/app/TrayController.*`: tray icon + menu (Open / next-event text / Silence / Exit), toggle on
  left click, placement near the tray (`placeNear`, pure and testable), hide-on-focus-loss
  (Windows only, 750 ms grace, `dialogOpen` guard for native dialogs), hides to quit when no tray.
- `src/app/SingleInstance.*`: `QLocalServer`; second process sends "show". Tested.
- `src/qml/Main.qml`: fixed-size frameless `Qt.Tool` window, starts hidden, `onClosing` hides,
  Esc hides, Ctrl+1..4 switch tabs, mood spread from tapped tab.
- `src/qml/navigation/BottomNav.qml` + `LiquidIndicator.qml` (now axis-aware), `PageHost` has
  `horizontal`. Pages: `PlaceholderPage` (Timer/Alarm/Stopwatch), `SettingsPage` (Exit only).
- `DemoTour.qml` adapted (`--tour`). `--autostart` starts hidden.
- Icons added to `Icons.qml` (clockCountdown, alarm, timer, bell, trash, pencil, plus, arrowLeft,
  speaker, folderOpen, power). Phosphor has no stopwatch glyph; the Stopwatch tab uses `timer`.
- Build quirk: QML type registration includes headers by bare name, so `src/app` is on the include path.

## Next steps (in order)

1. ~~M1~~ done. Qt-gotcha: DST gap resolves to the first valid time after the gap (Qt moves 02:30 to 03:30).
   `timertool_core` will need `Qt6::Sql` once `Store` lands.
2. **M2** `Store` (schema from FLTK `src/repository.cpp:162-181`, `user_version=1`, recreate on mismatch, WAL,
   transactions). Data dir `QStandardPaths::AppLocalDataLocation`.
3. **M3** `Scheduler` + `Clock` + `recover(startup|resume|clockChange)`; tests with fake clock.
4. M5..M12 per PRD section 8. Add `SystemEvents` (WM_TIMECHANGE / resume) in M10, `CommandLauncher` in M8.
5. Window size is fixed, so every page must scroll internally when its content is taller than the page area
   (use a Flickable/ListView); keep the tallest tab (editors) within ~660 px or make it scroll.

## Manual Windows test of the current build (PRD 9.3 items 1-7)

Download `TimerTool-windows-x64.zip` from the "Latest dev build" pre-release. Check: tray icon, left-click
shows centered, menu, Exit; X button/Esc hide, clicking elsewhere does NOT hide; second launch shows the window; no taskbar/Alt-Tab entry;
`--autostart` starts hidden; rounded corners on Windows 11.
Report anything off.

## Environment notes

- Local Qt is 6.4.2 (CI uses 6.8.3). Needed apt packages for running QML here:
  `qml6-module-qtqml-workerscript qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtquick`.
- Visual headless check: `xvfb-run -a -s "-screen 0 1000x900x24" ./build/TimerTool --tour <dir> --settings <ini>`.
  `QT_QPA_PLATFORM=offscreen` renders shaders blank.
