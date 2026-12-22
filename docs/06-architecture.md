# Architecture and implementation plan

Status: rewritten 2026-12-22 for the **normal application** concept. The previous revision of this
document described a Quickshell layer-shell overlay; that design is superseded. See
[08 - Decisions](08-decisions.md).

Assumptions:

- The app is an ordinary Qt window: fullscreen on an assigned workspace, minimizable, alt-tabbable.
- Hyprland 0.57+ is the first target. Other desktops and X11 are out of scope for v1.
- DMS/Dux Shell 2.2.1 is present on the reference machine and owns notifications, Polkit, idle and
  lock. The app is additive and must not claim those roles.
- `hyprboard` is an internal identifier only. The public name is unresolved (ADR-007).

---

## 1. What the requirements actually constrain

| Requirement | Consequence |
| --- | --- |
| Normal window, not a shell | Qt/GTK window, not layer-shell. No bar, tray, notification daemon, or Polkit agent. |
| Fullscreen on a dedicated workspace | Compositor rule, not app code. The app cannot choose its workspace or monitor. |
| Minimize / restore / stay open | Ordinary window lifecycle. No focus-stealing hacks. |
| Clicking a shortcut opens apps elsewhere | Compositor dispatch. The app shells out to a `Platform` adapter. |
| Screensaver-like board | A second window on a special workspace, plus an idle timer. Never a lock surface. |
| Persian/RTL/Jalali first-class | Affects the toolkit choice, not just strings. |
| User-arranged widgets | A real grid model with spans, persistence and collision handling. |

Two hard limits follow, and the architecture is built around them rather than pretending otherwise:

1. A client cannot place itself on a workspace, pick a monitor, or force another app onto a
   workspace. Those are compositor policies. Ship config and a `doctor` command.
2. A normal window cannot draw over the current workspace. Ambient mode works by living on a
   **special** workspace, which the compositor renders above the active one without switching.

---

## 2. Stack decision

| Layer | Choice | Why |
| --- | --- | --- |
| UI | Qt Quick (QML) | Declarative per-property animation, native RTL, real toplevel window |
| Logic | C++20, `QObject` models exposed to QML | Board state stays out of JavaScript |
| Qt floor | 6.8 LTS for distribution; 6.11 inside Flatpak; 6.12 on the dev box | Widest LTS baseline; guard newer APIs |
| Services | KF6: `KIdleTime`, `KCoreAddons` (`KDBusService`), `KCalendarCore` | All in `org.kde.Platform`, LGPL, dynamic linking |
| Persistence | JSON layout/settings; SQLite for notes, todo and event cache | Config hand-editable and diffable; user data queryable |
| Calendar | `KCalendarCore` over local `.ics`; `vdirsyncer` for sync | No OAuth, no provider backends in v1 |
| Weather | Open-Meteo + Nominatim geocoding | No key, cache last good response |
| Build | CMake + `qt_add_qml_module` | Gives `qmllint`, `qmlcachegen`, standard 6.x tooling |
| Packaging | AUR, tarball, Nix flake, Flatpak | See §13 |

### Rejected stacks

| Option | Why not |
| --- | --- |
| Quickshell | Shell runtime built around layer-shell; buys nothing for a normal window; LGPL-3; Hyprland-centric |
| GTK4 + libadwaita | `GtkGridView` is a scrolling index view with no spans, so the grid is hand-built anyway; weaker animation; no native Jalali |
| Qt Widgets | No declarative animation; stylesheets cannot express the visual language. Keep as a fallback for accessibility-critical dialogs |
| Slint | No base text direction, no bidi editing — fails Persian. Licence requires attribution |
| Electron / Tauri | Browser engine floor of 150-300 MB contradicts the native pitch |
| Fork a shell (DMS, Noctalia, Caelestia, end-4) | Those are full desktops. Extracting a board means owning the shell |

### Verified facts behind the choice

- `QCalendar::System::Jalali` converts `2026-12-22` to `1405-10-01`.
- `QLocale(Persian, Iran)` produces `۱٬۲۳۴٬۵۶۷` and `۱ دی ۱۴۰۵`.
- `QTextLayout` shapes `سلام دنیا` into one glyph run with Vazirmatn.
- `setMarkdown(MarkdownDialectGitHub)` renders tables, which covers notes preview.
- Memory floor, offscreen: empty QML window 59 MB; a 60-card 3840×2160 grid 123 MB.

