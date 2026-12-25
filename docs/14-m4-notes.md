# M4 notes: doctor, weather, command, packaging and the release preflight

M4 landed from [the plan](../specs/002-m4/PLAN.md) as nine units plus nine fix units. This page
records what it built, how it was verified offscreen and live, and what remains open. Version stays
`0.1.0`; U9's dogfood verdict (2027-01-05) is not part of this unit.

## What M4 built

- **Doctor.** `meez doctor` is a read-only report with nine fixed checks — `hyprland`, `monitors`,
  `placement`, `window-mode`, `config`, `data-dirs`, `fonts`, `bar-space`, `locale` — and exit 0
  clean, 1 failed, 2 bad invocation. It probes `hyprctl` with a per-command timeout and a whole-report
  deadline, never edits Hyprland configuration, and leaves a missing or broken config alone.
- **Weather.** One Open-Meteo location per card, keyed by card id. A reading younger than ten minutes
  is reused, every success is cached under `~/.cache/meez/weather/`, a relaunch hydrates the cache
  before any request, and a failed refresh keeps the reading with an offline line instead of a blank
  card. Only the configured coordinates and a `meez/<version>` User-Agent leave the machine.
- **Command.** One user-authored command per card under the `06 §7.1` limits: 1024 UTF-8 bytes, one
  line, no NUL, a 30 s interval floor, a 5 s timeout, a process-group kill and an output cap. The
  board adds no shell. Hiding the window or switching away from the board's workspace stops every
  interval and kills a run in flight; showing it runs a card that has never run.
- **Calendar expansion.** A far month is expanded on demand instead of showing the old range
  sentence, so navigating three years still lists the month's events.
- **Packaging.** CPack `TGZ` (`meez-0.1.0.tar.gz`) installs the binary, desktop entry, AppStream
  metainfo, hicolor icon, MIT/Apache texts and the Vazirmatn OFL text. The AUR release template
  copies the same set. Nix and Flatpak remain deferred and unbuilt.
- **Accessibility.** Weather, command and calendar cards name themselves in the accessible tree; the
  42-cell day grid is one tab stop with visual-direction roving focus; the settings form traps Tab
  and Shift+Tab; new controls carry `Accessible.role`/`name` and the Persian catalogue is complete.

## Verification

`tests/tst_kernel` walks KJ1–KJ7 offscreen against the real `Config`, `BoardModel`, services and qrc
QML:

| Slot | Journey |
| --- | --- |
| `kj1DoctorReportsTheInstalledSetup` | nine ids in order, no failure, exit 0, rendered report |
| `kj2AddsWeatherFromTheWireFixture` | «Tehran» / 35.70 / 51.42 → temperature, condition, fetch time, attribution |
| `kj3CachedReadingSurvivesAndRecovers` | cached reading + failing request keeps value and fetch time with the offline line; Retry replaces it |
| `kj4CommandRunsAndStopsWhenHidden` | `printf "build ok"` at interval 30 runs once; a hidden board runs nothing |
| `kj5LayoutCacheAndCommandSurviveRestart` | move/resize and settings survive; weather cache is reused; command runs once |
| `kj6PersianDataStaysPersianAndBytes` | Persian condition/labels/digits, byte-identical command stdout |
| `kj7AccessibleTreeAndKeyboardJourney` | named tree, one grid tab stop, visual roving, Tab trapped in settings |

The M2 and M3 journey slots stay in the same binary under `m2…`/`m3…` names, so older milestone
evidence remains reproducible without reusing M4's KJ numbers. Weather uses a loopback fixture
server and doctor uses the committed scrubbed captures; no test reaches the network or a compositor.

The Release build passes all 19 ctest binaries. The preflight evidence lives in
`artifacts/m4-walkthrough-2026-12-25/`:

- `tarball-listing.txt` — the CPack archive contains `bin/meez`, desktop, metainfo, icon and three
  licence files.
- `meez-version.txt` and `meez-doctor.txt` — the tarball extracted into a temporary prefix, run with
  temporary `XDG_CONFIG_HOME`/`XDG_DATA_HOME`; `--version` exits 0 and `doctor` reports no failure.
- `appstreamcli-validate.txt` — successful metainfo validation.
- `tst_doctor-perfBudget.txt` and `tst_calendar-perfBudget.txt` — the Release budget runs.
- `tst_kernel.txt` — 36 passed, 0 failed, including KJ1–KJ7.

One startup bug was found by KJ5 and fixed in this unit: services defaulted active, so a command
card built during `engine.load()` could start before the window was mapped and be killed by the
first `servicesActive=false`. `main.cpp` now starts weather and command inactive; `Main.qml`
activates them when the window becomes visible.

## Workspace exposure (walkthrough step 5)

The live walkthrough found the one false promise: Hyprland has no minimize action, so putting the
board away means switching workspace, and the window stays `mapped` and `hidden=false` there.
`Main.qml` bound services to `visible && not Minimized`, which stayed true, so the 30 s command kept
running and the weather aging timer kept ticking off-workspace.

`Platform` now owns `boardExposed`: a pure rule over `hyprctl clients -j` + `monitors -j` (board
client mapped, not hidden, and its workspace is a monitor's active workspace or a visible special
one), driven by the compositor's `.socket2.sock` events with a 150 ms debounce and reconnect backoff.
A successful capture with no board client is **not** exposed, so a launch while `home` is hidden
starts no service before the map event; the first `openwindow`/`movewindow` capture after the map
exposes it. `Main.qml`'s `servicesActive` adds it, so a visible but unfocused board still
refreshes. No Hyprland means exposed, which keeps `ctest` and offscreen runs working.
`tst_platform` pins the rule against the scrubbed doctor captures;
`tst_kernel::boardExposureGatesServices` stops an in-flight command, stops the weather timer and
restarts the interval when exposure returns, and `commandWaitsForStartupExposure` pins the hidden
launch. The Release tarball was rebuilt from the fix commit and its hash recorded beside this note;
stale archives are never walked.

## Live walkthrough (2026-12-25)

All twelve PLAN §8 steps passed on Hyprland 0.57.2 (DP-1 2560x1440, HDMI-A-1 1280x1024, board on
`home`) on the tarball rebuilt from the release commit; the report, screenshots and logs are in
`artifacts/m4-walkthrough-2026-12-25/`. Step 5 is the one that had to be re-walked twice: the first
archive was stale (built before U7/F4/U8), and hiding the board by switching workspace kept the 30 s
command running. F7 added `Platform::boardExposed`, F8 closed the startup race, and the F8 re-walk
records no tick, no child and no weather fetch over 91 s off-screen with the first tick 3 s after the
return. KJ7's Orca read of the weather summary and the localized `۱ رویداد` day name were the other
two F6 fixes.

One caveat for U9: temporary runs before `live/env.sh` exported `XDG_STATE_HOME` appended focus and
launch lines to the real `~/.local/state/meez/usage.jsonl` on 2026-12-25. They are recorded, not
removed, and the harness now isolates the state root; the verdict must treat that day's figures as
partly synthetic.

## Still open

ADR-011's 2027-01-05 verdict (U9) is the only open row. Nothing here claims Flatpak, Nix, `v1.0.0`,
or a release before that verdict.
