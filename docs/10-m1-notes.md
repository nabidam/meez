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
  weather, calendar, notes and agenda do not exist yet.
- **Jalali shows the date but not the Persian weekday**, and Persian digits are not applied. That is
  the M3 locale pass.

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

`ctest` runs four headless binaries (`QT_QPA_PLATFORM=offscreen`):

- `tst_grid` — margins, adjacency, span gaps, proportionality, clamping, mirroring.
- `tst_config` — first run, defaults fit 12×8, round trip, broken JSON preserved, missing layout.
- `tst_todo` — default file, checkbox parsing, toggle writes, add preserves other lines, reload.
- `tst_shortcuts` — `.desktop` filtering, duplicate ids, class fallback, icon validation, sorting,
  field-code stripping including `%%`.

`tst_usage` covers the dogfood log: one JSON object per line, focus/unfocus pairing, no duplicate
events, and a trailing focus that is not counted as measured time.

Not covered yet:

- Anything that needs a live compositor: window placement, launch-elsewhere, bind conflicts.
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

## Known gaps before the dogfood gate

- No edit mode, so the board is a fixed default layout. That is M2 after the gate.
- No notes, calendar, agenda, weather or command widget.
- No `doctor`; monitor ambiguity is not detected yet.
- No config migration; `version` is written but ignored.
- Accessibility (`Accessible.role`/`name`) and an Orca pass are missing.
- No packaging scripts: no AUR, tarball, Nix or systemd unit yet. `packaging/meez.desktop` and
  `packaging/meez.svg` exist and are installed by `cmake --install`.
- The board appears in task switchers. Hyprland has no skip-taskbar; a `tag` filter is a shell-side
  decision and not in v1.
