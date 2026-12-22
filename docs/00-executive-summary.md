# Executive summary

**Date:** 2026-12-22
**Question:** adopt an existing Hyprland/Wayland dashboard, or build `hyprboard`?
**Answer:** build it, as a focused Quickshell/QML dashboard rather than a fork of a full shell.

## What was asked for

A dashboard that behaves like a browser new-tab page - search, app shortcuts, clock, weather,
calendar, agenda, todos, notes - but runs natively on Hyprland/Wayland. Widgets must be
user-manageable: add, remove, move, resize, configure, and organise into boards, in the spirit of
Hyprland's tiling model. The visual reference is a Persian/RTL pink dashboard with a clock and
weather header, a large search field, an app grid, a todo card, and a month calendar.

## The short version

- The **look** exists in web dashboards and new-tab extensions. They are good at widgets and bad at
  being part of the desktop: browser sandbox, no Hyprland actions, no layer-shell, no system data
  without a server or extension permissions.
- The **desktop integration** exists in Quickshell, AGS/Astal, eww, Fabric, and the current
  generation of Hyprland shells. They are good at bars, launchers, notifications, and lock screens.
  Their dashboards are fixed: a clock, a media player, system stats, maybe a calendar tab.
- **Freeform, persistent, user-managed widget grids** exist in Noctalia's desktop widgets and
  Fabric's desktop widgets, but neither is a keyboard-driven full-screen dashboard with a widget
  gallery, per-widget settings, and Hyprland-aware actions.
- **No project found combines all four**: native Wayland layer-shell surface, freeform widget grid,
  widget lifecycle/management, and Hyprland integration. That is the gap.

## Closest existing options

| Option | What it gets right | Why it is not the answer |
| --- | --- | --- |
| **Noctalia** (12.8k stars, MIT) | Native C++/OpenGL shell, desktop widgets as Bottom-layer surfaces with a full drag/resize/rotate/lasso edit mode, Luau plugin system, bars, launcher, control centre, lock, notifications | Desktop widgets, not a full-screen dashboard. No search/shortcut/todo/notes dashboard, no per-breakpoint grid. v5 dropped Quickshell and is not a practical base to fork. |
| **Omarchy** (48.8k stars, MIT) | Quickshell shell where every surface is a plugin: manifest, capability-scoped facades, validation CLI, marketplace | Distro-coupled. Plugins target bar sections/panels, not a user-composed dashboard grid. |
| **nothingshell** (MIT) | Quickshell, Hyprland-first, polished dashboard with media/clock/system stats/notifications, launcher, overview, lock/greeter | Dashboard is a fixed 720 px 3-tab panel. No widget grid, no todo/notes/calendar widgets. |
| **waylandar** (92 stars, MIT) | Quickshell calendar widget plus dashboard, multi-account ICS/CalDAV/Google/iCloud, Matugen theming, read-only by design | Calendar only. Not a general dashboard, no app shortcuts, todo, notes, or widget grid. |
| **Caelestia / end-4 / DMS** (13.8k / 16.9k / 9.4k) | Beautiful, mature Quickshell shells with dashboards, launchers, lock screens, theming; end-4 already has clock/weather/calendar/todo/notes widgets | Opinionated full shells. Their dashboards are fixed layouts. Forking means owning a shell, not a dashboard. |
| **Fabric** (1.4k) | Python desktop widget framework, GTK3 layer-shell, free placement, signal-based data model | Desktop widgets only, GTK3, AGPL-3.0, Python/GTK theming, not a dashboard surface and no Hyprland-specific integration. |
| **Glance / Homepage / Homarr / Dashy** (38.7k / 34.2k / 5.6k / 27.3k) | Excellent widget model, layouts, integrations, active communities | Server/browser apps. No Wayland surface, no compositor control, no local app launching. |
| **Bonjourr / nightTab** (2.2k / 2.1k) | The exact visual language: search, shortcuts, clock, weather, quotes, notes | Browser new-tab pages. Cannot see the desktop or control Hyprland. |

Scores and weights are in [04 - Comparison](04-comparison.md). The best existing option scores about
78/100 against the brief; a purpose-built Quickshell dashboard is projected at about 96/100, with the
only real deductions being maturity and maintenance risk.