Jalali, Persian digits and shaping are native. No `jalaali-js` port, no `libjalali`, no JS date math.

---

## 3. Process model

One process, one window per mode. No daemon.

```
hyprboard                       normal launch: home board window
hyprboard --ambient             second instance: ambient window on special:ambient
hyprboard show|toggle|hide      talk to the running instance over D-Bus, else start one
hyprboard settings              settings window
hyprboard doctor                print the Hyprland config this app needs
```

- `KDBusService` provides single-instance and D-Bus activation, with a `QLocalServer` fallback.
- `hyprboard show` activates the existing instance; it does not spawn a second board.
- The ambient instance is separate on purpose: it has its own window, its own workspace and its
  own title, so one window rule cannot confuse the two roles.
- A crash takes down one window. Hyprland and the session are unaffected.

```
Hyprland
  └─ hyprboard (home)      normal window, fullscreen, name:home
  └─ hyprboard (ambient)   normal window, fullscreen, special:ambient
       ├─ BoardModel -> WidgetInstance list
       ├─ GridGeometry   cell <-> pixel, snap, collision, RTL mirror
       ├─ WidgetRegistry built-in descriptors
       └─ services: Idle, Calendar, Weather, Note/Todo, Theme, Platform
```

Timers are gated on window visibility. A hidden or minimized board does not poll, except a 60 s
clock.

---

## 4. Repository layout

```
hyprboard/
├─ CMakeLists.txt
├─ src/
│  ├─ main.cpp
│  ├─ app/
│  │  ├─ Application.{h,cpp}     # Home | Ambient, window lifecycle
│  │  ├─ SingleInstance.{h,cpp}  # KDBusService + QLocalServer fallback
│  │  └─ Cli.{h,cpp}             # show|toggle|hide|ambient|settings|doctor
│  ├─ board/
│  │  ├─ BoardModel.{h,cpp}      # ordered WidgetInstance list, add/remove/move
│  │  ├─ WidgetInstance.{h,cpp}  # typeId, col,row,colSpan,rowSpan, settings
│  │  ├─ GridGeometry.{h,cpp}    # pure math: cell->pixel, snap, collision, mirror
│  │  └─ LayoutStore.{h,cpp}     # JSON, per-column-count, atomic write
│  ├─ widgets/
│  │  ├─ WidgetRegistry.{h,cpp}  # built-in descriptors (v1)
│  │  └─ ManifestLoader.{h,cpp}  # reserved for v2; not shipped
│  ├─ services/
│  │  ├─ IdleService.{h,cpp}     # KIdleTime, ambient trigger, media exception
│  │  ├─ CalendarService.{h,cpp} # KCalendarCore, .ics watch
│  │  ├─ WeatherService.{h,cpp}  # QNetworkAccessManager + Open-Meteo
│  │  ├─ NoteStore.{h,cpp}       # JSON/Markdown now, SQLite later
│  │  └─ Theme.{h,cpp}           # palette, font scale, RTL flag
│  └─ platform/
│     ├─ Platform.h              # placeOnWorkspace, openOnWorkspace, capabilities
│     ├─ HyprlandAdapter.cpp     # hyprctl / IPC socket
│     └─ GenericAdapter.cpp      # degraded: plain launch, no workspace control
├─ qml/
│  ├─ Main.qml
│  ├─ Board/{BoardView,WidgetFrame,DragPreview,GridGhost,ResizeHandles}.qml
│  ├─ Ambient/AmbientView.qml
│  ├─ Widgets/{Clock,Weather,Calendar,Agenda,Todo,Notes,Shortcuts,Search}.qml
│  └─ Settings/{SettingsWindow,WidgetPicker}.qml
├─ data/
│  ├─ org.hyprboard.Board.desktop
│  ├─ org.hyprboard.Board.metainfo.xml
│  └─ presets/default.json
├─ packaging/{aur,flatpak,nix}/
└─ tests/{unit,gui}/
```

