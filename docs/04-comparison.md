# Comparison

The matrix scores options against **this brief**, not against general quality. A brilliant
self-hosted dashboard scores poorly because it cannot draw on Wayland; a small calendar widget scores
poorly because it is not a dashboard. Scores are 0-5 and deliberately coarse.

## Criteria and weights

| # | Criterion | Weight | What a 5 means |
| --- | --- | ---: | --- |
| 1 | Native Wayland surface | 15 | Draws directly on a layer-shell surface, no browser, correct scaling and input regions |
| 2 | Freeform widget grid | 20 | Add, drag, resize, snap, per-breakpoint layout, persistent |
| 3 | Widget management | 12 | Gallery, per-widget settings, enable/disable, profiles |
| 4 | Hyprland integration | 12 | Keybinds, IPC, workspaces, window actions, layer rules |
| 5 | Widget breadth | 10 | Clock, weather, search, shortcuts, todo, notes, calendar, media, stats |
| 6 | Persian / RTL / Jalali | 8 | RTL layout, Persian shaping/digits, Jalali calendar, fa locale |
| 7 | Theming | 6 | Wallpaper palette, light/dark, tokens, blur/translucency |
| 8 | Maintenance | 7 | Active, bus factor, release cadence, licence clarity |
| 9 | Extensibility | 6 | Documented widget API, third-party widgets, IPC |
| 10 | Resource use | 4 | Low idle memory/CPU, no polling while hidden |

Weights sum to 100. The weighted score is `sum(weight * score) / 5`, so the maximum is 100.

## Matrix

| Option | 1 Native | 2 Grid | 3 Mgmt | 4 Hypr | 5 Breadth | 6 RTL | 7 Theme | 8 Maint | 9 Ext | 10 Res | **Score** |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **HyprBoard (proposed)** | 5 | 5 | 5 | 5 | 5 | 5 | 5 | 3 | 5 | 4 | **96.4** |
| Noctalia v5 | 5 | 3 | 3 | 4 | 4 | 2 | 5 | 5 | 5 | 5 | **78.0** |
| Omarchy | 5 | 1 | 4 | 5 | 5 | 2 | 5 | 5 | 5 | 5 | **76.8** |
| DMS / Dux Shell | 5 | 2 | 3 | 5 | 5 | 2 | 5 | 4 | 5 | 4 | **76.2** |
| Home Assistant Lovelace | 0 | 5 | 4 | 0 | 5 | 4 | 5 | 5 | 5 | 2 | **66.6** |
| end-4 / dots-hyprland | 5 | 1 | 2 | 5 | 5 | 3 | 5 | 3 | 2 | 4 | **66.4** |
| Caelestia | 5 | 1 | 2 | 5 | 4 | 2 | 5 | 4 | 2 | 4 | **64.2** |
| Homarr | 0 | 5 | 4 | 0 | 5 | 3 | 4 | 5 | 4 | 2 | **62.6** |
| Fabric | 3 | 4 | 3 | 2 | 2 | 3 | 3 | 3 | 4 | 3 | **60.8** |
| nothingshell | 5 | 1 | 2 | 5 | 3 | 1 | 4 | 3 | 3 | 4 | **59.2** |
| Homepage | 0 | 3 | 4 | 0 | 5 | 3 | 4 | 5 | 5 | 2 | **55.8** |
| Waylandar | 5 | 1 | 2 | 3 | 1 | 4 | 3 | 4 | 1 | 5 | **53.8** |
| Glance | 0 | 3 | 3 | 0 | 5 | 1 | 4 | 5 | 5 | 4 | **51.8** |
| Bonjourr | 0 | 4 | 3 | 0 | 3 | 4 | 4 | 3 | 2 | 4 | **50.2** |
| TablissNG | 0 | 4 | 3 | 0 | 3 | 2 | 4 | 2 | 3 | 4 | **46.8** |
| nightTab | 0 | 3 | 3 | 0 | 2 | 1 | 4 | 2 | 2 | 4 | **38.0** |

Scores for HyprBoard are projections for the finished v1, not measurements. Every existing option's
score is its current state. A criterion score of 0 means "cannot do this at all", not "does it badly".

## Why the leaders are not answers

### Noctalia v5 - 78.0

The closest *shipped* product to the requested widget model, and the highest existing score. Native
C++/OpenGL ES, MIT, active, v5.8.0. Each desktop widget is a tightly sized Bottom-layer surface with
per-output position, scale, rotation, grid snap, and a real edit mode (drag, resize, rotate, lasso,
multi-select). It also has a Luau plugin system with official and community sources.

It still loses 22 points on the brief:

- **Grid 3/5.** Excellent freeform placement and edit mode, but these are desktop widgets, not a
  toggled full-screen dashboard with a 12-column grid and per-breakpoint layouts.
- **Management 3/5.** Edit mode and plugins are strong, but there is no dashboard widget gallery with
  schema-generated settings and named profiles.
- **Breadth 4/5.** No search, app-shortcut, todo, or notes *dashboard*; the widget set is fixed unless
  you write Luau.
- **RTL 2/5.** Calendar follows the system locale; no Persian-first UI, Jalali, or RTL layout work.
- **Extensibility 5/5**, but v5 dropped Quickshell and is not a practical codebase to fork.

