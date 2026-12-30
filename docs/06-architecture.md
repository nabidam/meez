# Architecture and implementation plan

Status: rewritten 2026-12-22 for the **normal application** concept, then revised after two external
reviews (ambient deferred, one process, spikes first). The previous revision of this document
described a Quickshell layer-shell overlay; that design is superseded. See
[08 - Decisions](08-decisions.md).

Assumptions:

- The app is an ordinary Qt window: fullscreen on an assigned workspace, minimizable, alt-tabbable.
- Hyprland 0.57+ is the first target. Other desktops and X11 are out of scope for v1.
- DMS/Dux Shell 2.2.1 is present on the reference machine and owns notifications, Polkit, idle and
  lock. The app is additive and must not claim those roles.
- **v1 has one process, one window and one role: the home board.** Ambient is deferred (ADR-008).
  If it returns, it is a second window in the same process (ADR-009).
- v1 targets **one configured monitor**. Ambiguous or multi-monitor setups are reported by `doctor`.
- The binary is `meez`, the application id is `org.meez.Board` (ADR-007, name re-opened).

---

## 1. What the requirements actually constrain

| Requirement | Consequence |
| --- | --- |
| Normal window, not a shell | Qt/GTK window, not layer-shell. No bar, tray, notification daemon, or Polkit agent. |
| Fullscreen on a dedicated workspace | Compositor rule, not app code. The app cannot choose its workspace or monitor. |
| Minimize / restore / stay open | Ordinary window lifecycle. No focus-stealing hacks. |
| Clicking a shortcut opens apps elsewhere | Compositor dispatch. The app shells out to a `Platform` adapter and focuses only after the window maps. |
| User-arranged widgets | A real grid model with integer spans, persistence and collision handling. |
| Single monitor in v1 | One named monitor in the rule; `doctor` reports ambiguity. |
| Persian/RTL/Jalali first-class | Affects the toolkit choice, not just strings. |
| Away/ambient board (post-v1) | A second window on a special workspace plus an idle timer; gated by ADR-008, not built now. |

Two hard limits follow, and the architecture is built around them rather than pretending otherwise:

1. A client cannot place itself on a workspace, pick a monitor, or force another app onto a
   workspace. Those are compositor policies. Ship config and a `doctor` command.
2. A normal window cannot draw over the current workspace. The deferred ambient mode would work by
   living on a **special** workspace, which the compositor renders above the active one without
   switching. That is source-read, not yet observed; it does not affect v1.

---

## 2. Stack decision

| Layer | Choice | Why |
| --- | --- | --- |
| UI | Qt Quick (QML) | Declarative per-property animation, native RTL, real toplevel window |
| Logic | C++20, `QObject` models exposed to QML | Board state stays out of JavaScript |
| Qt floor | 6.8 LTS for distribution; 6.12 on the dev box | Widest LTS baseline; build only against 6.8 APIs |
| Services | KF6 optional: `KCoreAddons` (`KDBusService`), `KCalendarCore` | `KIdleTime` only if ambient is admitted post-v1 |
| Persistence | JSON layout/settings; SQLite for notes, todo and event cache | Config hand-editable and diffable; user data queryable |
| Calendar | `KCalendarCore` over local `.ics`; `vdirsyncer` for sync | No OAuth, no provider backends in v1 |
| Weather | Open-Meteo, fixed per-card coordinates | No key; cached last good reading, no geocoding |
| Build | CMake + `qt_add_qml_module` | Gives `qmllint`, `qmlcachegen`, standard 6.x tooling |
| Packaging | AUR template and CPack tarball; Nix and Flatpak deferred | See §13 |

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

KF6 is not an architectural requirement. The core builds against Qt alone; a KF6 component is linked
only when it replaces code that would otherwise be written here (`KDBusService` for single-instance
D-Bus, `KCalendarCore` for `.ics`). Reviewer A's rule: "avoid making every KDE Framework a mandatory
architectural dependency". Reviewer B's: drop `KIdleTime` when ambient is cut. Both are applied.

---

## 3. Process model

One process. In v1 it owns exactly one window. No daemon, no second instance.

```
meez                       normal launch: home board window
meez show|toggle|hide      talk to the running instance over D-Bus, else start one
meez settings              settings window
meez doctor                report setup checks, read-only (exit 0/1/2)
meez setup --print         print the Hyprland snippet for this version
```

- `KDBusService` provides single-instance and D-Bus activation, with a `QLocalServer` fallback.
- `meez show` activates the existing instance; it never spawns a second board.
- `--ambient` does not exist in v1. If ambient returns, it is a **second window in the same
  process** (ADR-009), not a second application: shared model, one config watcher, one D-Bus
  registration.
- A crash takes the window down. Hyprland and the session are unaffected.

```
Hyprland
  └─ meez (home)   normal window, fullscreen, name:home
       ├─ BoardModel -> WidgetInstance list
       ├─ GridGeometry   cell <-> pixel, snap, collision, RTL mirror
       ├─ WidgetRegistry built-in descriptors
       └─ services: Calendar, Weather, Note/Todo, Theme, Platform
```

**Window identity.** Qt sets the Wayland `app_id` per process, not per window. With one window this is
moot. If a second role is added, both rules must match an exact title set in C++ **before** `show()`,
never `class` alone: otherwise the home rule also catches ambient, settings and dialogs (ADR-009).
Spike A verifies the title is present when Hyprland evaluates the rule.

Timers are gated on real exposure, not focus. A hidden or minimized board does not poll, and neither
does a board whose workspace no monitor shows — Hyprland has no minimize, so switching workspace is
how the board is put away and the window stays mapped and visible. `Platform` follows the compositor
event socket and re-evaluates the board's workspace against every monitor, so no timer polls while
the board is away.

### 3.1 `meez doctor`

