# Native Wayland landscape

This section covers software that can draw on a Wayland desktop without a browser: shells, bars,
widget toolkits, and dashboards. Star counts and last-push dates were captured on 2026-12-22 and are
approximate. Licences are from the repositories' `LICENSE` files.

## 1. The runtimes

### Quickshell

- Repo: <https://github.com/quickshell-mirror/quickshell>
- Docs: <https://quickshell.org/docs/>
- Licence: LGPL-3.0
- ~3.3k stars, last push 2026-10-22, docs at v0.3.0; the research machine runs **0.3.2**.

Quickshell is a QtQuick/QML toolkit for building Wayland (and X11) shells. It is the most complete
fit for this project because the primitives a dashboard needs already exist:

| Need | Quickshell type |
| --- | --- |
| Full-screen layer surface | `PanelWindow` with `WlrLayershell.layer`, `exclusionMode`, `keyboardFocus` |
| Per-monitor windows | `Variants` / `Screens` with one `PanelWindow` per `screen` |
| Toggle from a keybind | `IpcHandler`, `qs -c <name> ipc call ...` |
| App list and launching | `DesktopEntries`, `DesktopEntry.execute()` |
| Lazy widget loading | `LazyLoader`, `Loader` |
| Wallpaper palette | `ColorQuantizer` |
| Media, battery, audio | `Quickshell.Services.Mpris`, `UPower`, `Pipewire` |
| Notifications and tray | `Quickshell.Services.Notifications`, `SystemTray` |
| File watching, processes | `FileView`, `Process`, `Timer` |
| Hyprland state and dispatch | `Quickshell.Hyprland` |

It is a library, not a shell: there is no default bar, no settings app, no design. That is exactly
the level of control this project needs, and it is why every serious new Hyprland shell in 2026 is
built on it.

Trade-offs: QML/JavaScript, a relatively young API that still changes between minor versions, and
LGPL-3.0 (fine for an MIT shell that links it dynamically, but worth noting in packaging).

### AGS / Astal

- AGS: <https://github.com/Aylur/ags> (~3.1k stars, last push 2026-11-04)
- Astal: <https://github.com/Aylur/astal> (~1.0k stars, last push 2026-11-28)
- Docs: <https://aylur.github.io/astal/>, <https://aylur.github.io/ags/>

AGS is a scaffolding CLI for Astal + GJS/TypeScript. Astal is a set of GTK3 libraries for Wayland
shells: layer-shell windows, Hyprland, MPRIS, battery, network, tray, notifications, and widgets.

Strengths: a large body of existing configs, TypeScript, and a mature service layer. Weaknesses for
this project: GTK3 is legacy, animation and drag/resize are weaker than QML, and the ecosystem's
centre of gravity has shifted to Quickshell. AGS itself is now described as a scaffolding CLI, and
its author's newer work (Marble Shell) is a separate Quickshell project. Building a new dashboard on
AGS in 2026 means starting on the older stack.

### eww

- Repo: <https://github.com/elkowar/eww> (~12.8k stars, last push 2026-07-17)
- Licence: MIT

eww is a standalone widget system configured in a Lisp-like `yuck` syntax, with widgets defined as
expressions over shell-command outputs. It is superb for bars, simple popups, and read-only widgets.
It has layer-shell windows and can be made to look like a dashboard.

Why not: `yuck` is a config language, not a plugin runtime. There is no widget registry, no per-widget
settings schema, no drag/resize canvas, and state management for todos/notes/calendar would be a pile
of shell scripts. It is the right tool for a bar, not for a stateful application surface.

### Fabric

- Repo: <https://github.com/Fabric-Development/fabric> (~1.4k stars, last push 2026-12-15)
- Wiki: <https://wiki.ffpy.org>
- **GTK3 + Python, AGPL-3.0.**

Fabric is the closest thing to a generic desktop widget system on Wayland: Python widgets, a
signal-based data model, layer-shell placement, and free positioning on the desktop. It supports
X11 and Wayland, and its developer experience is genuinely good for people who know Python.

Why not as the base: it targets persistent desktop widgets, not a modal/full-screen dashboard with a
search field and a widget gallery. It is GTK3/Python (not GTK4), so the QML widget ecosystem cannot be
reused, the licence is AGPL-3.0 rather than a permissive one, and Hyprland integration is generic
layer-shell rather than compositor-aware. It is a credible alternative if the user prefers Python and
ambient widgets over a dashboard.

