# Decisions

Architecture decision record for the project. Each entry states the decision, why it was made, and
what it supersedes. Entries are binding until a later entry reverses them; do not silently edit an
old one.

The earlier documents in this repository describe two different products. Read the status line at the
top of each document before trusting its stack or architecture claims:

| Document | Status |
| --- | --- |
| 00 - Executive summary | rewritten for the workspace-app concept (2026-12-22) |
| 01 - Native landscape | evidence about shells and toolkits, still valid as survey |
| 02 - Web dashboards | evidence about web dashboards, still valid as survey |
| 03 - Hyprland projects | evidence about Hyprland ecosystem, still valid as survey |
| 04 - Comparison | rewritten: scores dashboard apps, not shells |
| 05 - Recommendation | rewritten for the workspace-app concept |
| 06 - Architecture | rewritten for a normal Qt application |
| 07 - Sources | extended |
| 08 - Decisions | this file |

---

## ADR-001: The product is a normal application, not a shell

**Status:** accepted, 2026-12-22. **Supersedes:** the layer-shell dashboard architecture in the
first revision of 05 and 06.

The application is an ordinary desktop window. It is fullscreen on a workspace it is assigned to, it
can be minimized and restored, it appears in the task switcher, it accepts IME input, and it can
host an editor for notes and todos. It does not replace the bar, the launcher, the notification
daemon, Polkit, or the lock screen.

Why:

- The requirement is a starting point and a board you visit, not a permanent overlay on every
  workspace.
- A normal window keeps ordinary desktop semantics, which the existing projects give up. Every
  dashboard in this space is a layer-shell surface: hyprwidgets (`Layer::Bottom`), waylandar
  (`WlrLayer.Bottom` + `Overlay`), omarchy-dashboard, niri-dash (overlay, with an `xdg-shell` path
  only for its standalone widget mode). None of them is a normal workspace window.
- A normal window is the only shape that can later run on KDE and X11 without a compositor-specific
  surface protocol.

Cost accepted: a normal window cannot draw on the wallpaper, cannot sit beside windows on other
workspaces, and cannot appear over the current workspace without a compositor action. Those are
addressed by ADR-002, not by changing the surface type.

Evidence: `research/dashboard-prior-art.md`, `docs/06-architecture.md`.

---

## ADR-002: Two roles, two workspaces, one binary

**Status:** accepted, 2026-12-22.

| Role | Surface | Workspace | Trigger |
| --- | --- | --- | --- |
| **Home board** | normal window, fullscreen, no chrome | persistent named workspace (`name:home`) | login, keybind, `app show` |
| **Ambient board** | same binary, second instance, normal window, fullscreen | `special:ambient` | idle timeout, keybind |

A normal window on a **special** workspace is rendered over the current workspace without switching
to a numbered workspace, because `Monitor::getCurrentWorkspace()` returns the active special
workspace first. Toggling it off restores focus to the last focused normal window. So the
"summon the board over my work" gesture is possible without layer-shell.

Why not one special workspace for both roles: a special workspace only exists while it has a mapped
window (`misc:close_special_on_empty` defaults to true), and it has no number, so the home board
would be unreachable by `SUPER+1` and would vanish whenever the app exited.

Why not a numbered workspace 1: the dominant Hyprland workflow uses workspace 1 for work. A named
workspace keeps the numbers intact and is reachable by name.

Evidence: `research/hyprland-integration.md` §1, `docs/06-architecture.md`.

---

## ADR-003: Qt 6 LTS + QML, C++ models, KF6 services

**Status:** accepted, 2026-12-22. **Supersedes:** Quickshell/QML as the implementation runtime.

| Layer | Choice |
| --- | --- |
| UI | Qt Quick (QML) |
| State and logic | C++20 `QObject` models |
| Qt floor | 6.8 LTS for distribution builds; current Qt for Flatpak |
| Services | `KIdleTime`, `KCoreAddons`, `KCalendarCore` (KF6) |
| Build | CMake |
| Persistence | JSON for layout and settings, SQLite for notes/todo/event cache |

Why not Quickshell: it is a shell runtime built around layer-shell surfaces. This application is a
normal window, and Quickshell buys nothing that Qt does not provide directly. It is also LGPL-3 and
Hyprland-centric.

Why not GTK4: `GtkGridView` is a scrolling index view with no span model, so the grid, hit-testing
and drag/resize would be rebuilt anyway; the animation model is weaker; there is no native Jalali
calendar.

Why not Slint: it has no base text direction and no bidi editing support, which fails the Persian
requirement. Its licence also requires attribution.

