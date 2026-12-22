# Spike A - the window on `name:home`

This is **not** the application skeleton. It is the smallest Qt window that can answer the
compositor questions in [06 - Architecture](../../docs/06-architecture.md) §17, before CMake classes,
CLI, config or grid code exist. If it fails, the architecture changes before it is written.

It sets:

- Wayland `app_id` = `meez` (`QGuiApplication::setDesktopFileName`);
- title = `Meez`, set in C++ **before** `showFullScreen()`;
- fullscreen, no chrome of its own.

## Build

Requires Qt 6.8+ development packages and CMake.

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/meez-spike-a --self-test
```

`--self-test` constructs the window and prints `app_id` and `title`, then exits. It does not need a
compositor; use it to confirm the build.

## Install the test rule

1. Find one monitor: `hyprctl monitors -j | jq -r '.[0].name'`.
2. Copy [`meez.lua`](meez.lua) somewhere your Hyprland config can `require`, or paste its contents.
3. Replace `DP-1` with the real monitor name.
4. Reload Hyprland, then run `./build/meez-spike-a`.

The rule is deliberately pinned to **one** monitor. Multi-monitor is post-v1 and not a Spike A
question.

## Checklist

Record pass/fail and evidence for each. The result goes into the M1 notes; do not silently "fix" a
failure by changing the rule until the cause is known.

| # | Check | How | If it fails |
| --- | --- | --- | --- |
| 1 | `class` is `meez` | `hyprctl clients -j \| jq '.[] \| select(.title=="Meez") \| .class'` | Qt did not apply the desktop file name; fix before anything else |
| 2 | Rule sees the title at map time | `hyprctl clients -j \| jq '.[] \| select(.class=="meez") \| {workspace:.workspace.name,fullscreen}'` | ADR-009 fallback: distinct desktop identity, not class-only matching |
| 3 | Lands on `name:home` | same query | Check `silent`, the workspace name, and the `persistent` workspace rule |
| 4 | Fullscreen covers the bar | visual | `fullscreen = true` may be applied before the window maps; check rule order |
| 5 | Spawning does **not** switch workspace | stand on another workspace, run the binary | `silent` missing or not last |
| 6 | Restart does not steal focus | focus a terminal, run the binary again | `no_initial_focus` / `suppress_event` |
| 7 | `SUPER + B` returns to the board | keybind | named workspace binding |
| 8 | Relaunch activates the same window | run the binary twice | D-Bus single-instance is not implemented in the spike; this is M1, not Spike A |
| 9 | Login show is visible | log in / relaunch after a full logout | `no_initial_focus` may also block the first show; if so, the rule needs a role/time distinction |
| 10 | One monitor is enforced | `hyprctl monitors -j \| jq length` | If >1, `doctor` must refuse until the rule is pinned |

## Launch race (ADR-010)

With a browser or editor **already open**, run:

```sh
./launch-probe.sh firefox
```

What to look for:

- the active workspace after the probe;
- whether a second Firefox window appeared on `emptyn`, or the existing one was raised;
- whether the board was left on a blank workspace.

The probe intentionally uses the old "exec on `emptyn`" primitive. If it strands the session, that is
the evidence for the map-then-focus flow in ADR-010. Do not paper over it by immediately focusing
`emptyn`; that is the bug.

## Not in this spike

- D-Bus single-instance, CLI, config, grid, widgets.
- Ambient or any idle handling. Ambient is deferred (ADR-008).
- Multi-monitor.
- Persian/RTL. The clock is deliberately plain; RTL is an M3 pass.

## Expected outcome

The window lands on `name:home`, fullscreen, without switching or stealing focus, and the class/title
query matches. If instead the title is empty at map time, or `no_initial_focus` makes the first login
show invisible, stop and revise ADR-009 before writing M1 code.

## Result

**Passed on a live Hyprland session on 2026-12-22.** The rule in [`meez.lua`](meez.lua) was used
unchanged; no deviations were reported. M1 implementation may proceed. See
[M1 notes](../../docs/10-m1-notes.md#spike-a-result) for the caveats and the parts that still need a
live session.