Rule: `qml/` holds no business logic; `src/` holds no visual constants. The board model is the
single source of truth.

User state never lives in the checkout:

```
~/.config/hyprboard/config.json         settings + layout
~/.local/share/hyprboard/hyprboard.db   notes, todo, event cache (when SQLite lands)
~/.cache/hyprboard/                     weather, geocoding, generated palettes
```

---

## 5. Window and Hyprland integration

### 5.1 What the app does, what the compositor does

| Action | Owner | Mechanism |
| --- | --- | --- |
| Fullscreen | app | `Window.visibility = Window.FullScreen` |
| Land on `name:home` at login | compositor | `window_rule { workspace = "name:home silent" }` |
| Ambient overlay | compositor + app | ambient instance on `special:ambient`, toggled |
| Open a shortcut app elsewhere | compositor | `hl.dsp.exec_cmd(cmd, { workspace = "emptyn silent" })` |
| No chrome, no gaps | compositor | window and workspace rules |
| Focus return after ambient | compositor | `setSpecialWorkspace(nullptr)` restores the last focused window |
| Keep out of the task switcher | — | **not supported.** Hyprland has no skip-taskbar concept, only `tag` for shell-side filtering |

The app ships the config, it does not edit it:

```sh
hyprboard doctor            # check what is present, report differences
hyprboard setup --print     # print the exact snippet for this Hyprland version
```

`setup --print` never rewrites a user config. The README tells users to paste the block.

### 5.2 Hyprland 0.57 Lua configuration

```lua
-- Home board: a normal window on a persistent named workspace.
hl.window_rule({
    name = "hyprboard-home",
    match = { class = "^(hyprboard)$" },
    workspace = "name:home silent",   -- do not switch to it on spawn
    fullscreen = true,
    no_initial_focus = true,          -- restarting must not yank the user out of work
    suppress_event = "activate activatefocus",
    no_blur = true, no_dim = true, no_shadow = true, no_border = true,
    decorate = false,
})

-- Ambient board: same binary, second instance, special workspace so it can be
-- toggled over the current workspace without switching.
hl.window_rule({
    name = "hyprboard-ambient",
    match = { class = "^(hyprboard)$", title = "^HyprBoard Ambient$" },
    workspace = "special:ambient silent",
    fullscreen = true,
    no_initial_focus = true,
    suppress_event = "activate activatefocus",
    idle_inhibit = "none",
    no_blur = true, no_dim = true, no_shadow = true, no_border = true,
    decorate = false,
})

hl.workspace_rule({
    workspace = "name:home", persistent = true,
    gaps_in = 0, gaps_out = 0, no_border = true, no_rounding = true,
    no_shadow = true, decorate = false,
})

hl.bind("SUPER + 1", hl.dsp.focus({ workspace = "name:home" }))
hl.bind("SUPER + D", hl.dsp.exec_cmd("hyprboard show"))
hl.bind("SUPER + grave", hl.dsp.workspace.toggle_special("ambient"))
```

Notes verified against Hyprland 0.57.2 source:

- `fullscreen = true` maps to `FSMODE_FULLSCREEN`, covering the whole logical box. It hides
  layer-**top** surfaces (the DMS bar) and keeps the overlay layer (notifications).
- `"… silent"` must be the last token and requires the explicit workspace string.
- `pin` cannot be combined with tiled fullscreen; `binds:allow_pin_fullscreen` defaults to false.
- `toggle_special` takes the bare name (`"ambient"`); every other dispatcher wants
  `special:ambient`.
- A special workspace is destroyed when its last window unmaps (`misc:close_special_on_empty`).
  The ambient instance must therefore stay resident.
- A named normal workspace needs `persistent = true` to survive being empty.

### 5.3 Launching apps from the board

```lua
-- bind provided by the user, or run by the app through the Platform adapter
hl.dispatch(hl.dsp.exec_cmd(app_command, { workspace = "emptyn silent" }))
hl.dispatch(hl.dsp.focus({ workspace = "emptyn" }))
```

`empty`, `emptym` and `emptyn` are source-supported workspace selectors meaning first free, same
monitor, next free. They are undocumented on the wiki, so `doctor` probes them and falls back to a
numbered workspace if they fail.