`meez doctor` is a one-shot, read-only report: no prompt, no file written (not even a missing
config), no display required, and no Hyprland configuration parsed. It compares live
`hyprctl clients -j` / `hyprctl monitors -j` answers with the config and the local trees, then
prints a header and one `<status> <id> <message>` line per check in this fixed order:

| id | source |
| --- | --- |
| `hyprland` | The live `hyprctl version` answer |
| `monitors` | Live monitor count; more than one is a warning for the one-monitor v1 rule |
| `placement` | The board client's monitor and `home` workspace; board stopped is a skip |
| `window-mode` | The board client's fullscreen state against `window.mode` |
| `config` | The config file parses; a missing file is a warning and is not seeded |
| `data-dirs` | The data root and notes directory exist and are writable |
| `fonts` | The embedded Vazirmatn Regular/Bold faces and the installed OFL licence beside the binary |
| `bar-space` | Total reserved bar area across monitors; zero is a warning in maximized mode |
| `locale` | The configured locale and, for `fa`, the Persian catalogue |

Every spawn is `hyprctl`, capped at 750 ms per command and 1500 ms for the whole report, so a
compositor that hangs still yields a full report. Exit is 0 when no check fails, 1 when any `fail`
line is printed, and 2 for a bad invocation; warnings and skips never fail. A failure names the
check and the next action (`meez setup --print`, fix the JSON, reinstall the font or catalogue).

---

## 4. Repository layout

```
meez/
├─ CMakeLists.txt
├─ src/
│  ├─ main.cpp
│  ├─ app/
│  │  ├─ Application.{h,cpp}     # home window lifecycle; ambient role reserved post-v1
│  │  ├─ SingleInstance.{h,cpp}  # KDBusService + QLocalServer fallback
│  │  └─ Cli.{h,cpp}             # show|toggle|hide|settings|doctor|setup
│  ├─ board/
│  │  ├─ BoardModel.{h,cpp}      # ordered WidgetInstance list, add/remove/move
│  │  ├─ WidgetInstance.{h,cpp}  # typeId, col,row,colSpan,rowSpan, settings
│  │  ├─ GridGeometry.{h,cpp}    # pure math: cell->pixel, snap, collision, mirror
│  │  └─ LayoutStore.{h,cpp}     # JSON, per-column-count, atomic write
│  ├─ widgets/
│  │  ├─ WidgetRegistry.{h,cpp}  # built-in descriptors (v1)
│  │  └─ ManifestLoader.{h,cpp}  # reserved for v2; not shipped
│  ├─ services/
│  │  ├─ CalendarService.{h,cpp} # KCalendarCore, .ics watch
│  │  ├─ WeatherService.{h,cpp}  # QNetworkAccessManager + Open-Meteo
│  │  ├─ NoteStore.{h,cpp}       # JSON/Markdown now, SQLite later
│  │  └─ Theme.{h,cpp}           # palette, font scale, RTL flag
│  └─ platform/
│     ├─ Platform.h              # launchAndPlace, focusAfterMap, capabilities
│     ├─ HyprlandAdapter.cpp     # hyprctl / IPC socket
│     └─ GenericAdapter.cpp      # degraded: plain launch, no workspace control
├─ qml/
│  ├─ Main.qml
│  ├─ Board/{BoardView,WidgetFrame,DragPreview,GridGhost,ResizeHandles}.qml
│  ├─ Widgets/{Clock,Weather,Calendar,Agenda,Todo,Notes,Shortcuts,Command}.qml
│  └─ Settings/{SettingsWindow,WidgetPicker}.qml
├─ data/
│  ├─ org.meez.Board.desktop
│  ├─ org.meez.Board.metainfo.xml
│  └─ presets/default.json
├─ packaging/{aur,fonts,licenses}/  # Nix and Flatpak deferred, not built
└─ tests/{unit,gui}/
```

`qml/Ambient/` and `src/services/IdleService` are not present in v1; they are added only if ADR-008's
gate passes.

Rule: `qml/` holds no business logic; `src/` holds no visual constants. The board model is the
single source of truth.

**Current state (2026-12-25, after M4/U8).** The tree above is the v1 target, not what exists yet.
What exists after U8:

```
src/app/{Doctor,Fonts,HyprlandSnippet,SingleInstance}
src/board/{BoardModel,GridGeometry}     # WidgetInstance is a struct in BoardModel.h
src/core/Config                         # load/save, defaults, per-column-count layouts, v3 keys
src/platform/Platform                   # launch + map-then-focus (ADR-010)
src/services/{CalendarService,ClockService,CommandService,IconProvider,Locale,
              MarkdownRenderer,NotesLibrary,ShortcutModel,TodoModel,UsageLog,
              WeatherService}
src/widgets/{WidgetCatalog,SettingsSchema}  # descriptors + schema-lite settings forms
qml/{Main,Board,Toast,NoteEditor,SettingsPanel}.qml
qml/widgets/{Agenda,Calendar,Clock,Command,Notes,Shortcuts,Todo,Weather}Card.qml
translations/meez_fa.ts                 # built to meez_fa.qm by lrelease at build time
packaging/{meez.desktop,meez.svg}        # icons, licences, Vazirmatn and the AUR template
packaging/{fonts/*,licenses/*,aur/PKGBUILD}
data/org.meez.Board.metainfo.xml
tests/tst_{grid,config,board,todo,shortcuts,usage,platform,snippet,notes,settings,
           clock,locale,calendar,kernel,a11y,weather,command,doctor,packaging}.cpp  # 19 binaries
tests/fixtures/{calendar/*.ics,config-{v1,v2,no-layouts}.json,doctor/*.json,weather/*.json}
```

The binary carries Vazirmatn Regular and Bold under `qrc:/fonts`; `meez doctor`'s `fonts` check
proves both faces and the installed OFL text, without opening a GUI font database. `cmake --install`
and the CPack TGZ tarball yield the same `bin/` and `share/` set; the AUR template in
`packaging/aur/PKGBUILD` installs that set and passes `makepkg --printsrcinfo`.

