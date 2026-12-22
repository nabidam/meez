# Research: Customizable Hyprland/Wayland Dashboard (Widgets: search, apps, todo, calendar/Jalali, agenda, notes, time, weather, media, system)

> **Status:** local-environment research from the first revision (2026-12-22). Environment facts and
> data-source notes remain valid. Stack recommendations are superseded by
> [research/stack-survey.md](../research/stack-survey.md) and [08 - Decisions](08-decisions.md).

Research date: 2026-12-22. All version numbers are from the local Arch box, Arch/AUR metadata, or upstream sources fetched that day.

---

## 0. TL;DR and an important reality check about *this* machine

Before any generic comparison: the target machine is not a blank Hyprland install.

| Fact | Evidence |
|---|---|
| Hyprland **0.57.2-5**, config is **Lua** (`~/.config/hypr/hyprland.lua`), not `hyprland.conf` | `/usr/bin/Hyprland`, `pacman -Qi hyprland`, user config tree |
| **Dux Modular Shell (DMS) 2.2.1** installed (`extra/dux-shell`), i.e. the project formerly named **DankMaterialShell** | `pacman -Qi dux-shell`; `dms version` → `v2.2.1` |
| DMS = **Quickshell QML UI + Go backend**, MIT, monorepo `duxlabs-dev/dux-shell`, UI runs on **dux-qt-runtime** (a Quickshell 0.3.2+ fork) | upstream README, `dux-qt-runtime` README |
| Quickshell **0.3.2** also installed standalone (`extra/quickshell`) | `qs --version` |
| DMS already owns a dashboard: IPC targets `dash`, `dankdash`, `desktopWidget`, `widget`, `launcher`, `spotlight`, `notepad` | `dms ipc --help` |
| DMS already ships weather, MPRIS, calendar sync, system monitoring (via `dgop`), notes ("notepad") | upstream README + `dms ipc` target list |
| Installed helper tools: `waybar 0.16.0`, `rofi 2.1.2`, `wofi 1.5.3`, `hyprlauncher 0.1.8`, `matugen 4.2.0`, `playerctl 2.4.1`, `upower`, `khal 0.14.1`, `obsidian 1.15.1`, `task 3.6.0`, `dux-gop 2.2.1` | `pacman -Q` |
| Missing: `gtk4-layer-shell` (available as `extra/gtk4-layer-shell 1.3.0`), `fuzzel` binary (package available 1.15.1), `vdirsyncer`, `calcurse`, `dux-calendar` | `pacman -Ss/-Qi` |
| `layer-shell-qt 6.8.4` **is** installed; `/usr/lib/qt6/plugins/wayland-shell-integration/liblayer-shell.so` present | `pacman -Q layer-shell-qt` |
| Persian stack already present: **1444** `:lang=fa` fonts incl. **Vazirmatn**, Vazir, Samim, Sahel, Shubbak, Morabba; keyboard layout `us,ir` (ISIRI 9147) in Hyprland config | `fc-list :lang=fa`, `hyprland.lua` |
| No existing todo/task/khal/vault data — clean slate | `~/.task`, `~/.config/khal`, `~/.config/joplin*` absent |

**Consequence:** "build a dashboard" here means one of

1. **A DMS plugin / QML module** — smallest delta, inherits theming (matugen), IPC, system stats, weather, MPRIS, multimonitor handling.
2. **A standalone Quickshell shell** (`qs -p`, or `dms -c <dir>` with `DMS_SHELL_DIR`) — full control, reimplements header/bar integration.
3. A separate GTK/Python/Rust process — cheapest to prototype, worst integration (no shared theme bus, duplicate daemons).

The generic research below still answers the question as asked, because it also tells you what you would be giving up by leaving the Quickshell ecosystem.

---

## 1. Layer-shell + UI stack options

### 1.1 Protocol facts that constrain every choice

- `zwlr_layer_shell_v1` (wlr-layer-shell-unstable-v1) — https://wayland.app/protocols/wlr-layer-shell-unstable-v1
  - Layers: `background` → `bottom` → `top` → `overlay`.
  - Per-surface: anchors (4 edges), margins, `exclusive_zone` (space reservation), `keyboard_interactivity` ∈ {`none`, `on_demand`, `exclusive`}, output binding.
  - A dashboard is normally `top` or `overlay` layer, **no exclusive zone** (floating card), `keyboard_interactivity=on_demand` (type only when focused).
- `ext-session-lock-v1` — lockscreen surfaces (gtk4-layer-shell supports it too).
- Not supported: GNOME-on-Wayland, X11. Supported: wlroots (Sway), Smithay (Hyprland/COSMIC/niri), Mir, KDE Plasma Wayland.
- Blur/transparency is **not** in the layer-shell protocol. It is compositor policy → Hyprland `layer_rule`.

