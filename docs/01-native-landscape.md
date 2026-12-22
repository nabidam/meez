# Native Wayland landscape

> **Status:** survey evidence from the first revision (2026-12-22). Still valid as evidence about
> shells, toolkits and protocols. The layer-shell stack it informed is superseded by
> [08 - Decisions](08-decisions.md).

This section covers software that can draw on a Wayland desktop without a browser: shells, bars,
widget toolkits, and dashboards. Star counts and last-push dates were captured on 2026-12-22 and are
approximate. Licences are from the repositories' `LICENSE` files.

One protocol caveat frames everything below: **layer-shell is still
`wlr-layer-shell-unstable-v1`**, not a `wayland-protocols` staging protocol. It is implemented by
wlroots, Hyprland/Smithay, KWin, Mir, and COSMIC, but not GNOME/Mutter. A dashboard targeting
Hyprland can rely on it; a cross-desktop product cannot. See
[07 - Sources](07-sources.md) for the protocol link.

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

AGS is a scaffolding CLI for Astal + GJS/TypeScript. Astal is a set of GTK3 and GTK4 libraries for
Wayland shells: layer-shell windows, Hyprland, MPRIS, battery, network, tray, notifications, and
widgets.

Strengths: a large body of existing configs, TypeScript, and a mature service layer. Weaknesses for
this project: the GTK3 half is legacy, animation and drag/resize are weaker than QML, and the
ecosystem's centre of gravity has shifted to Quickshell. AGS itself is now described as a
scaffolding CLI, and its author's newer work (Marble Shell) is a separate Quickshell project.
Building a new dashboard on AGS in 2026 means starting on the older stack.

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
sense of a panel that appears when you click a bar item or press a key. None pairs that toggled
dashboard with a user-managed widget grid.

### Noctalia

- Repo: <https://github.com/noctalia-dev/noctalia> (v5; the older Quickshell line is
  `noctalia-dev/noctalia-shell`)
- Docs: <https://docs.noctalia.dev>
- Licence: MIT
- ~12.8k stars, last push 2026-12-20; v5.8.0.

Noctalia v5 is a native C++/OpenGL ES shell with no Qt or GTK. It covers bars, dock, launcher,
control centre, notifications, wallpaper, lock screen, clipboard history, OSDs, tray, and **desktop
widgets**. This was a hard break: v5 is a separate package from the Quickshell-based v4 line, and v4
settings are not migrated.

Its `desktop_widgets` config is the strongest prior art for this project:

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
# rotation = 0.0
```

Each desktop widget is its own tightly sized layer-shell surface on the **Bottom** layer. Types
include clock, calendar, weather, media player, volume, sysmon, label, button, sticker, and audio
visualizers. Edit mode supports drag, resize, rotate, lasso select, Ctrl multi-select, grid snap, and
center guides; it is driven by `noctalia msg desktop-widgets-edit`.

It also has a real plugin system: Luau scripts in isolated VMs, `plugin.toml` manifests, official and
community sources, and plugins can add bar widgets, desktop widgets, panels, launcher providers, and
headless services.

Verdict: the closest *shipped* product to HyprBoard's widget model. But it is desktop widgets, not a
full-screen dashboard with search, app shortcuts, todo, and notes; the widget type set is fixed unless
you write Luau; and the C++/GLES renderer is not a practical base to fork. Copy the edit-mode model,
not the codebase.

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

### DankMaterialShell (DMS) / Dux Shell

- Repo: <https://github.com/duxlabs-dev/dux-shell> (~9.4k stars, last push 2026-12-13; v2.2.1)
- Quickshell QML + Go daemon, running on a Quickshell fork (`dux-qt-runtime`); supports Hyprland,
  niri, sway, MangoWC, labwc, Scroll, MiracleWM.
- MIT. Renamed from DankMaterialShell/DMS to Dux Shell in this cycle.

A cross-compositor shell with a dashboard, Spotlight-style launcher, control centre, notifications,
clipboard, notepad, and strong matugen theming. Its dashboard is fixed. It has a plugin registry at
<https://plugins.duxlabs.dev> with a `plugins.lock.json` pinning exact git commits, and
`dms plugins search|lock|restore`. The Go/QML split and the lockfile are useful architecture
references, but the project is a shell, not a dashboard kit.

### Omarchy

- Repo: <https://github.com/basecamp/omarchy> (~48.8k stars, MIT, last push 2026-12-21; v4.6.1)
- Shell: `omarchy-shell`, one long-lived Quickshell process.
- Marketplace: <https://plugins.omarchy.org>

Omarchy is a Hyprland-based distribution, and its shell is the strongest **plugin-platform** precedent
in the survey. The bar, panels, overlays, menu, lock screen, Polkit dialog, and headless services are
all plugins inside one Quickshell process.

The plugin model is directly reusable:

- `~/.config/omarchy/plugins/<id>/` with a `manifest.json` (`schemaVersion`, `id`, `name`, `version`,
  `kinds`, `entryPoints`, optional capabilities);
- first-party plugins live in the tree; third-party plugins are user-installed;
- enabled state in one `shell.json`;
- CLI verbs `plugin list|enable|disable|clone|validate`;
- QML **facades** (`PluginBarApi`, `PluginRegistryApi`) instead of raw host internals;
- a marketplace that states plainly that plugins run unsandboxed.

Omarchy itself is distro-coupled and its plugins target bar sections/panels, not a desktop widget
grid. But its manifest + capability + validation model is the best existing answer to "how should a
HyprBoard widget be packaged and trusted?"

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

The successor to HyprPanel. HyprPanel itself (~2.2k stars, last push 2026-04-23) is an Astal/GTK3
panel for Hyprland, now archived. This is a strong signal about the GTK3/Astal stack's direction.
Wayle is early and GTK4-based; not a dashboard grid yet.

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
   DMS, Omarchy, Nisfere, Waylandar, and Marble all use it. Noctalia v5 is the notable exception: it
   moved to a custom C++/OpenGL ES renderer, which is a reminder that a shell can outgrow its toolkit.
   Choosing Quickshell is not a bet; it is the mainstream.
2. **Every dashboard is fixed.** Across the shells surveyed, the dashboard is a curated layout with
   tabs or cards. Noctalia v5 is the exception in widget *placement* - its desktop widgets have a
   full edit mode - but it still has no toggled dashboard grid with search, shortcuts, todo, and
   notes. None exposes a dashboard widget registry with drag/resize and per-widget settings.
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
