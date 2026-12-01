# TimerTool (Qt) — PRD and Implementation Plan

Status: **Plan only. No feature code has been written.**
Date: 2026-12-01

This document replaces the old `docs/PRD.md`, which described the *Lumina* UI proof of concept
that this repo started as. That text is still in git history; the design reasoning for the
starter UI stays in [`IMPLEMENTATION_PLAN.md`](IMPLEMENTATION_PLAN.md) and is referenced below
instead of repeated.

Terms: **FLTK repo** = `timer-toolkit-fltk` (read-only, source of truth for behavior).
**Starter** = this repo as it is today (Lumina). Paths in `src/...` without a prefix refer to
the FLTK repo unless they start with `src/qml`, `src/shaders`, or are marked "starter".

---

## 1. Overview, goals, non-goals

### 1.1 Overview

TimerTool is a personal Windows alarm / timer / stopwatch app that lives in the system tray.
The FLTK version works but looks like a stock-widget app. This project re-creates it in
Qt Quick with a portrait, phone-proportioned, frameless window that reuses the starter's
aurora background, section moods, liquid selection pill, page transitions and custom controls.

### 1.2 Goals

1. **Behavior parity** with the FLTK app (section 3): timers, alarms (3 modes), stopwatch,
   sound, completion commands, completion notification queue, persistence, recovery after
   sleep/restart, tray lifecycle, single instance, autostart.
2. **Modern look**: portrait frameless window using the starter's animation system (section 4).
3. **Core logic in plain C++/Qt Core**, unit-tested on Linux in CI, separate from the UI.
4. **One Windows release artifact from GitHub CI** (section 10), plus a downloadable build on
   every push so you can test tray/frameless behavior on your machine.

### 1.3 Non-goals

Same as the FLTK spec's "Explicitly Out of Scope" (`timertool-prompt.md`, last section):
snooze, history, manual ordering, multiple stopwatches, stopwatch persistence, lap export,
command presets/retries/output capture, global hotkeys, themes, installer, 32-bit, non-Windows
*releases*, data migrations. Additionally for this project:

- No maximize, no resizing (the window is fixed-size).
- No new features beyond FLTK parity. Ideas are in section 11 only.
- The starter's demo content (Overview/Collections/Activity/Preferences pages, mock models) is
  removed, not kept "for later".

---

## 2. Findings

### 2.1 timer-toolkit-fltk

C++20, FLTK 1.4.5, SQLite, miniaudio, Catch2, CMake + vcpkg, Visual Studio generator, x64 Windows
only. About 3,000 lines of source plus a 529-line spec (`timertool-prompt.md`).

| File | Lines | Role | Windows API | FLTK | Reusability |
|---|---|---|---|---|---|
| `src/domain.hpp/.cpp` | 91 / 182 | Types (`Timer`, `Alarm`, `Completion`, `CommandConfig`), `calculateNextOccurrence`, `timerRemainingSeconds`, duration/date formatting, occurrence key, default names | `localtime_s` only | none | **High.** Pure logic; rewrite the `std::tm`/`mktime` code with `QDateTime` so DST handling is testable |
| `src/repository.hpp/.cpp` | 41 / 415 | SQLite for timers, alarms, completions (`scheduling.db`, `user_version=1`, recreated if mismatched) and a key/value `settings.db` | `SHGetKnownFolderPath` for `%LOCALAPPDATA%\TimerTool` | none | **High.** Same schema can be kept; swap raw SQLite for QtSql |
| `src/audio_player.hpp/.cpp` | 27 / 88 | miniaudio engine; one sound at a time, stream from file, loop, volume | none | none | **Very high.** Almost portable as is |
| `src/command_launcher.hpp/.cpp` | 47 / 168 | Launches `.exe`/`.bat`/`.cmd`/`.ps1` hidden or visible via `CreateProcessW`, tracks exit codes, env-var expansion | `CreateProcessW`, `GetExitCodeProcess`, `ExpandEnvironmentStrings`, `GetSystemDirectory` | none | **Medium.** Narrow Win32 class; keep Win32, replace UTF-8/wide helpers with `QString` |
| `src/main.cpp` | 2,284 | **Everything else**: all UI, the `App` coordinator *and the scheduling loop* (`tick`, `processDueItems`, `triggerCompletion`, completion queue, `recoverSchedules`), tray, single instance, autostart, focus-loss hide, centering | Win32 tray (`Shell_NotifyIcon`), mutex, `WM_TIMECHANGE`, `WM_POWERBROADCAST`, registry Run key, `GetForegroundWindow`, `SetWindowPos`/`WS_EX_TOOLWINDOW` | all UI | **Logic: rewrite, not port.** It is interleaved with widgets, but the logic is small and clear |
| `tests/*` | 12 / 68 / 118 | Catch2: domain (7 cases) and repository (4 cases) | — | none | Port to Qt Test; extend (see section 9) |

**Separation verdict.** Time math, persistence, audio and command launching are cleanly
separated (the four `timer_tool_core` files link no FLTK). **The scheduler is not separated:** it
lives inside `App` in `main.cpp` (lines ~1922–2128) and mutates FLTK-bound state. The first
architectural task is therefore to extract it into a testable class (section 6).

**Behaviors the code implements** (verified in source; the spec doc says the same):
timers (running/paused/completed, pause/resume/restart/edit/delete, sort order), alarms
(next occurrence / specific date / weekdays, enable/disable, recurring advance, duplicate
suppression via occurrence key), stopwatch with laps (max 1000, 30 Hz-style updating from a
monotonic clock), completion queue with looping sound, 15-minute sound cap, Silence/Dismiss,
command launching with exit-code tracking, missing-sound warning, per-item sound/command,
Launch-at-startup via the HKCU Run key, volume, default sound, typed `RESET` confirmation,
tray (left-click open, menu: Open / next-event summary / Silence / Exit), single instance,
`--autostart`, Esc and focus-loss hide, exit confirmation when anything is active, DST/clock-change
rescheduling (`WM_TIMECHANGE`), resume handling (`WM_POWERBROADCAST`).

**Where the spec and the code differ** (the Qt port must pick one; see Open Questions Q4):

| Spec says (`timertool-prompt.md`) | Code does |
|---|---|
| Running timers use elapsed real time, unaffected by wall-clock changes | Timers store a wall-clock `deadline` (`system_clock`), so a clock change moves them (`domain.cpp: timerRemainingSeconds`) |
| Delete of an inactive item offers Undo | No undo (`main.cpp: performTimerAction`) |
| A modified draft survives Back/tab switch/auto-hide | Editor fields are reset every time an editor opens (`openTimerEditor`) |
| Name limited to 80 characters | No limit |
| Save disabled while input is invalid, errors inline | Save always enabled; `fl_alert` dialogs on click |
| Warn when the default sound is missing | No warning; silently empty |
| Security acknowledgment only when command is first enabled or target/args change | Asked on every save with command enabled (`validateCommand`) |
| Esc hides the window only when no editor/dialog is active | Esc always hides (`MainWindow::handle`) |
| Completion window: Alt+F4 / Esc dismiss, appears without stealing focus, Alt-Tab visible | Buttons only; shown with `SWP_NOACTIVATE` |
| Missed completions on resume are listed chronologically, one per recurring alarm | Alarms/timers are processed in list order; recurring alarms advance once (so "one per interval" holds) |
| Per-monitor DPI awareness | No DPI manifest found in `src/app.rc` / CMake (FLTK may handle it internally — not verified) |