Verdict: the best existing *widget UX*, not a dashboard product.

### Omarchy - 76.8

The strongest **plugin-platform** precedent: ~48.8k stars, MIT, one Quickshell process where the bar,
panels, overlays, menu, lock, Polkit dialog, and services are all plugins. Its manifest
(`schemaVersion`, `kinds`, `entryPoints`), capability-scoped facades, validation CLI, enabled-state
JSON, and marketplace are exactly the governance model a widget ecosystem needs.

- **Grid 1/5.** Plugins target bar sections, panels, and overlays, not a user-composed dashboard grid.
- **Management 4/5.** Plugin enable/disable/validate is real, but there is no widget gallery tied to a
  dashboard canvas.
- **Hyprland 5/5**, **breadth 5/5**, **maintenance 5/5**, **extensibility 5/5**.
- **RTL 2/5.** No Persian-first work.

Verdict: copy the plugin contract, not the distro.

### DMS / Dux Shell - 76.2

Already installed on this machine (`dux-shell 2.2.1`, Quickshell fork + Go backend). It has a
dashboard, Spotlight launcher, control centre, notifications, system stats, theming, multi-monitor
support, an IPC surface (`dms ipc call ...`), and a plugin registry with a lockfile.

- **Grid 2/5.** Curated dashboard plus some desktop-widget placement, but no user-composed dashboard
  with drag/resize/snap and per-breakpoint layouts.
- **Management 3/5.** Plugin registry is strong; no dashboard widget gallery with per-widget settings
  and profiles.
- **RTL 2/5.** No first-class Persian/Jalali experience.
- **Maintenance 4/5.** Renamed from DankMaterialShell to Dux in this cycle; real churn.

It is the right *host* if the user wants a dashboard inside an existing shell, and the wrong *base*
if the goal is a standalone product with its own identity.

### end-4 - 66.4

The most popular Hyprland desktop, Quickshell-based, visually strong, and already contains clock,
weather, calendar, todo, notes, and search widgets. But they are arranged as sidebars and background
widgets; the layout is authored, not user-composed, and there is no plugin API.

### Lovelace / Homarr - 66.6 / 62.6

They win on grid, management, breadth, and extensibility. They score 0 on native surface and Hyprland
integration, which is fatal for this brief. They are the **model**, not the implementation.

### Fabric - 60.8

The only existing freeform desktop-widget system with a permissive-ish ecosystem story, but GTK3,
AGPL-3.0, Python, and no dashboard surface. If the user values ambient desktop widgets over a toggled
board, Fabric is worth a second look.

## Gap analysis

| Requirement | Closest existing | Gap |
| --- | --- | --- |
| Layer-shell dashboard | DMS, Noctalia, nothingshell, Caelestia | All fixed layouts |
| Freeform widget grid | Noctalia desktop widgets, Fabric, Homarr, Lovelace | None combines grid with a dashboard surface |
| Widget gallery + settings | Homarr, Lovelace, Noctalia (config) | None in a Wayland dashboard |
| Hyprland actions | DMS, nothingshell, Caelestia, end-4 | Partial: workspace/window actions exist, but not wired to dashboard widgets |
| Search + app shortcuts | Every shell's launcher | Not a dashboard widget with recents/frecency |
| Todo + notes | Web dashboards, phone apps | No native Hyprland dashboard ships both |
| Calendar + Jalali | Waylandar (calendar only) | No integration into a general dashboard |
| RTL/Persian | Bonjourr/MYNT (web), Waylandar (calendar) | No native dashboard with full RTL + Jalali |
| Widget API | Quickshell, Fabric, Glance, Homepage | No dashboard-level manifest/gallery contract |

The gap is not one feature. It is the **composition** of a dashboard surface, a widget grid, and a
widget lifecycle, with Hyprland and Persian as first-class concerns.

## Sensitivity check

Would a different weighting change the decision?

- **Weight grid + management higher (40%)**: HyprBoard and Homarr/Lovelace lead; no native option
  improves. Decision unchanged.
- **Weight maintenance higher (20%)**: Noctalia and DMS gain a few points, HyprBoard loses on
  maturity. Still no existing option exceeds ~78, and none gains a grid.
- **Weight native surface higher (30%)**: every web option collapses; Noctalia/Omarchy/DMS lead but
  remain fixed-layout or desktop-only. Decision unchanged.
- **Weight RTL higher (20%)**: only HyprBoard and Waylandar remain strong; Waylandar is calendar-only.
  Decision unchanged.

The conclusion is robust: **the best existing option is a good shell with a fixed dashboard, not a
customizable dashboard.**

## What "build" must beat

A build is only justified if it delivers, in v1:

1. a layer-shell dashboard that opens/closes in under 250 ms and idles at ~0% CPU;
2. a grid the user can actually rearrange, with persistence and no lost widgets;
3. the reference widget set (clock, weather, search, shortcuts, todo, notes, calendar, agenda);
4. Persian/RTL/Jalali that a Persian speaker would choose over a browser tab;
5. an install that works on Hyprland 0.57 Lua without editing five files by hand.

If it cannot beat DMS/Noctalia on 1 and 5, it should not ship. Those are the table stakes.
