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

## Dashboard apps, ambient boards, and prior art (second revision)

| Project | URL | Note |
| --- | --- | --- |
| hyprwidgets | <https://github.com/elyesghazel/hyprwidgets> | MIT, 0 stars, 21 commits; GTK4 `Layer::Bottom` widgets on empty workspaces |
| niri-dash | <https://github.com/barafael/niri-dash> | MIT OR Apache-2.0, 1 star, 225 commits; Slint overlay dashboard, niri + Plasma 6 |
| niri-dash show/hide model | <https://github.com/barafael/niri-dash/blob/main/book/src/explanation/show-and-hide.md> | Surface exists only while shown; data sources idle when hidden |
| Nisfere | <https://github.com/Nisfeight8/Nisfere> | MIT, 61 stars; Hyprland shell with draggable wallpaper widgets and 0..1 placement |
| DING / Adw Desktop Icons NG | <https://extensions.gnome.org/extension/5263/desktop-icons-ng/> | GPL-3.0; desktop widget layer, grid or free, WebKit widgets, runs standalone on Hyprland |
| omarchy-screensafe | <https://github.com/jeremydixon22/omarchy-screensafe> | MIT, 7 stars; Qt/QML ambient renderer, 18 packs, idle-following, frame safety |
| KDE Plasma Dashboard | <https://invent.kde.org/plasma/plasma-desktop> | GPL-2.0+; `index.docbook` on "Dashboard brings those widgets in front of you" |
| Apple StandBy | <https://www.apple.com/newsroom/2023/06/ios-17-makes-iphone-more-personal-and-intuitive/> | Docked ambient mode; commercial reference for the job, not the code |
| DAKboard | <https://dakboard.com/site> | Commercial ambient display; drag/drop/resizable blocks; pricing page 404, no prices quoted |
| Skylight Calendar | <https://www.skylightframe.com/calendar/> | Commercial ambient appliance; fixed layouts; 1M+ families |
| waylandar | <https://github.com/samjoshuadud/waylandar> | Quickshell + Python; `WlrLayer.Bottom` widget and `Overlay` dashboard |
| omarchy-dashboard | <https://github.com/fatjyc/omarchy-dashboard> | Quickshell + Rust; appears on empty Hyprland workspaces |
| infomarchy | <https://github.com/nixfred/infomarchy> | MIT, 151 stars; Omarchy plugin, wallpaper-as-desk |
| MagicMirror² | <https://github.com/MagicMirrorOrg/MagicMirror> | MIT, 24.3k stars; dedicated-screen ambient display |
| Anthias | <https://github.com/Screenly/Anthias> | Digital signage, 3.8k stars |
| Xibo CMS | <https://github.com/xibosignage/xibo-cms> | Digital signage, 527 stars |
| Omarchy idle/screensaver manual | <https://omarchy.org/manual/toggles-idle-screensaver> | ASCII screensaver, idle timing |
| Omarchy issue 6234 | <https://github.com/basecamp/omarchy/issues/6234> | Screensaver killed ~2 s after launch by the lock command |
| Omarchy issue 7507 | <https://github.com/omacom/omarchy/issues/7507> | No opt-out of lock-time blanking |
| Omarchy issue 10407 | <https://github.com/omacom/omarchy/issues/10407> | Inhibit portal routes to a backend that cannot work; screensaver interrupts video |
| Omarchy issue 15897 | <https://github.com/omacom/omarchy/issues/15897> | Lock/blank state machine bugs |
| Screensaver vs lock ADR | <https://alpymist.org/docs/adr/0009-screensaver-and-idle> | "The screensaver is a picture, and the lock is somewhere else" |
| Noctalia v5 announcement | <https://noctalia.dev/blog/noctalia-v5> | C++/OpenGL ES rewrite; v5 is a fresh install, not an upgrade |
| DMS v1.5 release | <https://duxlabs.dev/blog/v1-5-release> | 230+ plugins, contributor count |

## Hyprland 0.57 mechanics (second revision)

