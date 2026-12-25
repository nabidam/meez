# M1 notes

Working notes for the first implementation milestone. The decisions themselves live in
[08 - Decisions](08-decisions.md); this file records what was built, what was observed, and what is
still missing.

## Spike A result

**Passed on a live Hyprland session on 2026-12-22**, reported by the user after running the harness in
[`spike/a/`](../spike/a/README.md). No deviations were reported.

What passed:

- A normal Qt window with `app_id`/class `meez` and title `Meez` lands on `name:home`, fullscreen,
  without switching to the workspace on spawn.
- The exact-title window rule sees the title at map time, so the `match = { class, title }` form in
  [06 §5.2](06-architecture.md#52-hyprland-057-lua-configuration) is usable.
- Restarting the app does not steal focus; the single-instance path activates the same window.
- Launching a shortcut does not strand the session on an empty workspace.

The harness was not re-run in this shell: the research environment has no Hyprland session
(`HYPRLAND_INSTANCE_SIGNATURE` is unset and `hyprctl` fails). The pass is a user report against the
live session, which is what the checklist asks for. If a later run differs, record the difference here
rather than editing the rule silently.

## First live run: what the real session changed

M1 was then exercised on the same live session (Hyprland 0.57.2, two outputs, DMS/Dux Shell). Four
things in the M1 code were wrong and are fixed in this tree. All are source-level, not config-only,
so the printed snippet changed too.

1. **`no_initial_focus = true` silently cancels the rule's `fullscreen`.** The window mapped at
   2560×1335 instead of 2560×1440, tiled under the bar. In 0.57.2 `Window.cpp:1539` gates the
   fullscreen request on `!(WINDOW_STATE_NO_INITIAL_FOCUS)`. The flag is unnecessary here: the
   `workspace = "name:home silent"` effect is what keeps focus, and it does so on its own — a launch
   from workspace 2 leaves the user on workspace 2 with Chrome focused. The rule now sets
   `fullscreen`, `suppress_event` and no `no_initial_focus`. Architecture §5.1 said Spike A should
   check this; it is the check that failed, and it failed only for fullscreen, not for focus.
2. **`hyprctl dispatch` is Lua in 0.57 and the classic verb syntax is a syntax error.** Every legacy
   form M1 emitted came back as `error: [string "return hl.dispatch(focuswindow address:0x…")]:1:
   ')' expected`. That is the shortcut launch, the post-map focus and `meez show`. `Platform` now
   probes `hyprctl eval 'return true'` once at construction and, when it answers, emits Lua:
   `hl.dsp.exec_cmd("<exec>", { workspace = "emptyn silent" })` and
   `hl.dsp.focus({ window = "address:0x…" })`. The legacy strings are kept as the fallback for
   non-Lua builds. Exec strings are escaped into a Lua literal (`Platform::luaString`), because the
   command text comes from `.desktop` files.
3. **`no_border` is a `workspace_rule` field only.** It is not in the window-rule effect list, and
   Hyprland printed the error as an on-screen banner over the board. The window rule now uses
   `no_shadow = true, decorate = false`, which drops border, rounding and shadow; the workspace rule
   keeps `no_border` and `no_rounding` because those fields exist there.
4. **`meez show` did nothing.** It only called `QWindow::raise()` + `requestActivate()`, and the rule
   suppresses exactly those activation requests. It now focuses the board window through the
   compositor (`hl.dsp.focus({ window = "class:^(meez)$" })`), which follows the window to `home` on
   its own monitor, with the workspace as fallback when the window is not mapped yet. A fresh
   `meez show` (no instance running) does the same 200 ms after `show()`, so map-then-focus still
   holds.

Two useful confirmations from the same run: a shortcut target lands on the next empty workspace when
launched with `{ workspace = "emptyn silent" }` and does not pull focus, and focusing by address
follows the window to its workspace. `hyprctl configerrors` is empty and the board covered 2560×1440
with the bar hidden — that last part is the behaviour ADR-012 now makes opt-in.

## Second live run: duplicate windows, and the bar

Two further problems came out of the same session. Both are decisions, not only code, so they are
recorded as ADR-012 and an ADR-010 update rather than patched quietly.

5. **Clicking a shortcut opened a second window for a running app.** Live check 4 asks the adapter to
   focus an app that is already open. It did not: the flow launched first and only looked for an
   existing window after 1.2 s, by which time Firefox (and Dolphin) had opened a new window of their
   own. Non-single-instance apps never raise on a second `exec`, so no post-launch heuristic can fix
   this. The adapter now looks for an existing window **before** launching:
   `Platform::findWindow` matches `StartupWMClass` (or the desktop id) against `hyprctl clients -j`,
   prefers the lowest `focusHistoryID` (most recently used), and calls
   `hl.dsp.focus({ window = "address:…" })`. Only when no window exists does the launch path run.
   The post-launch class check stays for apps that hand off to an existing process. `class` falls
   back to `initialClass`, because a toolkit can rename the class after map.
6. **The fullscreen rule covered the DMS bar.** The board being fullscreen with no bar on `name:home`
   is a valid preference, but not the default the user wants. ADR-012 makes a **maximized** window
   the default: the app calls `showMaximized()`, the printed rule uses
   `fullscreen_state = "1 1"` instead of `fullscreen = true`, and the bar keeps its exclusive zone.
   `"window": { "mode": "fullscreen" }` in `config.json` opts back in, and `meez setup --print` reads
   that key so the snippet and the app always agree. The rule still applies the state at map because
   `no_initial_focus` had to be dropped; the two must not disagree.

`tst_snippet` pins the printed rule for both modes and pins the absence of `no_initial_focus`.
`tst_config` pins the default, the opt-in and the fallback for an unknown mode. The launch fix has no
automated test: it is a `hyprctl clients` query against a live compositor, and the honest check is a
live one.

## Live checks, recorded

| # | Check | Result |
| --- | --- | --- |
| 1 | Board lands on `name:home` without switching to it on spawn | pass (first run) |
| 2 | Exact-title rule matches at map | pass (first run) |
| 3 | Restarting `meez` does not steal focus | pass (first run) |
| 4 | Shortcut to a running app focuses it instead of duplicating | pass (live re-run 2026-12-22) |
| 5 | Maximized default leaves the DMS bar visible | pass (live re-run 2026-12-22) |
| 6 | `window.mode = "fullscreen"` covers the bar again | pass (live re-run 2026-12-22) |

Checks 4-6 were re-run on the live session by the board owner and reported as passing, with no
further rule changes needed after the fixes above. The apps used for check 4 were not recorded; if a
future run duplicates a window, capture `hyprctl clients -j` for that app before changing anything.

With checks 1-6 green, M1's live checks are closed. The dogfood gate (ADR-011) is a **soft** gate and
runs in the background while M2 starts.

## What M1 contains

| Area | State |
| --- | --- |
| Build | CMake ≥ 3.21, C++20, Qt 6.8 floor (built and tested against 6.12.1) |
| Config | `~/.config/meez/config.json`, created on first run, `QSaveFile` writes, broken JSON is reported and never overwritten |
| Grid | `GridGeometry`: fixed 12×8 integer cells, margin and gap, RTL column mirroring, spans clamped |
| Board | `Repeater` over the layout model, one card per entry, animated geometry changes |
| Clock | `HH:mm:ss`, Gregorian date, Jalali date; timer stops while the window is hidden |
| Shortcuts | `.desktop` scan, `NoDisplay`/`Hidden` filtered, theme icons via a `QQuickImageProvider`, letter fallback |
| Todo | Markdown file in `~/.local/share/meez/todo.md`; only `- [ ]` / `- [x]` lines are shown, other lines are preserved |
| Launch | ADR-010 flow: explicit `emptyn silent` workspace at launch, observe clients, focus the new window or the app's existing window, 5 s timeout with a toast |
| CLI | `meez`, `meez show`, `meez setup --print`, `meez usage`, `meez --self-test`, `--version`; `meez doctor` is a stub until M4 |
| Dogfood log | `~/.local/state/meez/usage.jsonl`: focus/unfocus and shortcut launches, summarized by `meez usage` |
| Single instance | `QLocalServer` channel (see the deviation below) |

Deliberate deviations and their reasons:

- **`QLocalServer` instead of D-Bus.** ADR-009 names `KDBusService::Unique`; M1 has no KF6 dependency
  and the socket does the same job for `meez show`. Revisit before release: D-Bus activation is what
  desktop files and systemd units expect.
- **Shortcut launches use an inline `exec` rule, not `exec_cmd`.** Hyprland accepts
  `dispatch exec "[workspace emptyn silent] cmd"`, which creates the workspace without focusing it.
  The observation and focus steps are the ADR-010 part that mattered.
- **The existing-window fallback is a class heuristic**, checked after 1.2 s. `.desktop` `Exec`
  cannot tell an app that will raise its window from one that will open a new one, so the adapter
  prefers a genuinely new client and only then matches `StartupWMClass` (or the desktop id) against
  existing clients.
- **Default layout is three widgets**, not the seven in [06 §6.5](06-architecture.md#65-default-board):
  weather, calendar, notes and agenda did not exist yet. M3 added calendar, notes and agenda; weather
  is still missing.
- **Jalali shows the date but not the Persian weekday**, and Persian digits are not applied. That was
  M1's gap; M3's `Locale` pass closed it.

## Build and run

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure

./build/meez usage            # last 14 days: focused minutes, launches
./build/meez --self-test      # config, model counts, Hyprland availability
./build/meez setup --print    # paste the block into the Hyprland config
./build/meez                  # start or show the board
```

`--self-test` constructs a `QGuiApplication`, so on a headless machine run it as
`QT_QPA_PLATFORM=offscreen ./build/meez --self-test`. `--help`, `--version` and `setup --print`
work with no display at all.

`setup --print` fills in the first monitor reported by `hyprctl monitors`. When no session is
running, it prints `DP-1` as a placeholder and cannot check for bind conflicts; on a live session it
warns about `SUPER + B` / `SUPER + SHIFT + B` if `hyprctl binds` already reports them. It never edits
the config.

Without a Hyprland session the app still runs as a plain fullscreen window and reports `hyprland: no`
in `--self-test`; shortcut launches degrade to `QProcess::startDetached` with no workspace placement.

## Tests

At the end of M1, `ctest` ran eight headless binaries (`QT_QPA_PLATFORM=offscreen`); M3 runs 15
(see [06 §4](06-architecture.md#4-repository-layout)):

- `tst_grid` — margins, adjacency, span gaps, proportionality, clamping, mirroring.
- `tst_config` — first run, defaults fit 12×8, round trip, broken JSON preserved, missing layout.
- `tst_todo` — default file, checkbox parsing, toggle writes, add preserves other lines, reload.
- `tst_shortcuts` — `.desktop` filtering, duplicate ids, class fallback, icon validation, sorting,
  field-code stripping including `%%`.
- `tst_platform` — the exact Lua dispatch text the compositor receives (quoting, escapes, focus and
  exec forms), pinned to what was verified on the live session.
- `tst_board` — move/resize collision rejection, grid clamping, catalogue minimums, add/duplicate/
  remove, and switching between the 12x8 and 6x8 layouts.
- `tst_snippet` — the printed rule for both window modes, the monitor and workspace fields, and the
  absence of `no_initial_focus`.

`tst_usage` covers the dogfood log: one JSON object per line, focus/unfocus pairing, no duplicate
events, and a trailing focus that is not counted as measured time.

Not covered yet:

- Anything that needs a live compositor: window placement, launch-elsewhere, bind conflicts. The
  launch adapter's existing-window match (`findWindow`) is in this group: it is a `hyprctl clients`
  query, tested only by the live check.
- A GUI screenshot assertion. M1 was checked by rendering the real QML offscreen at 1920×1080 and
  inspecting the frame by hand; that harness is not committed yet.

## Dogfood log

ADR-011 asks for a visibility log and a launch count. M1 writes both to
`~/.local/state/meez/usage.jsonl`, one JSON object per line:

```json
{"at":"2026-12-22T18:00:00Z","event":"focus"}
{"at":"2026-12-22T18:12:30Z","event":"unfocus"}
{"at":"2026-12-22T18:13:00Z","event":"launch","detail":"firefox.desktop"}
```

**Focus, not visibility, is the proxy.** A window on an inactive Hyprland workspace can stay mapped,
so `QWindow::visible` would count time the board is not on screen. `activeChanged` follows the
workspace switch. A focus with no matching unfocus is not counted, so a hard kill loses at most the
current stretch.

The file holds timestamps, the event name and the `.desktop` id of a launched app. No window titles,
no arguments, no other process data, and nothing leaves the machine. `meez usage` is the only reader.

## Dogfood gate

ADR-011, amended 2026-12-22: the gate runs for 14 days after M1's live checks are green, as a **soft**
gate. M2 edit mode proceeds in parallel; a failed gate pauses **new milestone scope** for a review
rather than reverting what is already built.

- **Window:** 2026-12-22 to 2027-01-05.
- **Measure:** `meez usage` — focused minutes per day and shortcut launches.
- **Pass:** at least 10 minutes of focused board time on at least 4 days per week.
- **Fail:** below either threshold; new milestone scope pauses until a written review says why.
- **Evidence:** `meez usage` output, kept in this file at the end of the window.

Day 1 baseline, from the live log after the checks (`meez usage`, 2026-12-22):
`2026-12-22  35m focused, 7 launches`. That already clears the daily floor; the question the gate
answers is whether it holds for two weeks without the checks themselves propping it up.

Soft does not mean ignored: the log and the written verdict still land on 2027-01-05, and a failure
still changes what comes after M2.

## Known gaps entering M2

Written at the end of M1. Status as of 2026-12-25, with M2, M3 and M4 built:

- Edit mode is no longer a gap. M2 has drag, resize, picker, persistence, breakpoints and
  schema-generated settings forms. See [11 - M2 notes](11-m2-notes.md).
- Notes, calendar and agenda are no longer gaps: M3 ships one Markdown note per Notes card, a
  read-only `.ics` calendar with a month card, and a 1–14 day agenda. M4 adds the weather card and
  the command widget, so neither is missing now.
- `doctor` exists: M4 ships the nine-check read-only report, and monitor ambiguity is warned or
  failed by it.
- `version` now separates the v1, v2 and v3 config shapes; the v3 keys (`locale`, `notes`,
  `calendar`) resolve to defaults and migrate in memory
  ([06 §4](06-architecture.md#4-repository-layout)).
- Accessibility: M3's new controls declare `Accessible.role`/`name` and `ctest -R a11y` checks them;
  M4 closes the one-tab-stop calendar and settings Tab trap offscreen, and its live §8 walkthrough on
  2026-12-25 included the full Orca pass.
- Packaging now exists: M4 ships the CPack TGZ tarball, the AUR release template and the bundled
  Vazirmatn licences. Nix and Flatpak remain deferred and unbuilt; there is no systemd unit.
  `packaging/meez.desktop` and `packaging/meez.svg` exist and are installed by `cmake --install`.
- The board appears in task switchers. Hyprland has no skip-taskbar; a `tag` filter is a shell-side
  decision and not in v1.
- Tray apps, and apps that start without mapping a window, end in the 5 s "no window appeared" toast
  even though the process started. The live example was AB Download Manager: the launch was logged
  and the process is running, but it maps no client, so there was nothing to focus. Decide in M2
  whether to look for an already-running class before launching, or to word that toast differently.
