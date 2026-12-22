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
| DMS / Dux Shell | 5 | 2 | 3 | 5 | 5 | 2 | 5 | 4 | 4 | 4 | **75.0** |
| Noctalia | 5 | 2 | 3 | 4 | 4 | 2 | 5 | 5 | 3 | 5 | **71.6** |
| end-4 / dots-hyprland | 5 | 1 | 3 | 5 | 5 | 3 | 5 | 3 | 3 | 4 | **70.0** |
| Home Assistant Lovelace | 0 | 5 | 4 | 0 | 5 | 4 | 5 | 5 | 5 | 2 | **66.6** |
| Caelestia | 5 | 1 | 2 | 5 | 4 | 2 | 5 | 4 | 3 | 4 | **65.4** |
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

### DMS / Dux Shell - 75

The strongest *existing* option, and it is already installed on this machine (`dux-shell 2.2.1`,
Quickshell 0.3.2 fork + Go backend). It has a dashboard, a launcher, a control centre, notifications,
system stats, theming, multi-monitor support, and an IPC surface (`dms ipc call ...`, targets
including `dash` and `desktopWidget`).

It still loses 25 points on the brief:

- **Grid 2/5.** It has a curated dashboard and some desktop-widget placement, but not a user-composed
  dashboard with drag/resize/snap and per-breakpoint layouts.
- **Management 3/5.** No dashboard widget gallery with per-widget settings and profiles.
- **RTL 2/5.** No evidence of a first-class Persian/Jalali experience. Qt can shape Persian, but the
  product does not ship the locale work.
- **Extensibility 4/5.** Plugin registry exists but is young; coupling to DMS's churn is real (it
  renamed from DankMaterialShell to Dux in this cycle).

It is the right *host* if the user wants a dashboard inside an existing shell, and the wrong *base*
if the goal is a standalone product with its own identity.

### Noctalia - 71.6

Best-in-class native shell with a real desktop-widget model: typed widgets, per-output placement,
scale, rotation, grid snapping. MIT. Active.

- **Grid 2/5.** Placement is freeform on the desktop, but this is not a dashboard surface with a
  12-column grid, collision handling, and edit mode.
- **Management 3/5.** Config-file widget entries, not a gallery and schema-driven settings UI.
- **Breadth 4/5.** Excellent shell breadth, but the dashboard-specific widgets (todo, notes, app
  shortcuts) are missing.
- **RTL 2/5.** No Persian-first calendar/locale work found.

### end-4 - 70

The most popular Hyprland desktop, Quickshell-based, visually strong, broad widget set. But the
dashboard is authored, not user-composed, and it is a full desktop, not a dashboard product.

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
- **Weight native surface higher (30%)**: every web option collapses; DMS/Noctalia/end-4 lead but
  remain fixed-layout. Decision unchanged.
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