### Ignis

- Repo: <https://github.com/ignis-sh/ignis> - LGPL-2.1
- GTK4, Python, TypeScript bindings; currently being rewritten in Rust.

Ignis is a widget framework for building desktop shells, with a strong Python API and GTK4. It is
capable, but it is mid-rewrite, GTK-based, and oriented at bars/popups. Same conclusion as Fabric:
possible, not the best fit, and the rewrite adds churn risk.

### Waybar, Ironbar, ashell

- Waybar: <https://github.com/Alexays/Waybar> (~12.3k stars, MIT) - the standard wlroots bar.
- Ironbar: <https://github.com/JakeStanger/ironbar> - Rust bar with modules and popups.
- ashell: <https://github.com/MalpenZibo/ashell> - ready-made Rust/GTK4 status bar.

All three are bars. They have modules and popups, not a dashboard canvas. Waybar in particular is
often paired with a browser dashboard or a Quickshell overlay; it is not a substitute for one.

## 2. Full shells with dashboards

These are the projects a user would actually compare against. All of them have a "dashboard" in the
sense of a panel that appears when you click a bar item or press a key. None of them has a
user-managed widget grid.

### Noctalia

- Repo: <https://github.com/noctalia-dev/noctalia-shell>
- Docs: <https://docs.noctalia.dev>
- Licence: MIT
- ~12.8k stars, last push 2026-12-20.

Noctalia is a native Wayland shell built directly on Wayland/OpenGL ES with no Qt or GTK. It covers
bars, dock, launcher, control centre, notifications, wallpaper, lock screen, clipboard history, OSDs,
tray, and **desktop widgets**.

Its `desktop_widgets` config is the most interesting prior art for this project:

```toml
[desktop_widgets]
enabled = false

# [desktop_widgets.grid]
# visible = true
# cell_size = 16
# major_interval = 4
# snap_to_center = true

# [desktop_widgets.widget.clock_main]
# type = "clock"
# output = "DP-1"
# cx = 960.0
# cy = 540.0
# scale = 1.5
```

This is a real widget model: typed widgets, per-output placement, scale, rotation, per-widget
settings, and grid snapping. But it is **ambient desktop widgets**, not a full-screen dashboard, and
the widget set is small. There is no todo/notes/app-shortcut dashboard, no widget gallery aimed at a
dashboard, and extending it means writing in its custom toolkit, not QML.

Verdict: the best existing shell to *adopt* if the user wants a polished desktop now. Not the base
for a dashboard product.

### Caelestia

- Repo: <https://github.com/caelestia-dots/shell> (~13.8k stars, GPL-3.0, last push 2026-12-21)
- Quickshell + Hyprland.

A very polished Quickshell shell with a launcher, dashboard, notifications, lock, and a strong
visual identity. Its dashboard is fixed and opinionated. GPL-3.0 also makes it a poor base for an
MIT project. Good source of QML patterns, not a base.

### end-4 / dots-hyprland

- Repo: <https://github.com/end-4/dots-hyprland> (~16.9k stars, last push 2026-12-06)
- Quickshell (`ii` config).

The most popular Hyprland dotfiles, with a sidebar/dashboard, launcher, lock, and a large widget
collection. It is a full desktop experience, not a reusable dashboard. Layout is fixed by the
author's design. Excellent reference for visual polish and Hyprland integration.

### DankMaterialShell (DMS)

- Repo: <https://github.com/AvengeMedia/DankMaterialShell> (~9.4k stars, last push 2026-12-22)
- Quickshell + Go, supports Hyprland, niri, sway, MangoWC, labwc, MiracleWM.

A cross-compositor shell with a dashboard, launcher, control centre, notifications, clipboard, and
strong theming. Its dashboard is fixed. The Go/QML split is a useful architecture reference for
system services, but the project is a shell, not a dashboard kit.

### nothingshell

- Repo: <https://github.com/Tsunami43/nothingshell> (MIT, ~28 stars, last push 2026-10-09)
- Quickshell + Hyprland, installs to `~/.config/quickshell/nothingshell`.

