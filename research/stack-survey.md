# Stack research notes: home workspace dashboard

> Historical note: this research was written while the working name was `HyprBoard` / `hyprboard`.
> The project is now **Meez**, and identifiers in new code are `meez` / `org.meez.Board` (ADR-007).


Raw working notes, 2026-12-22. Not documentation. Evidence-first: each claim marked
`[verified]` (checked on this machine or in primary source) or `[verify]` (believed, not
confirmed yet).

Constraint recap: normal app, fullscreen on a dedicated workspace, not a shell, not a
layer-shell surface; widget grid user-arranged; ambient idle mode; Hyprland first,
KDE/X11 later; MIT code; Persian/RTL/Jalali first class.

---

## 1. What the requirements actually constrain

| Requirement | Kills | Notes |
| --- | --- | --- |
| Normal window, not shell | Quickshell, wlr-layer-shell, anything that must own a Wayland surface role | Needs `xdg_toplevel`, so QWindow / GtkWindow / winit |
| Fullscreen on a workspace | App self-placement | Compositor does placement; app can only request fullscreen |
| User-arranged grid with spans | `GridView`-style linear views | Dashboard cells have col/row/colSpan/rowSpan |
| Animations that matter | Widgets toolkit | Need per-property `Behavior`-class animation |
| Persian shaping + bidi + Jalali | Slint, most immediate-mode toolkits | Needs HarfBuzz shaping + bidi + RTL mirroring + non-Gregorian calendar |
| Low memory, native | Electron, Tauri | Browser engine floor is hundreds of MB |
| Accessibility | "draw everything in a canvas" designs | Needs a real a11y tree |
| Tray + single instance + D-Bus activation | Minimalist toolkits | Needs StatusNotifierItem + org.freedesktop D-Bus |
| KDE/X11 later | Hyprland-only runtimes | Same binary must run on QPA xcb and Plasma Wayland |

The hard one is the combination of **free-form grid + animation quality + RTL + a11y**.
Every candidate is strong on two of those and weak on one.

---

## 2. Candidate sweep

### 2.1 Qt 6 + QML

**Status model.** Fullscreen is `QWindow::showFullScreen()` / QML `Window.visibility =
Window.FullScreen`, which maps to `xdg_toplevel.set_fullscreen` on Wayland and
`_NET_WM_STATE_FULLSCREEN` on X11. Same call both platforms. [verified: Qt docs for
QQuickWindow/Window; both QPA plugins implement it]

**Version reality.**
- Local: `qt6-base 6.12.1-2`, `qt6-declarative`, `qt6-wayland`. [verified]
- Qt 6.12 is an LTS release. [verified: Qt "What's New in Qt 6.12"]
- Flathub KDE runtime branches today: `org.kde.Platform/x86_64/6.10`, `6.11` — **no 6.12**.
  [verified: `flatpak remote-ls`]
- Consequence: code must compile against **6.11 max** to ship in Flatpak today, and
  against a lower floor for distro packages. Baseline decision in §3.

**Animation.** Qt Quick is the reason to pick this stack: `Behavior on <property>`,
`SpringAnimation`, `NumberAnimation` with `Easing.OutBack`, `Animator` types that run
on the render thread, and `Transitions` for list reorder. No Qt Widgets equivalent.

**RTL.** Qt Quick has first-class support:
- `LayoutMirroring.enabled` / `LayoutMirroring.childrenInherit` attached property.
  Docs: "causes anchors to be horizontally reversed, and also causes items that lay out
  or position their children (such as ListView or Row) to horizontally reverse the
  direction of their layouts." [verified: qml-qtquick-item.html]
- Text direction comes from `QLocale::textDirection()`; `Text` auto-detects bidi per
  string.
- Shaping is HarfBuzz, same engine as GTK/Pango. [verified indirectly: QTextLayout
  shaped "سلام دنیا" into 1 glyph run at 32px with Vazirmatn installed]
- **Trap:** `LayoutMirroring` does not mirror absolute `x` math. Our grid is absolute
  cell math, so mirroring must be done in the model (see §6.3). LayoutMirroring is for
  widget-internal layouts only.

**Jalali / Persian formatting.** Verified with a compiled Qt program on this machine:
- `QCalendar::System::Jalali`, `2026-12-22` → `1405-10-01`. [verified]
- `QLocale(Persian, Iran).toString(1234567)` → `۱٬۲۳۴٬۵۶۷` (Persian digits + Arabic
  thousands separator U+066C). [verified]