`tests/tst_kernel` walks M4's KJ1–KJ7 offscreen with the real `Config`, `BoardModel`, services and
qrc QML: the nine-check doctor report, weather from a loopback fixture, the stale/offline/recovery
cycle, the command's 30 s interval and hidden-board stop, relaunch persistence, Persian data with
byte-identical stdout, and the accessible/keyboard journey. M2 and M3 journey slots stay in the same
binary under `m2…`/`m3…` names. The Release preflight extracts the CPack tarball into a temporary
prefix and runs `bin/meez --version` and `bin/meez doctor` with temporary XDG roots.

`Config` owns the whole `config.json`: the `"layouts"` object keyed by column count (`"12x8"`,
`"6x8"`) plus version 3's `locale`, `notes.directory` and `calendar.paths`. Missing v3 keys resolve in
memory and an older file is not rewritten just to be read (a first-run file carries them all); a v1
`"layout"` file and a v2 file both migrate without losing a widget, a setting or an unknown key.
`BoardModel` is mutable and is the only writer of a layout; edit-mode gestures call it and the app
debounces the file write.
`qml/Widgets/` is `qml/widgets/` for now and holds one component per widget type.
`NotesLibrary`, `CalendarService` and `Locale` are the three M3 services; `MarkdownRenderer` is a thin
`QTextDocument` wrapper, so QML holds no parser.

User state never lives in the checkout:

```
~/.config/meez/config.json         settings, layouts keyed by columns, locale/notes/calendar (M2/M3)
~/.local/share/meez/todo.md        Markdown todo (M1)
~/.local/share/meez/notes/         one Markdown file per Notes card, never deleted by the board (M3)
~/.local/share/meez/calendar/      read-only .ics files or directories (M3)
~/.local/share/meez/meez.db        notes, todo, event cache (when SQLite lands)
~/.cache/meez/                     weather, geocoding, generated palettes
```

The board owns no file it did not create: removing a Notes, Calendar or Agenda card deletes nothing,
and config migration and locale switches leave every pre-existing note and `.ics` byte-identical
(R12). Notes and calendar are files the user can read, edit and diff without Meez.

Recurrences are expanded once, when the calendar files are read, across
`today − 365 … today + 730`. A month outside that window is expanded on demand from the same `.ics`
files the first time `monthView()` asks for it, cached by calendar system and month, and cleared by
the same reload and watcher revision that refreshes the window (R9). The query methods read no clock
of their own: `monthView()` still reports the base span (`rangeStartIso`/`rangeEndIso`), while
`outsideRange` is true only when the expanded month's files could not be read. A readable month is
therefore shown as a real month, empty or not, and the card has no separate "outside the loaded
range" sentence. Widening or removing the base horizon is a change to `CalendarService`, not to the
card.

---

## 5. Window and Hyprland integration

### 5.1 What the app does, what the compositor does

| Action | Owner | Mechanism |
| --- | --- | --- |
| Fill the workspace | app + compositor | `showMaximized()` by default; `showFullScreen()` when `window.mode` is `fullscreen` (ADR-012) |
| Land on `name:home` at login | compositor | `window_rule { workspace = "name:home silent", monitor = "<one monitor>" }` |
| One monitor only | compositor | `monitor` effect in the rule; `doctor` reports ambiguity |
| Open a shortcut app elsewhere | compositor + app | launch rule, then focus only after the window maps (ADR-010) |
| No chrome, no gaps | compositor | window and workspace rules |
| Keep out of the task switcher | — | **not supported.** Hyprland has no skip-taskbar concept, only `tag` for shell-side filtering |
| Ambient overlay (post-v1) | compositor + app | second window on `special:ambient`, gated by ADR-008 |

The app ships the config, it does not edit it:

```sh
meez doctor            # check what is present, report differences
meez setup --print     # print the exact snippet for this Hyprland version
```

`setup --print` never rewrites a user config. The README tells users to paste the block.

### 5.2 Hyprland 0.57 Lua configuration

```lua
-- Home board: a normal window on a persistent named workspace, one monitor.
hl.window_rule({
    name = "meez-home",
    -- class alone also matches settings and dialogs; the exact title does not.
    match = { class = "^(meez)$", title = "^Meez$" },
    workspace = "name:home silent",   -- do not switch to it on spawn
    monitor = "DP-1",                 -- v1 is single-monitor; setup fills the real name
    -- Maximized by default (ADR-012): the DMS bar stays visible.
    -- `fullscreen = true` covers the bar and is opt-in via config.
    fullscreen_state = "1 1",
    -- no no_initial_focus here: "silent" already keeps focus, and the flag clears the
    -- rule's window state at map (Window.cpp:1539 on 0.57.2).
    suppress_event = "activate activatefocus",
    no_blur = true, no_dim = true, no_shadow = true,
    decorate = false,                 -- border, rounding and shadow; no_border is workspace-only
})

hl.workspace_rule({
    workspace = "name:home", persistent = true,
    gaps_in = 0, gaps_out = 0, no_border = true, no_rounding = true,
    no_shadow = true, decorate = false,
})

hl.bind("SUPER + B", hl.dsp.focus({ workspace = "name:home" }))
hl.bind("SUPER + SHIFT + B", hl.dsp.exec_cmd("meez show"))
```

These are example binds, not reserved keys: `setup --print` must warn if either already exists. Do
not take `SUPER+1` (the dominant work workspace) or `SUPER+D` (often the launcher).

The ambient rule is **not printed in v1**. When ambient is admitted, it is a second window in the
same process with its own exact title and `workspace = "special:ambient silent"`; see ADR-008 and
ADR-009.

Notes verified against Hyprland 0.57.2 source:

- `fullscreen_state = "1 1"` is internal + client **maximize**: the window fills the work area,
  so a layer-top bar with an exclusive zone stays visible. `fullscreen = true` maps to
  `FSMODE_FULLSCREEN`, covering the whole logical box, hiding layer-**top** surfaces (the DMS bar)
  and keeping the overlay layer (notifications). ADR-012 makes maximize the default and fullscreen
  opt-in; `setup --print` reads `window.mode` and prints the matching rule.
- The app and the rule must agree. A maximized app under a `fullscreen = true` rule (or the reverse)
  leaves one of them to win by accident, which is why `setup --print` is the only supported way to
  produce the rule.
- `"… silent"` must be the last token and requires the explicit workspace string.
- `pin` cannot be combined with tiled fullscreen; `binds:allow_pin_fullscreen` defaults to false.
- The `monitor` effect is required in v1. Without it, a named workspace can land on whichever monitor
  the compositor chooses, and `doctor` must report that instead of guessing.
- `no_initial_focus` prevents a restart from pulling focus, but on 0.57.2 it also **cancels the rule's
  window state**: `Window.cpp:1539` only honours the request when the state bit is clear. Measured on
  a live session (see [10 - M1 notes](10-m1-notes.md)); the snippet relies on `"… silent"` for focus
  instead. Spike A check 6 covered the first show, not the window box; it now does both.
- A named normal workspace needs `persistent = true` to survive being empty.
- Title matching is checked at map time. The app sets the title in C++ before `show()`; Spike A
  verifies the rule sees it. If it does not, the fallback is a distinct desktop identity, not a
  class-only rule.
- `special:ambient` notes (resident window, `toggle_special`, `close_special_on_empty`) are kept for
  the post-v1 design, not applied in v1.

### 5.3 Launching apps from the board

The old flow (`exec` on `emptyn`, then focus `emptyn`) is withdrawn (ADR-010). It strands the user on
a blank workspace when the app is single-instance and raises an existing window. The adapter does:

```text
0. Look for an existing window for this app (StartupWMClass, else the desktop id).
   If one exists, focus the most recently used match and stop: do not launch.
1. Resolve the .desktop Exec, expand field codes, quote arguments.
2. Register a PID-bound launch rule:
     exec_cmd(cmd, { workspace = "emptyn silent" })
   plus a class-keyed fallback rule for apps that fork or hand off.
3. Watch Hyprland's client list / openwindow events for that PID or class.
4. On map: focus the window's actual workspace.
   On an existing window being raised by the new process: focus that window.
   On timeout (~5 s): stay on the board and report the failure.
```

Step 0 is what the first live session made necessary: browsers and file managers are not
single-instance, so launching them while a window exists opens a second window rather than raising
the old one. Focus-first is also the only path that cannot duplicate a window. Steps 1-3 remain for
apps that are not running, and step 4's class match still catches a process that hands off to an
existing instance.

Never focus the target workspace before step 4. The board stays visible because focus moves only
after the app has somewhere to put it.

**Dispatch dialect (0.57).** `hyprctl dispatch` no longer takes `verb argument` strings: the build
evaluates the argument as Lua, so `focuswindow address:0x…` fails with `')' expected`. Every call the
adapter makes is therefore a Lua expression, and `Platform` probes `hyprctl eval 'return true'` once
at startup to know which dialect to speak:

```text
exec (step 2)     hl.dsp.exec_cmd("<exec>", { workspace = "emptyn silent" })
focus (step 4)    hl.dsp.focus({ window = "address:0x…" })
show the board    hl.dsp.focus({ window = "class:^(meez)$" })
```

The exec text comes from `.desktop` files, so it is escaped into a Lua string literal rather than
concatenated. A build that is not Lua keeps the classic `exec [workspace emptyn silent] …` and
`focuswindow address:…` forms; `tst_platform` pins both the quoted output and the escape rules.

`meez show` uses the same `focus({ window = … })` call, which follows the board to `home` on the
board's monitor. `raise()` + `requestActivate()` are not enough: the rule suppresses exactly those
activation requests. A fresh `meez show` does the focus 200 ms after `show()`, so map-then-focus still
holds.

`empty`, `emptym` and `emptyn` are source-supported workspace selectors meaning first free, same
monitor, next free. They are undocumented on the wiki, so the adapter relies on the compositor's
implementation and reports a rejected launch rather than guessing a numbered workspace. The
workspace is created by the rule, not by focusing an empty selector.

Gotchas the adapter must handle:

- `misc:initial_workspace_tracking` defaults to 1: a child process keeps opening on the parent's
  workspace for ~10 s. Always pass an explicit `workspace` rule when launching from the board.
- Inline `exec_cmd` rules match the spawned PID. Apps that fork or hand off to an existing instance
  lose the rule, so a `class`-keyed window rule acts as fallback.
- `exec_cmd` runs through a shell; `exec_raw` does not. Use `exec_cmd` for anything with arguments,
  and never interpolate unvalidated user text into it.
- An app with its own user workspace rule should win. Check for an existing window before creating a
  new workspace; do not fight a rule the user wrote.

### 5.4 Startup

- A systemd user unit (`meez.service`) or one `exec-once` line starts the board.
- `meez` is the only process. A second launch activates the first over D-Bus.
- `hl.on("hyprland.start")` is for compositor glue only. Do not put a blocking wait in it.
- On this machine, add `require("meez")` after the DMS window rules. Never write inside the
  `DMS_STARTUP_BEGIN` / `DMS_STARTUP_END` markers.
- The app never edits the Lua config. It prints a block; the user pastes it.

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

