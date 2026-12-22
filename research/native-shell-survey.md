# Native Wayland shell and widget survey

> Historical note: this research was written while the working name was `HyprBoard` / `hyprboard`.
> The project is now **Meez**, and identifiers in new code are `meez` / `org.meez.Board` (ADR-007).


Research date: **2026-12-22**. Star counts and last-push dates are snapshots taken that day, not live
values. This file keeps the evidence behind [01 - Native landscape](../docs/01-native-landscape.md)
and [03 - Hyprland projects](../docs/03-hyprland-projects.md); it is deliberately more mechanical than
the report.

## 1. Layer map

```
compositor  Hyprland 0.57.2 (BSD-3)
protocol    wlr-layer-shell-unstable-v1
bindings    gtk4-layer-shell · gtk-layer-shell (GTK3) · layer-shell-qt · Quickshell.WlrLayershell
toolkits    GTK4 · Qt6/QML · Rust (Relm4/iced/GTK4) · hyprtoolkit
frameworks  Quickshell · Astal (+AGS) · eww · Fabric · Ignis · Ironbar
shells      Noctalia · Caelestia · end-4 · DMS/Dux · Omarchy · Wayle · nwg-shell · HyprPanel (archived)
```

**Protocol status.** Layer shell is still `wlr-layer-shell-unstable-v1`, hosted in
`wlroots/wlr-protocols`. It is not in `wayland-protocols` staging and is not expected to be soon.
It is implemented by wlroots, Hyprland/Smithay, KWin, Mir, and COSMIC, but not GNOME/Mutter. A
Hyprland dashboard can rely on it; a cross-desktop product cannot.

`ext-workspace-v1` is staged and is the compositor-agnostic workspace protocol; Noctalia uses it with
native fallbacks. Hyprland also exposes its own IPC, which is deeper than the generic protocol.

## 2. Runtimes