- Jalali month names present, both scripts: `آذر` / `Azar`. [verified]
- Full formatted date: `۱ دی ۱۴۰۵`. [verified]
- So: **no third-party Jalali library needed.** Drop `libjalali`/`jalali.js` from the
  prior plan.

**Markdown.** `QTextDocument::setMarkdown(..., MarkdownDialectGitHub)` renders tables and
task lists. [verified] Enough for notes preview, not for editing. Notes editor should be
`TextArea` + markdown preview pane, not WYSIWYG.

**Memory.** Measured, offscreen + software renderer, so these are floors not real
Hyprland numbers:
| Case | RSS |
| --- | --- |
| Empty QML `Window` | 59 MB |
| 60-card grid at 3840×2160, `Behavior`+`SpringAnimation` on x/y | 123 MB |
| Empty Qt Widgets window 1600×900 | 53 MB |
[verified: local builds, `/proc/<pid>/VmRSS`] Real session with GL on Hyprland will be
higher (GL driver + textures). Still ~1/4 of any WebKitGTK app.

**Accessibility.** Qt Quick exposes an a11y tree via `Accessible` attached property:
`Accessible.role`, `Accessible.name`, `Accessible.description`, `Accessible.onPressAction`,
`Accessible.toggleAction`, `checkable`/`checked`. [verified: qml-qtquick-accessible.html]
Caveat: **nothing is accessible by default on a bare `Rectangle`/`Text`.** Every custom
interactive item needs explicit role+name, and Linux delivery goes through the Qt AT-SPI
bridge. Qt Widgets is stronger out of the box. [verify: Orca/accerciser pass on a real
session] This is the weakest link in the stack and drives one of the top risks (§9).

**Tray.** `QSystemTrayIcon` uses D-Bus StatusNotifierItem on Linux (KDE, GNOME with the
extension, Xfce, LXQt, DDE). [verified: Qt docs] Hyprland ships **no SNI host**, so a tray
icon only appears if the user runs DMS/Quickshell/waybar-with-tray. Tray must never be
the only path to settings.

**Single instance / D-Bus activation.** Two options:
1. `KDBusService(KDBusService::Unique)` from KCoreAddons: registers the app bus name,
   forwards activations to the running instance via `activateRequested`, and supports
   `DBusActivatable=true` in the .desktop file. [verified: api.kde.org KDBusService,
   kdbusaddons source `handlePlatformData` + `XDG_ACTIVATION_TOKEN`]
2. ~100 lines of QtDBus + `QLocalServer` for the same two behaviours, zero KF dependency.

**Idle detection.** `KIdleTime` (KF6IdleTime 6.33 locally) has a real Wayland backend
plugin `KF6IdleTimeWaylandPlugin.so` built on `ext-idle-notify-v1`; X11 XCB plugins also
present. API: `addIdleTimeout`, `idleTime`, `timeoutReached`, `resumeFromIdle`,
`simulateUserActivity`. [verified: installed files + headers] Hyprland 0.57.2 ships
`ext-idle-notify-v1` and `hypridle` is built on it. [verified]

**Portals.** XDPH 1.5.0 exposes `org.freedesktop.impl.portal.GlobalShortcuts` but **not
`Inhibit`**. Installed portals: FileChooser, GlobalShortcuts, InputCapture, Screencopy,
Screenshot, WorkspaceCapture. [verified: XDPH binary + portal dir] So: no portal-based
idle inhibition on Hyprland. Do not design around it.

**Qt 6.12 nicety with a catch.** `QDesktopServices::openUrl()` now prefers
`org.freedesktop.portal.OpenURI` with `kde-open` fallback. [verified: Qt 6.12 changes]
Nice on Wayland, but it's 6.12-only → keep a manual fallback for the 6.8/6.11 floor.

### 2.2 Qt Widgets

+ Lowest memory, strongest a11y, `QGraphicsView` gives a real canvas with transforms.
+ Rock solid X11 and Wayland, excellent IME, 20 years of hardening.
− No declarative animation. `QPropertyAnimation` per property, manually composed; spring
  behaviour must be hand-rolled. A bouncy reorder animation costs a weekend in Widgets,
  an hour in QML.
− Styling: QSS is a CSS subset with no shadows, no blur, no rounded-corner compositing
  beyond `border-radius` painting. Cards that look modern need `QPainter` delegates.
− High-DPI + fractional scaling on Wayland works but is fussier.
**Verdict:** keep as fallback for a11y-critical dialogs, not the board.

### 2.3 GTK4 + libadwaita

+ Best accessibility story of any Linux toolkit (`GtkAccessible` per widget, mature
  AT-SPI, Orca is developed against GTK).