Small but technically excellent. One process provides a vertical bar, a hover dashboard, a launcher,
a workspace overview, a capture panel, settings, lock screen, and greetd greeter. It tracks Hyprland
0.57's move to Lua config (`hypr/nothingshell.lua`), which is directly relevant to installation.

Its dashboard is the clearest evidence of the gap. From `modules/Dashboard.qml`:

- a single `PanelWindow` anchored to the top edge, full output width, `WlrLayer.Top`,
  `ExclusionMode.Ignore`, `mask: Region` limited to the trigger strip;
- a fixed **720 px** panel whose height follows one of three tabs: Dashboard (media + clock +
  calendar), Performance (system stats), Notifications;
- no drag, no resize, no widget registry, no per-widget settings.

It is a great dashboard for its author's taste, and a great source for layer-shell mechanics. It is
not a widget board.

### Nisfere

- Repo: <https://github.com/Nisfeight8/Nisfere> (MIT, ~61 stars, last push 2026-12-17)
- Quickshell + Python daemon, Hyprland.

Developer-focused shell: Git repo manager, Docker dashboard, SSH quick-connect, embedded terminal,
wallpaper theming. Confirms the pattern: Quickshell for UI, a small daemon for data. Its dashboard is
domain-specific, not a generic grid.

### Wayle

- Repo: <https://github.com/wayle-rs/wayle> (~1.1k stars, last push 2026-11-02)
- Rust + GTK4, compositor-agnostic.

The successor to HyprPanel, which is in maintenance mode and moving to Wayle. HyprPanel itself
(~2.2k stars, last push 2026-04-23) is an Astal/GTK3 panel for Hyprland, now explicitly "soon to be
archived". This is a strong signal about the GTK3/Astal stack's direction. Wayle is early and
GTK4-based; not a dashboard grid yet.

### Dux Modular Shell

- Repo: <https://github.com/duxlabs-dev/dux-shell> (~9.3k stars, last push 2026-12-11)
- Quickshell + Go.

Another cross-compositor shell with a dashboard. Same conclusion: fixed dashboard, full-shell scope.

## 3. Calendar-specific prior art

### Waylandar

- Repo: <https://github.com/samjoshuadud/waylandar> (MIT, ~92 stars, last push 2026-11-16)
- Quickshell + Python backend.

Two modes:

- `waylandar-widget` - compact desktop agenda via wlr-layer-shell;
- `waylandar-dashboard` - full-month calendar overlay toggled on demand.

Backend supports Google Calendar, Nextcloud/CalDAV, iCloud, ICS subscriptions, and local
directories, with multiple concurrent accounts. It is **read-only** by design in the current release;
event creation is planned. Theming via Matugen. It fires `notify-send` reminders.

This is the best existing calendar component for the stack, and a possible collaboration or
inspiration target. It is not a general dashboard and does not attempt todos, notes, search, or app
shortcuts.

## 4. What the native landscape proves

1. **Quickshell is the consensus runtime** for new Hyprland shells: nothingshell, Caelestia, end-4,
   DMS, Nisfere, Waylandar, and Marble all use it. Choosing it is not a bet; it is the mainstream.
2. **Every dashboard is fixed.** Across nine shells, the dashboard is a curated layout with tabs or
   cards. None exposes a widget registry with drag/resize and per-widget settings.
3. **Widget management exists, but not for dashboards.** Noctalia and Fabric prove users want
   placeable widgets, but both target the desktop surface, not a toggled dashboard.
4. **Hyprland's config transition is live.** 0.57 removes hyprlang `.conf`; nothingshell already
   ships Lua integration and detects the format. Any installer must handle both.
5. **The calendar problem is already solved.** Waylandar's backend is a better starting point than a
   new CalDAV implementation. The dashboard should read `.ics` and optionally call Waylandar's
   patterns, not reinvent OAuth.

## 5. Where the gap is

The missing product is not another bar, shell, or calendar. It is:

> a layer-shell dashboard with a persistent, user-managed widget grid, a widget gallery and settings
> model, Hyprland-aware actions, and a first-class Persian/RTL experience.

That is a smaller scope than a shell and a larger scope than a widget. It is buildable by one person
in weeks, and it does not need to fork anyone's design.