**Hyprland primary source** (https://wiki.hypr.land/configuring/core/rules/layer-rules/) — effects available on layer surfaces:

| Effect | Meaning |
|---|---|
| `blur` | blur the layer |
| `blur_popups` | blur its popups |
| `ignore_alpha` (0.0–1.0) | blur ignores pixels at/below this alpha — **this is what makes rounded/translucent cards look right** |
| `xray` | blur sees through to the wallpaper instead of window stack |
| `dim_around` | dim everything behind |
| `no_anim` | no open/close animation (avoids drag/position glitches) |
| `no_screen_share` | hide from screencopy |
| `order` | exclusive-zone priority |
| `above_lock` | render above lockscreen (0/1/2) |

Documented example — rofi gets `blur = true, ignore_alpha = 0.5`. Note the wiki's own caveat: *"If blur doesn't work in certain layers when enabled, it might be controlled by the client settings."* That is the crux: the client must produce **premultiplied alpha with real transparency**, or blur has nothing to work with.

Namespaces matter: the existing config already has
`hl.layer_rule({ match = { namespace = "^(quickshell)$" }, no_anim = true })` and `namespace = "^dms:.*"`. A custom dashboard gets its own namespace (Quickshell: `WlrLayershell.namespace`), which is how you attach blur without touching the shell's rules.

### 1.2 GTK4 + gtk4-layer-shell

- Upstream: https://github.com/wmww/gtk4-layer-shell — **MIT**, C, GObject-introspection (so C, C++, Python/PyGObject, Vala, Lua-lgi, JS/GJS, Ruby).
- Version: **1.3.0** in Arch `extra` (not yet installed here). Covers layer shell **and** `ext-session-lock`.
- Rust: safe bindings `gtk4-layer-shell` crate by pentamassiv (https://github.com/pentamassiv/gtk4-layer-shell-gir), plus `gtk4-rs`.
- GTK4 4.24.2 present.
- Transparency: GTK4 windows are transparent when decorated=false and the CSS background is transparent/alpha; no `gtk_widget_set_app_paintable` dance needed (that was GTK3). Blur still compositor-side.
- Fractional scaling: GTK4 handles `wp_fractional_scale_v1` natively; layer-shell surfaces scale correctly. No known blocker.
- Input: real GTK event handling, text entry with IM (ibus/fcitx5) works; `keyboard_interactivity` mapped by the library.
- Multi-monitor: you create one window per `GdkMonitor` — more boilerplate than Quickshell's `Variants`.
- Downside: GTK4 gives you no ready-made system services. You write MPRIS/UPower/NM bindings yourself (or reuse Astal4's, which are GTK-agnostic GObject libs — this is a legit combo).
- The upstream README has an explicit **AI policy**: production code must be human-written; mark any AI-generated issue/PR text. Worth knowing if you plan to contribute.

### 1.3 Qt6 / QML

Two routes:

**(a) LayerShellQt** (KDE) — `layer-shell-qt 6.8.4`, plugin `liblayer-shell.so`, activated with `QT_WAYLAND_SHELL_INTEGRATION=layer-shell`. This is what KDE panels use. You write normal Qt Quick and the plugin makes the window a layer surface. Pros: any Qt Quick app becomes a panel. Cons: it is a *shell integration plugin* — one per process, coarse control (you cannot mix a layer-shell window and a normal window in one app easily).

**(b) Quickshell** — https://quickshell.org — **LGPL-3.0-only**, 0.3.2, C++/Qt Quick, purpose-built for this.
- Window types: `PanelWindow` (anchored, exclusion zone, `focusable`), `FloatingWindow` (free-floating, layer-shell optional), `PopupWindow` (anchored popups with `PopupAnchor`/`PopupAdjustment`), `QsWindow`.
- `WlrLayershell` attached properties: `layer` (`WlrLayer.Top` default), `namespace`, `keyboardFocus` (`WlrKeyboardFocus`, default `None`) — confirmed in docs.
- `Region` / `RegionShape` for **input regions** (click-through areas), `BackgroundEffect` for backdrop blur capture, `ScreencopyView`.
- Services already implemented: `Mpris`, `UPower`, `Pipewire`, `Networking` (NetworkManager), `Bluetooth`, `SystemTray`, `Notifications`, `Polkit`, `Pam`, `Hyprland` (workspaces/toplevels/events/`GlobalShortcut`/`HyprlandFocusGrab`), `I3`, `DesktopEntries`/`DesktopEntry`/`DesktopAction`, `SystemClock`, `DBusMenu`.
- `Quickshell.Io`: `Process`, `Socket`, `SocketServer`, `FileView` (+`FileViewAdapter`), `JsonAdapter`, `JsonObject`, `IpcHandler`, `SplitParser`, `StdioCollector`, `DataStream`.
- `Quickshell` extras: `PersistentProperties` (state persistence), `Variants` (per-monitor instantiation), `Singleton`, `ScriptModel`, `ObjectModel`, `LazyLoader`, `ColorQuantizer` (theming from wallpaper).
- Nix flake + overlay in-tree; Arch `extra/quickshell`; DMS ships a fork (`dux-qt-runtime`) that loads the runtime in-process.
- **Jalali for free:** Qt Core has `QCalendar::System::Jalali` (and `IslamicCivil`), https://doc.qt.io/qt-6/qcalendar.html — so a tiny QML singleton/plugin can expose real Jalali dates without a JS port.
- RTL: Qt Quick has first-class RTL (`LayoutMirroring`, `Text.alignment`, bidi via HarfBuzz); Qt docs explicitly list Persian: https://doc.qt.io/qt-6/qtquick-positioning-righttoleft.html

### 1.4 AGS / Astal

- https://github.com/Aylur/astal — **LGPL-2.1**, Vala/C, GObject-introspection → usable from **GJS, Python, Lua, Rust, C, Vala**. Astal4 = GTK4, Astal3 = GTK3 legacy.
- Libraries (docs: https://aylur.github.io/astal/guide/libraries/references): `apps`, `auth` (PAM), `battery` (UPower), `bluetooth`, `brightness`, `cava`, `greet`, `hyprland`, `idle-notify`, `mpris`, `network` (NM), `notifd`, `powerprofiles`, `quarrel` (CLI parsing), `river`, `tray`, `wayland` (framework), `wireplumber`, `workspace`.
- **AGS itself changed meaning**: https://github.com/Aylur/ags is now only a **scaffolding CLI for Astal + Gnim** (Gnim = JSX for GJS, MIT, https://github.com/Aylur/gnim). Old AGS v2 (GTK3, TS) is legacy.
- Ecosystem is large (hyprpanel, end-4's dots, countless configs) and the widget library (`Astal.Widget`?) is thinner than Quickshell's — you build most chrome yourself.
- Memory: GJS/SpiderMonkey + GTK4 typically ~70–150 MB RSS for a full shell (**estimate**, community reports, not measured here).

### 1.5 eww

- https://github.com/elkowar/eww — **MIT**, 12.8k★, Rust + **GTK3**, `yuck` DSL, last push 2026-07.
- Model: daemons per window, `deflisten`/`defpoll` shell hooks, `literal` widgets. Excellent for status bars and simple cards; painful for scrollable lists, rich text editing, drag/resize.
- Transparency fine (GTK3 `app_paintable`); blur must come from Hyprland `layer_rule` on its namespace.
- Author is now focused on **yolk** (dotfile manager); eww is maintained but not evolving fast.
- Verdict: fast to start, bad foundation for a multi-widget *dashboard with todo editing and calendar grids*.

### 1.6 Web UI on layer shell (Electron / Tauri / Wails / WebKitGTK)

Reality: **no browser engine implements layer-shell natively**, and there is no protocol for "make this Chromium window a layer surface". Every path is a hack.

| Stack | Linux window layer | Layer shell possible? | Notes |
|---|---|---|---|
| Electron | Ozone/Wayland; Chromium has no layer-shell client | ❌ not without patching Chromium | Fake it with a Hyprland **window rule** (`float`, `pin`, `noborder`, `size`, `move`, `noinitialfocus`). Transparency on Wayland needs `--enable-transparent-visuals` + `--ozone-platform=wayland`; historically flaky. Fractional scaling via Ozone `WaylandFractionalScaleV1` feature — still causes blurry/mis-scaled surfaces on some setups (**field reports; verify on 0.57**). |
| **Tauri v2 / wry** | GTK3 + WebKitGTK 4.1 | ⚠️ DIY but real | wry exposes `WebViewBuilderExtUnix::build_gtk(window.gtk_window())` / `WebViewExtUnix::new_gtk` precisely so you can embed the webview in your own **GTK container** (confirmed in wry README). Put that container in a `gtk-layer-shell` (GTK3) window → working layer surface with a web UI. WebKitGTK DMABUF rendering can be disabled (`WEBKIT_DISABLE_DMABUF_RENDERER=1`) on broken drivers. |
| **Wails v3.0.0** (stable) | GTK3 + WebKit2GTK | ⚠️ DIY | Same trick, but Wails owns window creation; you'd fork/patch `wails.Init` window handling. No layer-shell API. |
| **GTK4 + WebKitGTK 6.0 + gtk4-layer-shell** | GTK4 | ✅ cleanest web path | Best of the web options: GTK4 fractional scaling + transparency + real layer shell. Cost: webkitgtk-6.0 memory (100–200 MB) and GPU quirks. |

Also true for all of the above: **client-side decorations** must be off, **fractional scaling** is the recurring bug source, and **input regions** (click-through) require explicit handling (`set_input_region` / GTK `Region`), otherwise a full-screen translucent dashboard eats every click.

**Verdict:** do not pick a web stack for a Wayland shell in 2026 unless the dashboard is the product and you accept GTK3+WebKit hackery. If you must, use GTK4+WebKitGTK 6.0.

### 1.7 Other toolkits

| Toolkit | License | Layer shell | Verdict for this task |
|---|---|---|---|
| **Slint** | GPLv3 / royalty-free / commercial | ❌ (winit backends; no wlr-layer-shell) | Beautiful declarative UI, but no layer-shell client → dead end without custom backend. |
| **Iced** | MIT | ❌ (winit) | Same blocker; no text-input/IME story as mature as Qt/GTK. |
| **egui** | MIT/Apache-2.0 | ❌ (eframe/winit) | Immediate mode, great for tools, wrong for a shell. |
| **Relm4** | Apache-2.0/MIT | ✅ via gtk4-layer-shell | Best "Rust with GTK4 ergonomics" option; still needs Astal4 or hand-rolled services. |
| **gtk4-rs** | MIT | ✅ | Lower level than Relm4, same ceiling. |
| **Flutter (Linux)** | BSD-3 | ❌ (GTK3 embedder, no layer shell) | Heavy, wrong shape. |
| **hyprtoolkit** | **BSD-3**, C++, Hypr Development | ✅ (Wayland-native by design) | New (2025–26), small widget set, smooth animations, system theming; used by `hyprlauncher`, `hyprpolkitagent`. Promising **if** you accept a young API and a small component library. `hyprctl --help` also shows Hyprland-native `notify`. |

Slint/Iced/egui note: all three *can* be forced onto a layer surface via `smithay-client-toolkit` + a custom winit backend, but no upstream support exists — treat as R&D, not a plan.

### 1.8 Comparison matrix

Scores 1–5 (5 best). Memory is **estimated** for a full shell with 8–10 widgets on one 1440p output; nothing here was profiled.

| Stack | Perf | Transparency/blur | Input (IME/focus/click-through) | Multi-monitor | Theming | Dev speed | Ecosystem | Packaging | ~RSS |
|---|---|---|---|---|---|---|---|---|---|
| **Quickshell (QML)** | 5 | 5 (alpha + `ignore_alpha`, `BackgroundEffect`) | 5 (`focusable`, `WlrKeyboardFocus`, `Region`, `HyprlandFocusGrab`) | 5 (`Variants`, per-screen IPC) | 5 (matugen/Qt palette) | 4 | 5 | Arch `extra`, Nix flake | ~150–250 MB |
| **Qt6 + LayerShellQt** | 5 | 5 | 5 | 4 (manual per-screen) | 5 | 3 | 4 | `extra/layer-shell-qt` | ~120–200 MB |
| **GTK4 + gtk4-layer-shell (C/Vala/Py)** | 4 | 4 (needs CSS care) | 4 (GTK IM good; click-through needs `set_input_region`) | 3 (loop monitors) | 4 | 3 (Py: 4) | 3 | `extra/gtk4-layer-shell` | ~90–150 MB (Py ~120–180) |
| **Astal4 + Gnim/AGS** | 4 | 4 | 4 | 3 | 4 | 4 (JS/TS) | 4 | AUR `libastal-*`, Nix | ~90–160 MB |
| **Ignis (PyGTK4)** | 3 | 4 | 3 | 4 (built-in) | 4 | 5 (Python) | 3 | AUR/git | ~150–250 MB |
| **Fabric (PyGTK3)** | 3 | 4 | 3 | 3 | 3 | 5 | 3 | AUR | ~120–200 MB |
| **eww (GTK3)** | 4 | 3 | 2 (no real text input/lists) | 4 (per-monitor windows) | 3 | 3 | 4 | `extra/eww`? (AUR `eww`) | ~60–110 MB |
| **Relm4 / gtk4-rs** | 5 | 4 | 4 | 3 | 4 | 2 | 2 | crates.io | ~60–100 MB |
| **hyprtoolkit (C++)** | 5 | ? (new) | 3 | 2 | 4 (system theme) | 2 | 1 | `extra/hyprtoolkit` | low |
| **Web (Tauri+GTK3 layer shell)** | 2 | 3 | 3 | 3 | 4 (CSS) | 5 | 5 | cargo/AUR | ~180–350 MB |
| **Electron** | 1 | 2 | 3 | 3 | 5 | 4 | 5 | AUR | ~400–700 MB |
| **Slint / Iced / egui** | 5 | — | — | — | — | 4 | 2 | crates.io | low |

*Slint / Iced / egui: no layer shell ⇒ the desktop-surface column is N/A.*

---

## 2. Search / launcher integration

### 2.1 Available launchers

| Launcher | License | Toolkit | Layer shell | Notable | Status here |
|---|---|---|---|---|---|
| **rofi** 2.1.2 | MIT | C/GTK3 | ✅ (upstream Wayland **since 2025**, lbonn's fork merged) | `-dmenu`, `-show`, modi/scripts, `rofi -dump-*`, themes (rasi) | **installed** |
| **wofi** 1.5.3 | GPL-3.0-or-later | GTK3 | ✅ | dmenu mode, simple CSS | **installed** |
| **fuzzel** 1.15.1 | MIT | C/cairo+pango | ✅ | fastest startup, `--dmenu`, rofi icon protocol, calc/emoji | package avail |
| **tofi** | MIT | C | ✅ | "on screen within a single frame", dmenu only | — |
| **walker** | GPL-3.0 | Rust/GTK4 | ✅ | rich providers (apps, calc, files, clipboard, todo, bookmarks, bitwarden) **but depends on `elephant`** | — |
| **elephant** | GPL-3.0 | Go? (protobuf over unix socket) | n/a (backend) | **"Development is on hold"** per its README ⚠️ | — |
| **anyrun** | GPL-3.0 | Rust/GTK4 | ✅ | plugin architecture (`anyrun-plugin` crate), `anyrun-provider` since 25.12.0 | — |
| **hyprlauncher** 0.1.8 | **BSD-3** | C++/**hyprtoolkit** | ✅ | Hyprland-official, daemon, providers (desktop/emoji/math/font), frequency cache, **"manual entry providing"** (feed your own list) | `extra`, installed? |
| **sherlock** | GPL-3.0 | Python/GTK4 | ✅ | Python plugins, easy to hack | AUR |
| **ulauncher** | GPL-3.0 | Python/GTK | ✅ | daemon + extension ecosystem, heavier | AUR |
| **Albert** | GPL-3.0 | C++/Qt | ✅ (Qt layer shell) | plugin-rich (calculator, web search, files) | AUR |
| **DMS launcher / spotlight** | MIT | QML (Quickshell) | ✅ | `dms ipc call launcher openQuery …`, `spotlight`, `dmenu` subcommand | **installed** |

### 2.2 Can a dashboard *embed* a launcher?

**No.** Every launcher above is a separate process that creates its **own layer surface**; there is no widget-embedding API and no in-process host. What you *can* do:

1. **Summon** — `hyprctl dispatch exec fuzzel` / `rofi -show drun`; or `dms ipc call launcher toggle`.
2. **Use as a picker (dmenu protocol)** — pipe newline items to `rofi -dmenu`, `wofi --dmenu`, `fuzzel --dmenu`, `tofi --dmenu`, read the selection on stdout. This is the supported "API" and works from any language. Rofi's icon protocol is also implemented by fuzzel and wofi.
3. **Implement in-dashboard** — Quickshell `DesktopEntries` + `Fuzzy` (Qt) is ~150 lines and gives you results *inside* the dashboard surface, which is what a dashboard actually wants (a search widget, not a popup).
4. **hyprlauncher's "manual entry" mode** — feed your own list for a selector UI; useful if you like its look.

### 2.3 D-Bus interfaces

- **Ulauncher** exposes an extension/D-Bus surface (version/extension negotiation) — usable to trigger/prefill, but it is an app-specific API, not a standard.
- **Albert** has a Python plugin API; D-Bus usage exists for single-instance/commands (verify per version).
- rofi / wofi / fuzzel / tofi / anyrun / walker: **no D-Bus**. They are CLI/stdio tools.
- The de-facto standard is `org.freedesktop.Application` / `xdg-desktop-portal` for *launching*, and `org.freedesktop.DBus` `StartServiceByName` for activation — not for pickers.

Marked unknown: whether Albert/Hyprlauncher expose a documented D-Bus control interface in 2026 builds.

### 2.4 Hyprland IPC (primary source: https://wiki.hypr.land/ipc/ and .../using-hyprctl/)

**Two sockets**, under `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`:

- `.socket.sock` — request/response, `hyprctl`-like. **Synchronous**: "any unclosed connections will cause Hyprland to freeze until the five-second timeout". Always open→write→close.
- `.socket2.sock` — event stream, `EVENT>>DATA\n` lines. Events include `workspace(v2)`, `focusedmon(v2)`, `activewindow(v2)`, `fullscreen`, `monitoradded/removed(v2)`, `createworkspace`, `destroyworkspace`, `moveworkspace(v2)`, `renameworkspace`, `activespecial(v2)`, `activelayout`, `openwindow`, `closewindow`, `kill`, `movewindow`, … (full list on the wiki).

Useful commands for a dashboard: `hyprctl clients`, `hyprctl layers`, `hyprctl monitors`, `hyprctl activewindow`, `hyprctl dispatch exec <cmd>`, `hyprctl keyword`, `hyprctl notify`, `hyprctl --batch`.

**Hyprland 0.57 is Lua-configured** — a genuinely new capability for dashboards:

```
hyprctl eval 'hl.dispatch(hl.dsp.focus({ workspace = "3" }))'
hyprctl repl 'hl.get_active_window().class'
hyprctl repl      # interactive Lua REPL
```

Lua API (https://wiki.hypr.land/configuring/core/advanced-configuration/lua-utilities/): `hl.get_config`, `hl.get_active_window`, `hl.get_windows`, `hl.get_window`, `hl.get_workspaces`, `hl.get_monitors`, `hl.get_monitor_at_cursor`, `hl.get_cursor_pos`, `hl.get_layers`, `hl.exec_cmd`, `hl.bind`, `hl.dispatch`, `hl.dsp.*`, `hl.layer_rule`, `hl.window_rule`, `hl.on("hyprland.start", …)`, `hl.is_key_down`, `window:get_floating_restore_box()`, plus a stub LSP. `hyprctl reload full-reset` switches Lua↔hyprlang.

**Implication:** a dashboard can ship a `~/.config/hypr/dashboard.lua` module with `hl.bind("SUPER, D", ...)`, layer rules, and toggle logic — no separate settings daemon. This is a real integration advantage over GTK/Python stacks which would need to write config text.

---

## 3. Weather

| Provider | Key | Cost / limits | Iran coverage | Persian output | Notes |
|---|---|---|---|---|---|
| **Open-Meteo** | none | Free **non-commercial**: <10 000 calls/day, 5 000/h, 600/min; **CC-BY-4.0**; paid plans otherwise | ✅ global 1–11 km models; `&timezone=Asia/Tehran` | ❌ (WMO codes → you map) | Best default. Separate **Geocoding API** (`geocoding-api.open-meteo.com/v1/search?name=…&language=fa`). Sources include DWD/ECMWF/MET Norway/etc. Docs: https://open-meteo.com/en/docs, terms: https://open-meteo.com/en/terms |
| **MET Norway (api.met.no)** | none | Free, **requires identifying User-Agent** with contact; CC-BY-4.0/NLOD | ✅ | ❌ | Very good regional model; strict UA + caching etiquette |
| **wttr.in** | none | Best-effort, easily rate-limited | ✅ (`/Tehran?format=j1`) | partial | Fine for a fallback/mock, not for a shipping widget |
| **OpenWeatherMap** | key | Free tier ~1 000/day; One Call 3.0 needs card | ✅ | ❌ | Only if you need their icons/nowcasting |

**Persian-city support:** geocoding is the real problem, not weather. Two solid choices: Open-Meteo Geocoding (`language=fa` gives Persian names) and **Nominatim** (https://nominatim.org — OSM, ODbL data, 1 req/s, **mandatory UA**, no heavy autocomplete). Cache resolved lat/lon in config; never geocode per render.

**Persian weather text:** no API returns Persian descriptions. You map WMO weather codes → your own `fa` strings (e.g. `0`→«آسمان صاف», `61`→«باران سبک»). Keep the map in one i18n file; it is also where RTL punctuation and Persian digits get fixed.

---

## 4. Calendar, Jalali, holidays, RTL

### 4.1 Calendar backends

| Source | License | How to read | Verdict |
|---|---|---|---|
| **Local ICS file** | — | parse with `icalendar`/`ical.js` | Simplest start; no daemon |
| **CalDAV** (Radicale, Nextcloud, Fastmail) | Radicale **GPL-3.0** (server) | HTTP + `caldav` (Py 3.7.0) / `tsdav` (JS) / `libdav` | Correct long-term; Radicale 3.9.3 is in Arch `extra` |
| **Evolution Data Server (EDS)** | LGPL-2.1 | GObject-introspection `ECal.Client` (+ `EBook`), or its D-Bus/`ECal` backend API | **Best "one API for local+CalDAV+Google"**; GNOME/Phosh/Cinnamon all use it. Docs: https://gnome.pages.gitlab.gnome.org/evolution-data-server/ (ECal, EDataCal, EDataServer, EDataServerUI4) |
| **khal + vdirsyncer** | MIT / BSD-3 | local `vdir` (one `.ics` per event) — trivially parseable | khal 0.14.1 installed; vdirsyncer 0.21.0 packaged; robust sync, no daemon API |
| **gcalcli** | MIT | Google Calendar CLI | Google-specific |
| **Dux Calendar** (dux-calendar) | **MIT** | Quickshell+Go daemon, tray, CalDAV/Google/Microsoft/iCloud, Flathub `com.danklinux.dankcalendar` | Already in the same ecosystem as DMS; AUR `dux-calendar-bin`/`-git` |

Recommendation: **local ICS/vdir now, CalDAV later**; EDS only if you want Google/Microsoft without writing OAuth.

### 4.2 ICS parsing libraries

| Lang | Library | Version | License |
|---|---|---|---|
| Python | `icalendar` | 7.3.3 | BSD-2/3 (PyPI shows none; upstream is BSD) |
| Python | `recurring-ical-events` (RRULE expansion) | 3.10.3 | LGPL-3? (verify) |
| Python | `vobject` | 0.9.13 | Apache-2.0 |
| JS | `ical.js` | 2.2.1 | **MPL-2.0** |
| JS | `node-ical` | 0.27.7 | Apache-2.0 |
| Rust | `ical` / `icalendar` | unknown (**crates.io API rate-limited**) | unknown |

⚠️ RRULE is where naive dashboards break (weekly+dst, `BYSETPOS`, `EXDATE`). Use a library that expands recurrences (`recurring-ical-events` / `ical.js` `RecurExpansion`), never hand-roll.

### 4.3 Jalali / Persian calendar conversion

| Lang | Library | Version | License | Notes |
|---|---|---|---|---|
| **Qt/C++/QML** | **`QCalendar::System::Jalali`** (Qt ≥6.2) | Qt 6.12.1 here | LGPL-3/GPL/commercial | **Zero dependency.** `QCalendar cal(QCalendar::System::Jalali); cal.dateFromParts(1405,10,1)`. Expose via a QML singleton. |
| JS | `jalaali-js` | 2.0.1 | **MIT** | The canonical converter; pure JS → works in **QML JS** and any web/Node context. |
| JS | `moment-jalaali` / `jalaliday` / `date-fns-jalali` | 0.10.6 / 3.1.1 / 4.4.0-2 | MIT | If you need formatting/parsing/relative time |
| Python | `jdatetime` | 6.1.1 | MIT | `jdatetime.date.fromgregorian(...)`, strftime with Persian month names |
| Python | `Khayyam` | 3.0.17 | **GPLv3** ⚠️ | Rich (holidays, Jalali↔Gregorian, Persian digits) but copyleft — check compatibility |
| Rust | `jalali-date` 0.2.0 (3 374 dl), `persian-rs` 0.2.0, `jelal` 0.6.1 | — | MIT-ish (verify) | All low-download; audit before use |
| ICU | `ICU4C` Persian calendar (`persian`) | system | Unicode license | Overkill if Qt/Python already available |

**Leap-year/`۳۰ اسفند` edge cases** are the classic bug. Test: 1403 (leap), 1404, 1405; and `1404-12-30` must not exist.

### 4.4 Iran holidays

| Source | License | Coverage |
|---|---|---|
| **Python `holidays` 0.111** (`holidays.Iran`) | **MIT** | Solar (Nowruz etc. via `PersianCalendarHolidays`), Islamic (with **`estimated` label** for moon-dependent dates), `fa_IR` names, `weekend={FRI}`, `start_year=1980`, static + custom Islamic overrides. Best-in-class. https://github.com/vacanza/holidays |
| npm `persian-holidays` 2.1.0 | ? | "unified calendar events engine", bilingual, fixed+relative events |
| npm `date-holidays` 4.0.1 | ? | worldwide incl. IR |
| **time.ir** | reference only | Iranian official calendar; the `holidays` lib cites archived time.ir pages |

⚠️ Islamic holidays are **moon-sighting dependent**; libraries must expose "estimated" — don't present an estimate as official. `holidays` does this properly (`estimated_label`).

### 4.5 RTL and Persian text shaping

- **Shaping**: HarfBuzz everywhere modern — Pango (GTK3/4), Qt (Qt Quick `Text` uses HarfBuzz). Persian joining/ligatures work out of the box. **`tofi`** explicitly depends on harfbuzz+pango, which is why it renders Persian well.
- **Bidi**: Pango (GTK) and Qt both run the Unicode bidi algorithm. Mixed Persian+Latin+digits is where bugs appear; test `«جلسه 14:30 با Ali»`.
- **Layout mirroring**: Qt Quick `LayoutMirroring.enabled` + `childrenInherit`; GTK4 `gtk_widget_set_direction(GTK_TEXT_DIR_RTL)`. QML `Text.alignment` should be `Text.AlignRight`/`Text.AlignHCenter` per-locale, not hard-coded.
- **Persian digits**: none of the libs do this automatically except Khayyam. Write one `toFaDigits()` helper (`۰۱۲۳۴۵۶۷۸۹`) and apply at render, never in storage.
- **Fonts**: 1 444 `:lang=fa` fonts present, incl. **Vazirmatn** (`/usr/share/fonts/vazirmatn/`), Vazir, Samim, Sahel, Shubbak, Morabba. Vazirmatn is the safe UI default (OFL-1.1); it has variable + RD (round-dot) variants.

---

## 5. Todos and notes

| Option | Storage | License | Read/write from a dashboard | Sync |
|---|---|---|---|---|
| **todo.txt** | plain text, 1 line/task | format is public domain; `todo.txt-cli` MIT | trivial (read/write file) | Syncthing / git |
| **Taskwarrior 3.6** | `~/.task/*.data` (SQLite-ish in v3) | **MIT** | use `task export` / `task … add` (JSON), or `tasklib` (Py, MIT) | `tasksh`, `task sync` (with server), Syncthing |
| **calcurse** | `~/.calcurse/` text | BSD-2 | `calcurse -a`, or parse | ical export |
| **Obsidian vault** | markdown + frontmatter | app: proprietary-ish (`LicenseRef-Obsidian`); **your notes: yours** | read/write `.md` directly; tasks as `- [ ]` lines; Dataview syntax optional | Syncthing / git / Obsidian Sync |
| **Joplin** | SQLite + attachments | AGPL-3 (app) | **Data API** (REST, token) or read SQLite read-only | Joplin Cloud / WebDAV |
| **Standard Notes** | encrypted | AGPL-3 | needs client/SDK; encrypted | their sync |
| **Local SQLite (own)** | yours | — | best control, worst interop | Syncthing |

For a *dashboard* (not a note app): 
- Todo: own SQLite/JSON **or** todo.txt for interop, plus optional **CalDAV VTODO** (Radicale supports VTODO natively; so does Nextcloud) so phone reminders work.
- Notes: markdown files in a directory (Obsidian-compatible) — cheap, greppable, syncable, and Obsidian is already installed for the heavy editing.

---

## 6. Media and system stats

| Domain | Primary interface | Ready-made | Notes |
|---|---|---|---|
| **Media** | **MPRIS over D-Bus** (`org.mpris.MediaPlayer2.*`) | `playerctl 2.4.1` (LGPL-3) CLI/`--follow`; Quickshell `Services.Mpris`; Astal `Mpris` | `playerctl metadata --format '{{artist}} – {{title}}'`, `playerctl --follow status` for event-driven updates. Album art via `mpris:artUrl` (file:// or http). |
| **Battery / power** | UPower D-Bus (`org.freedesktop.UPower`) | `upower 1.91.6`; Quickshell `Services.UPower`; Astal `Battery`, `PowerProfiles` | `PowerProfiles` (power-saver/balanced/performance) is a nice dashboard toggle |
| **Network** | NetworkManager D-Bus | `nmcli`, Quickshell `Networking`, Astal `Network` | Prefer the D-Bus/`Networking` API over scraping `nmcli` |
| **Audio** | PipeWire (+ WirePlumber) | `pw-dump`, `wpctl`, Quickshell `Services.Pipewire`, Astal `WirePlumber` | `PwNodePeakMonitor` for per-app meters |
| **CPU/RAM/disk** | `/proc`, `/sys` | `psutil 7.2.2` (BSD-3) | cheap; poll 1–2 s |
| **Temps/fans** | hwmon | `lm-sensors` (`sensors -j`) | JSON output is easy to parse |
| **GPU** | NVML / sysfs | `nvidia-smi` (**not installed**), `pynvml 13.0.1` | AMD/Intel → `/sys/class/drm/*/device/gpu_busy_percent`, `hwmon` |
| **All-in-one** | **`dgop`** (dux-gop 2.2.1, **MIT**) | CLI + REST/JSON + OpenAPI | "Stateless, cursor-based system and process monitoring", powers DMS's built-in CPU/RAM/GPU/temps. **Already installed** — using it avoids writing a stats daemon. |
| **Notifications** | `org.freedesktop.Notifications` | Quickshell `Services.Notifications`, Astal `Notifd`, `dunst`, `mako` | DMS already owns this daemon; a second one will fight it. |
| **Brightness** | logind/sysfs | `brightnessctl 0.5.1`, Quickshell? / Astal `Brightness` | |
| **Hyprland state** | `hyprctl` + `.socket2.sock` / Quickshell `Hyprland` | workspaces, toplevels, active window | `HyprlandEvent` + `GlobalShortcut` in Quickshell |

⚠️ **Only one notification daemon, one polkit agent, one idle daemon.** If DMS is running, a standalone dashboard must *not* re-register these — read state, don't own the bus name.

---

## 7. Config, persistence, layout

### 7.1 Format

| Format | Ecosystem fit | Notes |
|---|---|---|
| **TOML** | Rust (`toml`), Python (`tomllib`, stdlib 3.11+), Go, JS (`smol-toml`) | best human-edited config; **no schema standard** |
| **JSON** | Quickshell (`JsonAdapter`, `FileView`), everything | Quickshell's native path; no comments |
| **YAML** | Python/Go | indentation pain, but great for lists of widgets |
| **Lua** | **Hyprland 0.57 already uses it** | one fewer language if the dashboard config is Lua too; sandboxing concerns |
| **QML/JS** | Quickshell/Astal | config *is* code; hot reload for free |

Pragmatic pick for a Quickshell-based dashboard: **JSON (or TOML parsed by a tiny `Process`/JS shim) + JSON Schema for validation**, because `JsonAdapter` + `PersistentProperties` already exist. If you go GTK/Python: **TOML + `jsonschema`**.

### 7.2 Hot reload

- Quickshell: `FileView` with `watchChanges` (reloads on write) — this is the built-in path; `Reloadable`/`LazyLoader` for partial reloads.
- GIO: `Gio.File.monitor_file` (GTK/Qt-independent).
- Python: `watchdog` (inotify wrapper) or `inotify_simple`.
- Rust: `notify` crate.
- Hyprland: config reloads instantly on save (upstream README), `hyprctl reload`.

### 7.3 Schema / per-widget instances

Shape that works for every stack:

```jsonc
{
  "version": 1,
  "screen": "DP-1",              // or "all"
  "grid": { "columns": 12, "rows": 8 },
  "widgets": [
    { "id": "clock",   "type": "time",     "cell": {"x":0,"y":0,"w":3,"h":1}, "options": {"format24": true} },
    { "id": "cal",     "type": "calendar", "cell": {"x":0,"y":1,"w":4,"h":4}, "options": {"calendar":"jalali","weekStart":6} },
    { "id": "todo-1",  "type": "todo",     "cell": {"x":4,"y":1,"w":4,"h":4}, "options": {"source":"todo.txt"} }
  ]
}
```

Rules: `id` unique → state (scroll, filters, draft text) keyed by `id`; `type` → registry of QML components / GTK widgets; `cell` → grid, converted to pixels by one layout engine.

### 7.4 Layout engines

| Option | Stack | License | Fit |
|---|---|---|---|
| **QML `Grid`/`GridLayout` + drag handles** | Quickshell | LGPL/Qt | best: no JS dep, works with `Variants` |
| **CSS Grid + `grid-template-areas`** | web | — | great semantics, needs JS for drag |
| **gridstack.js 14.1.1** | web | MIT | mature drag/resize, touch support |
| **react-grid-layout 3.1.0** | React | MIT | breakpoints + persistence built in |
| **react-resizable-panels 4.27.7** | React | MIT | split panes, not free grid |
| **@dnd-kit/core 6.3.1** | React | MIT | accessible DnD primitives (bring your own grid) |
| **muuri 0.9.5** | web | MIT | masonry-ish packing, drag, filter |
| **QML `Drag`/`DropArea`** | Quickshell | — | built-in; adequate for card reordering |

For a 8–12 widget dashboard, hand-rolled QML `DragHandler` + a cell grid beats any library: you need snapping, collision, and per-screen persistence, and all three libraries assume a browser.

---

## 8. Reusable projects worth reading or reusing

| Project | License | Why it matters |
|---|---|---|
| **Quickshell** (quickshell-mirror/quickshell) | LGPL-3.0 | The framework. 3.3k★. Services + Io + PanelWindow. |
| **Dux Modular Shell** (duxlabs-dev/dux-shell, formerly DankMaterialShell) | **MIT** | Complete shell on Quickshell: **dashboard**, launcher/spotlight, control center, notifications, notepad, plugin registry, `dms ipc`, `dms -c <dir>` custom UI, per-screen variants. **Best reference and best host for a plugin.** |
| **dux-qt-runtime** | LGPL-3 (Quickshell fork) | Shows how to embed the Quickshell runtime in your own binary. |
| **dux-calendar** | MIT | CalDAV/Google/iCloud daemon in Quickshell+Go — reusable sync layer. |
| **dux-gop / dgop** | MIT | System+process stats with CLI/REST/JSON/OpenAPI. |
| **dux-search / dsearch** | MIT | bleve-backed filesystem search (launcher backend). |
| **Astal** (Aylur/astal) + **Astal4** | LGPL-2.1 | Service libs usable from any GI language; `astal4` docs. |
| **AGS** (Aylur/ags) | GPL-3.0 | Now just scaffolding for Astal+Gnim; read for the JSX/GJS pattern. |
| **Gnim** (Aylur/gnim) | MIT | JSX → GJS; useful if the team is JS-first. |
| **Ignis** (ignis-sh/ignis) | LGPL-2.1 | Python GTK4 layer-shell framework with batteries (services, utilities). **Being rewritten in Rust** (branch `rust-rewrite`) — API churn risk. |
| **Fabric** (Fabric-Development/fabric) | **AGPL-3.0** ⚠️ | Python **GTK3** widget system, signal-based, X11+Wayland; `fabric-cli` (Go) for launcher/IPC. Great DX, but AGPL is a hard constraint for some. |
| **hyprpanel** | — | AGS-based full bar/panel; good patterns for Hyprland integration. |
| **swayr** (`swayr`, `swayrbar`) | GPL-3.0 | Sway window switcher/bar — reference for tree/IPC-driven UI. |
| **Waybar** 0.16.0 (MIT) | MIT | `custom/` modules speak **JSON on stdout** — the cheapest way to prototype a widget data source before porting it into the dashboard. Also `waybar` is installed, so you can A/B test. |
| **hyprtoolkit** | BSD-3 | Hyprland's own C++ toolkit; watch it. |
| **matugen** 4.2.0 (GPL-2.0) | GPL-2.0 | Material You palettes from wallpaper → GTK/Qt/terminal configs. DMS already drives it; reuse instead of re-theming. |

**Unknown / could not verify:** the brief mentions "fabric (Fabric shell by AUX/??)" and "**fabric** GTK4 widgets". I found only `Fabric-Development/fabric` (Python, **GTK3**, AGPL-3) and `fabric-cli`. No "AUX" association and no GTK4 fabric. Treat the GTK4 claim as unverified.

---

## 9. Recommendation matrix

### 9.1 Stack choice for *this* machine

| Rank | Option | Why | Main risk |
|---|---|---|---|
| **1** | **Quickshell QML dashboard, shipped as a DMS plugin** (or `dms -c` custom shell) | Zero new runtime; inherits MPRIS/UPower/Pipewire/NM/weather/stats/dgop/theming/IPC/`Variants`; `JsonAdapter`+`PersistentProperties`; Hyprland `layer_rule` blur via own namespace; Jalali via `QCalendar` | DMS API churn (it just renamed from DankMaterialShell); QML/Qt Quick learning curve; plugin registry still young |
| **2** | **Standalone Quickshell shell** (`qs -p ~/.config/hyprboard`) | Same tech, no DMS coupling; clean-room `PanelWindow` + services | Must duplicate bar/notifications/idle or run alongside DMS (two shells = conflicting exclusive zones and notification daemons) |
| **3** | **GTK4 + gtk4-layer-shell + Astal4 (Vala/C or PyGObject)** | Reuse Astal services, real layer shell, strong RTL/Pango; Python = fastest iteration | Two runtimes (GTK+Astal), manual per-monitor windows, weaker theming integration with matugen |
| **4** | **Relm4 / gtk4-rs** | Memory + type safety, single binary | Slowest to iterate; you re-implement every service |
| **5** | **Ignis (Python GTK4)** | Battery-included Python framework (`ignis` has services, options, CLI) | Mid-rewrite to Rust → API churn; LGPL-2.1 fine |
| **6** | **eww** | 30-minute prototype | Cannot host todo editing / calendar grid / scrollable lists well |
| **7** | **Tauri/Wails + GTK3 layer shell** | Web skills, CSS layout, React grid libs | GTK3 + WebKitGTK hackery, memory, transparency/fractional-scale bugs |
| **✗** | Electron, Slint, Iced, egui, Flutter | No layer-shell client | Not viable |

### 9.2 Widget → data source picks

| Widget | Recommended source | Library/impl | Fallback |
|---|---|---|---|
| **Time** | system clock | Quickshell `SystemClock` / Qt `QTime` | `date` via `Process` |
| **Search/launcher** | in-dashboard search over `DesktopEntries` + files | Quickshell `DesktopEntries`, `Fuzzy`; or `dms ipc call launcher openQuery` | dmenu protocol to `fuzzel`/`rofi` |
| **App shortcuts** | `.desktop` files (XDG) | `DesktopEntry.icon/exec/name`; `gtk-launch`/`gio launch` | pinned list in config |
| **Todo** | local JSON/SQLite **or** `todo.txt` | file read/write + `FileView` watch | CalDAV **VTODO** (Radicale/Nextcloud) |
| **Calendar** | local `.ics`/vdir → CalDAV later | `ical.js`/`icalendar` + RRULE expansion; EDS if Google/MS needed | `dux-calendar` daemon |
| **Jalali layer** | conversion only | **`QCalendar::System::Jalali`** (Qt) / `jalaali-js` (JS) / `jdatetime` (Py) | ICU `persian` |
| **Holidays** | Iran | Python `holidays.Iran` (MIT, `fa_IR`, estimated flag) → export JSON for QML | `persian-holidays` npm |
| **Agenda** | ICS RRULE expansion for next 7 days | same as calendar | |
| **Notes** | markdown dir (Obsidian-compatible) | read/write `.md`, `- [ ]` tasks | Joplin Data API |
| **Weather** | **Open-Meteo** (+ its geocoding, `language=fa`) | plain `fetch`/`Process` curl → JSON | MET Norway, wttr.in |
| **Media** | MPRIS | Quickshell `Services.Mpris` / `playerctl --follow` | |
| **System stats** | **`dgop`** (installed) | `dgop` JSON/REST | `psutil` + `/proc` + hwmon |

### 9.3 Suggested architecture (option 1/2)

```
Hyprland 0.57 (Lua)
  ~/.config/hypr/dashboard.lua      # layer_rule(namespace), hl.bind toggles, exec-once
        │  (hyprctl eval / .socket2.sock)
Quickshell (or dux-qt-runtime via dms -c)
  shell.qml
   ├─ DashboardSurface.qml   PanelWindow{ layer: Top; namespace: "hyprboard"; focusable:false }
   │     └─ grid: widgets[] from config.json (JsonAdapter + FileView watch)
   ├─ widgets/ Time, Weather, Calendar, Agenda, Todo, Notes, Media, Stats, Launcher
   ├─ services/ WeatherService (Open-Meteo cache), CalendarService (ICS/CalDAV),
   │            TodoStore (file/SQLite), Jalali (QCalendar singleton)
   └─ IpcHandler  → hyprctl? no: `qs ipc`/DMS ipc for toggle, query
config: ~/.config/hyprboard/config.json  (JSON Schema validated)
state:  PersistentProperties (scroll, filters, drafts) keyed by widget id
theme:  matugen output → single palette singleton
```

Key correctness rules:
1. `namespace` unique → blur via one `hl.layer_rule`, `no_anim` if you animate positions yourself.
2. `keyboardFocus: None` while closed; `Exclusive` on the active monitor while open, so Esc, arrows, and the search field work. Release focus before hiding.
3. Input regions: while open, the full-screen surface captures clicks and empty space closes the board. If the user enables click-through mode, mask input to the cards with `Region` so desktop clicks still land.
4. Never own `org.freedesktop.Notifications` / polkit / idle while DMS runs.
5. Poll weather ≥10 min, stats 1–2 s, MPRIS event-driven, calendar 5 min + on `.ics` mtime change.

---

## 10. Unknowns, dead ends, failed fetches

| Item | Status |
|---|---|
| GitHub REST API | **Rate-limited** (60/h unauthenticated, exhausted). Used `raw.githubusercontent.com` + Arch/AUR RPC + upstream docs instead. Star counts for repos after the 17th request are missing. |
| Web search | `websearch` returned **HTTP 403**; DuckDuckGo lite served a bot challenge. No search-engine evidence was used. |
| crates.io API | Rate-limited/abuse-blocked after ~6 calls → Rust `ical`, `icalendar`, `serde`, `toml`, `notify`, `rrule` versions **unknown**. |
| wiki.hypr.land | Several guessed paths 404; real paths are lowercase (`/configuring/core/rules/layer-rules/`, `/configuring/core/advanced-configuration/{lua-utilities,using-hyprctl}/`, `/ipc/`). Wiki is also not fully crawlable (JS-rendered nav). |
| Quickshell docs | Nav-heavy HTML; `guide/distributing-configurations` and `guide/` returned 404 — **unknown** whether config distribution docs moved for 0.3.x. `WlrLayershell`/`PanelWindow`/service lists confirmed. |
| Electron fractional scaling + transparency on Hyprland 0.57 | **Not verified empirically**; the claims above are field-report level. Would need a test window. |
| `layer-shell-qt` license | Not re-checked (KDE, expected LGPL-2.1-or-later) — verify before shipping. |
| Albert / hyprlauncher D-Bus control API | **Unknown**. |
| "fabric GTK4 widgets" / "Fabric by AUX" | **Not found**; only GTK3 Fabric (AGPL-3) exists. |
| Rust Jalali crate quality | Low download counts; **no audit**. `QCalendar`/`jalaali-js` are safer. |
| Memory figures | **Estimates**, not measured on this box. |
| `dux-calendar` packaging | AUR + Flathub only; no Arch `extra` package (as of today). |
| `elephant` (walker backend) | Upstream README: **"Development is on hold."** Treat walker as at-risk. |
| `gtk4-layer-shell` on this box | **Not installed** (`extra/gtk4-layer-shell 1.3.0` available) → any GTK4 route needs an install step. |
| Hyprland `.socket.sock` freeze caveat | Confirmed by wiki: synchronous, 5 s timeout. Any dashboard IPC client must open/write/close per call. |
| Test coverage for Jalali leap edge cases | Recommend explicit tests for 1403/1404/1405 and `1404-12-30`. |

---

## 11. Link index

**Frameworks / shells**
- Quickshell — https://quickshell.org · https://github.com/quickshell-mirror/quickshell (LGPL-3.0)
- Quickshell docs (PanelWindow) — https://quickshell.org/docs/v0.3.0/types/Quickshell/PanelWindow
- Dux Modular Shell — https://github.com/duxlabs-dev/dux-shell · https://duxlabs.dev/docs (MIT)
- dux-qt-runtime — https://github.com/duxlabs-dev/dux-qt-runtime (LGPL-3)
- dux-calendar — https://github.com/duxlabs-dev/dux-calendar (MIT)
- dgop — https://github.com/duxlabs-dev/dux-gop (MIT) · docs https://duxlabs.dev/docs/dgop
- dsearch — https://github.com/duxlabs-dev/dux-search (MIT)
- Astal — https://github.com/Aylur/astal · https://aylur.github.io/astal/guide/libraries/references (LGPL-2.1)
- AGS — https://github.com/Aylur/ags · https://aylur.github.io/ags
- Gnim — https://github.com/Aylur/gnim (MIT)
- eww — https://github.com/elkowar/eww · https://elkowar.github.io/eww (MIT)
- Ignis — https://github.com/ignis-sh/ignis · https://ignis-sh.github.io/ignis (LGPL-2.1)
- Fabric — https://github.com/Fabric-Development/fabric · https://wiki.ffpy.org (AGPL-3.0)
- hyprtoolkit — https://github.com/hyprwm/hyprtoolkit (BSD-3)

**Layer shell**
- wlr-layer-shell protocol — https://wayland.app/protocols/wlr-layer-shell-unstable-v1
- gtk4-layer-shell — https://github.com/wmww/gtk4-layer-shell · docs https://wmww.github.io/gtk4-layer-shell/ (MIT)
- gtk-layer-shell (GTK3) — https://github.com/wmww/gtk-layer-shell (MIT)
- Rust bindings — https://github.com/pentamassiv/gtk4-layer-shell-gir
- LayerShellQt (KDE) — https://invent.kde.org/plasma/layer-shell-qt

**Hyprland**
- IPC docs — https://wiki.hypr.land/ipc/
- hyprctl — https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/
- Lua utilities — https://wiki.hypr.land/configuring/core/advanced-configuration/lua-utilities/
- Layer rules (blur/ignore_alpha/xray) — https://wiki.hypr.land/configuring/core/rules/layer-rules/
- Repo — https://github.com/hyprwm/Hyprland (BSD-3)
- hyprlauncher — https://github.com/hyprwm/hyprlauncher (BSD-3)
- plugins — https://github.com/hyprwm/hyprland-plugins (BSD-3)

**Launchers**
- rofi — https://github.com/davatorium/rofi (MIT)
- wofi — https://hg.sr.ht/~scoopta/wofi (GPL-3.0)
- fuzzel — https://codeberg.org/dnkl/fuzzel (MIT)
- tofi — https://github.com/philj56/tofi (MIT)
- walker — https://github.com/abenz1267/walker · https://benz.gitbook.io/walker/ (GPL-3.0)
- elephant — https://github.com/abenz1267/elephant (GPL-3.0, dev on hold)
- anyrun — https://github.com/Kirottu/anyrun (GPL-3.0)
- sherlock — https://github.com/MarcoMendonca/sherlock-launcher (GPL-3.0)
- ulauncher — https://github.com/Ulauncher/Ulauncher (GPL-3.0)
- albert — https://github.com/albertlauncher/albert (GPL-3.0)

**Calendar / time**
- Qt `QCalendar` (Jalali) — https://doc.qt.io/qt-6/qcalendar.html
- Qt Quick RTL — https://doc.qt.io/qt-6/qtquick-positioning-righttoleft.html
- ical.js — https://github.com/kewisch/ical.js (MPL-2.0)
- icalendar (Py) — https://github.com/collective/icalendar
- Radicale — https://github.com/Kozea/Radicale (GPL-3.0) · https://radicale.org
- khal — https://github.com/pimutils/khal (MIT) · vdirsyncer — https://github.com/pimutils/vdirsyncer (BSD-3)
- EDS — https://gitlab.gnome.org/GNOME/evolution-data-server (LGPL-2.1) · docs https://gnome.pages.gitlab.gnome.org/evolution-data-server/
- jalaali-js — https://github.com/jalaali/jalaali-js (MIT)
- jdatetime — https://github.com/slashmili/python-jalali (MIT)
- holidays (Iran) — https://github.com/vacanza/holidays (MIT)
- Nominatim — https://nominatim.org

**Data**
- Open-Meteo — https://open-meteo.com/en/docs · terms https://open-meteo.com/en/terms · geocoding https://open-meteo.com/en/docs/geocoding-api
- MET Norway — https://api.met.no/doc/
- wttr.in — https://github.com/chubin/wttr.in
- OpenWeatherMap — https://openweathermap.org/api
- playerctl — https://github.com/altdesktop/playerctl (LGPL-3.0)
- psutil — https://github.com/giampaolo/psutil (BSD-3)
- matugen — https://github.com/InioX/matugen (GPL-2.0)

**Layout libs**
- gridstack.js — https://github.com/gridstack/gridstack.js (MIT)
- react-grid-layout — https://github.com/react-grid-layout/react-grid-layout (MIT)
- react-resizable-panels — https://github.com/bvaughn/react-resizable-panels (MIT)
- dnd-kit — https://github.com/clauderic/dnd-kit (MIT)
- muuri — https://github.com/haltu/muuri (MIT)
- Waybar custom modules — https://github.com/Alexays/Waybar/wiki/Module:-Custom (MIT)