## Recommendation

**Build `hyprboard` as a standalone Quickshell configuration**, not a fork:

1. **Quickshell 0.3.2 + Qt 6/QML** gives layer-shell surfaces, per-monitor windows, Hyprland IPC,
   MPRIS, UPower, PipeWire, tray, notifications, desktop entries, and an IPC server in one process.
   No browser engine, no Electron, no GTK.
2. **One process, one overlay per monitor**, hidden by default, toggled by a Hyprland keybind. The
   board draws its own background and uses a stable layer namespace for blur rules.
3. **A 12-column span-based grid** with edit mode: drag, resize, snap, collision resolution, widget
   gallery, schema-generated settings, and named profiles. Layouts persist per breakpoint.
4. **Built-in widgets for the reference design first**: clock, weather, search/launcher, shortcuts,
   todo, notes, calendar, agenda. Media, stats, and workspaces follow.
5. **A documented widget manifest + QML contract**, with built-ins loaded through the same registry
   as third-party widgets, so the plugin path is exercised from day one.
6. **Local-first data**: JSON config, SQLite for todos/notes/event cache, `.ics`/vdirsyncer for
   calendars, Open-Meteo for weather. No accounts, no telemetry.
7. **Persian and RTL as first-class**, not an afterthought: Vazirmatn, `LayoutMirroring`, Jalali
   conversion, Persian digits, Saturday week start, optional mirroring of the grid.

The detailed stack, repository layout, widget API, data model, performance budget, security posture,
packaging, and milestones are in [06 - Architecture and plan](06-architecture.md).

## Cost and sequence

| Phase | Scope | Estimate |
| --- | --- | --- |
| M1 | Overlay, toggle IPC, config, theme, static grid, clock + search + shortcuts | 1-2 weeks |
| M2 | Edit mode, drag/resize, gallery, settings UI, profiles | 1-2 weeks |
| M3 | Todo, notes, calendar/agenda, Jalali, ICS, RTL | 2-3 weeks |
| M4 | Weather, media, stats, workspaces, wallpaper palette | 1-2 weeks |
| M5 | Packaging, installer, docs, performance, accessibility | 1-2 weeks |

MVP in 6-8 focused weeks. A public 0.1 does not need CalDAV write, a plugin marketplace, or a
mobile client.

## Naming warning

`HyprBoard` is already used by [`shashstormer/HyprBoard`](https://github.com/shashstormer/HyprBoard),
an archived Rust/Iced Hyprland/Waybar/Hyprlock config manager pinned to Hyprland 0.52, plus several
tiny unrelated repos. There is no active dashboard with the name, but the collision is real.

Options, in order of preference:

1. Keep the product name **HyprBoard**, publish as `hyprboard-shell` (repo) and `hyprboard`
   (binary/wrapper), and state the difference in the first line of the README.
2. Rename to **HyprDeck** or **HyprDash** before the first release.
3. Keep `hyprboard` as the command and use a distinct repo name.

Decide before the AUR package, because renaming a package is worse than renaming a repo.

## What was not possible

- GitHub's REST API hit its unauthenticated rate limit (60/h), so star counts and metadata were
  taken from `ungh.cc` and repository HTML/raw files instead.
- The web search provider returned HTTP 403 for most queries, and Reddit's JSON endpoints were
  blocked. Community evidence therefore comes from GitHub search, READMEs, source inspection, and
  issue trackers, not from a systematic Reddit/forum census.
- Some previously known projects no longer resolve on GitHub (`Flame-HQ/flame`, `Tabliss/tabliss`,
  `rubynho/renewed-tab`). That churn is itself a finding: the new-tab ecosystem is less stable than
  it looks.

## Decision requested

Approve one of:

- **A. Build** the plan in [06 - Architecture](06-architecture.md), starting at M1. (Recommended)
- **B. Build a thinner MVP** - clock, search, shortcuts, todo, weather only - and defer calendar.
- **C. Do not build**; adopt Noctalia for the shell and waylandar for the calendar, accepting the
  missing dashboard grid.

If A or B, also confirm the name choice.
