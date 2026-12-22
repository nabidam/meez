# HyprBoard

A customizable, keyboard-friendly widget dashboard for **Hyprland** and **Wayland**.

HyprBoard is a full-screen layer-shell surface, not a browser new-tab page and not a bar. It opens
over the desktop like an overview, and holds a free-form grid of widgets: search/launcher, app
shortcuts, clock, weather, calendar, agenda, todos, notes, media, and system status. Widgets can be
added, moved, resized, configured, and grouped into boards/profiles.

> **Status:** research and design complete, implementation not started.
> Read the [executive summary](docs/00-executive-summary.md) first, then the
> [architecture and plan](docs/06-architecture.md).

## Why

Existing Hyprland shells ship a *fixed* dashboard: a clock, a media player, a few system stats, and
maybe a calendar tab. Existing web dashboards (Glance, Homarr, Homepage) have the widget model but
not the desktop integration. Browser new-tab pages have the look but live inside a browser. Nobody
combines the three for Wayland.

HyprBoard's bet is that the missing piece is a **generic widget grid on a layer-shell surface**,
with Hyprland-aware actions and a small, documented widget API.

## Documents

| Document | Contents |
| --- | --- |
| [00 - Executive summary](docs/00-executive-summary.md) | Decision, key findings, recommendation |
| [01 - Native landscape](docs/01-native-landscape.md) | Quickshell, AGS/Astal, eww, Waybar, full shells |
| [02 - Web dashboards and new tabs](docs/02-web-dashboards.md) | Glance, Homarr, Homepage, Tabliss, Bonjourr, ... |
| [03 - Hyprland projects and community](docs/03-hyprland-projects.md) | HyprPanel, nothingshell, Waylandar, dotfiles, ecosystem pain points |
| [04 - Comparison](docs/04-comparison.md) | Weighted matrix and gap analysis |
| [05 - Recommendation](docs/05-recommendation.md) | Build vs adopt, naming, decision gate |
| [06 - Architecture and plan](docs/06-architecture.md) | Stack, repo layout, data model, widget API, roadmap |
| [07 - Sources](docs/07-sources.md) | Every URL consulted, plus fetch notes |

### Research artifacts

The long-form evidence is kept separate from the report:

| File | Contents |
| --- | --- |
| [`research/widget-dashboards-survey.md`](research/widget-dashboards-survey.md) | Web dashboards and new-tab extensions, verified against source trees, with failure log |
| [`docs/RESEARCH.md`](docs/RESEARCH.md) | Local environment, stack matrix, launchers, weather, Jalali, RTL, todos, config, layout engines |

## Name

The working name is **HyprBoard**. The name is already used by several small projects, most
notably [`shashstormer/HyprBoard`](https://github.com/shashstormer/HyprBoard), a Rust/Iced
configuration manager for Hyprland/Waybar/Hyprlock that is archived and pinned to Hyprland 0.52.
No active dashboard with this name was found. See
[the naming note](docs/05-recommendation.md#naming) for the options before publishing packages.

## License

Code will be MIT. Documentation is CC BY 4.0. Third-party assets keep their own licenses; see
[07 - Sources](docs/07-sources.md).