Why not Electron/Tauri: a browser engine contradicts the native pitch and adds 150-300 MB.

Verified wins:

- Jalali is native: `QCalendar::System::Jalali` converts `2026-12-22` to `1405-10-01`.
- `QLocale(Persian, Iran)` gives Persian digits and month names.
- `QTextLayout` shapes Persian correctly; Markdown rendering covers notes preview.
- Memory floor: empty QML window ~59 MB, a 60-card 4K grid ~123 MB.

Evidence: `research/stack-survey.md`.

---

## ADR-004: Ambient mode is not a lock screen

**Status:** accepted, 2026-12-22.

The board never claims to lock the session, never draws over a lock surface, and never calls a
compositor or shell command that pretends to lock. Locking stays with the existing lock client.

On this machine the idle and lock owner is DMS/Dux Shell (`dms ipc call lock ...`,
`Quickshell.Wayland.IdleMonitor`); `hypridle` is not installed. Installing `hypridle` beside DMS
would create two idle policies and two lock callers.

The intended chain:

```
idle 10 min  -> board enters ambient (special:ambient), private widgets hidden
idle 20 min  -> existing lock policy runs unchanged
input        -> ambient dismissed, or covered by the lock surface
```

Security rules:

- Ambient mode hides notes, todo text and calendar titles by default; each widget can opt in.
- The app suspends ambient when the session is locked (`LockedHint`).
- The app never inhibits idle or DPMS from ambient mode.
- When the session locks, `misc:session_lock_xray = false` means the board is not even rendered
  underneath.

Evidence: `research/hyprland-integration.md` §5.

---

## ADR-005: Built-in widgets only in v1; a command widget is the escape hatch

**Status:** accepted, 2026-12-22.

v1 ships a fixed widget set with a shared manifest describing id, name, minimum size, default size,
QML source and default settings. There is no third-party plugin API, no marketplace, and no sandbox
promise.

The escape hatch is a **command widget**: run a shell command on an interval, render its stdout as
text or one line of JSON. That covers most "put my thing on the board" requests without inventing an
API, a versioning policy, or a security boundary that does not exist (QML plugins are unsandboxed by
construction).

Evidence: `research/product-and-demand.md` §5.3, `research/stack-survey.md`.

---

## ADR-006: Licence, packaging and distribution

**Status:** accepted, 2026-12-22.

- Code: **MIT OR Apache-2.0** dual licence. Documentation: CC BY 4.0.
- Distribution order: AUR, release tarball, Nix flake, then Flatpak.
- Flatpak is a reach channel, not the primary one. It sandboxes compositor IPC, idle notification
  and host app launching, so some features degrade. Do not use `flatpak-spawn --host` in v1.
- Do not advertise a distribution matrix that has not been built.

Evidence: `research/product-and-demand.md` §5.4, `research/stack-survey.md` §8.

---

## ADR-007: The name is Meez

**Status:** accepted, 2026-12-22. **Supersedes:** the earlier "drop HyprBoard, final name open" entry.

Public name: **Meez** (میز, Persian for "desk" or "table"). Binary and package `meez`; application
id `org.meez.Board`; config `~/.config/meez`; data `~/.local/share/meez`; D-Bus name
`org.meez.Board`.

`HyprBoard` is retired. It collided with `shashstormer/HyprBoard` (same audience, archived
2026-08-23), `codeberg.org/miketth/hyprboard`, `abjoru/hyprboard`, an RP2040 keyboard project and a
hoverboard SKU, and the `Hypr` prefix read as upstream Hyprland branding while the plan is
cross-desktop.

No trademark or registry clearance has been performed. Before publishing: AUR RPC, crates.io, npm,
GitHub org availability, DNS, and a plain search for "<name> linux desktop". Known noise: `meez.com`
was a defunct avatar service.

Interface language: **English by default**. Persian ships as a complete translation with RTL
mirroring, Persian digits and the Jalali calendar; Jalali is also selectable in an English UI.

Evidence: `research/product-and-demand.md` §9.

---

## Open questions

1. Does the ambient overlay on `special:ambient` behave correctly on a live 0.57.2 session? Three
   probes are listed in `research/hyprland-integration.md` §8 and have not been run.
2. Is the home board used often enough to justify it? The author's own usage is the kill criterion.
3. Does the away screen belong on the lock surface instead of a separate pre-lock surface? Apple
   ships widgets on the lock screen; Linux lock clients are a security-sensitive place to innovate.
4. Qt Quick accessibility is opt-in per item; an Orca pass on Hyprland is required before v1.