Gotchas the adapter must handle:

- `misc:initial_workspace_tracking` defaults to 1: a child process keeps opening on the parent's
  workspace for ~10 s. Always pass an explicit `workspace` rule when launching from the board.
- Inline `exec_cmd` rules match the spawned PID. Apps that fork or hand off to an existing instance
  lose the rule, so a `class`-keyed window rule acts as fallback.
- `exec_cmd` runs through a shell; `exec_raw` does not. Use `exec_cmd` for anything with arguments.

### 5.4 Startup

- A systemd user unit (`hyprboard.service`) or one `exec-once` line starts the board.
- `hl.on("hyprland.start")` is for compositor glue only. Do not put a blocking wait in it.
- On this machine, add `require("hyprboard")` after the DMS window rules. Never write inside the
  `DMS_STARTUP_BEGIN` / `DMS_STARTUP_END` markers.

---

## 6. Grid model

A board is a column/row grid of base cells. Widgets store **spans in a fixed 12×8 logical grid**,
never pixels.

```json
{ "id": "w_clock", "type": "clock", "col": 0, "row": 0, "colSpan": 3, "rowSpan": 2,
  "settings": { "format": "24h", "calendar": "jalali", "seconds": false } }
```

```
cw = (width  - 2*margin - (cols-1)*gap) / cols
ch = (height - 2*margin - (rows-1)*gap) / rows
rect(c,r,cs,rs) = (margin + c*(cw+gap), margin + r*(ch+gap),
                   cs*cw + (cs-1)*gap,  rs*ch + (rs-1)*gap)
```

Because the grid is fixed, a span is a fraction of the usable area: a 3-column card is 25% of the
width, a 2-row card is 25% of the height. That is the property that makes a layout survive resolution
changes, fractional scaling and a changed bar height. Nisfere stores the same idea as floats in
0..1 of the room; this project stores it as integer cells, which is easier to hand-edit and gives
snapping for free.

### 6.1 Do not use GridView

`GridView` is a scrolling, index-linear view: item N goes where the flow puts it. Dashboard cards
have column, row and spans, and the board does not scroll. Use a `Repeater` over the model and bind
each card's geometry to `GridGeometry::rect()`, with a `Behavior` on `x`, `y`, `width` and `height`
so drops and reflows animate.

Precedent: Plasma's desktop containment persists applet geometry per resolution
(`ItemGeometries-1920x1080`) instead of deriving position from a view index, and even its
`FolderView` computes drop cells on top of its `GridView`.

### 6.2 Drag, resize and collision

- Drag: `DragHandler` moves a ghost; on release, snap with
  `col = round((x - margin) / (cw + gap))`, clamp the span to the grid, then test collisions.
- Collision policy: **reject and animate back**. Auto-reflow (push neighbours down) fights the user;
  offer it later as an explicit "tidy" action, not as drop behaviour.
- Resize: corner handles only in v1. Minimum size comes from the widget descriptor.
- Keyboard: `Tab` cycles cards, arrows move the focused card in edit mode, `Alt+Arrow` resizes,
  `Delete` removes, `Ctrl+D` duplicates.
- Persistence: debounce 300 ms, write atomically (`config.json.tmp` then rename).

Edit mode follows patterns that already work in shipped projects:

- **Dimmed state with chrome.** The board dims, cards get a highlight border, and the drag surface
  sits *above* the widget's own buttons, so dragging never presses a button. Nisfere does exactly
  this at 0.35 opacity.
- **One exit.** `Esc` leaves edit mode; there is no second hidden gesture.
- **Config is truth, the GUI writes overrides.** niri-dash and Noctalia converged on this
  independently. The file stays hand-editable; the UI never owns state the file cannot express.
- **Snap to edges and centre first, then the grid.** Edge alignment matters more than cell
  quantisation for a board that looks composed.
- **Allowed shapes per widget.** A calendar that can be resized to 1×1 is a bug. Descriptors declare
  allowed aspect classes (`square`, `wide`, `tall`, `any`) so the grid refuses nonsense.

### 6.3 RTL, precisely