Because the grid is fixed, a span is a **proportion** of the usable area: a 3-column card is 25% of
the width, a 2-row card is 25% of the height. That is the property that makes a layout survive
resolution changes, fractional scaling and a changed bar height. Nisfere stores the same idea as
floats in 0..1 of the room; this project stores **integer cells only**. There is no fractional
geometry in the file, no free positioning, and no rounding drift on resize: a span is a count, and
`GridGeometry` derives pixels from it. Reviewer B's objection to fractional `0..1` storage is
accepted; Reviewer A's fixed-grid recommendation is the same decision.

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
changes keep the same layout because cells are proportional; only a genuinely narrower board (a
portrait monitor or a small window) switches to the 6-column layout. **Implemented in M2:** the
switch happens when the window is narrower than 1000 px or its width/height ratio drops below 1.15;
the 6×8 key is derived at minimum spans and stored the first time it is needed. An ultrawide reshapes the same
cells instead of inventing a second layout. Users who want a different arrangement there can add an
aspect override (`"21x9"`); the default is one file. Multi-monitor layouts are post-v1.

### 6.5 Default board

| Widget | col | row | colSpan | rowSpan |
| --- | ---: | ---: | ---: | ---: |
| Clock | 0 | 0 | 4 | 2 |
| Weather | 4 | 0 | 3 | 2 |
| Shortcuts | 7 | 0 | 5 | 2 |
| Todo | 0 | 2 | 4 | 4 |
| Calendar | 4 | 2 | 4 | 4 |
| Notes | 8 | 2 | 4 | 2 |
| Agenda | 8 | 4 | 4 | 2 |

At 6 columns the same widgets stack in reading order. The preset is a JSON file, not code.

---

## 7. Widget contract

**v1.0 ships built-in widgets only.** The long-term third-party contract is settled in
[13 - Plugin platform](13-plugin-platform.md) and ADR-013: Tier 2 QML packages in v1.1, Tier 1
declarative widgets in v1.2. The descriptor below is the v1.0 built-in shape; it maps onto the v1.1
manifest rather than being a second permanent format.