**Windows-specific features to re-implement (all are inherently Windows):** tray icon,
single-instance, autostart registry entry, time-change and resume events, launching external
programs, "out of taskbar / Alt-Tab" window style, "show without stealing focus", DWM
rounded corners, per-monitor placement near the tray.

**Data/config formats:** SQLite files in `%LOCALAPPDATA%\TimerTool\` (`scheduling.db`,
`settings.db`, WAL mode). Schema is three tables (`timers`, `alarms`, `completions`) at
`PRAGMA user_version=1` (`src/repository.cpp:162-181`). Settings keys: `volume` (default 80),
`default_sound`, `default_sound_configured`. No JSON, no INI.

**CLI:** only `--autostart` (starts hidden). No other arguments.

### 2.2 timer-app-qt (the starter, "Lumina")

| Item | Value |
|---|---|
| Qt | Supported target **6.8** (CI and releases use 6.8.3); `find_package(Qt6 6.4 ...)`, so it also builds on the Qt 6.4.2 installed in this environment |
| Build | CMake ≥ 3.21 + Ninja, C++17, one `build/` folder (`CMakeLists.txt`, `AGENTS.md`) |
| UI stack | **Qt Quick / QML** with Qt Quick Controls (style `Basic`, every control custom-drawn), Qt Shader Tools (5 shaders in `src/shaders/`). **No Qt Widgets, Qt Sql, or Qt Multimedia** are linked today |
| Module | One QML module `Lumina` built with `qt_add_qml_module` (`QML_ELEMENT`, singletons via `QT_QML_SINGLETON_TYPE`); QML files are aliased to the module root |
| Platform code | `WindowChrome` + `PlatformWindowWin.cpp` (DWM rounded corners, opaque window on Windows) / `PlatformWindowGeneric.cpp` (transparent window on Linux) |
| Tests | Qt Test: `tst_tasksimulator`, `tst_collectionmodel`, `tst_appsettings` (all pass here) |
| CI | `.github/workflows/ci.yml`: Windows (MinGW 13.1) + Linux build, ctest, Xvfb `--tour` with screenshots. `release.yml`: on `v*.*.*` tags builds Windows zip + Linux tar.gz and publishes a GitHub Release |
| Fonts/icons | Inter (4 weights) + Phosphor (regular and fill; ~490 KB each, appears to be the full icon set), bundled in `resources/fonts/` |
| Window today | 1180×760 resizable, frameless, custom title bar, maximize/restore, `ResizeBorder`, quits when the window closes |

**What the starter does *not* provide** (all new work): tray, hide-on-close, single instance,
persistence of anything except UI settings, scheduling, audio, process launching, portrait
layout, bottom navigation, any timer/alarm/stopwatch UI.

#### 2.2.1 Catalog of reusable UI pieces

| Name | Path | What it is | Used for in TimerTool |
|---|---|---|---|
| `Theme` | `src/qml/theme/Theme.qml` | Singleton: typography, spacing, radii, glass colors, status colors, animated `accent`/`accentSecondary` bound to `Theme.section`; helpers `withAlpha`, `mix`. Also holds window-shell numbers (`sidebarWidth`, `titleBarHeight`, `resizeGrip`) | Kept. Remove sidebar/resize constants, add window size and bottom-nav height |
| `Motion` | `src/qml/theme/Motion.qml` | Singleton of every duration/distance/easing; `reducedMotion` collapses them | Kept unchanged; all new animations must use its names |
| `Palettes` | `src/qml/theme/Palettes.qml` | Four moods (Nebula, Lagoon, Ember, Glacier): 4 blob colors, base, two accents | Kept. One mood per tab (section 4.3) |
| `Icons` | `src/qml/theme/Icons.qml` | Phosphor glyph codepoints by name | Kept; add the glyphs we need (bell, timer, stopwatch, trash, pencil, arrow-left, plus, speaker, folder-open…) by looking up codepoints in the bundled font |
| `AuroraBackground` + `aurora.frag` | `src/qml/effects/`, `src/shaders/` | Full-window shader; `setMood()`, `spreadMood(mood, origin)` ink-spread palette change, retargets if interrupted | Kept; portrait size needs checking (uses `itemSize`, so it should scale) |
| `AmbientClock` | `src/AmbientClock.*` | C++ `QTimer` at 30 Hz that drives all endless motion; stops when not running | Kept. Hidden-to-tray ⇒ `ambientActive=false` ⇒ zero rendering and zero ticks |
| `PageHost` | `src/qml/pages/PageHost.qml` | Keeps pages alive after first visit, cross-fade + 18 px slide, direction-aware, retargets on rapid switching, only the current page is `enabled` | Kept; slide axis changed to horizontal for tabs (section 4.3). Also reused for list ↔ editor |
| `PageBase` | `src/qml/pages/PageBase.qml` | `reveal(order)` staggered entrance driven by one clock | Kept; cards and rows use it |
| `LiquidIndicator` | `src/qml/navigation/LiquidIndicator.qml` | Pill whose leading edge moves first, trailing edge overshoots | Needs an **axis option** (currently vertical only) for the bottom bar |
| `Sidebar` / `SidebarItem` | `src/qml/navigation/` | Vertical nav with icon + label, keyboard Up/Down, emits click origin for the mood spread | Replaced by a new `BottomNav` built on the same pattern |
| `TitleBar`, `WindowButton`, `ResizeBorder` | `src/qml/shell/` | Drag via `startSystemMove`, double-click maximize, window buttons; edge resize | `TitleBar` simplified (drag + one hide button); `WindowButton` kept; `ResizeBorder` removed |
| `GlassCard`, `GlassPanel`, `SoftShadow` | `src/qml/controls/`, `effects/` | Glass surfaces; card lifts, tilts and catches light on hover | Timer/alarm cards, editor panels, settings groups |
| `PrimaryButton`, `SecondaryButton` | `src/qml/controls/` | Accent-gradient CTA with glow; secondary glass button; hover/press/focus/disabled states | All actions (Save, New Timer, Dismiss…) |
| `ToggleSwitch` | `src/qml/controls/` | Squash-and-stretch switch | Alarm enabled, Launch at startup, command enabled, show window |
| `SegmentedControl` | `src/qml/controls/` | Sliding-pill option row, arrow-key navigation | Alarm mode (Next / Date / Weekdays) |
| `StyledSlider` | `src/qml/controls/` | Accent slider | Global volume |
| `SettingRow` | `src/qml/controls/` | Icon + title + description + control | Settings tab rows |
| `ProgressRing` + `ring.frag` | `src/qml/controls/`, `src/shaders/` | Shader ring, animated value, glow | Timer card progress (replaces FLTK's flat bar; presentation only) |
| `StatusCard` | `src/qml/controls/` | Card that morphs icon/color between idle/running/paused/completed/failed | Stopwatch state; completion window header; command-error state maps to `failed` |
| `AnimatedNumber` | `src/qml/controls/` | Counts up to a value | Not for countdown digits (would re-animate every second). Probably unused |
| `Icon` | `src/qml/controls/` | Glyph text item | Everywhere |
| `PerformanceOverlay`, `FrameStats` | `src/qml/controls/`, `src/FrameStats.*` | FPS/frame-time overlay | Kept as a developer flag, not in the UI |
| `DemoTour` | `src/qml/DemoTour.qml` | `--tour <dir>`: navigates, saves screenshots, rapid-switch check, prints `TOUR stress OK` | **Adapt** to the new screens; it is our headless UI verification (section 9) |
| `StepTimeline`, `EnergyOrb`, `CollectionModel`, `TaskSimulator`, four pages | various | Demo content | Removed (EnergyOrb optional, see section 11) |
| `AppSettings` | `src/AppSettings.*` | `QSettings` INI wrapper; `reducedMotion`, `ambientEnabled`, etc. | Kept as the base for the persisted UI/app settings (volume, default sound, last sound folder) |

---

## 3. Feature parity table

Decision legend: **keep** = same behavior, **change** = same feature, different mechanism or
presentation, **drop** = not carried over. "Spec only" = described in `timertool-prompt.md` but
not implemented in the FLTK code (see 2.1); these default to *implement* unless you say otherwise
(Q4).

Sources: `main.cpp` (MC), `domain.cpp` (DOM), `repository.cpp` (REPO), `audio_player.cpp` (AUD),
`command_launcher.cpp` (CMD), `timertool-prompt.md` (SPEC).

| # | Feature | Source | Decision | Reason / notes |
|---|---|---|---|---|
| **Timers** |||||
| 1 | Create timer (H 0–99, M/S 0–59, max 99:59:59, non-zero), starts immediately | MC `saveTimerEditor`, `openTimerEditor` (default 00:05:00) | keep | Inline validation + Save disabled while invalid is *spec only* → implement |
| 2 | Pause / Resume / Restart / Edit / Delete; completed shows "Start" | MC `performTimerAction` | keep | |
| 3 | Edit: metadata keeps progress; changing duration restarts, with confirm | MC `saveTimerEditor` | keep | Confirm is an in-window sheet, not an OS dialog |
| 4 | Sort: running (soonest first) → paused → completed; creation order ties | MC `rebuildTimerList` (`stable_sort`) | change | Sorting moves from UI code into `TimerModel` |
| 5 | Persist remaining time (paused) / deadline (running); recover on restart; clamp to completed | DOM `timerRemainingSeconds`, REPO | keep | |
| 6 | Display never completes early (round up) | DOM `timerRemainingSeconds` | keep | |
| 7 | Timers immune to wall-clock changes | SPEC only | change/implement | Needs a monotonic reference while running (Q4) |
| 8 | Card: name, big time, state, "Set for", sound/command markers, progress | MC `rebuildTimerList` | change | Progress bar → `ProgressRing`; same information |
| 9 | Delete running timer confirms; inactive deletes immediately | MC `performTimerAction` | keep | Undo toast: spec only (Q4) |
| 10 | Default names `Timer`, `Timer 2`… | DOM `defaultItemName` | keep | Name ≤ 80 chars: spec only |
| **Alarms** |||||
| 11 | Modes: next occurrence / specific date / selected weekdays | DOM `calculateNextOccurrence`, MC alarm editor | keep | |
| 12 | Seconds supported; hour 0–23 | MC alarm editor | keep | |
| 13 | Save blocked if no future occurrence / no weekday selected | MC `saveAlarmEditor` | keep | Becomes inline + disabled Save |
| 14 | New alarm enabled; edit preserves enabled state | MC `saveAlarmEditor` | keep | |
| 15 | One-shot alarms become disabled after firing; recurring advance | MC `processDueItems` | keep | |
| 16 | Duplicate-fire suppression by occurrence key (`%Y-%m-%dT%H:%M:%S`) | DOM `makeOccurrenceKey`, MC `processDueItems` | keep | |
| 17 | Recompute on clock/time-zone change; never fire retroactively | MC `rescheduleAfterSystemChange` (`WM_TIMECHANGE`) | keep | Windows event hook (section 6.4) |
| 18 | DST gap → next valid time; repeated hour → first occurrence | SPEC; DOM uses `mktime` with `tm_isdst=-1` | keep | Re-expressed with `QDateTime`; explicit tests (section 9). Exact `mktime` behavior at gaps was not verified |
| 19 | Sort: enabled by next time, then disabled | MC `rebuildAlarmList` | change | Moves into `AlarmModel` |
| 20 | Card: name, next local date/time, recurrence summary, enabled, markers, relative time | MC `rebuildAlarmList`, DOM `alarmRecurrenceSummary` | keep | |
| **Stopwatch** |||||
| 21 | Start / Pause / Resume / Reset / Lap, `HH:MM:SS.hh`, max 1000 laps, lap list with split and total, session-only | MC `toggleStopwatch`, `addLap`, `updateStopwatchDisplay` | keep | Update at ~30 Hz **only while visible** |
| **Sound** |||||
| 22 | WAV/MP3 playback, loop, volume, one sound at a time | AUD | keep | miniaudio retained (Q3) |
| 23 | Per-item sound: default path / chosen file / none; Browse, Default, No sound, Preview (plays once, Stop) | MC `browseSound`, `previewSound` | keep | |
| 24 | Default sound `%WINDIR%\Media\Alarm01.wav` → `Windows Notify Calendar.wav` → none | MC `defaultSoundPath` | keep | |
| 25 | Completion sound loops until Silence/Dismiss, auto-stops after 15 min | MC `tick`, `showCurrentCompletion` | keep | |
| 26 | Missing sound file → item warning, silent completion | MC `rebuildTimerList`, `showCurrentCompletion` | keep | |
| 27 | Audio failure shown in completion window; command still runs | MC `showCurrentCompletion` | keep | |
| 28 | Volume 0–100 (default 80), persisted | MC `changeVolume` | keep | Never touches Windows system volume |
| **Completion commands** |||||
| 29 | Optional per-item command: `.exe/.bat/.cmd/.ps1`, args, working dir, show-window checkbox | CMD, MC `readCommandEditor`, `validateCommand` | keep | Win32 `CreateProcess` kept, hidden behind a narrow interface |
| 30 | At-most-once: mark processed *before* launching; persisted per completion | MC `processPendingCommands`, REPO `completions.command_processed` | keep | |
| 31 | Exit code/launch error shown on card and notification | MC `processCommandResults` | keep | |
| 32 | Launched processes outlive the app | CMD (handles closed, not terminated) | keep | Rules out `QProcess` (kills child on destruction) |
| 33 | Security acknowledgment before saving a command | MC `validateCommand` | keep | Code asks on every save; spec says only when enabled/changed → follow spec (Q4) |
| **Completion notification** |||||
| 34 | One always-on-top window, FIFO queue, "+N queued", Silence, Dismiss, error band | MC `buildCompletionWindow`, `showCurrentCompletion`, `dismissCompletion` | change | Becomes a second QML window styled like the main window |
| 35 | Pending completions survive a crash | REPO `completions`, MC ctor | keep | |
| 36 | Deleting an item removes its queued completions | MC `removeCompletions` | keep | |
| 37 | Esc / Alt+F4 dismiss; no focus steal; visible in Alt-Tab | SPEC only | implement | Windows-only parts need manual testing |
| 38 | Snooze | — | drop | Not in FLTK, explicitly out of scope |
| **Persistence / settings** |||||
| 39 | SQLite scheduling DB, `user_version=1`, recreate on mismatch, WAL, `synchronous=FULL` | REPO | change | Same schema via **QtSql** (Q3); location decision Q2 |
| 40 | Settings store separate from scheduling store | REPO `settings.db` | change | `QSettings` INI (the starter's `AppSettings` pattern); simpler than a second DB. Reset must not touch it |
| 41 | Reset saved alarms and timers with typed `RESET` | MC `resetSchedulingData` | keep | Typed-confirmation field in an in-window sheet |
| 42 | Launch at startup via HKCU Run key (`--autostart`), registry is source of truth | MC `setAutoStart`, `isAutoStartEnabled` | keep | `QSettings(NativeFormat)` on the Run key |
| 43 | Settings tab: startup, default sound, volume, reset, exit | MC `buildSettingsTab` | keep | |
| **Window / tray / process** |||||
| 44 | Tray icon; left-click opens; menu: Open / next-event summary / Silence active / Exit | MC `trayWindowProcedure` | change | `QSystemTrayIcon` (needs Qt Widgets, Q5) |
| 45 | Exit confirms if any timer running or alarm enabled | MC `requestExit` | keep | |
| 46 | Single instance; second launch shows the first | MC `wWinMain` (named mutex + posted message) | change | `QLocalServer`/`QLocalSocket` (Q6) |
| 47 | `--autostart` starts hidden | MC `wWinMain` | keep | |
| 48 | Close/Esc/focus-loss hide, timers keep running | MC `MainWindow::handle`, `hideIfFocusWasLost` | keep | |
| 49 | Re-center on every show (cursor monitor for tray, foreground monitor otherwise) | MC `centerWindow` | change | Place near the tray icon (Q8) |
| 50 | Out of taskbar and Alt-Tab (`WS_EX_TOOLWINDOW`) | MC `show` | keep | `Qt.Tool` window flag |
| 51 | Fixed size 460×620, frameless, drag by header, Hide button | MC constants, `MainWindow::handle` | change | New portrait size (Q7); drag via `startSystemMove` |
| 52 | Four tabs with active-count labels (`Timer (2)`) | MC `buildUi`, `rebuildTimerList` | keep | Count shown as a badge on the bottom bar |
| 53 | Keyboard navigation, tooltips on icon buttons, no paste into time fields | SPEC, MC `TimeSpinner` | keep | Tooltips are spec-only; paste block exists |
| 54 | Time-change and sleep/resume handling | MC `WM_TIMECHANGE`, `WM_POWERBROADCAST` | keep | Native event filter (section 6.4) |
| 55 | Per-monitor DPI | SPEC | change | Qt 6 is per-monitor DPI aware by default |
| 56 | Preserve list scroll position across refresh | MC `rebuildTimerList` | change | Free with a model/delegate list |
| 57 | Empty states with one prominent New button | MC `rebuildTimerList` | keep | |
| **Not carried over** |||||
| 58 | Starter demo pages, mock models, EnergyOrb hero, Aurora/glass **Preferences** (ambient speed, intensity, glass highlights, performance overlay) | starter | drop | FLTK has no theme settings (SPEC "Do not provide theme"). Defaults are fixed; reduced motion honored via flag (section 11) |
| 59 | FLTK custom tabs/cards/painting, `Fl_*` widgets, vcpkg/Visual Studio build | MC | drop | Replaced by Qt Quick and Qt's CMake build |

---

## 4. Screens and UX

Window: **fixed-size, portrait, frameless, out of taskbar/Alt-Tab, hides to tray.** Proposed
size 400×720 logical px (≈ 9:16; FLTK was 460×620). The final number is an open question (Q7);
it is one constant in `Theme.qml`.

### 4.1 Screen list

```
┌───────────────────────────────┐   Title bar (drag area): "TimerTool" + Hide (×)
│ TimerTool                  ×  │
│                               │
│   [ tab content ]             │   One of 4 tabs. Timer and Alarm each have a
│                               │   list view and an editor view (push/pop).
│                               │
│  ┌──────────────────────────┐ │
│  │ ⏲ Timer²  ⏰ Alarm¹  ⏱  ⚙ │ │   Bottom nav, liquid pill, count badges
│  └──────────────────────────┘ │
└───────────────────────────────┘
```

1. **Timer — list.** Cards sorted per row 4. Header shows active count and a "New Timer"
   button; empty state has one prominent button.
2. **Timer — editor.** Name; H/M/S fields (type, arrow keys, wheel, +/−; paste blocked);
   sound row (Default / Browse / No sound / Preview+Stop); command section (checkbox, target,
   arguments, working directory, "show window"); Save / Cancel; inline errors.
3. **Alarm — list.** Cards sorted per row 19.
4. **Alarm — editor.** Name; H/M/S; mode `SegmentedControl` (Next / Date / Weekdays); date
   fields *or* seven weekday chips; sound; command; Save / Cancel.
5. **Stopwatch.** Big `HH:MM:SS.hh`, state chip, Start/Pause/Resume, Lap, Reset, lap list.
6. **Settings.** Launch at startup, default sound, volume, Reset saved alarms and timers,
   Exit TimerTool.
7. **Confirmation sheet** (in-window, animated): delete running/enabled item, change timer
   duration, security acknowledgment, exit with active items, typed-`RESET`.
8. **Completion window** (separate always-on-top frameless window, same visual language):
   TIMER/ALARM label, item name, "+N queued", error band, Silence (while audio plays), Dismiss.

### 4.2 Navigation

Bottom bar with four tabs; Ctrl+1…4 (already in `Main.qml`) switch tabs; Left/Right arrows move
within the bar (adapting `Sidebar`'s Up/Down). Editors open *inside* their tab; Back or switching
tabs keeps the draft (spec); explicit Cancel discards it. At most one draft per tab type.
Esc: FLTK hides the window on Esc. **Proposed (follows the spec):** Esc closes an open sheet;
otherwise, inside an editor it does nothing; otherwise it hides the window.

### 4.3 Which existing animation applies where

| Interaction | Existing piece | How it is used |
|---|---|---|
| Switch tab | `PageHost` cross-fade + slide, `Motion.pageIn/pageOut` | Axis changed to horizontal, direction from tab order. Pages stay alive, so scroll position and drafts survive |
| Switch tab | `AuroraBackground.spreadMood` + `Theme.accent` re-tint | Mood spreads from the tapped bottom-bar icon. Mapping: Timer = Nebula, Alarm = Lagoon, Stopwatch = Ember, Settings = Glacier (keeps `Palettes.moods` order, no palette changes) |
| Switch tab | `LiquidIndicator` | Horizontal variant under the active tab |
| Tab content appears | `PageBase.reveal(order)` stagger | Cards/rows fade and rise in sequence |
| List ↔ editor | `PageHost` nested per tab (2 pages: list, editor) | Same slide/fade; direction forward on open, back on Back. Editor stays alive between visits = draft preserved |
| Card hover | `GlassCard` lift/tilt/light | Kept for mouse use; tilt is subtle (4°) |
| Buttons | `PrimaryButton` / `SecondaryButton` states | Every action; destructive actions use `Theme.danger` tint |
| Enable/disable, startup, command toggles | `ToggleSwitch` | |
| Timer progress | `ProgressRing` (value glides, glow while running) | Per running/paused card |
| Timer/stopwatch state, command errors | `StatusCard` icon morph + color shift | Stopwatch header; completion window header; `failed` = command error |
| Alarm mode | `SegmentedControl` sliding pill | |
| Volume | `StyledSlider` | |
| Window shown | starter `introAnimation` (opacity + scale 0.985, `Motion.windowIntro`) | Replayed each time the window is shown from the tray (cheap, pleasant) |
| Reduced motion | `Motion.reducedMotion` | All durations collapse automatically; `--reduced-motion` flag kept |
| Countdown digits | none | Plain text updated once per second (no animation) |

Ambient background runs only when the window is visible (`Main.qml: ambientActive` already
requires `shown`), so a hidden app renders nothing.

### 4.4 Title bar, close, minimize

- Title bar = drag area (`DragHandler` + `startSystemMove`, already in `TitleBar.qml`) with the
  app name and **one Hide button**. FLTK also has just a Hide button.
- No maximize, no resize (`ResizeBorder` removed, `minimumSize == maximumSize`).
- **Minimize** is not offered: a tool window has no taskbar button, so "minimize" and "hide"
  would be the same action. Hide button, Esc (see 4.2), Alt+F4 and focus loss all **hide to tray**.
- Quit paths: tray menu **Exit** and Settings → **Exit TimerTool** (both confirm when anything
  is active).
- Interactive controls must not start a drag: the title bar sits *under* the content in z-order
  (as in the starter), so only empty title area drags.

### 4.5 Window positioning

- Tray left-click: place the window above/beside the tray icon, clamped to the screen's
  `availableGeometry()`; the taskbar edge is inferred from `geometry()` vs `availableGeometry()`.
  Fallback when the tray rectangle is empty or unreliable (Windows 11 overflow area): bottom-right
  of the available area of the screen under the cursor.
- Manual launch: same placement, using the cursor's screen (FLTK used the foreground window's
  monitor; Qt has no portable API for that).
- Re-positioned on every show, like FLTK re-centers. Dragging moves the window only until it is
  hidden (Q8).
- Show animation: starter intro. On Windows 11 the DWM rounded corners are requested
  (`PlatformWindowWin.cpp`); Windows 10 gets square corners, as agreed for the starter.

---

## 5. Tray and background behavior

| Aspect | Design |
|---|---|
| Application type | `QApplication` (not `QGuiApplication`) — required by `QSystemTrayIcon`/`QMenu`. `setQuitOnLastWindowClosed(false)` |
| Icon | `app_icon.ico` from the FLTK repo is copied here (it is an asset, not FLTK code) and used for the tray and the exe resource |
| Left-click | Show/position the window (toggle: click again hides) |
| Menu | **Open TimerTool**; disabled item "next event" (same logic as `nextEventSummary`: nearest running timer or enabled alarm, or "No active schedules"); **Silence active notification** (only visible while a sound plays); **Exit**. Menu text refreshed in `aboutToShow` |
| Hide | Hide button, Esc, Alt+F4, focus loss → `window.hide()`; scheduler, completion queue, tray keep running |
| Focus-loss hide | `QWindow::activeChanged(false)` → 120 ms deferred check: hide unless focus went to another TimerTool window (completion window) or a native dialog is open (`dialogOpen` flag around file pickers). Confirmations are in-window sheets, so they do not leave the window |
| Single instance | `QLocalServer` (named pipe on Windows) listening under a fixed name; a second process connects, sends `show`, exits. A stale server name is removed on start. Qt-only, so it can be unit-tested on Linux. (FLTK spec says "no sockets"; that was about network IPC — a named pipe is the same idea as its hidden-window message — Q6) |
| Autostart | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, value `"<exe>" --autostart`, via `QSettings(NativeFormat)`; registry is the source of truth. Value name is `TimerToolQt` during development to avoid colliding with the FLTK app (Q2) |
| `--autostart` | Start with the window hidden |
| Quit path | Tray Exit / Settings Exit → confirm if active → stop audio → hide tray icon → `QCoreApplication::quit()`. Launched commands keep running |
| Notifications while hidden | The **completion window** (as in FLTK) appears always-on-top without taking keyboard focus, plus looping sound. No OS toast in v1 (optional enhancement) |
| Session end | Windows shutdown/logoff: let Qt quit normally; persisted state is already on disk, so nothing extra is needed |

---

## 6. Architecture

### 6.1 Principles

Follows `AGENTS.md`: small concrete classes, composition, RAII, platform code behind narrow
interfaces, no speculative abstraction. C++17 is the starter's standard and is enough
(no need to move to C++20).

### 6.2 Layers and folders

```
CMakeLists.txt                 targets: timertool_core (static), TimerTool (WIN32 exe), tests
src/
  core/                        Qt Core + QtSql only. No QtGui/Quick. Unit-testable anywhere.
    Domain.h/.cpp              Timer, Alarm, Completion, CommandConfig, enums, formatting
    Recurrence.h/.cpp          nextOccurrence(alarm, now), occurrenceKey, DST rules (QDateTime)
    Store.h/.cpp               QtSql/SQLite: load/save/delete, schema v1, reset, recreate-on-mismatch
    Scheduler.h/.cpp           owns timers, alarms, completion queue; single QTimer; recovery
    Clock.h                    tiny injectable clock (wall ms + monotonic ms) for tests
  audio/
    AudioPlayer.h/.cpp         miniaudio (single TU defines MINIAUDIO_IMPLEMENTATION)
  platform/                    each interface has a Windows .cpp and a stub/Generic .cpp
    CommandLauncher.h          Win32 CreateProcess + exit tracking; stub on other OSes
    AutoStart.h                Run-key read/write
    SystemEvents.h             WM_TIMECHANGE / power resume → signals (native event filter)
    PlatformWindow.h           (starter) DWM corners; add: tool-window/no-activate helpers
  app/                         QObject adapters exposed to QML
    TimerModel.h/.cpp          QAbstractListModel over Scheduler timers (roles + sort)
    AlarmModel.h/.cpp          same for alarms
    StopwatchController.h/.cpp
    CompletionController.h/.cpp  front of the queue, Silence/Dismiss, audio hookup
    TrayController.h/.cpp      QSystemTrayIcon + menu + show/hide/placement
    SingleInstance.h/.cpp
    AppSettings.h/.cpp         (starter) + volume, defaultSound, lastSoundDir
    WindowChrome.h/.cpp        (starter) frameless/rounded handling
  main.cpp
  qml/  theme/ shell/ navigation/ pages/ controls/ effects/   (starter layout, section 2.2.1)
  shaders/