Mirror the **column index inside `GridGeometry`**, not `LayoutMirroring` on the board root.
Mirroring the root flips both `x` and the drag delta, and they cancel out. Widget *contents* mirror
via `LayoutMirroring.enabled`, which is correct there.

### 6.4 Persistence key

Key layouts on **column count** (`"12x8"`, `"6x8"`), not pixel resolution. Resolution and scale
changes keep the same layout because the grid is fractional; only a genuinely narrower board (a
portrait monitor or a small window) switches to the 6-column layout. Two 1080p monitors share one
file, and an ultrawide reshapes the same cells instead of inventing a second layout. Users who want a
different arrangement there can add an aspect override (`"21x9"`); the default is one file.

### 6.5 Default board

| Widget | col | row | colSpan | rowSpan |
| --- | ---: | ---: | ---: | ---: |
| Clock | 0 | 0 | 4 | 2 |
| Weather | 4 | 0 | 3 | 2 |
| Search | 7 | 0 | 5 | 1 |
| Shortcuts | 7 | 1 | 5 | 1 |
| Todo | 0 | 2 | 4 | 4 |
| Calendar | 4 | 2 | 4 | 4 |
| Notes | 8 | 2 | 4 | 2 |
| Agenda | 8 | 4 | 4 | 2 |

At 6 columns the same widgets stack in reading order. The preset is a JSON file, not code.

---

## 7. Widget contract

v1 ships **built-in widgets only**. Each is described by a C++ descriptor:

```cpp
struct WidgetDescriptor {
    QString id;            // "clock"
    QString name;          // translated
    QSize   minCells{2,2};
    QSize   defaultCells{3,2};
    AspectSet allowedShapes;     // square | wide | tall | any
    QUrl    qmlSource;     // qrc:/widgets/Clock.qml
    QJsonObject defaultSettings;
    QJsonObject settingsSchema;  // generates the settings form
};
```

The registry is a `QAbstractListModel` consumed by the picker and the board. Settings forms are
generated from a small schema (`string`, `number`, `bool`, `enum`, `color`), so adding a widget does
not require writing a settings page.

Widget QML receives:

| Property | Meaning |
| --- | --- |
| `settings` | live settings object; writes go through `WidgetHost::set` |
| `editing` | true in edit mode; disable hover and launch actions |
| `active` | false when the window is hidden or minimized; stop timers |
| `palette` | theme tokens (surface, on-surface, primary, radius, font sizes) |
| `locale` | `fa_IR`, `en_US`; also exposes `isRtl` |

`WidgetHost` is the only bridge to the app: `set`, `openApp`, `openUrl`, `now`, `refresh`,
`notify`. No widget touches services directly.

### 7.1 The command widget is the escape hatch

Instead of a plugin API, ship one widget that runs a command on an interval and renders stdout as
text or as a single line of JSON:

```json
{ "output": "42", "command": "~/.local/bin/my-status", "interval": 300, "format": "text" }
```

That covers most "put my own thing on the board" requests with no API promise and no sandbox
fiction. QML plugins are unsandboxed by construction; adding a manifest would only add the
appearance of a boundary.

Out-of-tree QML loading (`QQmlComponent::isError()`, per-widget error isolation) exists in Qt and is
reserved for v2. It is not designed now, because an API with three users is all API and no users.

---

## 8. Services and data

| Widget | Source | Refresh | Notes |
| --- | --- | --- | --- |
| Clock | `QDateTime` | 1 s while visible | Digital/analog, Persian digits, Jalali + Gregorian |
| Weather | Open-Meteo + Nominatim | 10 min; cache 60 min | No key; show "updated X min ago" |
| Search | `.desktop` index, math parser, `xdg-open` | on keystroke | Apps first; defer if it cannot beat rofi/fuzzel |
| Shortcuts | `.desktop` parsing | on directory change | `QFileSystemWatcher`; icon from theme |
| Todo | JSON/Markdown, SQLite later | on write | `- [ ]` lines; no sync |
| Notes | Markdown files | on write | Preview via Qt Markdown; no WYSIWYG |
| Calendar | `KCalendarCore` over `.ics` | 5 min + `inotify` | Month + agenda; read-only |
| Command | `QProcess` | user interval | stdout text or one JSON line |