Each built-in is described by a C++ descriptor:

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
generated from a small schema (`string`, `number`, `boolean`, `enum`, `color`, plus the built-in-only
`app` picker over installed `.desktop` ids), so adding a widget does not require writing a settings
page. v1.1 uses the same schema subset in package manifests
([13 §7](13-plugin-platform.md#7-settings-schema-lite)); `app` stays built-in-only.

Widget QML receives:

| Property | Meaning |
| --- | --- |
| `settings` | live settings object; writes go through `WidgetHost::set` |
| `editing` | true in edit mode; disable hover and launch actions |
| `active` | false when the window is hidden, minimized, or its workspace is not shown; stop timers |
| `palette` | theme tokens (surface, on-surface, primary, radius, font sizes) |
| `locale` | `fa_IR`, `en_US`; also exposes `isRtl` |

`WidgetHost` is the only bridge to the app: `set`, `openApp`, `openUrl`, `now`, `refresh`,
`notify`. No widget touches services directly.

**What M2 wires today** is narrower than the table above, and only for the three built-ins: cards
receive the schema-resolved `cardSettings` object from the model, the theme arrives through the
`theme` context property, and writes go through `BoardModel::setWidgetSettings` rather than a
`WidgetHost`. `settingsSchema` is live on `WidgetDescriptor` and `WidgetCatalog::schemaFor()` serves
the parsed form. The rest of the table stays the v1.1 target.

### 7.1 The command widget is the escape hatch

In v1.0, instead of a plugin API, ship one widget that runs a command on an interval and renders
stdout as text or as a single line of JSON:

```json
{ "output": "42", "command": "~/.local/bin/my-status", "interval": 300, "format": "text" }
```

That covers most "put my own thing on the board" requests with no API promise and no sandbox
fiction. QML plugins are unsandboxed by construction; the v1.1 manifest adds disclosure and
host-mediated API control, not a containment boundary (ADR-013).

Execution limits, because this is arbitrary local code, not just another widget (both reviewers):

- one configured command string per card; a newline is rejected, so it is not a script channel;
- `QProcess` with a 5 s timeout, process-group kill, and no terminal;
- stdout capped at 64 KiB, truncated with a visible marker; stderr is logged, never rendered;
- interval floor 30 s; hiding the board stops the interval and kills an in-flight run with the same
  process-group kill, so nothing keeps running while the board is hidden;
- no shell interpolation of widget data; the command is passed as configured by the user;
- the string is split exactly like `QProcess::splitCommand`: **double quotes group words and
  single quotes do not**, and no shell is added. `sh -c '…'` reaches `sh` as literal quote
  characters and fails; write `sh -c "…"` when shell syntax is wanted. This is the v1.0
  contract, not a quoting bug;
- a shared or downloaded layout that contains a command card is **untrusted**: importing it prompts
  for explicit confirmation and shows the command before it is enabled;
- the widget description states that it runs with the user's privileges.

Out-of-tree QML loading (`QQmlComponent::isError()`, per-widget error isolation) is designed for
v1.1 as the Tier 2 package contract, not for v1.0. It is not implemented yet; the settled scope,
manifest and permission model are in [13 - Plugin platform](13-plugin-platform.md) and ADR-013.
v1.0 still ships built-ins only.

---

## 8. Services and data

| Widget | Source | Refresh | Notes |
| --- | --- | --- | --- |
| Clock | `QDateTime` | 1 s while visible | Digital/analog, Persian digits, Jalali + Gregorian |
| Weather | Open-Meteo | 10 min while visible; cache last good | No key, no geocoding; show the fetch time |
| Shortcuts | `.desktop` parsing | on directory change | `QFileSystemWatcher`; icon from theme |
| Launcher | `.desktop` + `Platform` | on click | one app or command; workspace, terminal, cwd, confirm |
| Todo | JSON/Markdown, SQLite later | on write | `- [ ]` lines; no sync |
| Notes | Markdown files | on write | Preview via Qt Markdown; no WYSIWYG |
| Calendar | `KCalendarCore` over `.ics` | 5 min + `inotify` | Month + agenda; read-only |
| Command | `QProcess` | user interval, floor 30 s | stdout text or one JSON line; see §7.1 limits |

Search is explicitly cut from v1: it loses to rofi/fuzzel and drags in a launcher's scope. Reviewer A
and B both argued against building a general-purpose launcher.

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

## 10. Ambient mode and idle (post-v1, not scheduled)

**Status:** deferred by ADR-008. This section is the design if the mode is admitted, not a v1 task.
Nothing here is built, no `KIdleTime` is linked, and `setup --print` does not emit a special
workspace rule. The five-point gate in ADR-008 decides whether it is scheduled at all.

### 10.1 Policy

Ambient is a **mode of the app**, not a lock screen. It never authenticates, never claims
`ext-session-lock`, and never draws over a lock surface.

```
idle 10 min  -> show special:ambient, hide private widgets
idle 20 min  -> the existing lock policy runs (DMS here, hyprlock elsewhere)
input        -> hide special:ambient, or stay covered by the lock surface
```

Ambient renders the **same widgets as the board**, through the same model, with a stricter profile:
a default-deny allowlist, larger type, no interactive chrome, and content useful from across a room.
There is no separate screensaver format and no separate data path.

Privacy is default-deny, with **zero free-text fields** (both reviewers):

- public: clock, date, weather;
- aggregate counts only: number of open todos, number of remaining events;
- calendar: free/busy blocks, never titles, attendees or locations;
- never: notes, todo text, command output, search queries, notification contents;
- no "opt in per widget" in the first version. A widget type is either safe for ambient or it is not
  on the ambient allowlist. Adding a free-text field to that list requires a new review.

Ambient must cover **every output** or refuse to start. One blanked monitor beside an exposed one is
the failure Reviewer B named; a single special workspace cannot span monitors, so multi-monitor
ambient needs per-output surfaces or is not shipped.

Precedent worth copying: omarchy-screensafe owns its renderer, borrows the compositor's idle timer,
ships its content as data, and hash-binds approval for video. Copy the ownership split — the app
draws, the compositor and the lock client decide when — not the screensaver packs. Its frame-safety
work (flashing limits, confined workers) is the right bar for anything animated in ambient mode.

### 10.2 Idle source

Only if ambient is scheduled: `KIdleTime` with the `ext-idle-notify-v1` backend. Create one
notification at the ambient timeout, obeying inhibitors so video playback does not trigger the board.
Do not use logind `IdleHint`: it is set by the session, not by the app.

On this machine DMS owns idle and lock. Installing `hypridle` beside it would create two policies
and two lock callers. Reviewer B's stronger point: do not run a second idle daemon at all. The app
must either use DMS's own idle signal (once its D-Bus/hook API is documented) or not ship ambient.
Reading `ext-idle-notify-v1` beside DMS is a coordination risk, not a neutral observer.

### 10.3 Suppression

There is no XDG Inhibit portal on Hyprland with XDPH today. The app therefore checks MPRIS
`PlaybackStatus` and refrains from entering ambient while media is playing, and honours its own
`idle_inhibit` window rule.

### 10.4 Security

- Ambient is default-deny with no free-text fields; see 10.1.
- Ambient suspends on `LockedHint`.
- Ambient never inhibits idle or DPMS.
- With `misc:session_lock_xray = false` (default), the board is not rendered under a lock.
- An unfocused ambient window must not pass the first keypress or click through to the window
  underneath. If the compositor cannot guarantee that, ambient is not shipped.
- If any output cannot be covered, ambient refuses to start rather than exposing a second screen.

---

## 11. Performance budget

| Metric | Target | Basis |
| --- | --- | --- |
| Cold start to first frame | < 800 ms | Qt Quick startup |
| Open/close animation | 180-240 ms at 60 fps | `Behavior` on opacity/scale |
| Drag/resize | 60 fps at 1440p | geometry-only changes, no relayout |
| Idle RSS, hidden | < 90 MB | measured QML floor ~59 MB |
| Open RSS, 8 widgets | < 160 MB | measured 60-card 4K grid 123 MB |
| CPU, hidden or off-workspace | ~0% | timers gated on real exposure |
| CPU, visible idle | < 1% | clock only |

Rules: no polling while hidden, no per-widget 60 Hz timers, cache network responses, lazy-create
heavy widgets, avoid `ShaderEffect` on every card, measure with `ps_mem` and Qt frame timing.

---

## 12. Security

- No telemetry, no accounts, no cloud sync in v1.
- The only local log is `~/.local/state/meez/usage.jsonl` (ADR-011 dogfood gate): timestamps, the
  event name and the `.desktop` id of a launched app. No window titles, no arguments. `meez usage`
  is its only reader.
- Secrets, if any, live in `~/.config/meez/secrets.json`, mode `0600`, never logged.
- Launching apps uses parsed `.desktop` `Exec` values, expanded and quoted field by field. Never
  build a shell string from the file name, the app title or board data.
- URLs are validated (`http`/`https`) before `xdg-open`.
- `.ics` and note content is rendered as plain text or Markdown, never injected into QML.
- The command widget runs a command the user wrote, with the timeout and output limits in §7.1. A
  layout file is not a trusted code container: command cards require explicit confirmation on import.
- Third-party widgets (v1.1, ADR-013) are trusted code, not sandboxed. The public statement is in
  [13 §2](13-plugin-platform.md#2-public-trust-statement). Permissions are concrete and host-mediated;
  no aggregate security level exists. Direct QML network is denied and network goes through the
  declared-host allowlist.
- Widget install is local and explicit; there is no auto-update and no index in v1.1. Package
  extraction rejects paths outside the package, symlinks and hardlinks, and replaces packages
  atomically.
- Secrets are not exposed to widgets in v1.1. Authenticated HTTP and keyring-backed secrets are v1.2.
- A widget can still hang the board's event loop or exhaust memory in-process. Safe mode must skip
  third-party widgets after an unclean start.
- The app never edits Hyprland configuration. `doctor` compares; `setup --print` prints.
- Qt 6.8 API floor: do not call 6.9+ symbols in core code, even when the dev box has 6.12.

---

## 13. Packaging

| Channel | Status | Notes |
| --- | --- | --- |
| AUR | primary | release `PKGBUILD` template in `packaging/aur/`; the `-git` package is not built |
| Release tarball | primary | CPack `TGZ` (`meez-0.1.0.tar.gz`); works on any distro with Qt 6.8+ |
| Nix flake | **deferred, not built** | overlay + Home Manager module; no channel is advertised yet |
| Flatpak | **deferred, not built** | Qt 6.11 inside `org.kde.Platform`; compositor IPC, host launching and `.desktop` scanning degrade |

Reviewer A allows Flatpak later; Reviewer B argues it fights the app's core jobs (host `.desktop`
scanning, Hyprland IPC, command execution) and should be dropped. No Flatpak work is scheduled. If
it is ever built, do not use `flatpak-spawn --host` in v1: it is a broad permission and a Flathub
review flag. Do not publish a distribution matrix that CI has not built.

Widgets are not a distribution channel of their own. v1.1 installs third-party packages from a local
directory or tarball; a distro may ship packages in `/usr/share/meez/widgets`, which is treated as
installed by the distro and listed by `doctor`. No widget index is hosted in v1.1 (ADR-013).

---

## 14. Roadmap

| Milestone | Scope | Estimate |
| --- | --- | --- |
| M0 | Research, decision, architecture, two external reviews (this document) | done |
| **Spike A** | Bare Qt window on `name:home`: exact-title rule, `silent`, fullscreen, restart focus, one monitor, launch-elsewhere against a running app | **done, 2026-12-22** |
| M1 | Config, static 12×8 grid, clock/date, shortcuts, Markdown todo, `setup --print`, race-safe launching | **implemented, see [M1 notes](10-m1-notes.md)** |
| **Gate** | 14 days of daily use + visibility log + written verdict (ADR-011, soft gate, in progress alongside M2/M3) | 2 weeks |
| M2 | Edit mode: drag, resize, snap, collision, picker, schema settings, breakpoints | **done, see [M2 notes](11-m2-notes.md)**; live settings walkthrough passes |
| M3 | Notes, calendar + agenda, `.ics`, Jalali and RTL pass | **done, see [M3 notes](14-m3-notes.md)**; `ctest` (15 binaries) and the offscreen M2/M3 kernel slots are green; the live walkthrough passed all fourteen PLAN §8 steps on 2026-12-24 |
| M4 | `doctor`, weather, hardened command widget, packaging, accessibility pass | **implemented and walked live on 2026-12-25: KJ1–KJ7 and the Release preflight are green on 19 binaries, and all twelve PLAN §8 steps passed on the tarball built from the release commit, Orca included; U9 verdict due 2027-01-05, see [M4 notes](14-m4-notes.md)** |
| **v1.1** | Tier 2 QML widgets: manifest, loader, `WidgetHost` v0, concrete permissions, local install + consent, built-in migration, placeholders, safe mode. Starts only after v1.0 ships, ADR-011 passes, and 30 days of post-v1.0 use follow | 5-8 weeks, planning number |
| **v1.2** | Tier 1 declarative widgets, static index with optional signatures, custom settings UI, per-package translations, authenticated HTTP + keyring secrets, opt-in `runCommand`, contract harness | 6-10 weeks, not scheduled |
| M5 (post-v1) | Ambient, idle, privacy allowlist — only after ADR-008's five checks pass | gated |

A usable v0.1 is M1-M4. Spike A is not a milestone; it is the first two days and it may change the
rule design before any C++ class exists. Ambient is not scheduled and does not block v0.1. v1.1 and
v1.2 are post-v1.0 and do not delay M4; the plugin platform is not a rescue for an unused board.
The v1.1 contract and scope are in [13 - Plugin platform](13-plugin-platform.md).

The M1 board is deliberately not the full v1: clock, shortcuts and a Markdown todo are enough to
answer "do I visit this place", which is the only question the gate asks.

---

## 15. Testing

- **Spike A (manual, live session):** exact-title rule matches before map; lands on `name:home`;
  fullscreen covers bar; restart does not steal focus; single monitor; `meez` relaunch activates the
  same window; shortcut to an already-running browser does not strand on a blank workspace.
- **Unit (C++):** `GridGeometry` snap/collision/mirror, `BoardModel` move/resize/collision/
  duplication/breakpoints, config migration, Jalali conversion against known dates, `.ics` parsing,
  `.desktop` `Exec` field codes.
- **Doctor:** `tst_doctor` drives the check model with committed `hyprctl`-shaped JSON (one and two
  monitors, board absent, maximized/fullscreen, zero reserved area) and never needs a compositor or
  a display. It hashes the config and data trees around a run, including an absent tree that must
  stay absent; `tst_config` pins `loadReadOnly()`'s no-seed, no-save contract. `tst_doctor
  perfBudget` is the R13 benchmark: a runner that sleeps past both deadlines, median under 2000 ms.
- **GUI:** run under a headless compositor for CI (`weston --backend=headless` or a nested
  Hyprland), capture frames, assert non-blank and correct grid geometry.
- **Locale:** screenshot tests under `LANG=fa_IR`, with Gregorian ISO as the stored source of truth.
- **Manual matrix:** Hyprland 0.57 only in v1; **one monitor**; 100% and 150% scale; RTL; dark and
  light; no network; missing font. Multi-monitor is post-v1 and must be tested before it is claimed.
- **Launch matrix:** browser already running, editor already running, terminal, an app with its own
  workspace rule, an app that forks, and a failed launch.
- **Performance:** `ps_mem`, frame timing while dragging, CPU while hidden.
- **Dogfood:** visibility minutes and shortcut launches per day for 14 days (ADR-011).
- **Plugin platform (v1.1):** manifest validation, path/symlink rejection, duplicate-id refusal,
  permission checks and revocation, settings schema defaults, config v3→v4 migration, missing-widget
  round trip, and four hostile QML fixtures in a disposable subprocess. Prototype gate: 8 dynamically
  loaded cards under 500 ms in the harness, app cold start still within the 800 ms budget, no drag
  regression, RSS ceiling fixed before the test. Full list in
  [13 §12](13-plugin-platform.md#12-testing).

---

## 16. Risks and mitigations

| Risk | Mitigation |
| --- | --- |
| Board is never visited (top risk) | ADR-011: soft 14-day daily-use gate alongside M2; verdict pauses new scope |
| App cannot place itself or other apps | `Platform` interface + `doctor`; degraded mode is a plain fullscreen window that still works |
| Launch race strands the user on a blank workspace | ADR-010: focus only after the window maps; test with already-running apps |
| Window rule bleeds onto settings and dialogs | Exact title match, not class alone; Spike A |
| Hyprland rule churn | Rules live in user config, not app code; version-probe and print, never rewrite |
| Qt Quick accessibility is opt-in | `Accessible.role/name/onPressAction` on every interactive item; Orca pass before v1 |
| Grid unusable at fractional scale | Integer cells plus per-width layout; test 100%/150% before claiming |
| Command widget exposes secrets or hangs | Timeout, output cap, no newline, import confirmation (§7.1) |
| Third-party widget hangs or crashes the board | In-process QML is not contained; safe mode skips third-party widgets after an unclean start; placeholder cards; performance gate before v1.1 |
| Permission model over-promises safety | No aggregate security levels; concrete host-mediated permissions; normative "trusted code, not sandboxed" statement (13 §2) |
| Malicious or replaced widget package | Explicit consent, no auto-update, per-package grants, atomic replacement, duplicate ids refused, provenance shown |
| Supply-chain risk from a widget index | No index in v1.1; local install only; index deferred to v1.2 with checksums and an unmoderated-directory warning |
| Tier 1 becomes a second framework | Deferred to v1.2; if built, a constrained consumer of the same host data service, never a parallel runtime |
| Per-package translations collide (`QTranslator` is process-global) | No per-package `.qm` loading in v1.1; manifest-scoped strings or per-engine approach in v1.2 |
| Grid/RTL regressions | Mirror in the model, unit-test the math, Persian screenshot tests |
| Scope creep into a shell | ADR-001: no bar, tray, notifications, Polkit or lock, ever |
| Name collision | ADR-007: name kept by user decision; collision accepted, no exclusivity claimed |
| Ambient failure modes (post-v1) | ADR-008 gate: wake input, rule bleed, DMS idle, privacy, all outputs |

Deferred risks are still recorded: a special workspace is destroyed when its last window unmaps
(`misc:close_special_on_empty`), so an ambient window would have to stay resident; `no_initial_focus`
may pass the first input through; one special workspace cannot cover multiple monitors. None of these
are v1 problems because ambient is not built.

---

## 17. Must test before promising anything

**Spike A, before M1 code (blocking).** Harness: [`spike/a/`](../spike/a/README.md) — a bare Qt
window, a Lua rule, and the pass/fail checklist. **Passed on a live Hyprland session on 2026-12-22**:
the titled window lands on `name:home`, fullscreen, without stealing focus, and the exact-title rule
matches. M1 may proceed.

1. A normal window with the exact title lands on `name:home`, filling the workspace, `silent`, on
   one monitor. **Checked on a live session 2026-12-22**: 2560×1440, `fullscreen = 2`,
   `configerrors` empty, and a launch from workspace 2 leaves the user on workspace 2. Dropping
   `no_initial_focus` was required; see [10 - M1 notes](10-m1-notes.md). Maximize is the default
   since ADR-012, and **checked on the second run**: the bar keeps its exclusive zone in maximize and
   is covered again in `window.mode = "fullscreen"`.
2. The title is visible to the rule at map time; class-only does not catch dialogs or settings.
3. Restarting the app does not steal focus; launching it again activates the same window.
4. A shortcut to an app that is **already running** focuses that app and does not leave the user on
   a blank `emptyn` workspace. **Checked on a live session 2026-12-22** after the adapter learned to
   look for an existing window before launching; it no longer opens a second window.
5. `workspace = "N silent"`, `emptyn` and `misc:initial_workspace_tracking` behave as documented.
6. `no_initial_focus` does not prevent the first show after login. It does not: it prevents the rule
   applying its window state at map instead, so the rule no longer sets it and `"… silent"` carries
   the focus guarantee.

**Before v1:**

7. Orca reads the board on Hyprland.
8. Real GL memory at 4K with a full board.
9. Fractional scaling at 150% keeps text and cards usable.
10. Actual Qt versions in each target distribution.

**Post-v1, before ambient is scheduled (ADR-008):**

11. A fullscreen normal window on `special:ambient` covers the bar and the previous workspace;
    toggling it off restores focus.
12. The first wake keypress or click does not reach the window underneath.
13. Ambient fires before the DMS lock, exactly one lock screen appears, and input dismisses ambient
    without unlocking.
14. Every output is covered, or ambient refuses to start.

**Before v1.1 (plugin platform, ADR-013):**

15. A migrated built-in and one external package load together; 8 dynamically loaded cards reach a
    usable frame in under 500 ms in the harness, and app cold start stays within the 800 ms budget;
    RSS is recorded against the v1.0 baseline; drag stays at 60 fps.
16. `host.http` reaches a declared host, refuses an undeclared one, and revalidates redirects. Direct
    QML `XMLHttpRequest` is denied and does not fall back to an allowed host.
17. A hostile widget that hangs the event loop does not lock the user out: the next start enters safe
    mode, the board opens, and the card can be disabled or removed.
18. Installing a tarball with `..`, an absolute path or a symlink is refused; a duplicate id from a
    different source is refused; uninstall leaves a placeholder with settings intact.
19. Config v3→v4 migration gives unique instance ids, preserves unknown keys, and a missing package
    round-trips as a placeholder.
