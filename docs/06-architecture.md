# Architecture and implementation plan

This is the plan if the recommendation is **build** (it is). It assumes:

- Hyprland 0.57+ as the primary target, with a compatibility path for 0.55/0.56.
- Quickshell **0.3.2** as the shell runtime (the version installed on the research machine).
- Qt 6.8+ / QML for all UI. No WebView, no Electron, no GTK.
- Linux only, Wayland only. X11 is explicitly out of scope.
- **Coexistence:** DMS/Dux Shell 2.2.1 is already installed and owns the notification daemon,
  Polkit agent, and idle daemon. HyprBoard is a dashboard, not a second shell, and must not claim
  those bus names.

## 1. Stack decision

| Layer | Choice | Why |
| --- | --- | --- |
| Shell runtime | [Quickshell](https://quickshell.org) 0.3.2 (LGPL-3) | Purpose-built for Wayland shells: layer-shell panels, per-screen windows, Hyprland IPC, MPRIS, UPower, PipeWire, tray, notifications, desktop entries, IPC server, file watchers, color quantizer. One process, no browser engine. |
| UI | QML (Qt 6.8+) | Declarative, GPU-accelerated, strong animation primitives (`Behavior`, `SpringAnimation`, `Spatial` easing), native Wayland scaling, RTL support via `LayoutMirroring`. |
| Language | QML + JavaScript | Widgets are QML components; services are small JS modules. A compiled helper is only added if profiling proves it necessary. |
| Storage | JSON for config/layout, SQLite for user data | Config must be hand-editable and diffable. Todos/notes/event cache go to SQLite for queries and crash safety. |
| Calendar | Local `.ics` + optional CalDAV via `vdirsyncer`; Jalali conversion | Avoid OAuth and provider-specific backends in v1. `vdirsyncer` already solves sync; HyprBoard only reads files. `khal` is already installed on the target machine. |
| Weather | Open-Meteo + Nominatim geocoding | No API key, no tracking, global coverage. Cache last good response. Open-Meteo's free tier is non-commercial (<10k/day); Nominatim requires an identifying User-Agent and <=1 req/s. |
| Packaging | AUR (`hyprboard-git`), Nix flake, `install.sh` for Arch | Matches how Quickshell-based shells are distributed. |

### Rejected stacks

| Option | Why not |
| --- | --- |
| Electron / Tauri / WebKitGTK + layer-shell | 150-400 MB RSS, fragile transparency and input regions on Wayland, no native blur, and `gtk4-layer-shell` + WebKit has known fractional-scaling issues. A dashboard must be lighter than the apps it launches. |
| GTK4 + `gtk4-layer-shell` (Rust/Python) | Viable and native, but drag/resize, spring animation, and a widget grid are all hand-built. QML gives those for free and has a larger shell ecosystem. |
| eww | Excellent for a bar; poor fit for a stateful dashboard with a widget registry, per-widget settings, and freeform drag/resize. Yuck is not a plugin format. |
| AGS / Astal (GJS/TypeScript, GTK3/GTK4) | Strong ecosystem, but GTK3 is legacy, animations are weaker, and AGS is oriented at bars/popups rather than a canvas. QML is the current centre of gravity for new Hyprland shells. |
| Fork nothingshell / Caelestia / end-4 | Fastest demo, slowest product. Those are opinionated full shells (bar, lock, greeter, notifications). Extracting a generic grid means carrying the shell and fighting upstream. Borrow patterns, not the repo. |

## 2. Process model

One `qs -c hyprboard` process. Per monitor, one `PanelWindow`. No daemon in v1.

Because DMS is already running, HyprBoard must be additive:

- It does **not** register `org.freedesktop.Notifications`, a Polkit agent, or an idle daemon.
  Quickshell's service singletons are only read when the dashboard is open (MPRIS, UPower, PipeWire).
- It uses a unique layer namespace (`hyprboard`) so DMS's `^dms:.*` layer rules do not conflict.
- It does not reserve an exclusive zone.
- Closing the board releases keyboard focus; a hidden board has no input surface.

```
Hyprland
  └─ qs -c hyprboard
       ├─ PanelWindow (screen 1) ── Board ── Widget instances
       ├─ PanelWindow (screen 2) ── Board ── Widget instances
       ├─ Services (singletons): Config, Theme, Weather, Calendar, Todos, Notes, Launcher, Hypr
       └─ IpcHandler (target: "hyprboard")
```

- The dashboard is hidden by default: `visible: false` on the panel, not an off-screen window.
- Opening sets `visible: true` and gives the panel on the focused monitor
  `WlrKeyboardFocus.Exclusive`; the search field takes focus so typing starts a search immediately.
  Other monitors stay `None`, so there is exactly one keyboard-grabbing surface.
- Closing sets `None` first, then `visible: false`. A hidden board never holds focus or input.
- `Esc` clears the search, then leaves edit mode, then closes. `E` toggles edit mode. These keys work
  because the open board owns the keyboard; they are not global shortcuts.
- Widget timers are gated on `Board.open`; a closed dashboard does no polling except a 60 s clock.
- A crash takes only the dashboard down; Hyprland is unaffected.
- A future `hyprboardd` helper (Rust) is an option for IMAP/CalDAV/Indexing, not a v1 dependency.

## 3. Repository layout

```
hyprboard/
├── shell.qml                    # ShellRoot: screens, IPC, services, board
├── qmldir
├── src/
│   ├── core/
│   │   ├── Config.qml           # JSON load/save, migrations, schema validation
│   │   ├── Layout.qml           # grid math, collision, snapping, profiles
│   │   ├── WidgetRegistry.qml   # built-in + third-party widget discovery
│   │   ├── Theme.qml            # palette, fonts, radii, blur/dim tokens
│   │   └── I18n.qml             # locale, RTL, Persian digits, date calendars
│   ├── components/
│   │   ├── Card.qml
│   │   ├── GridCanvas.qml
│   │   ├── DragHandle.qml
│   │   ├── ResizeHandles.qml
│   │   ├── Icon.qml
│   │   └── SettingRow.qml
│   ├── widgets/
│   │   ├── clock/
│   │   ├── weather/
│   │   ├── search/
│   │   ├── shortcuts/
│   │   ├── todo/
│   │   ├── notes/
│   │   ├── calendar/
│   │   ├── agenda/
│   │   ├── media/
│   │   ├── stats/
│   │   └── workspaces/
│   ├── services/
│   │   ├── Weather.qml
│   │   ├── CalendarStore.qml
│   │   ├── TodoStore.qml
│   │   ├── NoteStore.qml
│   │   ├── Launcher.qml
│   │   ├── Wallpaper.qml
│   │   └── Hypr.qml
│   └── pages/
│       ├── Board.qml
│       ├── WidgetGallery.qml
│       └── Settings.qml
├── assets/
│   ├── fonts/                   # Vazirmatn (OFL), Inter (OFL)
│   ├── icons/                   # symbolic SVG set
│   └── presets/                 # default board layouts
├── locales/
│   ├── en.json
│   └── fa.json
├── docs/
├── packaging/
│   ├── PKGBUILD
│   ├── flake.nix
│   └── hyprboard.desktop
├── tests/
└── README.md
```

`qs -c hyprboard` resolves `~/.config/quickshell/hyprboard`; the installer symlinks the checkout
there, as nothingshell does. User state never lives in the checkout:

- `~/.config/hyprboard/config.json` - settings and layout.
- `~/.local/share/hyprboard/hyprboard.db` - todos, notes, cached events.
- `~/.cache/hyprboard/` - weather, geocoding, generated palettes.
- `~/.local/share/hyprboard/widgets/<id>/` - third-party widgets.

## 4. Window and Hyprland integration

```qml
PanelWindow {
    required property var modelData
    screen: modelData
    anchors { top: true; bottom: true; left: true; right: true }
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.namespace: "hyprboard"
    // None while closed. On the active monitor only, Exclusive while open so Esc, arrows, edit
    // mode, and the search field all receive keys. Other monitors stay None.
    WlrLayershell.keyboardFocus: (Board.open && modelData === Board.activeScreen)
        ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    color: "transparent"
    visible: Board.open
}
```

- Layer `Overlay` keeps the board above normal windows. Fullscreen windows may still cover it; that
  is a compositor policy and acceptable.
- `ExclusionMode.Ignore` means no reserved space.
- `namespace: "hyprboard"` gives users a stable target for Hyprland layer rules (blur, no-anim,
  ignore-alpha). It also keeps DMS's `^dms:.*` rules from matching this surface.
- The background is drawn by QML (wallpaper crop + gradient + optional blur). Transparency is the
  default; the user can pick an opaque surface.
- Input: when open, the surface accepts input on the cards and the search field. Empty space can
  either close the board or be click-through via `Region`; the default is close-on-click, because a
  modal board should not leak clicks to the desktop. This is a setting, not a hard-coded behaviour.

Hyprland wiring (0.57 Lua config):

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("qs -c hyprboard")
end)