Calendar is the risky service: read-only `.ics` only in v1, `vdirsyncer` for sync, no OAuth, no
CalDAV write. Recurrence support comes from `KCalendarCore`, which is more complete than a
hand-rolled parser and is already in the Flatpak runtime.

Weather terms: Open-Meteo's free tier is for non-commercial use; cache aggressively, identify the
client, and document that a commercial deployment needs a paid plan. Nominatim requires an
identifying User-Agent and at most one request per second.

---

## 9. Theming, RTL and Persian

- **Palette:** built-in themes plus optional wallpaper extraction. Generate surface,
  surface-variant, primary and on-* tokens with contrast checks. A Matugen template is optional, not
  a dependency.
- **Materials:** translucent cards, 1 px inner border, soft shadow, 20-24 px radius. The compositor
  draws the blur; QML draws the tint.
- **Typography:** Vazirmatn for Persian, Inter for Latin, both OFL and bundled. Tabular numerals for
  clocks.
- **RTL:** mirror column indices in `GridGeometry`; mirror widget contents with `LayoutMirroring`.
  Per-board "mirror layout" switch for users who want the visual mirrored in both locales.
- **Jalali:** `QCalendar::System::Jalali` from C++, exposed to QML through a `QObject` facade. Week
  starts Saturday in `fa_IR`. Gregorian is a secondary line, never a replacement.
- **Numbers:** `QLocale(fa_IR).toString(int)` for Persian digits. No custom digit maps.

---

## 10. Ambient mode and idle

### 10.1 Policy

Ambient is a **mode of the app**, not a lock screen. It never authenticates, never claims
`ext-session-lock`, and never draws over a lock surface.

```
idle 10 min  -> show special:ambient, hide private widgets
idle 20 min  -> the existing lock policy runs (DMS here, hyprlock elsewhere)
input        -> hide special:ambient, or stay covered by the lock surface
```

Ambient renders the **same widgets as the board**, through the same model, with a different profile:
a visibility allowlist, larger type, no interactive chrome, and content that is useful from across a
room. There is no separate screensaver format and no separate data path.

Precedent worth copying: omarchy-screensafe owns its renderer, borrows the compositor's idle timer,
ships its content as data, and hash-binds approval for video. Copy the ownership split — the app
draws, the compositor and the lock client decide when — not the screensaver packs. Its frame-safety
work (flashing limits, confined workers) is the right bar for anything animated in ambient mode.

### 10.2 Idle source

`KIdleTime` with the `ext-idle-notify-v1` backend. Create one notification at the ambient timeout,
obeying inhibitors so video playback does not trigger the board. Do not use logind `IdleHint`: it is
set by the session, not by the app.

On this machine DMS owns idle and lock. Installing `hypridle` beside it would create two policies
and two lock callers, so the app reads idle itself and leaves lock alone.

### 10.3 Suppression

There is no XDG Inhibit portal on Hyprland with XDPH today. The app therefore checks MPRIS
`PlaybackStatus` and refrains from entering ambient while media is playing, and honours its own
`idle_inhibit` window rule.

### 10.4 Security

- Ambient excludes notes, todo text and calendar titles by default. Each widget opts in.
- Ambient suspends on `LockedHint`.
- Ambient never inhibits idle or DPMS.
- With `misc:session_lock_xray = false` (default), the board is not rendered under a lock.

---

## 11. Performance budget

| Metric | Target | Basis |
| --- | --- | --- |
| Cold start to first frame | < 800 ms | Qt Quick startup |
| Open/close animation | 180-240 ms at 60 fps | `Behavior` on opacity/scale |
| Drag/resize | 60 fps at 1440p | geometry-only changes, no relayout |
| Idle RSS, hidden | < 90 MB | measured QML floor ~59 MB |
| Open RSS, 8 widgets | < 160 MB | measured 60-card 4K grid 123 MB |
| CPU, hidden or minimized | ~0% | timers gated on visibility |
| CPU, visible idle | < 1% | clock only |

Rules: no polling while hidden, no per-widget 60 Hz timers, cache network responses, lazy-create
heavy widgets, avoid `ShaderEffect` on every card, measure with `ps_mem` and Qt frame timing.

