# Sources

All links were checked or fetched on **2026-12-22**. Versions and star counts are snapshots, not
current guarantees.

## Primary documentation

| Source | URL | Used for |
| --- | --- | --- |
| Hyprland repository | <https://github.com/hyprwm/Hyprland> | Version, activity, compositor facts |
| Hyprland wiki | <https://wiki.hypr.land/> | Config, layer rules, IPC |
| Hyprland layer rules | <https://wiki.hypr.land/configuring/core/rules/layer-rules/> | `blur`, `ignore_alpha`, `no_anim`, namespace matching |
| Hyprland Lua utilities | <https://wiki.hypr.land/configuring/core/advanced-configuration/lua-utilities/> | `hl.bind`, `hl.layer_rule`, `hl.on`, `hl.exec_cmd`, `hl.dsp` |
| Hyprland IPC | <https://wiki.hypr.land/ipc/> | Socket events and commands |
| wlr-layer-shell protocol | <https://wayland.app/protocols/wlr-layer-shell-unstable-v1> | Layers, anchors, exclusive zone, keyboard interactivity; still an unstable wlroots protocol, absent from wayland-protocols staging as of 2026-12-22 |
| Quickshell | <https://github.com/quickshell-mirror/quickshell> | Runtime, licence, activity |
| Quickshell docs | <https://quickshell.org/docs/> | `PanelWindow`, `WlrLayershell`, `IpcHandler`, services, IO |
| Quickshell Hyprland API | <https://quickshell.org/docs/v0.3.2/types/Quickshell/Hyprland/> | `usingLua`, workspaces, toplevels, dispatch |
| Quickshell 0.3.2 release notes | <https://github.com/quickshell-mirror/quickshell/releases> | Version facts (0.3.2 installed locally) |
| Qt 6 QML | <https://doc.qt.io/qt-6/qmlapplications.html> | QML, `LayoutMirroring`, animation |
| Qt `QCalendar` | <https://doc.qt.io/qt-6/qcalendar.html> | Jalali calendar support in Qt (C++ side) |

## Native shells, toolkits, and bars

| Project | URL | Licence / note |
| --- | --- | --- |
| Quickshell | <https://github.com/quickshell-mirror/quickshell> | LGPL-3.0, ~3.3k stars |
| AGS | <https://github.com/Aylur/ags> | Scaffolding CLI for Astal+Gnim, ~3.1k stars |
| Astal | <https://github.com/Aylur/astal> | LGPL-2.1, ~1.0k stars |
| eww | <https://github.com/elkowar/eww> | MIT, ~12.8k stars |
| Fabric | <https://github.com/Fabric-Development/fabric> | AGPL-3.0, GTK3 + Python, ~1.4k stars |
| Fabric wiki | <https://wiki.ffpy.org> | Desktop widget system docs |
| Ignis | <https://github.com/ignis-sh/ignis> | LGPL-2.1, GTK4 + Python, Rust rewrite in progress |
| Waybar | <https://github.com/Alexays/Waybar> | MIT, ~12.3k stars |
| Ironbar | <https://github.com/JakeStanger/ironbar> | Rust bar |
| ashell | <https://github.com/MalpenZibo/ashell> | Rust/GTK4 status bar |
| gtk4-layer-shell | <https://github.com/wmww/gtk4-layer-shell> | MIT, 1.3.0 |
| cage kiosk | <https://github.com/cage-kiosk/cage> | MIT, single-app Wayland kiosk |

## Hyprland shells and dashboards

| Project | URL | Licence / note |
| --- | --- | --- |
| Noctalia | <https://github.com/noctalia-dev/noctalia> | MIT, ~12.8k stars; v5 native C++/OpenGL ES, desktop widgets, Luau plugins |
| Noctalia docs | <https://docs.noctalia.dev> | Installation, config, desktop widgets, plugins |
| Noctalia scope | <https://github.com/noctalia-dev/noctalia/blob/main/SCOPE.md> | In/out of scope, desktop widgets |
| Caelestia shell | <https://github.com/caelestia-dots/shell> | GPL-3.0, ~13.8k stars |
| end-4 / dots-hyprland | <https://github.com/end-4/dots-hyprland> | ~16.9k stars |
| DMS / Dux Shell | <https://github.com/duxlabs-dev/dux-shell> | MIT, ~9.4k stars; Quickshell + Go |
| DMS docs | <https://duxlabs.dev/docs> | Install, IPC, plugins |
| Omarchy | <https://github.com/basecamp/omarchy> | MIT, ~48.8k stars; Hyprland distro with a Quickshell plugin shell |
| Omarchy plugins | <https://plugins.omarchy.org> | Third-party plugin marketplace and trust notice |
| nothingshell | <https://github.com/Tsunami43/nothingshell> | MIT, ~28 stars; Quickshell + Hyprland 0.57 Lua |
| Nisfere | <https://github.com/Nisfeight8/Nisfere> | MIT, ~61 stars; Quickshell + Python daemon |
| HyprPanel | <https://github.com/Jas-SinghFSU/HyprPanel> | Astal/GTK3, archived, ~2.2k stars |
| HyprPanel archive notice | <https://github.com/Jas-SinghFSU/HyprPanel/issues/1193> | Move to Wayle |
| Wayle | <https://github.com/wayle-rs/wayle> | Rust/GTK4, ~1.1k stars |
| Waylandar | <https://github.com/samjoshuadud/waylandar> | MIT, ~92 stars; Quickshell + Python calendar |
| HyprBoard (name collision) | <https://github.com/shashstormer/HyprBoard> | Archived Rust/Iced config manager, Hyprland 0.52 |
| Marble Shell | <https://github.com/Aylur/marble-shell> | Personal Quickshell shell, ~62 stars |

