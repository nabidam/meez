# Web dashboards and new-tab pages

> **Status:** survey evidence from the first revision (2026-12-22). Still valid as a design reference
> for widget models. The runtime conclusion is unchanged: this app is native, not a web page.
> Current direction: [08 - Decisions](08-decisions.md).

Web dashboards are the strongest evidence for what the widget model should feel like, and the
weakest possible runtime for a Wayland dashboard. This section separates three different things
that are often conflated:

1. **Self-hosted dashboard servers** - Glance, Homepage, Homarr, Dashy, Heimdall, Flame.
2. **Browser new-tab extensions** - Tabliss/TablissNG, Bonjourr, nightTab, Renewed Tab, and peers.
3. **Desktop web wrappers** - Electron/Tauri/WebKitGTK dashboards that pretend to be desktop apps.

Only the first two matter as design references. The third is an anti-pattern here.

A fuller, per-project survey with file-tree verification and fetch-failure notes is kept in
[`research/widget-dashboards-survey.md`](../research/widget-dashboards-survey.md). All figures below
are from 2026-12-22.

## 1. Self-hosted dashboard servers

| Project | Stars | License | Stack | Config | Widget model | Layout |
| --- | ---: | --- | --- | --- | --- | --- |
| [Glance](https://github.com/glanceapp/glance) | 38.7k | AGPL-3.0 | Go, single binary | YAML | **30** typed widgets (`widget-*.go`): feeds, calendar, markets, bookmarks, Docker, server stats, weather, search, todo, ... | YAML pages -> columns; no drag |
| [Homepage](https://github.com/gethomepage/homepage) | 34.2k | GPL-3.0 | Next.js/React | YAML + Docker labels | **~160** service widgets plus info widgets; documented authoring SDK | groups -> cards; no drag |
| [Homarr](https://github.com/homarr-labs/homarr) | 5.6k | Apache-2.0 | TypeScript, Next.js, tRPC, Redis | UI + database | 80+ integrations, icon picker, auth | **drag-and-drop grid** |
| [Dashy](https://github.com/lissy93/dashy) | 27.3k | MIT | Vue/Node | YAML + UI editor | ~95 documented widgets, 40+ themes | sections; UI editor, no drag-resize |
| [Heimdall](https://github.com/linuxserver/Heimdall) | 9.4k | MIT | PHP/Laravel | UI | app tiles only | tile grid |
| [Flame](https://github.com/pawelmalak/flame) | 6.7k | MIT | React/Node | UI + SQLite | apps, bookmarks, weather, search, Docker labels | GUI editors, pin-to-home |
| [Home Assistant Lovelace](https://github.com/home-assistant/frontend) | 5.9k (frontend) | Apache-2.0 | Lit web components | YAML/UI | cards as the widget unit; HACS ecosystem | **sections: drag + resize + per-user** |

### What they get right

- **Widgets are first-class.** Each has a type, a config object, and a renderer. Glance's 30 widgets
  are essentially the feature backlog for any dashboard: calendar, markets, feeds, bookmarks, Docker
  containers, server stats, weather, search, videos, repository activity, todo.
- **Layout is persistent and declarative.** Glance and Homepage use YAML columns; Homarr offers
  visual drag-and-drop. Users expect to rearrange without hand-editing config forever.
- **Search is a launcher.** Homepage and Glance both put a search field at the top that can search
  services, bookmarks, and the web. Glance supports bang-style shortcuts.
- **Theming is a product feature.** Dashy ships 40+ themes; Glance uses HSL triplets; nightTab-style
  theme presets as data are easy to share.
- **The plugin contracts are documentable.** Glance's extension protocol is four HTTP headers; Homepage's
  widget authoring docs pair a client component with a server-side proxy for secrets; Tabliss's widget
  type is about 40 lines of TypeScript. That is the level of clarity HyprBoard needs.
- **Home Assistant's Lovelace is the mature model.** A card is a widget *instance* (`type` + config),
  `custom:` loads third-party cards, themes are variables every card consumes, and the sections view
  does drag + resize. Copy the model, not the runtime.

### Why they cannot be the answer

- **They are servers.** Glance/Homepage/Homarr/Dashy require a running HTTP service, usually Docker.
  A desktop dashboard that needs Docker to show a clock is absurd.
- **They are browser pages.** Even locally hosted, they run in a browser tab with browser input,
  fonts, scrolling, and sandboxing. They cannot integrate with Hyprland, cannot blur with it, and
  cannot receive a keybind without a browser extension or wrapper.
- **They cannot act on the desktop.** Launching a local app, focusing a Hyprland window, switching
  workspaces, locking the session, or reading MPRIS requires native APIs. A web dashboard would need
  a local agent and a WebSocket bridge for all of it.
- **Resource cost is wrong.** A Next.js/Redis stack is hundreds of MB before widgets. The dashboard
  should cost less than the apps it launches.
- **Auth and multi-user are irrelevant.** This project is a personal surface on a personal machine.
- **Layout depth is still limited.** Only Homarr and Lovelace do true drag grids. None of these
  targets a single-user desktop with per-breakpoint layouts.

### What to borrow

- Glance's widget taxonomy and its one-block-per-widget clarity.
- Homepage's widget authoring split: component + data proxy + metadata + translations.
- Homarr's drag-and-drop editing and icon picker.
- Homepage's and Glance's search behaviour, including a calculator and bangs.
- Dashy's status-check model (useful later for a "services" widget).
- Lovelace's instance/config split and token-only theming.
- The idea of a **widget gallery** with previews, not a settings list of toggles.

## 2. Browser new-tab pages

These are the closest visual match to the reference screenshot. They are also the clearest proof
that the *look* is not the hard part.

| Extension | Stars | License | Widgets | Layout | Status |
| --- | ---: | --- | --- | --- | --- |
| [Tabliss](https://github.com/joelshepherd/tabliss) | 2.8k | GPL-3.0 | 14 plugins: clock, weather, quotes, links, notes, todo, ... | fixed zones | Last commit Jan 2024; AMO update 2022. Effectively dead. |
| [TablissNG](https://github.com/BookCatKid/TablissNG) | 489 | GPL-3.0 | Tabliss 14 + bookmarks, custom HTML, binary clock, ... | **free-move drag mode** | Active fork (v1.8.1, 2026) |
| [Bonjourr](https://github.com/victrme/Bonjourr) | 2.2k | GPL-3.0 | clock/date, greeting, weather, quick links + folders, search, notes, background video | **drag to move + resize widgets** | Active; 42 locales incl. `fa`, `ar`, `he` |
| [nightTab](https://github.com/zombieFox/nightTab) | 2.1k | GPL-3.0 | bookmark grid, clock, date, greeting, search, notes, themes | grid columns + bookmark drag | Last commit 2024; AMO 2021. Stable/unmaintained. |
| [Renewed Tab](https://gitlab.com/rubenwardy/renewedtab) | - (GitLab) | GPL-3.0 | weather, news, RSS, **todo**, bookmarks, quotes, search | grid + move mode | Active (v1.27.2, 2026) |
| [Humble New Tab](https://github.com/ibillingsley/HumbleNewTabPage) | 784 | **MIT** | bookmarks, most visited, weather | drag folders -> columns | Maintained; 43 files, no build |
| [MYNT](https://github.com/prem-k-r/MaterialYouNewTab) | 799 | GPL-3.0 | clock, search, shortcuts, weather, quotes | fixed cards | Active; 33 locales incl. RTL |
| [Mue](https://github.com/mue/mue) | 777 | **BSD-3** | weather, notes, bookmarks + **marketplace** | customisable | Active-ish |

### What they get right

- **The visual grammar.** A large clock, a greeting, a search field, a grid of app tiles, and two or
  three information cards (weather, todo, calendar). This is exactly the reference design.
- **Zero-friction customization.** Toggle a widget, pick a background, choose a layout, done. No
  config file, no restart.
- **Drag and resize are achievable.** Bonjourr and TablissNG prove that free widget movement inside a
  new-tab page is not exotic; users expect it.
- **Local-first.** Settings live in browser storage or a sync backend. No mandatory account.
- **RTL is solved in places.** Bonjourr ships `fa`, `ar`, `he`; MYNT ships `ar_SA`, `fa`, `ur`.
  nightTab and Glance ship no RTL locales. This is a real differentiator for a Persian-first design.

### Why they cannot be the answer

- **Browser-only by construction.** Extensions run in the browser's sandbox. They cannot open a
  layer-shell surface, cannot see Hyprland windows, cannot launch a `.desktop` app without a protocol
  handler, and cannot read MPRIS or UPower.
- **Storage is browser storage.** Todos and notes would be trapped in a browser profile, not
  available to the rest of the desktop.
- **The sync quota is a hard ceiling.** Tabliss documents a 100 KB total budget across all plugins in
  `browser.storage.sync`. Any calendar cache or background image must move to local storage or
  IndexedDB. A desktop overlay has no such limit, so porting these designs means *removing* the
  storage split, not adding one.
- **Permission and API churn.** New-tab extensions live at the mercy of browser extension policies;
  Tabliss's 2022 store update despite a 2024 repo commit is a warning.
- **No system data.** Weather works because it is an HTTP call. Battery, volume, media, workspaces,
  and window focus do not.

### What to borrow

- The **default board composition**: clock + weather header, search, shortcuts, todo, calendar.
- The **customization UX**: a gallery, live preview, drag to place, per-widget settings, no restart.
- The **visual restraint**: translucent cards, one accent, generous spacing, large type hierarchy.
- The **empty states**: a new board should look good before the user adds anything.
- The **widget instance type** from Tabliss: key, name, component, optional settings component,
  `data` vs `cache` split. HyprBoard's manifest is a superset of this.
- The **search provider record**: `{ id, name, urlTemplate with %s, bang }`.

## 3. Desktop web wrappers (rejected)

A common shortcut is to wrap a web dashboard in Electron, Tauri, or a WebKitGTK window with
`gtk4-layer-shell`, then call it a native dashboard.

The hard constraint: **no mainstream browser implements `wlr-layer-shell`.** Chromium and Firefox map
to `xdg-toplevel` windows. There is no off-the-shelf browser dashboard that can be an overlay. The
real routes are:

| Route | What it gives | Cost |
| --- | --- | --- |
| `cage` kiosk on a second VT/output | Works today, zero code | Loses click-through and z-order; not a dashboard overlay |
| GTK4 + WebKitGTK + `gtk4-layer-shell` | True background layer, transparency, input-region control | ~150 lines of host glue, WebKit scaling/blur issues |
| Normal browser window + Hyprland rules | Pragmatic, no new stack | `layerrule` only applies to layer-shell clients; cannot go behind windows without a plugin |
| Render PNG -> `hyprpaper`/`swaybg` | Bulletproof, read-only | No interaction |

Even the best of these is still a browser engine. Why reject it:

- **Memory.** Electron is 150-300 MB baseline; WebKitGTK is smaller but still a full engine. A
  dashboard must be lighter than the apps it launches.
- **Layer-shell and input regions.** Transparent, click-through, keyboard-grabbing surfaces are
  fragile through a webview. Hyprland blur and layer rules apply to the surface, not the page.
- **Fractional scaling.** WebKitGTK + layer-shell has known fractional-scale and blur artifacts;
  Qt/QML handles Wayland scaling natively.
- **No native services.** Every integration becomes a bridge: MPRIS, UPower, PipeWire, tray,
  notifications, Hyprland IPC. The bridge is the actual work, and it is easier in QML.
- **Theming mismatch.** The dashboard would not share fonts, icons, or colour tokens with the rest of
  the desktop unless the web app reimplements them.

The web stack is the right choice for a dashboard that is *served*. It is the wrong choice for a
dashboard that *is part of the compositor's desktop*.

## 4. What the web landscape proves

1. **The widget set is known.** Clock, weather, search, shortcuts, todo, notes, calendar, media,
   feeds, stats. There is no research risk in the feature list.
2. **The interaction model is known.** Grid, drag, resize, gallery, settings, profiles. Homarr,
   Bonjourr, and Lovelace have already validated it.
3. **The visual language is known.** The reference screenshot is achievable with cards, a 12-column
   grid, one accent colour, and a good type scale.
4. **The missing piece is native integration.** That is precisely what Quickshell provides and what a
   browser cannot.
5. **Across the projects surveyed, nobody combines snap-to-grid resize with per-breakpoint desktop
   layouts.** The closest are Lovelace (per-device dashboards) and Bonjourr (drag + resize, no desktop
   integration). That intersection is genuinely unoccupied.

## 5. Implication for HyprBoard

Do not embed a web dashboard. Reimplement the *model* natively:

- a declarative board file (JSON) with typed widget instances;
- a canvas with drag/resize/snap and per-breakpoint layouts;
- a gallery fed by widget manifests;
- schema-generated settings, with an optional custom settings page per widget;
- a search field backed by `DesktopEntries` and a calculator, not a web search redirect;
- cards rendered in QML with the desktop's fonts and palette.

The web projects are the specification, not the dependency.