hl.bind("SUPER, D", hl.dsp.exec_cmd("qs -c hyprboard ipc call hyprboard toggle"))

hl.layer_rule({
    match = { namespace = "^hyprboard$" },
    blur = true,
    ignore_alpha = 0.2,
    no_anim = true,
})
```

Field names (`blur`, `ignore_alpha`, `no_anim`) and the `hl.layer_rule` call shape match the 0.57
Lua layer-rule API used by the existing config (`hl.layer_rule({ match = { namespace = "^(quickshell)$" }, no_anim = true })`).
The hyprlang equivalents for older versions are `layerrule = blur, hyprboard`,
`layerrule = ignorealpha 0.2, hyprboard`, and `layerrule = noanim, hyprboard`. The installer detects
`hyprland.lua` vs `hyprland.conf` and writes the matching snippet, or prints it.

`Quickshell.Hyprland` exposes `usingLua`; dispatcher syntax differs between Lua and hyprlang. Put
every dispatch behind one `Hypr.qml` adapter and branch on that flag, with a `hyprctl` fallback. Never
parse `hyprland.conf`.

IPC surface:

| Command | Effect |
| --- | --- |
| `hyprboard toggle` | Show/hide on the focused monitor |
| `hyprboard open <profile>` | Open a named board |
| `hyprboard close` | Close |
| `hyprboard add <widget-id>` | Add a widget at the first free cell |
| `hyprboard edit` | Enter/leave edit mode |
| `hyprboard reload` | Re-read config and widget registry |

`hyprboard` is a 20-line shell wrapper around `qs -c hyprboard ipc call ...`; the long form always
works without it.

## 5. Grid model

A board is a 12-column grid with square base cells. Widgets store **spans**, not pixels:

```json
{ "id": "w_clock", "type": "clock", "col": 0, "row": 0, "w": 3, "h": 2,
  "settings": { "format": "24h", "calendar": "jalali", "seconds": false } }
