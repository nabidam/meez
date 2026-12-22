# Meez

A home board and away screen for Wayland desktops. One workspace holds a fullscreen board of
user-placed widgets — clock, weather, calendar, agenda, todo, notes, app shortcuts — and the same
board can take over as an ambient screen when the machine goes idle.

It is a **normal application**, not a shell: it can be minimized, it appears in the task switcher,
it accepts IME input, and it does not replace your bar, launcher, notifications, Polkit agent or lock
screen.

> **Status:** research and design complete, implementation not started.
> Read the [executive summary](docs/00-executive-summary.md), then the
> [decisions](docs/08-decisions.md) and the [architecture](docs/06-architecture.md).

## Why

Existing Hyprland dashboards are layer-shell surfaces: bottom-layer desktop widgets, or an overlay
summoned over your work. That means no minimize, no task-switcher entry, and a weaker story for
editing notes or typing in Persian. Existing web dashboards (Glance, Homepage, Homarr) have the
widget model but no desktop integration. Shells (DMS, Noctalia, Omarchy) bundle a fixed dashboard
inside a much larger desktop.

This project's bet is narrow: **a normal window that owns a workspace**, plus an ambient mode on a
special workspace that does not require layer-shell at all.

## Scope

In:

- Fullscreen board on a persistent named workspace, launched at login or by keybind.
- Grid of user-placed widgets with drag, resize, snap and per-column-count layouts.
- Shortcuts that open apps on another workspace, leaving the board in place.
- Ambient mode after an idle timeout, with private widgets hidden.
- Persian, RTL and Jalali as first-class.
- Local-first data: Markdown todo/notes, read-only `.ics`, no account.

Out:

- Bar, tray, notification daemon, Polkit, lock screen.
- Plugin API or marketplace. A command widget is the escape hatch.
- CalDAV write, accounts, sync, mobile.
- Cross-desktop parity in v1. Hyprland first; KDE and X11 later.

## Documents

| Document | Contents |
| --- | --- |
| [00 - Executive summary](docs/00-executive-summary.md) | Decision, findings, sequence |
| [01 - Native landscape](docs/01-native-landscape.md) | Quickshell, AGS, eww, Waybar, shells (survey) |
| [02 - Web dashboards and new tabs](docs/02-web-dashboards.md) | Glance, Homarr, Homepage, Tabliss, Bonjourr |
| [03 - Hyprland projects and community](docs/03-hyprland-projects.md) | HyprPanel, nothingshell, Waylandar, ecosystem pain |
| [04 - Comparison](docs/04-comparison.md) | Weighted matrix for dashboard apps |
| [05 - Recommendation](docs/05-recommendation.md) | Build vs adopt, positioning, kill criteria, naming |
| [06 - Architecture and plan](docs/06-architecture.md) | Stack, repo layout, Hyprland rules, grid, roadmap |
| [07 - Sources](docs/07-sources.md) | Every URL consulted, plus fetch notes |
| [08 - Decisions](docs/08-decisions.md) | Architecture decision record; supersedes the shell plan |
| [09 - Expert review brief](docs/09-expert-review-brief.md) | Self-contained brief and fixed response format for external review |

### Research artifacts

| File | Contents |
| --- | --- |
| [`research/native-shell-survey.md`](research/native-shell-survey.md) | Runtimes, shells, launchers, plugin models |
| [`research/widget-dashboards-survey.md`](research/widget-dashboards-survey.md) | Web dashboards and new-tab extensions |
| [`research/dashboard-prior-art.md`](research/dashboard-prior-art.md) | Source-level comparison of dashboards that exist; every one is layer-shell |
| [`research/dashboard-landscape.md`](research/dashboard-landscape.md) | 15-project landscape, five closest products, gap analysis, UX patterns, dead projects |
| [`research/hyprland-integration.md`](research/hyprland-integration.md) | Hyprland 0.57.2 source-level notes: rules, workspaces, idle, launching |
| [`research/stack-survey.md`](research/stack-survey.md) | Qt vs GTK vs Slint vs web; grid, idle, packaging, risks |
| [`research/product-and-demand.md`](research/product-and-demand.md) | Demand evidence, positioning, licensing, naming, kill criteria |
| [`docs/RESEARCH.md`](docs/RESEARCH.md) | Local environment, stack matrix, launchers, weather, Jalali, RTL |

## Name

**Meez** (میز, "desk" or "table" in Persian). The binary is `meez`, the application id is
`org.meez.Board`.

The previous working name `HyprBoard` was dropped: it collided with
[`shashstormer/HyprBoard`](https://github.com/shashstormer/HyprBoard) (archived 2026-08-23), a
Codeberg Go project, an RP2040 keyboard and a hoverboard SKU, and the `Hypr` prefix implied
Hyprland-only while the plan is cross-desktop. See
[the naming decision](docs/08-decisions.md#adr-007-the-name-is-meez).

No trademark or registry clearance has been performed for *Meez*. Before publishing packages, check
AUR, crates.io, npm, the GitHub org name, and a plain web search. Known noise: `meez.com` was a
defunct avatar service, and the word appears in food contexts.

The interface is **English by default**. Persian is a full translation with RTL layout and the
Jalali calendar, not a later add-on.

## License

Code: MIT OR Apache-2.0. Documentation: CC BY 4.0. Third-party assets keep their own licenses; see
[07 - Sources](docs/07-sources.md).