| Source | URL | Used for |
| --- | --- | --- |
| Window rules | <https://wiki.hypr.land/configuring/core/rules/window-rules/> | `workspace`, `fullscreen`, `no_initial_focus`, `suppress_event`, `idle_inhibit` |
| Workspace rules | <https://wiki.hypr.land/configuring/core/rules/workspace-rules/> | `persistent`, gaps, borders |
| Dispatchers | <https://wiki.hypr.land/configuring/core/dispatchers/> | `exec_cmd`, `focus`, `toggle_special`, `force_idle`, `dpms` |
| Autostart | <https://wiki.hypr.land/configuring/core/autostart/> | `exec-once` vs `hl.on("hyprland.start")` |
| `hyprctl` | <https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/> | `clients -j`, `workspaces -j`, `dispatch` |
| Hyprland 0.57.2 source | local extraction of the packaged tarball | `Monitor.cpp`, `Window.cpp`, `Resolver.cpp`, `FullscreenHandler.cpp`, `IdleNotify.cpp` |
| Lua API stubs | `/usr/share/hypr/stubs/hl.meta.lua` | Authoritative call shapes for the installed version |

## Qt, KDE frameworks, and stack evidence

| Source | URL | Used for |
| --- | --- | --- |
| Qt 6 QML | <https://doc.qt.io/qt-6/qmlapplications.html> | QML, animation, `LayoutMirroring` |
| `QCalendar` | <https://doc.qt.io/qt-6/qcalendar.html> | `System::Jalali` |
| `QLocale` | <https://doc.qt.io/qt-6/qlocale.html> | Persian digits, month names |
| `QTextLayout` | <https://doc.qt.io/qt-6/qtextlayout.html> | Shaping and bidi |
| `QTextDocument::setMarkdown` | <https://doc.qt.io/qt-6/qtextdocument.html> | Notes preview |
| Qt Quick `GridView` | <https://doc.qt.io/qt-6/qml-qtquick-gridview.html> | Why it is the wrong grid |
| Qt Quick accessibility | <https://doc.qt.io/qt-6/qml-qtquick-accessible.html> | Opt-in `Accessible` properties |
| KIdleTime | <https://api.kde.org/frameworks/kidletime/html/> | Idle on Wayland and X11 |
| KCalendarCore | <https://api.kde.org/frameworks/kcalendarcore/html/> | `.ics` parsing |
| KDBusService | <https://api.kde.org/frameworks/kcoreaddons/html/classKDBusService.html> | Single instance and D-Bus activation |
| ext-idle-notify-v1 | <https://wayland.app/protocols/ext-idle-notify-v1> | Idle notification protocol |
| xdg-desktop-portal GlobalShortcuts | <https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html> | Why it is deferred |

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
| Vazirmatn latest release | <https://github.com/rastikerdar/vazirmatn/releases/latest> | v33.003; `vazirmatn-v33.003.zip` |

### Bundled assets

Meez embeds Vazirmatn Regular and Bold in the binary under `qrc:/fonts` and installs the licence as
`share/licenses/meez/Vazirmatn-OFL-1.1`. The provenance is the official v33.003 release archive
(downloaded 2026-12-24): `https://github.com/rastikerdar/vazirmatn/releases/download/v33.003/vazirmatn-v33.003.zip`,
SHA256 `0a9afd41967e6f57096a56a181a23f81a2b999b62f1f2a4e4b26736580854fdb`.

| File in `packaging/fonts/` | SHA256 | Licence |
| --- | --- | --- |
| `Vazirmatn-Regular.ttf` | `b69fd4c680b8f3f225feabcc655a2c585d97627b8f5f5c0f9985e894069f3a56` | SIL OFL 1.1 |
| `Vazirmatn-Bold.ttf` | `f635fdbea28f265de395ba83b4b1570dcf2f58d13c65469e61903b1c2d2ae723` | SIL OFL 1.1 |
| `Vazirmatn-OFL-1.1` | `17e355067c8284f47743a1ee3b1ef7ff684ff0601eda357f9353b10b3016ab31` | SIL OFL 1.1 |

The extracted TTFs are byte-identical to the copies at
`/usr/share/fonts/vazirmatn/Vazirmatn-{Regular,Bold}.ttf` on the reference machine, which is the
independent check that the archive above is the genuine upstream build. The font files are
unmodified; `packaging/fonts/Vazirmatn-OFL-1.1` is the release archive's `OFL.txt` verbatim.

