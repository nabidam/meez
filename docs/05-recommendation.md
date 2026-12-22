# Recommendation

## Decision

**Build `hyprboard` as a standalone Quickshell/QML dashboard.** Do not fork an existing shell. Do not
embed a web dashboard. Reuse Quickshell's services and borrow patterns from Noctalia's edit mode,
Omarchy's plugin contract, nothingshell's layer-shell mechanics, Waylandar's calendar model, and
Lovelace's instance/config split.

This is a **conditional build**: it is justified because no existing option combines a native
layer-shell dashboard with a user-managed widget grid. If the goal were simply "a nicer dashboard
today", the answer would be **adopt Noctalia, Omarchy, or DMS** and stop.

## Why build

### 1. The gap is real and narrow

The comparison in [04 - Comparison](04-comparison.md) found no existing project that scores above
~78 against the brief. Every native shell has a fixed dashboard. Every freeform widget system is
either a web app, a desktop-widget layer, or a GTK toolkit. The missing product is specific:

> a layer-shell dashboard with a persistent, user-managed widget grid, a widget gallery and settings
> model, Hyprland-aware actions, and first-class Persian/RTL.

That is small enough for one maintainer and large enough that no existing project will grow into it
by accident.

### 2. The stack is no longer a gamble

Quickshell is the consensus runtime for new Hyprland shells: nothingshell, Caelestia, end-4, DMS,
Omarchy, Nisfere, Waylandar, and Marble all use it. It already provides the hard parts:

- `PanelWindow` with layer-shell, per-output screens, input regions, keyboard focus;
- `IpcHandler` for keybind-driven toggle and commands;
- `DesktopEntries` for the app launcher and shortcuts;
- MPRIS, UPower, PipeWire, NetworkManager, Bluetooth, tray, notifications, Polkit;
- `FileView`/`JsonAdapter`/`PersistentProperties` for config and hot reload;
- `ColorQuantizer` for wallpaper theming.

A dashboard does not need a browser engine, a daemon, or a new compositor protocol. It needs QML and
a grid.

### 3. The environment already proves the stack

The research machine (the same one this repository lives on) is not a blank box:

| Fact | Evidence |
| --- | --- |
| Hyprland **0.57.2-5**, config in Lua (`~/.config/hypr/hyprland.lua`) | `hyprctl` supports `eval`/`repl`; Lua utilities in the wiki |
| Quickshell **0.3.2** available, plus `waybar`, `rofi`, `wofi`, `hyprlauncher`, `matugen`, `playerctl`, `khal` | `pacman -Q` |
| **DMS / Dux Shell 2.2.1** installed (Quickshell QML + Go) | `dms version` |
| 1,444 Persian-capable font entries (1,055 families), including **Vazirmatn**; keyboard layout `us, ir` | `fc-list :lang=fa`, `hyprland.lua` |
| No todo/vault/khal data yet | absent paths |

This removes two risks: the target compositor and the Persian font stack are already present and
testable. It also reveals a coexistence constraint: **on this machine, DMS already owns the
notification daemon, Polkit agent, and idle daemon.** HyprBoard must not claim those bus names. It is
a dashboard, not a second shell.

### 4. The alternative is a permanent compromise

Adopting Noctalia, Omarchy, or DMS gives a polished desktop now, but the dashboard stays fixed or
desktop-only. The user would be customizing someone else's layout forever, and the Persian/Jalali
experience would remain a patch on top. Building is the only path to the requested interaction model.

## Why not the alternatives