third_party/miniaudio/         miniaudio.h (public domain / MIT-0), vendored with its license (Q3)
resources/ fonts/, app_icon.ico
tests/                         Qt Test (+ QtQuickTest later)
```

The existing flat `src/` becomes this layout in milestone M0. `AGENTS.md` ("C++ in `src/`, QML
in `src/qml/`") is still respected. `AGENTS.md` mentions a `vcpkg.json`; this repo has none and
CI uses `install-qt-action`, so no vcpkg is introduced (Q3).

### 6.3 How the core is ported and exposed

- **Scheduling.** `Scheduler` replaces the logic currently in `App` (`tick`, `processDueItems`,
  `triggerCompletion`, `recoverSchedules`, `rescheduleAfterSystemChange`, `removeCompletions`).
  Instead of FLTK's 100 ms polling, it arms **one `QTimer` (single-shot, `Qt::PreciseTimer`)**
  for the nearest deadline and re-arms after every mutation, completion, resume and time change
  (this is what the FLTK spec asks for; the code polls). A 1 s UI tick runs only while the window is visible.
- **Time.** Alarms use `QDateTime`/`QTimeZone` (DST gap → first valid time after; repeated hour →
  first occurrence; both unit-tested). Running timers keep a monotonic deadline in memory
  (`QElapsedTimer`/steady clock) *and* a wall-clock deadline in the DB for recovery after restart.
- **Recovery.** `Scheduler::recover(reason)` with `startup | resume | clockChange`:
  startup/resume queue completions for everything past due, chronological, at most one per
  recurring alarm, then advance; `clockChange` recomputes alarms without firing.
- **Clock for tests.** `Scheduler` takes a small `Clock` (two `std::function<qint64()>` values),
  not a virtual hierarchy. Fake clock in tests; real one in the app.
- **Persistence.** `Store` keeps the FLTK schema and rules (three tables, `user_version=1`,
  recreate on mismatch, WAL + `synchronous=FULL`, transactions around completion/command-processed
  transitions). Writes happen on the GUI thread (no worker thread), as in FLTK.
- **Exposure to QML** follows the starter's pattern: objects created in `main.cpp`,
  passed through `engine.setInitialProperties` as `required property`s (as `chrome`, `appSettings`
  are today), classes marked `QML_ELEMENT` + `QML_UNCREATABLE`. Lists are
  `QAbstractListModel`s (`TimerModel`, `AlarmModel`) with `Q_INVOKABLE` actions
  (`pause(id)`, `restart(id)`, `remove(id)`, `save(...)`) and a countdown role that QML refreshes
  from a once-per-second tick. Editors submit plain `QVariantMap` drafts to a C++ `validate()`
  that returns field errors, so validation rules live in C++ and are tested there.
- **Audio.** Keep miniaudio (Q3). `AudioPlayer` is ported almost verbatim (`std::string` →
  `QString::toUtf8`, stays one-sound-at-a-time with priority: completion over preview). 15-minute
  cap is a `QTimer`. Device-lost handling: re-init on next play; no retry loop (spec).
- **Commands.** `CommandLauncher` (Windows) keeps `CreateProcessW` with the same per-extension
  launchers and `CREATE_NO_WINDOW`; exit codes observed with a `QWinEventNotifier` on the process
  handle (no polling). On Linux the stub returns "not supported", so the whole core still builds
  and tests.
- **Settings.** `AppSettings` (INI via `QSettings`) gains `volume`, `defaultSound`,
  `defaultSoundConfigured`, `lastSoundDir`. The INI is separate from the scheduling DB, so Reset
  cannot touch it.
- **Autostart / system events.** Small Windows-only files behind `AutoStart.h` and
  `SystemEvents.h`. `SystemEvents` installs a `QAbstractNativeEventFilter` for `WM_TIMECHANGE`
  and `WM_POWERBROADCAST/PBT_APMRESUMEAUTOMATIC`. Whether those broadcasts reach a hidden Qt
  window is **not verifiable here** (section 9, risk R3).

### 6.4 Build

- Core compiled into a static library `timertool_core` linked by the app and by all tests (the
  starter compiles sources directly into each test; the library avoids the duplication).
- Qt modules: `Core Gui Qml Quick QuickControls2 ShaderTools` (existing) + **`Widgets`** (tray),
  **`Sql`** (SQLite driver `qsqlite`, deployed by `windeployqt`), and **`QuickDialogs2`**
  (`FileDialog`, native Windows picker).
  All are present in this environment (Qt 6.4.2: Widgets, Sql with `libqsqlite.so`, Test, ShaderTools).
  `Qt Multimedia` is not used.
- Rename project/target/org from `Lumina` to `TimerTool` in M0 (CMake, `main.cpp`
  `setOrganizationName/ApplicationName`, QML module URI, CI artifact names).

---

## 7. Reuse vs. new code

| Area | From FLTK (re-written in Qt idioms) | From starter (reused) | New |
|---|---|---|---|
| Time/recurrence | `domain.cpp` logic and semantics | — | `Recurrence` on `QDateTime`; DST tests |
| Persistence | `repository.cpp` schema, rules, queries | `AppSettings` pattern | `Store` on QtSql |
| Scheduler | behavior of `App::tick/processDueItems/recover*` | — | `Scheduler` class (new structure; spec-aligned) |
| Audio | `audio_player.cpp` (near-verbatim) | — | volume/priority glue |
| Commands | `command_launcher.cpp` (Win32 core) | — | `QWinEventNotifier` exit tracking |
| Tray/lifecycle | behavior of `trayWindowProcedure`, `wWinMain`, `requestExit` | — | `TrayController`, `SingleInstance`, `AutoStart`, `SystemEvents` |
| Window shell | size/behavior rules | `WindowChrome`, `PlatformWindow*`, `TitleBar`, `WindowButton`, `Main.qml` skeleton | fixed-size portrait, tool window, placement near tray |
| Visual system | — | `Theme`, `Motion`, `Palettes`, `Icons`, `AuroraBackground`, `AmbientClock`, `PageHost`, `PageBase`, `LiquidIndicator`, `GlassCard`, buttons, `ToggleSwitch`, `SegmentedControl`, `StyledSlider`, `SettingRow`, `ProgressRing`, `StatusCard`, `SoftShadow`, `Icon`, `DemoTour`, shaders, fonts, CI/release workflows | `BottomNav`, `TimeField`, `WeekdayChips`, cards, editors, sheet, completion window |
| Tests | cases from `domain_tests`, `repository_tests` (ported) | Qt Test setup | scheduler/recovery/recurrence/DST tests |

Nothing from `main.cpp`'s FLTK widget code is carried over; only the rules it implements.

---

## 8. Milestones

Each step builds and has a check you can run. Steps are ordered so a Windows build you can try
exists as early as M3.

**M0 — Rename and strip.** Rename Lumina → TimerTool; reorganize `src/` into the layout above;
delete demo pages, `TaskSimulator`, `CollectionModel`, `StepTimeline`, their tests; add
`timertool_core` (empty), `QApplication`; keep a placeholder page per tab.
*Accept:* builds on Linux; `ctest` passes (settings test); `--tour` under Xvfb still saves
screenshots. Also confirm here which headless mode is usable (section 9).

**M1 — Domain and recurrence (no UI).** `Domain`, `Recurrence`, timer remaining-time rules,
formatting, default names, validation. Port the 7 domain test cases and add DST/leap/weekday cases.
*Accept:* new `tst_recurrence`, `tst_domain` pass on Linux, including `TZ=America/New_York` and
`Europe/Istanbul`-style zones for gap/repeat cases.

**M2 — Store.** `Store` on QtSql with schema v1, recreate-on-mismatch, reset, completions with
`command_processed`. Port the 4 repository cases.
*Accept:* `tst_store` passes: persistence round trip, reset keeps settings, incompatible schema
recreated, transactional completion + processed flag.

**M3 — Scheduler + recovery.** `Scheduler`, `Clock`, completion queue, `recover(startup|resume|clockChange)`,
single-shot timer re-arm. Still no UI.
*Accept:* `tst_scheduler` with a fake clock: timer fires within tolerance, pause/resume math,
alarm modes, one-shot disables, weekday advance, duplicate suppression after clock rollback,
missed completions in order, recurring only once, crash recovery of pending completions,
at-most-once command flag.

**M4 — Portrait shell + tray (first Windows-testable build).** Fixed-size frameless tool window,
simplified `TitleBar`, hide-on-close, `TrayController` (icon, menu, left-click toggle),
`SingleInstance`, `--autostart`, placement near the tray, Esc hide, focus-loss hide, 4 empty tabs
with `BottomNav` + horizontal `PageHost` + mood spread + horizontal `LiquidIndicator`.
CI: upload the Windows zip on every push (section 10).
*Accept (Linux):* tour screenshots show portrait window and tab transitions; rapid-switch check passes.
*Accept (Windows, manual):* items in section 9 "Manual".

**M5 — Timer tab.** `TimerModel`, list cards with `ProgressRing`, empty state, editor (time fields,
validation, name), actions, confirmations (in-window sheet), badge count, draft kept across Back/tab switch.
*Accept:* create/pause/resume/restart/edit/delete work against the real scheduler; state survives
restart (kill and relaunch the Linux build); QML test for editor validation.

**M6 — Alarm tab.** `AlarmModel`, three modes, weekday chips, date fields, enable/disable,
relative-time text, editor.
*Accept:* all modes create and persist; "no future occurrence" blocks Save; sort order right.

**M7 — Audio + completion window.** `AudioPlayer`, default sound resolution, completion window and queue,
Silence/Dismiss, 15-min cap, missing-sound/audio-failure messages, sound row in editors (Browse, Preview, Stop,
Default, No sound), volume.
*Accept:* Linux: with the miniaudio null backend, completion queues and dismisses in order,
sound state tracked; Windows manual: audible loop, Silence, Dismiss.

**M8 — Completion commands.** `CommandLauncher`, validation, security acknowledgment, exit-code display on card and notification,
processed-before-launch rule.
*Accept:* Linux: launcher stub path and all validation tested; Windows manual: `.exe/.bat/.cmd/.ps1` run, window show/hide, nonzero exit shown.

**M9 — Stopwatch.** `StopwatchController` (monotonic), laps (cap 1000), 30 Hz updates only while visible.
*Accept:* unit tests for elapsed/laps; screenshot shows lap list; no ticks when hidden (counter check).

**M10 — Settings tab and lifecycle.** Launch at startup, default sound, volume, Reset (typed), Exit (confirm),
`SystemEvents` (time change, resume), tray "Silence" item, next-event text.
*Accept:* Linux: reset/volume/default-sound tests; Windows manual: autostart entry, resume and clock-change behavior.

**M11 — Polish and a11y.** Tooltips on icon buttons, Tab order and focus rings, keyboard coverage, reduced motion pass,
empty/error states, tour covers all screens, README rewritten (replace Lumina text).
*Accept:* tour in CI saves all screens; manual smoke checklist (below) executed once on Windows.

**M12 — Release.** Windows-only release workflow (section 10); tag `v1.0.0`.
*Accept:* tag produces a Release with the zip; zip runs on a clean Windows machine.

---

## 9. Testing strategy

### 9.1 Automated (Linux, CI on every push)

- **Core unit tests (Qt Test, no display):** `tst_domain`, `tst_recurrence`, `tst_store`,
  `tst_scheduler`, `tst_stopwatch`, `tst_appsettings` (existing). Cases to port/extend from FLTK
  `tests/`: duration formatting, timer rounding, next-occurrence for all modes, invalid dates,
  weekday selection, persistence, scheduling reset vs settings, pending completions + command-processed
  flag, incompatible schema recreation. New: DST gap/repeat (via `TZ` set in the test), manual clock
  change, sleep/offline recovery ordering, duplicate suppression, at-most-once command flag.
- **Fake clock** instead of sleeping: tests advance time explicitly, so they are fast and not flaky.
- **Audio** with miniaudio's null backend (initialized without a real device) to test state, not sound.
- **Single instance:** two `QLocalServer`/`QLocalSocket` participants in one test.
- **QML logic:** Qt Quick Test (`QuickTest` package is installed here) for editor validation and
  navigation; run with `-platform offscreen`.

### 9.2 Headless UI verification (what works and what does not)

Verified in this environment on the starter (Qt 6.4.2):

| Mode | Command | Result |
|---|---|---|
| Xvfb + Mesa software GL | `xvfb-run -a -s "-screen 0 1400x900x24" ./build/Lumina --tour <dir>` | **Renders correctly**, including shaders. This is what the starter's CI already uses. Use it for all screenshot checks |
| `QT_QPA_PLATFORM=offscreen` | `QT_QPA_PLATFORM=offscreen ./build/Lumina --tour <dir>` | **Runs, but shader effects render blank** (aurora background and glass appear as flat white/grey in the screenshot). Good for QML logic and layout tests, **not** for visual checks |

(Both modes required `qml6-module-qtqml-workerscript`, which was missing here and was installed with apt; CI on
`install-qt-action` is unaffected.) `QT_QUICK_BACKEND=software` is not an option for this UI, because
`ShaderEffect` needs the GPU/RHI path.

`DemoTour` will be rewritten to: visit each tab, open each editor, open a sheet, create a sample timer and
alarm, trigger a completion window, hammer the tabs (rapid-switch check), and save screenshots. CI uploads them.

### 9.3 Manual on Windows (cannot be verified here)

You test the CI-built zip. The checklist, adapted from the FLTK README and spec:

1. Tray icon appears; left-click opens/toggles; right-click menu items correct; Exit confirms when active.
2. Closing, Hide button, Esc, Alt+F4, focus loss all hide; timers and alarms still fire while hidden.
3. Second launch shows the existing window; no second tray icon.
4. `--autostart` starts hidden; Settings toggle creates/removes the Run entry (check `regedit`).
5. Frameless drag by title bar; buttons in the title bar do not drag; no taskbar button; not in Alt-Tab (main window).
6. Window opens next to the tray icon on every monitor and taskbar position (bottom, left, top, right) and at 100/125/150/200 % DPI.
7. Native file picker opens, and the window does not hide while it is open.
8. Completion window: always on top, appears without stealing typing focus, looping sound, Silence, Dismiss, queue of several.
9. Sleep/resume with a timer and an alarm due in between; changing the system clock and time zone; DST (change zone to one with a transition).
10. Audio device unplugged during a completion; muted (volume 0).
11. Commands: all four types, hidden vs visible, nonzero exit shown, process survives Exit.
12. Windows 10 (square corners) and Windows 11 (rounded corners) look.
13. Rounded corners/shadow quality of the frameless window.

---

## 10. CI and release

Current workflows already install Qt 6.8.3 (MinGW 13.1 kit on Windows), build, test, and publish
on `v*.*.*` tags. Planned changes (small):

1. **Every push:** keep Linux (build, ctest, Xvfb tour, upload screenshots) and Windows (build, ctest)
   jobs, and add to the Windows job a step that runs `windeployqt` and **uploads
   `TimerTool-windows-x64.zip` as a workflow artifact** (retention 7–14 days). That gives you a
   test build per commit without publishing a release.
2. **Release (tag `v*.*.*`):** Windows zip only (drop the Linux AppDir/tar.gz; Linux is not a target).
   Keep `softprops/action-gh-release`. Add `--qmldir src/qml` (already used), and make sure
   `windeployqt` picks up `sqldrivers/qsqlite.dll` and the Widgets platform/style plugins.
3. Rename artifacts and the exe (`TimerTool.exe`), set the exe icon (`.rc`) and version resource.
4. Optional: pin `actions/*` to the same major versions in both workflows (`checkout` is `@v5` in
   CI and `@v4` in release today).

No installer (FLTK spec). The zip is portable, same as the starter.

---

## 11. Optional enhancements (not part of parity; do only if you ask)

- Windows toast notification via `QSystemTrayIcon::showMessage` when a completion appears while hidden
  (the completion window already covers this).
- Tray icon state (badge/tint when something is running or ringing).
- Honor Windows "animation effects" setting for reduced motion by default (the flag/setting exists).
- Settings toggle for reduced motion (the FLTK spec has no theme settings, so omitted).
- Aurora intensity/speed controls from the starter's Preferences page.
- Reuse `EnergyOrb` as the pulse behind a ringing completion.
- Import of existing FLTK data (Q2).
- Snooze, history, presets (explicitly out of scope in the FLTK spec).

---

## 12. Risks and open questions

### 12.1 Risks

| # | Risk | Mitigation |
|---|---|---|
| R1 | Frameless **Tool** window + `startSystemMove` + focus-loss hide interact in Windows-specific ways (activation, dragging, losing focus when clicking the tray icon, which can instantly re-hide the window) | Build the shell first (M4) and test early on your machine; debounce tray click vs focus-loss by ignoring focus loss for ~750 ms after show (what FLTK does) |
| R2 | "Show completion window without stealing focus, yet clickable and Esc-dismissible" is delicate in Qt (`Qt.WindowDoesNotAcceptFocus` blocks keyboard input) | Use `SWP_NOACTIVATE` through a small Windows helper as FLTK does; verify manually; fall back to normal activation if awkward |
| R3 | `WM_TIMECHANGE` / resume broadcasts may not reach a hidden Qt window through a native event filter | Add a cheap fallback: compare wall-clock and monotonic deltas on each scheduler wake; manual test of sleep and clock change |
| R4 | DST semantics differ between `mktime` (FLTK) and `QDateTime`; FLTK's actual gap/repeat behavior was not executed | Write the expected behavior from the spec as tests first; compare on a Windows machine if differences matter |
| R5 | Tray icon geometry is unreliable on Windows 11 (overflow area) | Fallback placement near cursor/bottom-right (4.5) |
| R6 | Shader rendering on very old GPUs/RDP sessions | Starter already measured; `--no-translucency`/reduced motion exist. Windows uses D3D11 by default |
| R7 | Shadow under a frameless window on Windows is not guaranteed (starter README) | Accept; shadow is cosmetic |
| R8 | Qt 6.8 vs 6.4 differences (CI 6.8.3 vs local 6.4.2) | Keep `find_package(Qt6 6.4)`; CI is the 6.8 truth; avoid 6.5+ only APIs unless gated |
| R9 | `QSettings` INI and `QSqlDatabase` need the app/org name early; renaming Lumina → TimerTool changes the settings file location | Fine (no data to preserve); done in M0 |

### 12.2 Open questions (answer before M0 unless noted)

| # | Question | Recommended default |
|---|---|---|
| Q1 | **Window size.** 400×720 (more phone-like) vs the FLTK 460×620? | 400×720 |
| Q2 | **Data location and migration.** FLTK stores in `%LOCALAPPDATA%\TimerTool\`. Should the Qt app (a) use a separate folder and start empty, (b) share the same files and schema, or (c) import once? Sharing is risky: the "incompatible schema → delete DB" rule could wipe FLTK data, and both apps would use the same Run-key/instance names | (a) during development, with Run-key value `TimerToolQt`; revisit at cutover. Import is optional (11) |
| Q3 | **Dependencies.** (a) Audio: keep **miniaudio** (vendored single header, WAV+MP3, tiny) vs Qt Multimedia (heavier, MP3 via FFmpeg, not installed here). (b) Storage: **QtSql/SQLite** vs plain JSON/INI (FLTK spec forbids JSON; recovery needs transactions). (c) No vcpkg | miniaudio vendored; QtSql; no vcpkg |
| Q4 | **Spec vs code gaps** (table in 2.1): should the Qt app follow the *spec* (monotonic timers, inline validation, Undo, draft preservation, 80-char names, default-sound warning, Alt+F4/Esc dismiss, ack only on change) or only what the *code* does? | Follow the spec, but treat **Undo toast** as the one item to defer unless you want it |
| Q5 | **Qt Widgets dependency** for `QSystemTrayIcon`/`QMenu` (adds `Qt6Widgets` to the zip, ~+6 MB) vs Qt Labs Platform `SystemTrayIcon` (QML, still pulls Widgets for its menu fallback) | `QSystemTrayIcon` in C++ — simpler, testable, well-known |
| Q6 | **Single instance via `QLocalServer`** (named pipe) instead of mutex + hidden-window message | Yes |
| Q7 | **Minimize/maximize:** confirm there is none (Hide button only) | Confirmed in 4.4 unless you want a minimize |
| Q8 | **Positioning:** re-place near the tray on every show (my default) vs remember where you dragged it | Re-place every show |
| Q9 | **Tab/mood mapping** (Timer=Nebula, Alarm=Lagoon, Stopwatch=Ember, Settings=Glacier) and ring-instead-of-bar for timers are presentation choices | Accept; trivial to change in `Palettes.qml` |
| Q10 | **Release scope:** Windows-only zip (my default) or also keep the Linux tar.gz from the starter? | Windows only |
| Q11 | **Branch/process:** this PRD is committed on `claude/exciting-dirac-uyhogg`. Implementation on the same branch, one commit per milestone? | Yes; open a PR when you say so |
| Q12 | **Per-monitor DPI in the FLTK app** could not be confirmed from its sources; irrelevant for Qt 6 but noted for parity expectations | None needed |

---

## 13. Reference index

FLTK repo (read-only): `timertool-prompt.md` (spec), `README.md`, `AGENTS.md`,
`CMakeLists.txt`, `vcpkg.json`, `src/domain.*`, `src/repository.*`, `src/audio_player.*`,
`src/command_launcher.*`, `src/main.cpp`, `tests/*`.
Qt repo (starter): `CMakeLists.txt`, `AGENTS.md`, `README.md`, `docs/IMPLEMENTATION_PLAN.md`,
`src/main.cpp`, `src/AmbientClock.*`, `src/AppSettings.*`, `src/WindowChrome.*`,
`src/PlatformWindow*.cpp`, `src/qml/Main.qml`, `src/qml/theme/*`, `src/qml/pages/PageHost.qml`,
`src/qml/pages/PageBase.qml`, `src/qml/navigation/*`, `src/qml/shell/*`, `src/qml/controls/*`,
`src/qml/effects/*`, `src/shaders/*`, `.github/workflows/ci.yml`, `.github/workflows/release.yml`.