+ Excellent RTL and bidi, good IME.
+ `GtkGridView` exists with `factory`, `max-columns`, `min-columns`, and section headers
  via `GtkSectionModel`. [verified: docs.gtk.org/gtk4/class.GridView.html]
− **`GtkGridView` is the wrong primitive.** Doc: "uses its factory to generate one child
  widget for each visible item and shows them in a grid... The orientation of the grid
  view determines if the grid reflows vertically or horizontally." [verified] That is a
  scrolling icon grid, index-linear, no spans. A dashboard needs absolute cells with
  spans → `GtkFixed`/`GtkGrid` + hand-written drag/resize/hit-testing, i.e. we rebuild
  the hard part ourselves.
− Animation model is weak: `AdwSpringAnimation` exists (libadwaita), but there is no
  per-property `Behavior` equivalent; timing/physics must be sequenced manually.
− Forces GNOME HIG look (headerbar, AdwCard). A dashboard with its own visual language
  fights libadwaita.
− No native Jalali calendar → third-party conversion.
− Rust bindings (gtk4-rs) are good if Rust is wanted.
**Verdict:** wins a11y, loses the core interaction. Rejected.

### 2.4 Slint

+ Tiny footprint, Rust or C++ API, designed for embedded; good fit for a kiosk.
+ Licensing: GPLv3 for open source, royalty-free license for proprietary desktop,
  commercial for embedded. [verified: slint.dev licensing]
