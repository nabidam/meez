# Comparison

Status: rewritten 2026-12-22 for the **normal-application** concept. The previous matrix scored
layer-shell shells against a shell brief and is withdrawn.

The matrix scores options against **this brief**, not against general quality. A brilliant shell
scores badly because it is a shell. A great web dashboard scores badly because it is a browser page.
Scores are 0-5 and deliberately coarse.

## Criteria and weights

| # | Criterion | Weight | What a 5 means |
| --- | ---: | --- | --- |
| 1 | Normal window semantics | 15 | An ordinary window: minimize, restore, alt-tab, IME, accessibility |
| 2 | Owns a workspace as a place | 15 | Fullscreen on a workspace you can return to; not an overlay over someone else's |
| 3 | Ambient / away board | 15 | Takes over after idle, hides private content, is not a lock screen |
| 4 | User-arranged widget grid | 15 | Add, drag, resize, span, snap, persistent per breakpoint |
| 5 | Widget set | 10 | Clock, weather, calendar, agenda, todo, notes, shortcuts, search |
| 6 | Hyprland integration | 8 | Open apps on another workspace; correct rules; no focus theft |
| 7 | Persian / RTL / Jalali | 8 | RTL layout, Persian shaping/digits, Jalali calendar |
| 8 | Native and local-first | 6 | No browser engine, no account, data on disk |
| 9 | Maintenance and activity | 5 | Recent pushes, releases, bus factor, licence clarity |
| 10 | Portability beyond Hyprland | 3 | Runs on KDE, sway, X11 with the same code |

Weights sum to 100. The weighted score is `sum(weight * score) / 5`, so the maximum is 100.

## Matrix

| Option | 1 Win | 2 Ws | 3 Amb | 4 Grid | 5 Wid | 6 Hypr | 7 RTL | 8 Nat | 9 Maint | 10 Port | **Score** |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **Proposed app (projected v1, ambient deferred)** | 5 | 5 | 1 | 4 | 3 | 4 | 5 | 5 | 2 | 3 | **75.2** |
| niri-dash | 2 | 1 | 3 | 4 | 5 | 2 | 2 | 5 | 4 | 5 | **59.4** |
| hyprwidgets | 1 | 3 | 2 | 4 | 4 | 4 | 1 | 5 | 2 | 2 | **55.2** |
| Noctalia | 1 | 1 | 2 | 3 | 5 | 5 | 2 | 5 | 5 | 3 | **55.0** |
| KDE Plasma 6 | 1 | 2 | 2 | 5 | 4 | 0 | 3 | 5 | 5 | 2 | **55.0** |
| DMS / Dux Shell | 1 | 1 | 2 | 2 | 5 | 5 | 2 | 5 | 5 | 3 | **52.0** |
| Glance/Homepage + idle hook | 1 | 3 | 3 | 3 | 4 | 1 | 1 | 1 | 5 | 4 | **49.8** |
| DING widget layer | 2 | 2 | 1 | 4 | 3 | 1 | 1 | 5 | 4 | 3 | **48.0** |
| MagicMirror² | 0 | 2 | 5 | 3 | 4 | 0 | 1 | 1 | 5 | 3 | **47.6** |
| end-4 dots-hyprland | 1 | 1 | 1 | 1 | 5 | 5 | 3 | 5 | 3 | 2 | **45.0** |
| Omarchy | 1 | 1 | 2 | 1 | 4 | 5 | 1 | 5 | 5 | 2 | **44.8** |
| Fabric | 1 | 1 | 2 | 4 | 3 | 2 | 2 | 3 | 3 | 2 | **44.2** |
| omarchy-screensafe | 1 | 1 | 5 | 1 | 2 | 2 | 1 | 5 | 3 | 2 | **43.0** |
| Nisfere | 1 | 2 | 1 | 2 | 3 | 3 | 1 | 5 | 4 | 2 | **41.6** |
| waylandar | 1 | 1 | 1 | 1 | 1 | 3 | 3 | 5 | 3 | 3 | **34.4** |
| Tabliss / Bonjourr | 0 | 0 | 0 | 3 | 3 | 0 | 3 | 0 | 3 | 2 | **24.0** |

The proposed score is a **projection for v1**, not a measurement. Every other score is that
project's current state. A score of 0 means "cannot do this at all", not "does it badly".

The proposed row is now **75.2**, not 81.2, because ambient is deferred (ADR-008) and scores 1/5:
designed but not in v1, and not proven on a live session. Counting it would be marketing. The shape
advantage survives, but it is narrower than the second revision claimed.