## Research artifacts in this repository

| File | Contents |
| --- | --- |
| [`research/widget-dashboards-survey.md`](../research/widget-dashboards-survey.md) | Deep survey of web dashboards and new-tab extensions, with file-tree verification and fetch-failure log |
| [`research/native-shell-survey.md`](../research/native-shell-survey.md) | Runtimes, shells, launchers and plugin models |
| [`research/dashboard-prior-art.md`](../research/dashboard-prior-art.md) | Cloned repos, surface types, licence notes for the closest dashboards |
| [`research/dashboard-landscape.md`](../research/dashboard-landscape.md) | Full landscape: 15-row master table, five closest products, gap analysis, UX patterns, dead projects |
| [`research/hyprland-integration.md`](../research/hyprland-integration.md) | Hyprland 0.57.2 workspace, window-rule, launch and idle mechanics with source citations |
| [`research/stack-survey.md`](../research/stack-survey.md) | Qt/GTK/Slint/web comparison, measured memory, grid and idle APIs |
| [`research/product-and-demand.md`](../research/product-and-demand.md) | Demand signals, positioning, licensing, naming, kill criteria |
| [`research/expert-a.md`](../research/expert-a.md) | External review A, GO WITH CHANGES, 2026-12-22 |
| [`research/expert-b.md`](../research/expert-b.md) | External review B, RECONSIDER, 2026-12-22 |

## Naming checks (post-review, 2026-12-22)

| Source | URL | Finding |
| --- | --- | --- |
| meez recipe software | <https://getmeez.com> | Active culinary recipe-management and food-costing software company; owns the "meez" name in software search |
| meez terms | <https://www.getmeez.com/terms-of-use> | Returned 403 to the fetcher; existence and product class confirmed from search results, not the terms text |
| mise | <https://mise.jdx.dev/> | Developer tool, explicitly pronounced "meez"; same audience as this project |
| mise about | <https://mise.jdx.dev/about.html> | States the pronunciation directly |

No trademark register search was performed. The fetcher could not read `getmeez.com/terms-of-use`
(403), so no claim is made about its trademark scope.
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

### Second revision (2026-12-22)

- **No live Hyprland session** existed in the research shell (`HYPRLAND_INSTANCE_SIGNATURE` unset).
  All compositor behaviour is read from the packaged 0.57.2 source and the autogenerated Lua stubs,
  not observed. The three probes that need a live session are listed in
  [`research/hyprland-integration.md`](../research/hyprland-integration.md) §8.
- **GitHub search API** was rate-limited (403) after a few queries. Repository metadata came from
  `ungh.cc`; counts below 10 stars are exact, larger counts are snapshots.
- **Reddit** thread bodies were mostly unreachable. Quotes attributed to Reddit are search-result
  excerpts, not full reads, and are labelled as such in
  [`research/product-and-demand.md`](../research/product-and-demand.md).
- **Cloned repositories** for source-level claims: hyprwidgets, niri-dash, waylandar,
  omarchy-dashboard. Surface types in
  [`research/dashboard-prior-art.md`](../research/dashboard-prior-art.md) come from those trees.
- **Qt claims were measured, not assumed:** `QCalendar::System::Jalali`, `QLocale(fa_IR)` digits,
  `QTextLayout` shaping, Markdown table rendering, and offscreen memory floors were all exercised on
  the research machine with Qt 6.12.1.
- **Flatpak runtime check:** `flatpak remote-ls` showed `org.kde.Platform` at 6.11, not 6.12.
- **Corrections to earlier notes:** `Jas-SinghFSU/HyprPanel` last pushed 2026-04-23 (stale, not
  archived mid-2026); DMS star count is ~9.4k, higher than the first revision's 7k. Both are reflected
  in [04 - Comparison](04-comparison.md).
- **Landscape pass:** `gitlab.gnome.org` returned 403, so DING came from its
  extensions.gnome.org release notes; KDE documentation came from `invent.kde.org` raw docbook
  because the user wiki 404s; `xibo-player` is not public; Hearth was dropped after a 403.
  `websearch` returned 403 for every query again. Nothing was guessed to fill a gap.