− **Fails the Persian requirement.** No base-direction / default-alignment control, no
  automatic RTL layout mirroring, bidi text *editing* unsupported (upstream issue
  #7841). [verified: Slint docs + issue tracker]
− Accessibility is AccessKit-based and only partial: context menus expose plain labels
  with no menu roles (issue #14989); the `accessibility` feature must be opted in.
  [verified: issue tracker]
− License friction with an MIT project: GPLv3 or a non-OSI royalty-free license.
**Verdict:** rejected on RTL, a11y maturity, and license.

### 2.5 Tauri (WebKitGTK)

+ CSS Grid makes the widget layout trivial; RTL/bidi is the browser's problem and solved;
  Persian typography is easy.
+ Small-ish compared to Electron, Rust backend, good ecosystem.
− WebKitGTK on Wayland is the weakest WebKit port: DMA-BUF/GBM issues, compositing
  regressions per release. [verify: current 2.5x status on Hyprland]
− Memory floor is the web engine: typically 150–300 MB for a simple app. [verify: measure]
− Accessibility through WebKitGTK is limited and not a strength of the port.
− "Native, no browser engine" is an explicit product differentiator. Using a browser
  engine contradicts the pitch.
**Verdict:** rejected on memory + a11y + product claim.

### 2.6 Electron

Rejected outright: 200 MB+ floor, Chromium security patch treadmill, same "not native"
contradiction, worse Wayland support than WebKitGTK.

### 2.7 Quickshell (prior plan)

+ Purpose-built for Wayland shells: layer-shell, per-screen windows, Hyprland IPC,
  MPRIS, UPower, tray, notifications, IPC server.
− It is a **shell runtime**. The new brief says normal app, not shell, not layer-shell,
  and KDE/X11 later. Quickshell is LGPL-3, Hyprland-centric, and its value (layer
  surfaces, shell services) is exactly what we must not use.
**Verdict:** dropped as runtime. Keep as prior art for widget manifest and IPC design.

---

## 3. Recommendation

**Qt 6 LTS + QML for UI, C++ for services, KF6 frameworks where they save real work.**

| Layer | Choice | Why |
| --- | --- | --- |
| UI toolkit | Qt Quick (QML) | Only option with declarative per-property animation *and* native RTL *and* a real window model |
| Logic | C++20, `QObject` models exposed to QML | Avoid JS for state that persists; models stay fast |
| Qt floor | **6.8 LTS** for distro builds | Widest LTS baseline; 6.12 APIs are optional |
| Flatpak Qt | **6.11** (current `org.kde.Platform`) | CI must build inside the runtime |
| Dev/build | 6.12.1 (installed) | Local dev is ahead; guard 6.12-only APIs with `QT_VERSION_CHECK` |
| Frameworks | KF6: `KIdleTime`, `KCoreAddons` (KDBusService), `KCalendarCore` | All present in `org.kde.Platform`, so zero vendoring in Flatpak |
| Persistence | JSON for layout/settings, SQLite (`QSQLITE`) once notes search is needed | `libqsqlite.so` present [verified] |
| Build | CMake + `qt_add_qml_module` | Standard for 6.x; gives qmllint/qmlcachegen |
| Packaging | native (Arch AUR, Fedora COPR) + Flatpak | Flatpak first for non-Arch users |

Why KF6 is not "extra weight": choosing Qt already commits us to a large dependency
tree; `KIdleTime` solves idle on Wayland *and* X11 with one API, `KDBusService` solves
single-instance + D-Bus activation, `KCalendarCore` reads `.ics`. All three are
LGPL-2.0/2.1-or-later, dynamically linked, allowed in an MIT-licensed app, and already
inside the Flatpak runtime. [verified: kcalendarcore 6.33 licenses LGPL-2.0-only/
LGPL-3.0-only; libical LGPL-2.1-only or MPL-2.0]

License check for the shipped product:
- Our code: MIT. Data/docs: CC BY 4.0. No conflict.
- Qt 6: LGPLv3 (or commercial). Dynamic linking, no static Qt, ship license texts and
  offer relinking → compliant. **Do not static-link Qt.**
- KF6, libical: LGPL → same rule.
- No GPL-only dependency in the core. Slint's GPLv3 avoided by not choosing Slint.

---

## 4. Repo / module layout

```
hyprboard/
├─ CMakeLists.txt
├─ src/
│  ├─ main.cpp                  # QGuiApplication, CLI parse, engine setup
│  ├─ app/
│  │  ├─ Application.{h,cpp}    # mode: Home | Ambient, window lifecycle
│  │  ├─ SingleInstance.{h,cpp} # KDBusService wrapper + QLocalServer fallback
│  │  └─ Cli.{h,cpp}            # toggle|show|ambient|settings|doctor
│  ├─ board/
│  │  ├─ BoardModel.{h,cpp}     # list of WidgetInstance; add/remove/move
│  │  ├─ WidgetInstance.{h,cpp} # typeId, col,row,colSpan,rowSpan, settings
│  │  ├─ GridGeometry.{h,cpp}   # cell→pixel, snap, collision, mirror for RTL
│  │  └─ LayoutStore.{h,cpp}    # JSON, per-breakpoint, atomic write
│  ├─ widgets/
│  │  ├─ WidgetRegistry.{h,cpp} # built-in type descriptors (v1 only)
│  │  └─ ManifestLoader.{h,cpp} # reserved for v2 out-of-tree widgets
│  ├─ services/
│  │  ├─ IdleService.{h,cpp}    # KIdleTime, ambient trigger, MPRIS exception
│  │  ├─ CalendarService.{h,cpp}# KCalendarCore, .ics watch
│  │  ├─ WeatherService.{h,cpp} # QNetworkAccessManager + Open-Meteo
│  │  ├─ NoteStore.{h,cpp}      # JSON now, SQLite later
│  │  └─ Theme.{h,cpp}          # palette, font scale, RTL flag
│  └─ platform/
│     ├─ Platform.{h}           # interface: placeOnWorkspace, openOnWorkspace
│     ├─ HyprlandAdapter.cpp    # hyprctl / Hyprland IPC socket
│     └─ GenericAdapter.cpp     # degraded: gio/desktop portal, plain launch
├─ qml/
│  ├─ Main.qml
│  ├─ Board/{BoardView,WidgetFrame,ResizeHandles,DragPreview,GridGhost}.qml
│  ├─ Ambient/AmbientView.qml
│  ├─ Widgets/{Clock,Weather,Calendar,Agenda,Todo,Notes,Shortcuts,Search}.qml
│  └─ Settings/{SettingsWindow,WidgetPicker}.qml
├─ data/
│  ├─ org.hyprboard.Board.desktop
│  ├─ org.hyprboard.Board.metainfo.xml
│  └─ presets/default.json
├─ packaging/{flatpak,aur,nix}/
└─ tests/{unit,gui}/
```

Rule: `qml/` has no business logic; `src/` has no visual constants. The board model is
the single source of truth, QML renders it.

---

## 5. Fullscreen on a dedicated workspace

What the app can and cannot do:

| Action | App can | How |
| --- | --- | --- |
| Go fullscreen | yes | `Window { visibility: Window.FullScreen }` |
| Be placed on workspace 1 at login | no | compositor rule |
| Open a clicked app on workspace 2 | no | `hyprctl dispatch exec` / Lua `hl.dsp` |
| Stay fullscreen after focus loss | yes | it is a normal fullscreen window |
| Cover other workspaces | no | that is layer-shell |
| Choose monitor | no on Wayland | compositor rule |

Shipping config, not pretending: `hyprboard doctor` prints the exact Hyprland lines and
`hyprboard setup-hyprland --print` emits a diff. **Never silently rewrite user config.**

```ini
# ~/.config/hypr/hyprland.conf (printed by `hyprboard doctor`)
exec-once = hyprboard --start
windowrulev2 = workspace 1 silent,class:^(hyprboard)$
windowrulev2 = fullscreen,class:^(hyprboard)$
windowrulev2 = noborder,class:^(hyprboard)$
windowrulev2 = noshadow,class:^(hyprboard)$
# optional: keep it out of the task switcher
windowrulev2 = suppressevent maximize,class:^(hyprboard)$
```

Note: `workspace 1 silent` means the board sits on workspace 1 without switching focus to
it at boot, so the user lands where they were. Verify: `silent` is valid in the current
Hyprland rule parser version on the target machine [verify].

Also worth exposing: `bind = SUPER, D, exec, hyprboard toggle` and a Lua equivalent
`hl.bind("SUPER, D", hl.dsp.exec_cmd("hyprboard toggle"))` for Lua-config users.

---

## 6. Grid and widget system

### 6.1 Do not use GridView (or GtkGridView)

`GridView` docs: it "displays data from models created from built-in QML types",
supports `reuseItems`, `positionViewAtIndex`, snap modes, and flows (`LeftToRight`,
`TopToBottom`). [verified: qml-qtquick-gridview.html] It is a **scrolling, index-linear
view**: item N goes where the flow puts it. Dashboard widgets have `col/row/colSpan/
rowSpan`, gaps, and no scrolling.

Evidence from the mature implementation: Plasma's desktop containment persists applet
geometry per resolution under keys like `ItemGeometries-1920x1080`, with
`ItemGeometriesHorizontal/Vertical` fallbacks, rather than deriving positions from a
view index. [verified: `/usr/share/plasma/plasmoids/org.kde.desktopcontainment/contents/ui/main.qml`]
Plasma does use `GridView` in `FolderView.qml` for icon grids, with computed
`cellWidth`/`cellHeight` and drop-cell arithmetic [verified] — that is an icon grid, and
it still hand-computes drop targets because the view will not do spans.

Conclusion: own the geometry. ~200 lines of C++ + `Behavior` beats fighting a view.

### 6.2 GridGeometry

```cpp
// GridGeometry: pure functions, unit-testable, no Qt Quick dependency
struct GridSpec {
    int cols = 12, rows = 6;
    qreal margin = 32, gap = 16;
};

// cellW = (width - 2*margin - (cols-1)*gap) / cols
inline qreal cellW(const GridSpec& s, qreal w) {
    return (w - 2*s.margin - (s.cols-1)*s.gap) / s.cols;
}
inline QRectF cellRect(const GridSpec& s, QSizeF win, int col, int row,
                       int cs, int rs, bool mirrored)
{
    const qreal cw = cellW(s, win.width()), ch = cellH(s, win.height());
    int c = mirrored ? s.cols - col - cs : col;         // mirror in the model
    return QRectF(s.margin + c*(cw+s.gap), s.margin + row*(ch+s.gap),
                  cs*cw + (cs-1)*s.gap, rs*ch + (rs-1)*s.gap);
}
```

Snap on drop: `col = round((x - margin) / (cw + gap))`, then clamp spans so
`col + cs <= cols`. Collision: reject and animate back; do not auto-reflow (auto-reflow
in a hand-arranged board feels like the app fighting the user).

### 6.3 RTL, precisely

- Component tree: `LayoutMirroring.enabled: Theme.rtl` for anchors and widget-internal
  Rows. [verified semantics: qml-qtquick-item.html]
- Grid math: mirror `col` in `GridGeometry` as above. **Do not** apply LayoutMirroring to
  the board root, or `x` and the drag delta both flip and cancel out.
- Text: rely on bidi in `Text`; set `horizontalAlignment` from locale, not hardcoded
  `Text.AlignLeft`.
- Numbers/dates: `QLocale` with `Persian, Iran` for display; keep canonical values in
  Gregorian ISO internally. Never store a Jalali string as the source of truth.
- Test matrix: `LANG=fa_IR` + `RTL=1`, checked on screenshots, not by eyeballing logic.

### 6.4 Drag and resize

`DragHandler` gives `activeTranslation`, `xAxis`/`yAxis` enable flags, and `target`.
[verified: qml-qtquick-draghandler.html] The real-world pattern is the Plasma applet
delegate: `DragHandler` + `grabToImage()` + `Drag` for cross-container drag, with the
grab image as the drag cursor. [verified:
`plasmoids/.../explorer/AppletDelegate.qml`]

For an in-place board we do not need cross-container `Drag`; we need position updates +
a ghost:

```qml
WidgetFrame {
    id: frame
    property int col: model.col, row: model.row
    property int colSpan: model.colSpan, rowSpan: model.rowSpan

    x: board.rectFor(col, row).x
    y: board.rectFor(col, row).y
    width: board.rectFor(col, row).width
    height: board.rectFor(col, row).height

    Behavior on x { SpringAnimation { spring: 3.2; damping: 0.42; mass: 0.9 } }
    Behavior on y { SpringAnimation { spring: 3.2; damping: 0.42; mass: 0.9 } }
    Behavior on width  { SpringAnimation { spring: 3.2; damping: 0.42 } }
    Behavior on height { SpringAnimation { spring: 3.2; damping: 0.42 } }

    DragHandler {
        id: drag
        target: null                       // we move by cell, not by pixel
        enabled: board.editing
        onActiveTranslationChanged: {
            frame.x = board.snapRect(col, row, activeTranslation.x,
                                     activeTranslation.y).x
            frame.y = board.snapRect(col, row, activeTranslation.x,
                                     activeTranslation.y).y
        }
        onActiveChanged: if (!active) {
            const cell = board.cellAt(frame.x, frame.y)
            if (!board.occupiedByOther(model.id, cell, colSpan, rowSpan))
                model.moveTo(cell.col, cell.row)
        }
    }
    z: drag.active ? 100 : 0
}
```

Resize: one `DragHandler` per handle (start with the bottom-end handle only), computing
new span from the drag delta in cell units, clamped to `minSize`. Four-corner resize is a
v2 polish item; two handles (bottom-end, right-end) cover 95% of use.

Editing affordance: the grid must not eat clicks in normal mode. `board.editing` toggles
on long-press or a dedicated edit key, dims the board, and shows cell guides. Otherwise
widgets receive all input normally — this is what makes it an app rather than a canvas.

### 6.5 Persistence

```json
{
  "schemaVersion": 1,
  "breakpoints": {
    "12x6": [
      { "id": "w1", "type": "clock",  "col": 0, "row": 0, "colSpan": 4, "rowSpan": 2 },
      { "id": "w2", "type": "agenda", "col": 4, "row": 0, "colSpan": 4, "rowSpan": 4 }
    ]
  }
}
```

Key on the **column count**, not on pixel resolution like Plasma's
`ItemGeometries-1920x1080`. Column count is the thing that actually changes layout; two
different 1080p screens should share a layout. Keep a `default` bucket for unknown
breakpoints and remap by clamping. Write atomically (temp file + rename) so a crash
mid-save does not lose the board.

### 6.6 Widget model

v1: built-in only, registered in C++:

```cpp
struct WidgetType {
    QString id;            // "clock"
    QString name;          // translated
    QSize   minSize{1,1}, defaultSize{2,2};
    QString qmlSource;     // "qrc:/qt/qml/HyprBoard/Widgets/Clock.qml"
    QVariantMap defaultSettings;
};
```

Instances carry their own `settings` map. Settings UI is generated from a JSON schema per
type (`type: string|number|enum|bool`, `min`, `max`, `values`, `label`) — one generic
form, no per-widget settings QML in v1.

v2 out-of-tree widgets (deferred, see §10) would load `manifest.json` + `Widget.qml` via
`QQmlComponent`:

```cpp
QQmlComponent comp(engine, QUrl::fromLocalFile(widgetFile));
if (comp.isError()) { log(comp.errors()); return nullptr; }   // isolate, keep board alive
QObject* obj = comp.createWithInitialProperties({{"instanceId", id}}, ctx);
```

[verified: `QQmlComponent` has `isError()`, `errors()`, `createWithInitialProperties`,
`loadFromModule`, `loadUrl`] Isolation is error-level only: a bad widget can throw, spin,
read files, or open sockets. See prior art: Omarchy plugins use a `manifest.json` with
`schemaVersion/id/name/version/kinds/entryPoints` and run **unsandboxed**, with
capability-scoped facades added in 4.0.3 [verified]. Any plugin API we ship must say
plainly that it is not a security boundary.

---

## 7. Idle / ambient / lock

Three separate mechanisms, do not conflate:

| Need | API | Reality on Hyprland |
| --- | --- | --- |
| "user idle N minutes" | KIdleTime (`ext-idle-notify-v1` backend) | works [verified] |
| "screen locked" | logind `LockedHint`, `lock-session` | works if the lock flow sets it |
| "don't go ambient, video playing" | MPRIS `PlaybackStatus` | works, ours to implement |
| "inhibit other apps' idle" | XDG Inhibit portal | **not available** (XDPH has no Inhibit) [verified] |

logind semantics: `IdleHint` is set by the session, `LockedHint` by the lock screen;
`SetLockedHint` is documented as "intended to be used by desktop environments"
[verified: `man org.freedesktop.login1`]. So `IdleHint` is not a reliable cross-desktop
idle source; `KIdleTime` is. `LockedHint` is the right signal for "we are locked, stop
ambient mode".

Design:

```
idle 5 min      → ambient (dim board, hide private widgets)
idle 10 min     → hand off to compositor: hypridle → hyprlock (lock)
any input       → ambient exits immediately, no auth
LockedHint true → ambient suspends
MPRIS Playing   → idle timer keeps resetting
```

Ambient is a **mode of the same window**, not a second window and not a lock surface:
- same fullscreen window, `Main.qml` swaps `BoardView` for `AmbientView`
- private widget types (notes, todo, agenda) are excluded by an allowlist by default
- optional `--ambient` CLI mode for a dedicated "always on" board
- do **not** claim screensaver semantics; a normal toplevel cannot cover other apps, and
  a real screensaver overlay needs layer-shell (explicitly out of scope)

Implementation sketch:

```cpp
// IdleService
auto* t = kidletime->addIdleTimeout(5*60*1000);
connect(kidletime, &KIdleTime::timeoutReached, this,
        [this](int id, qint64 msec){ if (id == t->id() && !isPlaybackActive()) emit wentIdle(); });
connect(kidletime, &KIdleTime::resumeFromIdle, this, &IdleService::wokeUp);
// isPlaybackActive(): QDBus query of org.mpris.MediaPlayer2.* PlaybackStatus == "Playing"
// inhibit: kidletime->addIdleTimeout keeps the count but does not stop the compositor's
// own idle; for that use hypridle's rules, not a portal.
```

`simulateUserActivity()` is for resetting our own timer after programmatic navigation, not
for faking system activity. [verified: KIdleTime API]

### 7.1 Global shortcut

v1, no portal:

```
bind = SUPER, D, exec, hyprboard toggle
```

`hyprboard toggle` talks to the running instance over D-Bus (`org.hyprboard.Board.Toggle`)
or `QLocalSocket`; if none is running, it launches and shows. One code path, works
identically on X11 (`xdotool`-free) and Wayland.

Optional, v2: XDG `GlobalShortcuts` portal. It is implemented by XDPH 1.5.0 on this
machine [verified], but on Hyprland the app must still be wired with
`hyprctl globalshortcuts` and a `hl.dsp.global("app:id")` binding [verified: Hyprland
wiki]. GNOME only has it from xdg-desktop-portal-gnome 48+ [verified: release notes].
Given that, the portal buys nothing over a compositor bind for Hyprland-first v1: defer.

KDE path later: `KGlobalAccel` when running under Plasma, since Plasma owns its own
shortcut registry. Keep behind the `Platform` interface.

---

## 8. Desktop integration details

**Exec field codes.** The .desktop `Exec` key has field codes (`%f`, `%F`, `%u`, `%U`,
`%i`, `%c`, `%k`) and they must be escaped correctly; a literal `%` needs `%%`
[verified: desktop-entry spec, "The Exec key"]. Our desktop file:

```ini
[Desktop Entry]
Type=Application
Name=HyprBoard
Exec=hyprboard %U
TryExec=hyprboard
DBusActivatable=true
StartupNotify=false
Categories=Utility;
Icon=org.hyprboard.Board
```

`DBusActivatable=true` requires a matching `org.hyprboard.Board.service` plus D-Bus
method handling — KDBusService gives this nearly free.

**Autostart.** `~/.config/autostart/hyprboard.desktop` per the autostart spec
[verified: autostart-spec], but on Hyprland prefer `exec-once` in `hyprland.conf` so it
starts with the compositor, not with a session manager that may not exist.

**Notifications.** `QSystemTrayIcon::showMessage` / org.freedesktop.Notifications. On
Hyprland a notification daemon (mako/dunst/swaync) provides the service; if absent,
nothing happens — degrade silently.

**Opening apps on another workspace.** Hyprland: `hyprctl dispatch exec "[workspace 2
silent] app"` or the Lua `hl.dsp` equivalent. Generic fallback: launch normally and let
the board lose focus (it stays fullscreen on its own workspace, so nothing is lost). This
must be a `Platform` interface method with two implementations, and the fallback must be
the default when detection fails:

```cpp
class Platform {
public:
    virtual bool placeBoardOnWorkspace(int ws) = 0;
    virtual bool openOnWorkspace(const QString& cmd, int ws) = 0;
    virtual bool isAvailable() const = 0;
};
```

Never shell out to `hyprctl` on a non-Hyprland session. Detect via
`HYPRLAND_INSTANCE_SIGNATURE` + socket presence, and via `XDG_CURRENT_DESKTOP` for the
KDE adapter.

**Flatpak and host commands.** Inside the sandbox, `hyprctl` and arbitrary app launching
need `flatpak-spawn --host` and `--talk-name=org.freedesktop.Flatpak` [verified:
flatpak-spawn(1)]. That is a broad permission and a review flag on Flathub. Options:
- request the permission and document it, or
- keep the compositor integration native-only and let Flatpak users get degraded mode.

Recommend: ship Flatpak **without** host-spawn in v1 (no `hyprctl`, no launch-on-workspace),
and make the AUR/native package the full-featured one. Turning a dashboard into a
sandbox escape hatch for `hyprctl` is a bad trade.

**Weather data.** Open-Meteo needs no API key and allows non-commercial use [verify: terms].
That keeps v1 account-free, matching the local-first goal.

---

## 9. Risks

| # | Risk | Severity | Mitigation |
| --- | --- | --- | --- |
| 1 | Qt Quick accessibility is opt-in per item and untested against Orca on Hyprland | High | Keyboard-first navigation from day one; `Accessible.*` required on every interactive item; add an Orca/accerciser smoke test to CI-adjacent manual gate; keep QWidget fallback possible for settings |
| 2 | A normal app cannot place itself on a workspace, choose a monitor, or launch apps elsewhere | High | `Platform` interface + `doctor` command that prints exact compositor config; degraded mode is a plain fullscreen window that still works; never fake the capability |
| 3 | Ambient mode leaks private data on an unlocked screen | High | Default ambient allowlist excludes notes/todo/agenda; require an explicit opt-in per widget; suspend ambient on `LockedHint`; document it in the UI |
| 4 | Flatpak runtime lags Qt (6.11 vs local 6.12) and host integration is sandboxed | Medium | Baseline 6.8, CI builds inside `org.kde.Platform`, no host-spawn in v1, native packages are first-class |
| 5 | RTL regressions from absolute grid math + mirrored drag deltas | Medium | Mirror `col` in the model, not the scene; `LANG=fa_IR` screenshot tests; keep Gregorian ISO as source of truth |
| 6 | Idle/shortcut fragmentation across compositors and desktops | Medium | KIdleTime as the one idle API, compositor bind for shortcuts, portal and KGlobalAccel as optional adapters behind `Platform`, feature-detect and degrade |

Honorable mentions: LGPL compliance if anyone tries to static-link Qt (forbid it in
CMake); Hyprland config syntax drift (`windowrulev2` vs newer rule syntax) breaking the
generated snippet (version the snippet and test on the target release).

---

## 10. Defer

| Item | Why defer |
| --- | --- |
| Out-of-tree widget plugin API | QML plugins are unsandboxed; a manifest is not a boundary. Built-ins prove the contract first |
| Layer-shell overlay / true screensaver surface | Explicit non-goal; Hyprland-only; conflicts with "normal app" |
| Multi-monitor per-screen boards | Needs one window per screen + compositor placement rules; v2 |
| XDG GlobalShortcuts portal | Adds a code path that still needs a manual compositor binding on Hyprland |
| KGlobalAccel / KDE adapter | After the Qt-only build is stable |
| Photos, media, system stats widgets | Widget count is not the differentiator |
| CalDAV write, OAuth | Read-only `.ics` + vdirsyncer covers the job |
| WYSIWYG markdown | `setMarkdown` renders; editing stays plain text |
| Auto-reflow of the grid on collision | Feels like the app fighting the user; reject + animate back instead |
| Four-corner resize | Bottom-end + right-end handles first |

---

## 11. Open items to verify before committing

1. Orca + Qt Quick a11y pass on Hyprland, with `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`.
2. Real memory with GL (`QSG_RHI_BACKEND=opengl|vulkan`) on Hyprland at 3840×2160.
3. Whether `workspace 1 silent` is still valid syntax on the target Hyprland release.
4. Distro Qt 6 versions for the packages we promise (Debian/Fedora/Ubuntu) — do not
   publish a support matrix until checked.
5. `libqsqlite` FTS5 availability in the Qt build we ship (only matters when notes search
   moves to SQLite).
6. Open-Meteo terms for a bundled non-commercial app.
7. WebKitGTK/Tauri numbers, only if we ever need to re-argue the rejection.