| Project | Stack | Licence | Stars | Last push | Notes |
| --- | --- | --- | ---: | --- | --- |
| [Quickshell](https://github.com/quickshell-mirror/quickshell) | C++/Qt6/QML | LGPL-3.0 | ~3.3k | v0.3.2, 2026-10-08 | Layer shell, Hyprland IPC with `usingLua`, screencopy, MPRIS/UPower/PipeWire/tray/notifications, IPC server, live reload. Pre-1.0; ~971 open issues. |
| [AGS](https://github.com/Aylur/ags) + [Astal](https://github.com/Aylur/astal) | GJS/TypeScript + GTK3/GTK4 | GPL-3.0 / LGPL-2.1 | ~3.1k / ~1.0k | 2026-11-04 / 2026-11-28 | AGS is now a scaffolding CLI; Astal is the service library. GTK CSS is the draw; GJS memory and no built-in hot reload are the costs. |
| [eww](https://github.com/elkowar/eww) | Rust + GTK3 | MIT | ~12.8k | release 2024-04-21 | `yuck` + `defpoll`; bars and popups, no grid, no drag. Wayland build needs `gtk-layer-shell`. |
| [Fabric](https://github.com/Fabric-Development/fabric) | Python + GTK3 | AGPL-3.0 | ~1.4k | 2026-12-15 | Signal-based desktop widgets; pre-alpha versioning; free placement but no dashboard surface. |
| [Ignis](https://github.com/ignis-sh/ignis) | Python + GTK4 | LGPL-2.1 | ~0.7k | 2026-12-07 | Layer shell on wlroots/Smithay/KWin; mid-rewrite in Rust. |
| Waybar / Ironbar / ashell | C++/Rust + GTK | MIT / GPL | 12.3k / 1.5k / 1.2k | active | Bars. Modules and popups, not a dashboard canvas. |

## 3. Full shells

| Project | Stack | Licence | Stars | Dashboard / widget model |
| --- | --- | --- | ---: | --- |
| [Noctalia](https://github.com/noctalia-dev/noctalia) v5.8.0 | C++/OpenGL ES, no Qt/GTK | MIT | ~12.8k | Desktop widgets as tightly sized Bottom-layer surfaces: `cx/cy`, `box_width/height`, rotation, flip, grid snap, edit mode (drag, resize, lasso, Ctrl multi-select). Luau plugins with `plugin.toml`, official/community sources. **v5 is a separate package from the Quickshell-based v4 line; v4 settings are not migrated.** |
| [Caelestia](https://github.com/caelestia-dots/shell) v2.6.0 | Quickshell QML | GPL-3.0 | ~13.8k | Fixed dashboard page, launcher, notifications, lock, dynamic schemes. Hyprland-only. |
| [end-4](https://github.com/end-4/dots-hyprland) | Quickshell QML | GPL-3.0 | ~16.9k | Sidebars plus background widgets. Tree has clock, weather, calendar, todo, notes, and search, but the layout is authored. |
| [DMS / Dux](https://github.com/duxlabs-dev/dux-shell) v2.2.1 | Quickshell QML + Go | MIT | ~9.4k | Fixed dashboard, Spotlight launcher, plugin registry with `plugins.lock.json` pinning commits. Multi-compositor. Renamed from DankMaterialShell to Dux. |
| [Omarchy](https://github.com/basecamp/omarchy) v4.6.1 | Quickshell, one process | MIT | ~48.8k | Bar, panels, overlays, menu, lock, Polkit, services are all plugins. `manifest.json` (`schemaVersion`, `kinds`, `entryPoints`, capabilities), user plugins in `~/.config/omarchy/plugins/<id>/`, CLI validation, QML facades, marketplace. Plugins run unsandboxed. |
| [nothingshell](https://github.com/Tsunami43/nothingshell) | Quickshell | MIT | ~28 | Vertical bar, hover dashboard, launcher, overview, lock, greeter. Dashboard is a fixed 720 px, three-tab panel. |
| [Waylandar](https://github.com/samjoshuadud/waylandar) | Quickshell + Python | MIT | ~92 | Calendar widget plus month dashboard; Google/Nextcloud/iCloud/ICS/local providers; read-only. |
| [Wayle](https://github.com/wayle-rs/wayle) | Rust + GTK4 | MIT | ~1.1k | Successor to HyprPanel. Bar, OSD, notifications, device controls; no dashboard grid yet. |
| [HyprPanel](https://github.com/Jas-SinghFSU/HyprPanel) | TypeScript + AGS v2/Astal | MIT | ~2.2k | Archived 2026-04-23. Its README names configurability, installation, dependency, and GJS pain as reasons for the Wayle rewrite. |

## 4. Launchers and search

| Project | Stack | Notes |
| --- | --- | --- |
| [rofi](https://github.com/davatorium/rofi) 2.1.2 | C, native Wayland since 2.0 | `-dmenu` is a universal integration point. |
| [walker](https://github.com/abenz1267/walker) | Rust + GTK4 | Provider architecture via Elephant (apps, calc, files, commands, websearch, clipboard, todo, bookmarks, packages). Good model for a search-provider interface. |
| [hyprlauncher](https://github.com/hyprwm/hyprlauncher) | C++ | Official Hypr launcher; daemon plus providers, fuzzy matching, frequency cache, "manual entry providing". Embeddable. |
| [anyrun](https://github.com/Kirottu/anyrun) | Rust + GTK4 | Wayland-native runner with plugin `.so`s over JSON. |

Every serious shell ships a launcher. HyprBoard should expose a **search provider interface**, not
build a new indexer.

## 5. Patterns worth copying

1. **Noctalia edit mode** - one widget, one surface; explicit edit mode; drag, resize, rotate, lasso,
   Ctrl multi-select; IPC verb to toggle editing. This is the only shipped, coherent "widgets on a
   Wayland desktop" UX in the survey.
2. **Omarchy plugin contract** - manifest with schema/version/kinds/entry points, a scoped facade
   instead of host internals, one enabled-state file, CLI verbs, and a validation/security baseline.
3. **Windows/macOS size semantics** - mandatory small/medium/large (plus span), right-click to
   configure, a desktop-level "Edit Widgets" mode, and dim/monochrome when unfocused.

## 6. Risks confirmed by the survey

| Risk | Evidence | Mitigation |
| --- | --- | --- |
| Hyprland syntax churn | Lua optional in 0.55, mandatory in 0.57; dispatchers differ | One dispatch adapter, branch on `Hyprland.usingLua`, `hyprctl` fallback |
| Plugin ABI churn | hyprexpo dropped from `hyprwm/hyprland-plugins`; Hyprspace pins 0.57.0 | No C++ plugins; IPC + layer shell only |
| Quickshell pre-1.0 | 0.x releases, migration guides, many open issues | Pin 0.3.2; narrow host API; wrap services |
| Shell rewrites | Noctalia v4 -> v5 changed renderer entirely; HyprPanel archived; AGS v2 -> v3 orphaned configs | Own the runtime; do not depend on another shell's internals |
| Layer shell not upstream | Absent from `wayland-protocols` staging on 2026-12-22 | Target wlroots/Smithay/KWin; document GNOME exclusion |
| Unsandboxed plugins | Omarchy marketplace states plugins run unsandboxed | Scoped API, source path, explicit warning, validation |

## 7. Provenance and failures

- GitHub REST API hit its unauthenticated limit (60/h) after roughly a dozen calls. Metadata came
  from `ungh.cc`, GitHub HTML, raw files, and repository clones.
- The `websearch` tool returned HTTP 403 for every query; DuckDuckGo HTML served a bot challenge.
  Discovery used the GitHub search API instead.
- `kde.org` returned 403 without a browser user agent; `develop.kde.org` worked.
- Renames confirmed: `noctalia-dev/noctalia-shell` -> `noctalia-dev/noctalia`,
  `AvengeMedia/DankMaterialShell` -> `duxlabs-dev/dux-shell`,
  `Jas-SinghFSU/Wayle` -> `wayle-rs/wayle`, `linkfrg/ignis` -> `ignis-sh/ignis`.
- Unverified: fuzzel star count (Codeberg, no GitHub mirror), vicinae repository path, licences for
  nwg-panel, Ax-Shell, colorshell, and epik-shell.
- Star counts are not usage. A 28-star shell can be better engineered than a 13k-star one.

## 8. Verdict

No existing project combines a toggled layer-shell dashboard, a user-managed widget grid, a widget
gallery with per-widget settings, Hyprland actions, and Persian/RTL. Noctalia has the best widget
placement but not a dashboard; Omarchy has the best plugin governance but not a dashboard grid; DMS
has the best fixed dashboard and is already installed. Build the dashboard, copy these patterns, and
keep the runtime independent.