---

## 12. Security

- No telemetry, no accounts, no cloud sync in v1.
- Secrets, if any, live in `~/.config/hyprboard/secrets.json`, mode `0600`, never logged.
- Launching apps uses parsed `.desktop` `Exec` values, never `sh -c` with interpolated user text.
- URLs are validated (`http`/`https`) before `xdg-open`.
- `.ics` and note content is rendered as plain text or Markdown, never injected into QML.
- The command widget runs a command the user wrote. Say so in the widget description.

---

## 13. Packaging

| Channel | Status | Notes |
| --- | --- | --- |
| AUR | primary | `-git` plus a release `PKGBUILD`; this audience is on Arch |
| Release tarball | primary | works on any distro with Qt 6.8+ |
| Nix flake | secondary | overlay + Home Manager module |
| Flatpak | reach | Qt 6.11 inside `org.kde.Platform`; compositor IPC and host launching degrade |

Do not use `flatpak-spawn --host` in v1: it is a broad permission and a Flathub review flag. Do not
publish a distribution matrix that CI has not built.

---

## 14. Roadmap

| Milestone | Scope | Estimate |
| --- | --- | --- |
| M0 | Research, decision, architecture (this document) | done |
| M1 | Window, CLI/D-Bus, config store, theme tokens, static grid, clock, shortcuts | 1-2 weeks |
| M2 | Edit mode: drag, resize, snap, collision, picker, schema settings, breakpoints | 1-2 weeks |
| M3 | Todo, notes, calendar + agenda, Jalali, RTL, `.ics` | 2-3 weeks |
| M4 | `doctor`, Hyprland adapter, launch-on-workspace, weather, command widget | 1-2 weeks |
| M5 | Ambient mode, idle, privacy allowlist, packaging, accessibility pass | 1-2 weeks |

MVP is M1-M3 plus `doctor` and weather. Ambient is v1.0, not v0.1: it carries the security and idle
risk and should not block the first usable board.

---

## 15. Testing

- **Unit (C++):** `GridGeometry` snap/collision/mirror, config migration, Jalali conversion against
  known dates, `.ics` parsing, `.desktop` `Exec` field codes.
- **GUI:** run under a headless compositor for CI (`weston --backend=headless` or a nested
  Hyprland), capture frames, assert non-blank and correct grid geometry.
- **Locale:** screenshot tests under `LANG=fa_IR`, with Gregorian ISO as the stored source of truth.
- **Manual matrix:** Hyprland 0.57 only in v1; 1 and 2 monitors; 100% and 150% scale; RTL; dark and
  light; no network; missing font.
- **Performance:** `ps_mem`, frame timing while dragging, CPU while hidden.

---

## 16. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| App cannot place itself or other apps | `Platform` interface + `doctor`; degraded mode is a plain fullscreen window that still works |
| Hyprland rule churn | Rules live in user config, not app code; version-probe and print, never rewrite |
| Special workspace destroyed when empty | Ambient instance stays resident; `doctor` reports it |
| Qt Quick accessibility is opt-in | `Accessible.role/name/onPressAction` on every interactive item; Orca pass before v1 |
| Ambient leaks private content | Allowlist excludes private widgets; suspend on `LockedHint`; documented |
| Flatpak lags Qt and sandboxes IPC | Baseline 6.8, CI builds in the runtime, no host spawn, documented degradation |
| Grid/RTL regressions | Mirror in the model, unit-test the math, Persian screenshot tests |
| Scope creep into a shell | ADR-001: no bar, tray, notifications, Polkit or lock, ever |
| Name collision | ADR-007: decide before publishing |

---

## 17. Must test before promising anything

1. A fullscreen normal window on `special:ambient` covers the bar and the previous workspace, and
   toggling it off restores focus. (Source says yes; not run on a live session.)
2. `workspace = "N silent"` and `emptyn` behave as documented, and
   `misc:initial_workspace_tracking` does not drag later windows back.
3. Ambient fires before the DMS lock, exactly one lock screen appears, and input dismisses ambient
   without unlocking.
4. Orca reads the board on Hyprland.
5. Real GL memory at 4K with a full board.
6. Actual Qt versions in each target distribution.