## Self-hosted dashboards

| Project | URL | Licence / note |
| --- | --- | --- |
| Glance | <https://github.com/glanceapp/glance> | AGPL-3.0, ~38.7k stars, Go/YAML |
| Homepage | <https://github.com/gethomepage/homepage> | GPL-3.0, ~34.2k stars, Next.js |
| Homarr | <https://github.com/homarr-labs/homarr> | Apache-2.0, ~5.6k stars, drag-and-drop grid |
| Dashy | <https://github.com/lissy93/dashy> | MIT, ~27.3k stars, 40+ themes |
| Heimdall | <https://github.com/linuxserver/Heimdall> | MIT, ~9.4k stars, app tiles |
| Flame | <https://github.com/pawelmalak/flame> | MIT, ~6.7k stars, React/Node |
| Home Assistant frontend (Lovelace) | <https://github.com/home-assistant/frontend> | Apache-2.0; card/sections model |

## New-tab extensions

| Project | URL | Licence / note |
| --- | --- | --- |
| Tabliss | <https://github.com/joelshepherd/tabliss> | GPL-3.0; last commit Jan 2024, AMO update 2022 |
| TablissNG | <https://github.com/BookCatKid/TablissNG> | GPL-3.0; active fork with free-move mode |
| Bonjourr | <https://github.com/victrme/Bonjourr> | GPL-3.0; drag + resize, 42 locales incl. `fa` |
| nightTab | <https://github.com/zombieFox/nightTab> | GPL-3.0; static vanilla JS, last commit 2024 |
| Renewed Tab | <https://gitlab.com/rubenwardy/renewedtab> | GPL-3.0; plugin widgets incl. todo/RSS |
| Humble New Tab | <https://github.com/ibillingsley/HumbleNewTabPage> | MIT; no build step |
| MYNT | <https://github.com/prem-k-r/MaterialYouNewTab> | GPL-3.0; RTL locales |
| Mue | <https://github.com/mue/mue> | BSD-3-Clause; marketplace |

## Data sources and APIs

| Source | URL | Notes |
| --- | --- | --- |
| Open-Meteo | <https://open-meteo.com/> | Free non-commercial tier; no key |
| Open-Meteo docs | <https://open-meteo.com/en/docs> | Forecast and geocoding parameters |
| Open-Meteo terms | <https://open-meteo.com/en/terms> | <10k/day, 5k/h, 600/min, CC-BY-4.0 |
| Nominatim | <https://nominatim.org/> | OSM geocoding, 1 req/s, identifying User-Agent |
| Radicale | <https://radicale.org/> | CalDAV server, useful for testing |
| vdirsyncer | <https://vdirsyncer.pimutils.org/> | Calendar file sync |
| khal | <https://khal.readthedocs.io/> | Installed on the target machine |
| Material You / matugen | <https://github.com/InioX/matugen> | Palette generation |
| Vazirmatn | <https://github.com/rastikerdar/vazirmatn> | OFL Persian UI font |

## Research artifacts in this repository

| File | Contents |
| --- | --- |
| [`research/widget-dashboards-survey.md`](../research/widget-dashboards-survey.md) | Deep survey of web dashboards and new-tab extensions, with file-tree verification and fetch-failure log |
| [`docs/RESEARCH.md`](RESEARCH.md) | Deep survey of the local environment, stack options, launchers, weather, Jalali, RTL, todos, config, and layout engines |

## Fetch notes and limitations

These are recorded so future research does not repeat dead ends or mistake missing data for absence.

- **GitHub REST API:** unauthenticated limit (60 requests/hour) was exhausted mid-research. Metadata
  was then taken from `ungh.cc`, `img.shields.io`, raw files, and rendered repository pages. Star
  counts can differ by a few hundred between sources.
- **Web search:** the configured `websearch` tool returned **HTTP 403** for every query. Discovery
  was done through GitHub search, raw files, package registries, and known URLs. No search-engine
  snippets were used as evidence.
- **Reddit:** JSON endpoints and old.reddit were blocked or returned bot challenges. This report does
  **not** claim a systematic Reddit/forum census. Community claims are limited to repository READMEs,
  issues, and source code.
- **GitLab:** `gitlab.com` returned 403, so Renewed Tab's source was not read; only its AMO listing
  and metadata were used.
- **crates.io:** rate-limited, so Rust crate versions (e.g. `ical`) are not asserted.
- **Dead/renamed repositories:** `Flame-HQ/flame`, `Tabliss/tabliss`, and `rubynho/renewed-tab` no
  longer resolve. Their canonical locations were found as `pawelmalak/flame`,
  `joelshepherd/tabliss`, and the GitLab Renewed Tab repository respectively.
- **Hyprland wiki:** several guessed paths 404 because the wiki uses lowercase, versioned paths. The
  real paths are linked above.
- **Screenshots:** the reference screenshot is the user's attachment, not a public URL, so it is not
  linked here.
- **Licences:** Quickshell is LGPL-3.0; the research machine also has a Quickshell fork
  (`dux-qt-runtime`, LGPL-3.0) behind DMS. Fabric is AGPL-3.0 (not GTK4); Noctalia and Waylandar are
  MIT; Caelestia is GPL-3.0.
- **Environment facts:** Hyprland 0.57.2-5 with a Lua config, DMS 2.2.1, Quickshell 0.3.2, Vazirmatn,
  khal, taskwarrior, and Obsidian were verified on the research machine. They are not universal
  assumptions for other users.