```

- `cell = (boardWidth - 2*margin - 11*gap) / 12`.
- `x = margin + col * (cell + gap)`, `width = w * cell + (w - 1) * gap`.
- Rows are computed from height; the board scrolls if content exceeds the viewport.
- Drag: a `DragHandler` moves a ghost; on release the target cell is clamped and collision-resolved
  (nearest free cell, then swap if the user holds Shift).
- Resize: eight handles, but only corners are shown by default; minimum size comes from the widget
  manifest.
- Keyboard: `Tab` cycles widgets, arrows move the focused widget in edit mode, `Alt+Arrow` resizes,
  `Delete` removes, `Ctrl+D` duplicates.
- Responsive: below 1100 px logical width the grid drops to 6 columns; layouts are stored per
  breakpoint (`12` and `6`) so a laptop and an ultrawide do not fight.
- Persistence is debounced 300 ms and written atomically (`config.json.tmp` then rename).

Edit mode follows the model users already know from Noctalia and macOS:

- `E` or `hyprboard edit` toggles it; `Esc` exits.
- Drag the body to move; drag an edge/corner to resize; a ghost previews the target cell.
- Drag empty canvas to lasso-select; `Ctrl`+click adds to the selection; `Delete` removes selected.
- Snap to the grid; hold `Shift` to temporarily ignore snapping.
- A settings inspector opens on click/right-click, with schema-generated fields.
- Widgets render non-interactive previews in edit mode, so clicking a button does not launch an app.

### Default board (reference layout)

The first-run board mirrors the reference screenshot without copying its exact styling:

| Widget | col | row | w | h |
| --- | ---: | ---: | ---: | ---: |
| Clock | 0 | 0 | 4 | 2 |
| Weather | 4 | 0 | 3 | 2 |
| Search | 7 | 0 | 5 | 1 |
| Shortcuts | 7 | 1 | 5 | 1 |
| Todo | 0 | 2 | 4 | 4 |
| Calendar | 4 | 2 | 4 | 4 |
| Notes | 8 | 2 | 4 | 2 |
| Agenda | 8 | 4 | 4 | 2 |

At the 6-column breakpoint the same widgets stack in reading order: clock, weather, search,
shortcuts, todo, calendar, notes, agenda. The preset is a JSON file in `assets/presets/`, so users can
start from it or replace it.

## 6. Widget contract

Every widget is a directory with a manifest and a QML root:

```
widgets/weather/
├── manifest.json
├── Widget.qml
└── Settings.qml      # optional custom settings page; schema-generated UI otherwise
```

```json
{
  "schemaVersion": 1,
  "id": "weather",
  "name": "Weather",
  "description": "Current conditions and a short forecast",
  "version": "1.0.0",
  "apiVersion": 1,
  "kinds": ["widget"],
  "entryPoints": {
    "widget": "Widget.qml",
    "settings": "Settings.qml"
  },
  "minSize": [2, 2],
  "defaultSize": [3, 2],
  "settings": {
    "location": { "type": "string", "default": "Tehran", "label": "City" },
    "units": { "type": "enum", "values": ["metric", "imperial"], "default": "metric" },
    "days": { "type": "number", "min": 1, "max": 7, "default": 4 }
  }
}
```

The shape borrows Omarchy's manifest discipline (`schemaVersion`, `kinds`, `entryPoints` validated to
stay inside the widget directory) and Tabliss's instance model (a widget type plus per-instance
config). `apiVersion` lets the host support old widgets while the contract evolves.

`Widget.qml` receives:

- `property var settings` - live settings object; writes go through `WidgetHost.set(key, value)`.
- `property bool editing` - true in edit mode; widgets should disable hover/scroll effects.
- `property bool active` - false when the board is closed; stop timers.
- `WidgetHost` - a capability-scoped facade: `set`, `notify`, `openApp`, `openUrl`, `now`,
  `requestRefresh`. No direct access to host internals.
- `signal requestRefresh()` is not needed; services are shared singletons.

The host scans `~/.local/share/hyprboard/widgets/<id>/manifest.json`, rejects ids with `/` or `..`,
rejects entry points that escape the widget directory, and catches load errors per widget so one
broken plugin does not blank the board. Third-party widgets are plain QML and therefore
**unsandboxed**; the gallery shows a warning, the source path, and the requested capabilities before
install. A future v2 can add signatures, an allowlist, or out-of-process widgets.

Built-in widgets are compiled into the config and discovered from the same registry, so the plugin
path is dogfooded from day one. A `hyprboard widget list|enable|disable|validate` CLI mirrors
Omarchy's verbs and makes broken widgets diagnosable without opening the UI.

## 7. Services and data

| Widget | Source | Refresh | Notes |
| --- | --- | --- | --- |
| Clock | `SystemClock` | 1 s (only when visible) | Analog/digital, world clocks, Persian digits |
| Weather | Open-Meteo + Nominatim | 10 min, cached 60 min | No key; show "updated X min ago" |
| Search | `DesktopEntries`, math parser, `xdg-open` | on keystroke | Apps first, then calculator, then web fallback |
| Shortcuts | `DesktopEntries` | on `.desktop` change | Drag from gallery; icon from theme |
| Todo | SQLite | on write | Projects, due dates, priority; todo.txt import/export |
| Notes | SQLite + Markdown | on write | Plain text/Markdown, search, pin |
| Calendar | `.ics` files (local/`vdirsyncer`) | 5 min / inotify | Month + agenda; Jalali and Gregorian |
| Media | MPRIS | event-driven | Art, title, transport, per-player |
| Stats | `/proc`, UPower, PipeWire | 2 s only when visible | CPU, RAM, battery, volume |
| Workspaces | `Quickshell.Hyprland` | event-driven | Click to focus, drag window to workspace (v2) |

Calendar parsing is the risky part. v1 supports single events and simple `RRULE` (daily/weekly/
monthly/yearly, `COUNT`/`UNTIL`). If that proves insufficient, add a small Rust helper using the
`ical` crate, or document `khal` as the source. Do not block the MVP on CalDAV write support.
For Persian dates, prefer a small tested `jalaali-js` port in QML JS (zero native code). Qt itself has
`QCalendar::System::Jalali`, but exposing it to QML needs a C++ singleton; that is a clean upgrade if
the JS port becomes a performance or correctness problem.

## 8. Theming, RTL, and Persian

- **Palette:** built-in themes plus wallpaper extraction via `ColorQuantizer` (Quickshell type).
  Generate surface, surface-variant, primary, on-* tokens with contrast checks. Optional Matugen
  template for users who already run it.
- **Materials:** translucent cards, 1 px inner border, soft shadow, 20-24 px radius, optional noise.
  Blur is delegated to Hyprland via layer rules; QML draws the tint.
- **Typography:** Vazirmatn for Persian, Inter for Latin, both OFL and bundled. Optical sizing and
  tabular numerals for clocks.
- **RTL:** `LayoutMirroring.enabled` for widget contents when locale is `fa`; the grid coordinate
  system stays LTR so layouts are portable. Provide a per-board "mirror layout" switch.
- **Jalali:** a small, tested port of `jalaali-js` (MIT) in `src/core/jalali.js`. Week starts
  Saturday; holiday overlay is optional data, not bundled by default (rules and dates change).
  Show Gregorian as a secondary line, not a replacement.
- **Numbers:** `Intl.NumberFormat("fa-IR")` where available; fall back to a digit map.

## 9. Performance budget

| Metric | Target |
| --- | --- |
| Cold start to first frame | < 800 ms |
| Open/close animation | 180-240 ms, 60 fps |
| Drag/resize | 60 fps at 1440p, no layout thrash |
| Idle RSS (closed) | < 120 MB |
| Open RSS (8 widgets) | < 250 MB |
| CPU while closed | ~0% |
| CPU while open, idle | < 1% |

Rules: no polling while closed, no `Timer` per widget at 60 Hz, cache network responses, lazy-load
off-screen widgets, avoid `ShaderEffect` on every card, and measure with `qs` logs + `ps_mem`.
Qt/QML has a higher memory floor than a hand-written C++ shell; 120/250 MB is realistic and still
well below an Electron or WebKit dashboard.

## 10. Security

- No telemetry, no accounts, no cloud sync in v1.
- API keys (if a user adds a provider) live in `~/.config/hyprboard/secrets.json`, mode `0600`, and
  are never logged.
- Widgets execute arbitrary QML; installing one is equivalent to running code. Show that plainly.
- Launching apps uses `DesktopEntry.execute()` or `Quickshell.execDetached`, never `sh -c` with
  interpolated user text.
- URLs are validated (`http`/`https` only) before `xdg-open`.
- ICS/HTML content is rendered as plain text, never rich text or injected QML.

## 11. Packaging and install

- `install.sh` for Arch: install `quickshell`, `qt6-declarative`, `qt6-shadertools`, fonts; symlink
  the checkout to `~/.config/quickshell/hyprboard`; offer to append the Hyprland snippet.
- `PKGBUILD` for `hyprboard-git`; `flake.nix` with an overlay and a Home Manager module.
- Detect Hyprland config format: `hyprland.lua` (0.55+) vs `hyprland.conf` (<=0.56, removed in
  0.57). Never assume one.
- Version-gate Quickshell APIs with `Quickshell.hasVersion()` and the preprocessor, as the
  Quickshell distribution guide recommends.

## 12. Roadmap

| Milestone | Scope | Estimate |
| --- | --- | --- |
| M0 Research | This report, decision, architecture | done |
| M1 Skeleton | `qs` config, per-monitor overlay, toggle IPC, config store, theme tokens, static grid, clock + search + shortcuts | 1-2 weeks |
| M2 Canvas | Edit mode, drag, resize, snapping, collision, widget gallery, schema-driven settings, profiles | 1-2 weeks |
| M3 Productivity | Todo, notes, calendar month + agenda, Jalali, ICS import, RTL/i18n | 2-3 weeks |
| M4 Ambient | Weather, media, stats, workspaces, wallpaper palette, animations | 1-2 weeks |
| M5 Ship | AUR/Nix, installer, docs, performance, accessibility, first-run tour | 1-2 weeks |

MVP = M1 + M2 + todo + notes + calendar month + weather + Persian. Target: 6-8 weeks of focused
work. A public 0.1 should not wait for CalDAV write, plugin marketplace, or mobile.

## 13. Testing

- **Unit (JS):** grid collision, snapping, config migration, Jalali conversion (known dates,
  leap years, month lengths), ICS recurrence.
- **QML smoke:** run `qs -c hyprboard` under the real session, and under a headless compositor
  (`weston --backend=headless` or `sway --headless`) for CI-style checks; inspect `qs` logs and
  screenshot with `grim`. There is no reliable `--check` flag to rely on, so a tiny "render one frame
  and exit" harness is part of M1.
- **Manual matrix:** Hyprland 0.55/0.56/0.57, 1/2 monitors, 100%/150% scale, RTL locale, dark/light,
  missing network, missing font, broken third-party widget.
- **Performance:** `ps_mem`, `perf stat`, frame timing while dragging.

## 14. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| Quickshell API churn | Pin a minor version; version-gate; keep widgets on a narrow host API. DMS uses a fork (`dux-qt-runtime`), so do not assume every Quickshell change is available in the installed runtime. |
| Hyprland config format transition | Detect `.lua` vs `.conf`; document both; test 0.57. |
| Coexistence with DMS | Unique namespace, no notification/Polkit/idle daemons, no exclusive zone, test both running. |
| Layer blur/namespace differences | Stable namespace; fallback tint if blur is unavailable; `ignore_alpha` needs real premultiplied transparency. |
| Drag/resize complexity | Prototype the canvas first (M2); keep collision simple (nearest free cell). |
| Calendar scope explosion | Read-only ICS in v1; vdirsyncer for sync; no OAuth. |
| Third-party QML trust | Explicit warning, source path, no auto-install. |
| Name collision | See naming note; pick repo/package names deliberately. |
| Solo-maintainer bus factor | Small core, documented widget API, MIT license, no exotic deps. |
| Weather API terms | Cache, identify the client, keep calls under Open-Meteo's non-commercial limits; document that a commercial deployment needs a paid plan. |

## 15. Decisions still open

1. **Name:** keep `hyprboard`, or ship as `hyprboard-dash` / `hyprdeck` to avoid the archived config
   manager. Decision needed before the AUR package.
2. **Default board:** replicate the reference screenshot (search + shortcuts + clock/weather +
   calendar + todo) or start minimal (clock + search + shortcuts).
3. **Third-party widgets in v1:** allow from day one with a warning, or defer until the host API is
   stable.
4. **Config format:** JSON (easy JS, verbose) vs TOML (nicer, needs a parser). Current plan: JSON
   with a JSON Schema; a TOML front-end can come later.
5. **Multi-page boards:** profiles in v1, tabs/pages in v1.1.
6. **Standalone vs DMS plugin:** standalone `qs -c hyprboard` (recommended, installable without DMS)
   vs a DMS QML module (inherits services/theming, but couples to DMS). The M1 spike should test the
   standalone path against a running DMS.