| Option | Verdict |
| --- | --- |
| **Fork nothingshell** | Small and clean, but its dashboard is a 720 px, three-tab panel. Extracting a grid means carrying the bar, launcher, lock, greeter, and settings. Borrow the layer-shell code; do not fork the product. |
| **Fork Caelestia / end-4 / DMS** | Large, opinionated, and (for Caelestia) GPL-3.0. Fast demo, slow product. Upstream churn becomes your churn. |
| **Build an Omarchy plugin** | Inherits a mature plugin registry and 48.8k-star distribution. But plugins target bar sections/panels, not a dashboard grid, and the host is a distro. Wrong scope. |
| **Build a Noctalia plugin** | Inherits desktop-widget edit mode and Luau isolation. But the widget surface is the desktop, not a toggled dashboard, and the host is C++/GLES. Useful spike only. |
| **Build a DMS plugin** | Fastest integration: inherits services, theming, IPC, and multi-monitor. But it couples the dashboard to DMS's API and identity, and it cannot be installed by a non-DMS user. Good spike, wrong product. |
| **Build on AGS/Astal** | GJS + GTK3/GTK4, weaker animation, and an ecosystem moving away (HyprPanel -> Wayle, AGS repositioned as a scaffolding CLI). Starting here in 2026 is starting on the older stack. |
| **Build on Fabric** | Python/GTK3/AGPL, desktop widgets rather than a dashboard. A different product. |
| **Embed Glance/Homepage in a WebKit layer shell** | Works, but 150-300 MB, fragile input regions, fractional-scaling issues, and every native action becomes a bridge. Rejected in [02](02-web-dashboards.md#3-desktop-web-wrappers-rejected). |
| **Adopt Noctalia + Waylandar + a launcher** | The best no-build combination. Gives a polished shell, a calendar, and a launcher, but not a dashboard grid, todo/notes dashboard, or app-shortcut board. Choose this only if the build is not funded. |

## Recommended shape

### Product

- A single Quickshell config: `qs -c hyprboard`.
- One full-screen `PanelWindow` per monitor, hidden by default, toggled by `SUPER + D`.
- A 12-column board with drag, resize, snap, collision resolution, and per-breakpoint layouts.
- A widget gallery with previews and schema-generated settings.
- Named profiles (`default`, `work`, `focus`) and an edit mode.
- Built-in widgets: clock, weather, search/launcher, shortcuts, todo, notes, calendar, agenda, media,
  system stats, workspaces.
- Persian/RTL/Jalali as a first-class locale, not a translation afterthought.

### Technical

- Quickshell 0.3.2 (pin a minor), Qt 6.8+, QML/JS.
- JSON config with a JSON Schema; SQLite for todos/notes/event cache.
- `.ics`/vdirsyncer for calendars; Open-Meteo for weather; MPRIS/UPower/PipeWire for system data.
- No daemon in v1. A small Rust helper only if calendar parsing or indexing demands it.
- MIT for code, CC BY 4.0 for docs.

The full design is in [06 - Architecture and plan](06-architecture.md).

## Naming

`HyprBoard` collides with [`shashstormer/HyprBoard`](https://github.com/shashstormer/HyprBoard), an
archived Rust/Iced configuration manager for Hyprland/Waybar/Hyprlock, pinned to Hyprland 0.52. It is
not a dashboard and not maintained, but it owns the name in search results. Several tiny unrelated
`hyprboard` repositories exist too.

Options:

| Option | Pros | Cons |
| --- | --- | --- |
| **Keep HyprBoard**, repo `hyprboard-shell`, command `hyprboard` | Matches the user's name and the brief; clear README disclaimer | Search collision; package name may need a suffix anyway |
| Rename to **HyprDeck** | Distinct, easy to say, no active collision found | Loses the user's chosen name |
| Rename to **HyprDash** | Descriptive, short | Generic; likely collisions |
| Keep repo `hyprboard`, command `hwb` | Short, unique binary | Two names to explain |

**Recommendation:** keep the product name **HyprBoard**, publish the repository as
`hyprboard-shell` if the plain name is taken, and use `hyprboard` as the command. Put the
disambiguation in the first line of the README. Decide before the AUR package, because renaming a
package is worse than renaming a repo.

## Decision gate

Before committing to the full roadmap, run a **two-week spike**:

1. `qs -c hyprboard` opens a full-screen overlay on both monitors via `SUPER + D`.
2. A 4x3 grid with clock, search, shortcuts, and weather renders and persists.
3. Drag/resize works at 60 fps and writes JSON atomically.
4. The installer detects Hyprland 0.57 Lua and adds the keybind/layer rule without breaking DMS.
5. A Persian board shows Vazirmatn, RTL cards, Persian digits, and a Jalali month.

If all five pass, proceed to M2-M5. If the grid or the coexistence with DMS fails, stop and adopt
DMS + Waylandar instead. This gate prevents a sunk-cost build.

## Success criteria

| Criterion | Target |
| --- | --- |
| Toggle latency | < 250 ms to first frame |
| Idle CPU (closed) | ~0% |
| Idle RSS (closed) | < 120 MB |
| Open RSS (8 widgets) | < 250 MB |
| Drag/resize | 60 fps at 1440p |
| Layout safety | No lost or overlapping widgets after 100 random drags |
| Install | One command on Arch; one flake on NixOS; no manual Hyprland edit required |
| Persian | RTL, Jalali, Persian digits, Vazirmatn, Saturday week start |
| Coexistence | Does not replace DMS's notification/Polkit/idle daemons |

Memory targets are higher than a hand-written C++ shell because Qt/QML has a floor. They are still
below an Electron dashboard and below a browser tab with a heavy start page.

## What would change this recommendation

- A mature Quickshell dashboard with a freeform grid appears before M2. Then contribute instead.
- DMS ships a user-composed widget dashboard with a gallery and Jalali. Then adopt it.
- The user decides the priority is a polished shell, not a dashboard. Then adopt Noctalia or DMS.
- The grid proves unstable on multi-monitor/fractional scaling in the spike. Then ship a fixed
  "sections" dashboard instead of a freeform canvas, which is still useful and much cheaper.

## Open questions for the user

1. **Name:** keep `hyprboard`, or rename before release?
2. **Default board:** replicate the reference screenshot, or start minimal?
3. **DMS coexistence:** standalone `qs -c hyprboard` (recommended), or a DMS plugin?
4. **Calendar scope:** read-only `.ics` in v1 (recommended), or CalDAV write?
5. **Third-party widgets:** allow from v1 with a warning, or defer until the host API stabilises?