## Reading the matrix

### The leaders lose on the shape, not the craft

**niri-dash (59.4)** is the best existing implementation of the *idea*: a fullscreen widget
dashboard with an edit mode, a real manual, a browser demo, and dual licensing. It targets niri and
Plasma 6. It still scores below 60 here because it is an **overlay**: summoned over the current
workspace, destroyed when hidden, and it takes over the screen you are already using. Its
`xdg-shell` path exists only for running one widget as a standalone app, not for the board. It was
created in November 2026, so its 1 star is not yet evidence of demand either way — the demand signal
comes from the pattern across projects, not from this one number. Treat it as the concept twin: 80%
of the product, 0% of the market. Shipping without Hyprland integration or launch-in-place would
make this project a worse niri-dash; ambient is not what closes that gap, because it is deferred.

**hyprwidgets (55.2)** is the closest thing to "widgets on the workspace", and the closest to zero
users: a polished GTK4 bottom-layer widget set with iCal, weather, Apple Reminders and a themes
system, 0 stars. It earns the only decent score for "owns a workspace" among existing projects
because it appears on empty workspaces — but it does not own a designated one, cannot be minimized,
and has no ambient path.

**Nisfere (41.6)** is the most important project to watch: a Quickshell + Python **Hyprland shell**
with draggable wallpaper widgets, a real edit mode, and a launcher with `@keyword` providers. It has
the right audience and can absorb a board at any time. Its fractional 0..1 placement model is the
one this project should copy.

**DING / Adw Desktop Icons NG (48.0)** is the sleeper. A GNOME extension that grew a desktop widget
layer with grid or free positioning, WebKit HTML widgets, and a "keep below normal windows" mode —
and its standalone app now runs on Hyprland and Sway. It is the proof that bottom-layer widgets work
across compositors, and the model for an install-time permission prompt if this project ever grows a
widget format.

**omarchy-screensafe (43.0)** is the ambient half, already native: Qt/QML, 18 data-driven packs,
follows the compositor's idle timer, optional info overlay, and real safety engineering for flashing
and video. It is not a board and has no content model. Use it as the renderer precedent and as the
benchmark: a screensaver is judged on visual quality and frame safety.

**Noctalia (55.0)** and **DMS (52.0)** are whole shells. Their dashboards are one panel inside a
desktop replacement. Adopting them means adopting a bar, launcher, notifications, lock and settings
app. Neither has a pre-lock ambient board.

**KDE Plasma 6 (55.0)** has the best freeform widget grid in the business and Activities for
workspace-like separation. It cannot integrate with Hyprland at all, its widgets are per-desktop
rather than per-board, and its single-instance panel model fights a dedicated fullscreen board.

**Glance/Homepage + an idle hook (49.8)** is the incumbent and deserves respect: a browser window is
a normal window, it can be assigned to a workspace, and `hypridle` can open it. It loses on desktop
integration, shortcut launching, RTL/Jalali, and the ambient/privacy story. It costs ten lines of
config, which is why any app has to be clearly better, not marginally better.

**MagicMirror² (47.6)** is the reference implementation of the ambient surface: a dedicated screen,
a module ecosystem, 24.3k stars since 2014. It is a kiosk product for a different screen, not a
board on your workstation, and it is a browser app underneath.

### Why the projected app still does not score 90

The deductions are deliberate:

- **Ambient 1/5.** Deferred from v1 (ADR-008). A special-workspace overlay is source-supported but
  unverified, and the ambient-specific failure modes (wake input, multi-monitor, DMS idle) are not
  measured. A deferred feature is not a v1 score.
- **Grid 4/5.** Drag, resize, snap and collision are planned; lasso, rotation, multi-select and
  per-monitor layouts are not.
- **Widget set 3/5.** v1 ships seven core widgets plus the command card, not fifteen.
- **Hyprland 4/5.** Launch-on-workspace works, but Hyprland has no skip-taskbar concept, so the board
  will appear in switchers that enumerate windows.
- **Maintenance 2/5.** Nothing is written yet, and the project is one person.
- **Portability 3/5.** The window is portable; the workspace and launch adapters are Hyprland-only in
  v1.

A matrix that puts an unbuilt app at 96 is marketing. 75 is a plan with known holes, one of which is
now explicitly outside the first release.

## The gap, stated narrowly

Every clause of the concept is individually occupied. The **v1 conjunction** is two clauses, not
four:

| Clause | Occupied by | What is missing there |
| --- | --- | --- |
| Fullscreen board on demand | niri-dash, Plasma Dashboard, waylandar, nothingshell | Hyprland (niri-dash); normal-window semantics (all) |
| Persistent board on its own workspace | **nobody** | — |
| Drag and resize widget grid | niri-dash, Homarr, DAKboard, Nisfere (drag only) | Hyprland; native; local-first |
| Widgets on the wallpaper | Nisfere, DING, hyprwidgets, Noctalia | resize, summon, ambient |
| Launcher that leaves the board in place | **nobody** | — |
| Idle / ambient surface | omarchy-screensafe, Apple StandBy, hyprlock | any content, any interaction; **deferred** |
| One content model for board *and* ambient | **nobody** | **deferred** |

The defensible v1 claim is the first two unoccupied rows together:

> A normal app that owns a workspace, and stays put when you launch from it.

The longer claim — "the board you launch from, that becomes your away screen" — is post-v1 and
conditional on ADR-008. Do not put it in a v1 release note.

Claims that are **false** and must not be made: "first widget dashboard for Wayland", "first
layer-shell board", "nobody lets you arrange widgets on your desktop". niri-dash, Nisfere and DING
refute all three in one search.

## What the matrix does not capture

- **Retention.** Every option here, including the proposed app, can be abandoned in a month. The
  evidence is in [05 - Recommendation](05-recommendation.md).
- **The incumbent's price.** Glance + hypridle is free and already works. The app must justify its
  install, not just its feature list.
- **Security.** Ambient mode showing private content on an unlocked screen is a failure that no score
  reflects. It is handled as a hard constraint in
  [06 - Architecture](06-architecture.md) §10.

## Per-option notes

### Proposed app - 75.2

Native Qt window, fullscreen on a persistent named workspace, one process and one window, built-in
widgets, an integer grid with spans, Hyprland-aware launching that focuses only after the app maps,
native Jalali and RTL. Ambient is deferred and does not contribute to the v1 score. Everything above
2 on maintenance is unearned until it exists.

### niri-dash - 59.4

Cloned and read. Slint + `smithay-client-toolkit`; a fullscreen `wlr-layer-shell` surface on the
overlay layer, created on show and destroyed on hide, with the Slint component kept alive. Also
supports an ordinary `xdg-shell` window for standalone widgets. 225 commits, mdBook manual, security
policy, MIT OR Apache-2.0, 1 star.

### hyprwidgets - 55.2

Cloned and read. Rust + GTK4, `gtk4_layer_shell`, `Layer::Bottom`, `KeyboardMode::OnDemand`,
exclusive zone 0. Widgets on empty workspaces, fading when a window opens. MIT, 0 stars, 21 commits.
This is the most useful cautionary example: the concept, executed competently, with no audience.

### Noctalia - 55.0

Native C++/OpenGL ES shell after v5, MIT, 12.8k stars. Desktop widgets are tightly sized bottom-layer
surfaces with a real edit mode. Dashboard is one panel. v5 is a fresh install, not an upgrade, which
also orphaned its Quickshell plugins.

### KDE Plasma 6 - 55.0

Best freeform desktop widget grid and a mature settings model, but no Hyprland integration and no
notion of a fullscreen board on a dedicated workspace.

### DMS / Dux Shell - 52.0

Quickshell + Go shell, ~9.4k stars, 200+ contributors, 230+ plugins, packaged on seven distributions.
Owns notifications, Polkit, idle and lock. The strongest "just use a shell" argument, and the strongest
case for shipping this concept as a plugin instead of an app.

### Glance/Homepage + idle hook - 49.8

The incumbent. Server-rendered web dashboards, 38.7k and 34.2k stars, excellent widget models, zero
desktop integration. A browser window assigned to a workspace plus a `hypridle` command reproduces
the core loop in minutes.

### MagicMirror² - 47.6

Electron/browser ambient display for a dedicated screen. The module ecosystem is the moat and the
lesson: ambient boards live or die on what they can show.

### end-4 / Omarchy - 45.0 / 44.8

Whole-desktop packages. Their dashboards are features of a look, not products. Omarchy's plugin shop
is actively colonising the widget niche, which is both competition and a distribution opportunity.

### Fabric - 44.2

GTK3 + Python desktop widget framework, AGPL-3.0, free placement, signal-based data model. Desktop
widgets only, no board, no ambient path.

### waylandar - 34.4

Quickshell + Python calendar. A bottom-layer agenda widget plus an overlay month view. Excellent at
one thing; not a board.

### Tabliss / Bonjourr - 24.0

The visual language this project borrows: calm background, clock, shortcuts, search, notes. Browser
new-tab pages, so every desktop criterion is zero.
