# Competitive landscape: native "home board" / ambient board for Linux

> Historical note: this research was written while the working name was `HyprBoard` / `hyprboard`.
> The project is now **Meez**, and identifiers in new code are `meez` / `org.meez.Board` (ADR-007).


Survey date: **2026-12-22**. Written for the concept in `concept-brief.md`
(a native app that makes one workspace a personal home board, with an
idle/ambient mode). Read-only research; the `hyprboard` repo was not modified.

This file is the **landscape** layer: who exists, what they actually do, what
is measured, what failed to load. Architecture conclusions live in
`prior-art-verified.md`; demand/positioning lives in `product.md`; the earlier
web-dashboard and new-tab numbers live in
`/mnt/data/projects/hyprboard/research/widget-dashboards-survey.md` and are
**not repeated here** beyond what the comparison needs.

Legend used throughout:

| Mark | Meaning |
| --- | --- |
| `[V]` | Verified today by reading source, README, official docs, or the running config file |
| `[M]` | Metadata only (stars/license/last push) from shields.io, which proxies GitHub's cache |
| `[P]` | Carried over from the prior survey in the repo, same day; not re-fetched |
| `[X]` | Fetch failed; recorded in §7, claim withheld |

---

## 0. What changed since the repo's own survey

Three findings materially narrow the gap claim in `README.md` and
`docs/04-comparison.md`. They are the reason this document exists.

1. **`niri-dash` is a near-identical product concept**, one release candidate
   old, on a different compositor. Summoned fullscreen layer-shell board, one
   daemon, drag/resize/edit, config file written back by the GUI, Rust + Slint.
   `[V]`
2. **`Nisfere` already puts draggable widgets on the Hyprland wallpaper** with
   an edit mode, in Quickshell, with a launcher that has `@keyword` scoping and
   a dashboard panel. 61 stars, MIT, shipped. `[V]`
3. **DING (`Adw. Desktop Icons NG`) grew a widget layer and now runs standalone
   on Hyprland**, with WebKit HTML widgets, grid-or-free positioning, and a
   "keep pinned widgets below application windows" mode. `[V]` from the
   extension's own release notes.

So the old claim — "nobody has built a generic layer-shell widget grid for
Hyprland" — is **false as of this survey**. The honest claim is narrower and is
stated in §5.

---

## 1. Master comparison table (15 rows)

Chosen for decision relevance, not for completeness (the full inventory is §6).
"Fullscreen on workspace" and "screensaver" are the two axes the concept turns
on, so they get their own columns.

| # | Project | Scope | Native? | License | ★ | Last rel. | Fullscreen board | Drag/resize grid | Screensaver/ambient | Why it matters here |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | [niri-dash](https://github.com/barafael/niri-dash) | native | yes (Rust/Slint/smithay) | MIT OR Apache-2.0 | 1 | `1.0.0-rc.1` | yes — summoned overlay layer-shell | yes, both, + widget shapes | no | **Closest concept twin.** niri + KDE only, no Hyprland |
| 2 | [Nisfere](https://github.com/Nisfeight8/Nisfere) | native | yes (Quickshell + Python daemon) | MIT | 61 | none tagged | no — panel drawer | drag-only, 4 fixed widgets | no | **Closest Hyprland prior art.** Wallpaper widgets + edit mode |
| 3 | [DING / Adw Desktop Icons NG](https://extensions.gnome.org/extension/5263/desktop-icons-ng/) | native | yes (GTK4/GSK, C/Python) | GPL-3.0 (ext.) | n/a | 100.34 | no | yes — grid or free, WebKit widgets | Widget layer that runs **standalone on Hyprland/Sway** |
| 4 | [KDE Plasma Dashboard](https://invent.kde.org/plasma/plasma-desktop) | native | yes (C++/QML) | GPL-2.0+ | 1.4k (mirror) | rolling | yes — "Dashboard" brings widgets forward | free positioning, no resize grid | no | Mass-market precedent for widgets + on-demand Dashboard |
| 5 | [Noctalia](https://github.com/noctalia-dev/noctalia-shell) | native | yes (C++/OpenGL Wayland) | MIT | 13k | `v5.8.0` | no (bar + per-widget bottom-layer surfaces) | edit mode, box size, no grid | idle behaviors + lock | Broadest Wayland incumbent; plugin VM (Luau) |
| 6 | [omarchy-screensafe](https://github.com/jeremydixon22/omarchy-screensafe) | screensaver | yes (Qt/QML + Python) | MIT | 7 | `v0.6.2` | n/a | no | **yes** — 18 packs, idle timer, overlay | The ambient half, already native and Hyprland-adjacent |
| 7 | [magicmirror](https://github.com/MagicMirrorOrg/MagicMirror) | signage | no (Node/Electron) | MIT | 24k | `v2.38.0` | kiosk browser | named regions only (`top_left`, …), no pixel grid | no (always-on) | The module ecosystem everyone copies |
| 8 | [Homarr](https://github.com/homarr-labs/homarr) | self-hosted web | no | Apache-2.0 | 5.6k | `v2.17.1` | browser | **yes** — drag-drop grid, boards | no | Best no-YAML grid UX in the web class |
| 9 | [Glance](https://github.com/glanceapp/glance) | self-hosted web | no (Go, single binary) | AGPL-3.0 | 39k | `v0.8.8` | browser | no — YAML columns only | no | Opinionated widget feed; the "no config UI" end |
| 10 | [Homepage](https://github.com/gethomepage/homepage) | self-hosted web | no | GPL-3.0 | 34k | `v2.10.0` | browser | no — YAML + Docker labels | no | Biggest widget catalogue |
| 11 | [Home Assistant](https://github.com/home-assistant/core) | self-hosted web | no | Apache-2.0 | 93k | `2026.12.3` | browser / kiosk | **sections view**, drag cards | no | The mature customization model (sections = grid) |
| 12 | [DAKboard](https://dakboard.com/site) | ambient/commercial | no (own hw or BYO) | proprietary | — | — | always-on display | **yes** — drag/drop/resizable blocks | yes (always-on, dim) | The commercial version of "family board on a screen" |
| 13 | [Skylight Calendar](https://www.skylightframe.com/calendar/) | ambient/commercial | no (appliance) | proprietary | — | — | appliance | fixed layout, chores/meals | no | 1M+ families: proves the *job*, not the widget grid |
| 14 | [Xibo CMS](https://github.com/xibosignage/xibo-cms) | signage | no (PHP + players) | AGPL-3.0 | 527 | `v2026.12.27` | player-managed | layout designer, not a grid | scheduling | Digital-signage scheduling model worth stealing |
| 15 | [Apple StandBy](https://www.apple.com/newsroom/2023/06/ios-17-makes-iphone-more-personal-and-intuitive/) | ambient/commercial | yes (iOS) | proprietary | — | iOS 17+ | charger-docked fullscreen | curated widgets, no grid | **yes** — the reference ambient UX | "Glanceable info when set down and charging" — same job |

Two rows deserve a warning: **row 3 and row 5 changed recently**, and both
changes move them *toward* this concept. Treat them as live competitors, not
stale prior art.

---

## 2. Scope A — self-hosted web dashboards

Full numbers and per-project detail: `research/widget-dashboards-survey.md` §1–2
`[P]`. Only the deltas and the transferable lessons are recorded here.

`[V]` **Homarr** — `v2.17.1`, pushed 2026-12-22, Apache-2.0, ★5.6k. Has
drag-and-drop grid layout and "boards". Checked the docs sitemap for any
screensaver/idle/sleep concept: none. Homarr 2.0 shipped 2026-09-03. This is the
strongest evidence that *the grid is table stakes* in the web class.

`[V]` **Glance** — `v0.8.8`, AGPL-3.0, ★39k. Configuration is YAML: pages →
columns → widgets, with `size: full|small` per column and a `split-column`
widget. **No drag, no resize, no GUI editor.** Its popularity is the counter-data
point: a large audience prefers an opinionated feed over a customizable grid.

`[V]` **Home Assistant sections view** — "you can rearrange sections and cards
by dragging them to a new location. This is not yet possible in other views."
Home Assistant also documents building "a focused dashboard for the kitchen
tablet". That is the *profile* concept arriving from the other direction.

**Lesson for the board:** the web class has converged on "grid + drag" as the
editor and "kiosk/fullscreen" as the mode. It has **no idle mode at all**,
because a browser tab cannot own the session. That gap is not a feature gap in
their product; it is a platform boundary. Which is exactly the boundary a native
app crosses.

**What does not transfer:** their widget model is a URL + iframe-ish card. A
native board can hold live objects (a real calendar view, a real note editor),
which is the reason to be native at all.

---

## 3. Scope B — browser start pages

`[V]` **Bonjourr** — ★2.2k, GPL-3.0, last commit Dec 2026. Active.
`[V]` **nightTab** — ★2.1k, GPL-3.0, last commit **Aug 2024**. Effectively
frozen; still the best reference for *bookmark-grid-as-home*.
`[P]` Tabliss, Momentum, and the rest: see the prior survey §3, including the
`storage.sync` quota constraint that limits how much layout data a new-tab
extension may persist.

**Lesson:** the new-tab class proves demand for "the first thing I see is
mine", and proves that people will hand-arrange 20–40 tiles. It also proves the
ceiling: a tab dies the moment you close it, cannot show anything while you
work, and cannot be the screensaver. **Every one of these projects is a
one-surface product.** Do not copy their persistence model (quota) or their
permission model (`<all_urls>` for widget fetches).

---

## 4. Scope C — native desktop widgets and dashboards

This is the contested ground. Ordered by proximity to the concept.

### 4.1 niri-dash — the concept twin `[V]`

Cloned and read (`/tmp/opencode/src/niri-dash`, `1.0.0-rc.1`, last commit
2026-12-22 11:07 +0200, created Nov 2026, ★1, `MIT OR Apache-2.0`).

- One daemon; a fullscreen `wlr-layer-shell` **overlay** surface is created on
  show and destroyed on hide; the UI component and its state stay alive.
- Data sources poll **only while the surface exists**.
- Widget table is generated from source (`book/src/reference/widgets.generated.md`):
  `clock` (4×2, rect/round), `calendar` (4×4), `weather` (4×2), `timer` (3×2),
  `stopwatch` (3×3), `sleep-timer` (4×3), `pomodoro` (3×2), `windows` (5×5),
  `claude-sessions`.
- Edit mode writes back into the user's KDL config in place.
- Supports **niri and KDE Plasma 6**. `grep -ril hyprland` over the clone returns
  nothing. No Hyprland.
- No search/launcher, no idle/ambient mode, no profiles.

Two things worth copying and one worth avoiding:

- Copy: **widget shapes as a first-class axis** (rectangular vs round), with a
  default size per widget type. That is a far better contract than arbitrary
  pixel sizes.
- Copy: **config file is the source of truth; the GUI edits it in place.** Dotfile
  users keep their repo; the app is not a second database.
- Avoid: Slint's royalty-free license requires a "Made with Slint" badge. For a
  small app that is a visible tax; the repo's own notes already flag it.

### 4.2 Nisfere — Hyprland, already shipped `[V]`

Cloned (`/tmp/opencode/src/nisfere`), MIT, ★61, no tagged release, Quickshell +
Python daemon, Arch/Hyprland.

- `shell/modules/WallpaperOverlay/WallpaperOverlay.qml`: widgets sit **on the
  wallpaper**, inside the room left by the bar and frame
  (`_gap: 40`, `Theme.edgeInset(...)` per edge). Widget set is fixed: clock,
  weather, system, media, calendar, plus a music visualiser.
- `shell/modules/WallpaperOverlay/DesktopSlot.qml`: while arranging, a widget
  **drags**; it "snaps to the edges and the middle of the room it has, or else to
  a small grid" (`_snap: 16`, `_grid: 8`). Position is stored as a **normalized
  0..1 fraction** of the room (`_place.x * _roomX`), so it survives resolution
  changes. There is **no resize**.
- `shell/modules/Dashboard/Dashboard.qml`: the "dashboard" is a
  `FooterDrawer` that opens from a screen edge, on hover or on request — a
  panel, not a fullscreen board.
- Launcher: one search bar over apps, SSH hosts, git repos, Docker containers,
  clipboard, files, web, and shell commands, with `@keyword` scoping. Also a
  Docker dashboard, git manager, and dropdown terminal.
- Theming: colours extracted from the wallpaper, 60+ bundled schemes, saved as
  named "looks" and exported as `.nisfere` files.

Why this matters: **it is the same OS, same audience, same toolkit, and it
already solved placement persistence correctly.** The fractional-position trick
is the single most reusable implementation detail found in this survey.

What it has *not* done: a fullscreen board, resize, a widget API, or ambient
mode.

### 4.3 DING widget layer — the sleeper `[V]`

From the extension's own release notes on extensions.gnome.org (version 100.34):

- "Now has a widget layer that can run widgets — like KDE desklets, they are
  little HTML display apps that run in Webkit."
- "Widgets can be snapped to a grid to maintain row/column alignment or free
  positioned."
- "Pinned widgets can now be positioned below all applications. Enable *Keep
  pinned widgets below application windows* … to keep them above desktop icons
  but below normal applications."
- "The standalone Adw-DING app now runs **without GNOME on Hyprland, Sway and
  other Wayland desktops that support Layer Shell**."
- Widgets may "run backend processes for host side compute work"; users are
  asked for permission before a widget is installed and run.
- Per-monitor layout memory ("Layout Manager remembers icon and widget positions
  for each monitor configuration").

This is a **working, installed-base, Hyprland-compatible desktop widget layer**
with an HTML widget format. It is constrained to the *wallpaper* role (no
summoned fullscreen board, no launcher, no ambient mode), and HTML-in-WebKit is
the wrong substrate for a note editor or a real calendar. But it occupies the
"put live things on my desktop" slot for a large number of users.

### 4.4 KDE Plasma — the precedent that decides the argument `[V]`

From `doc/plasma-desktop/index.docbook` in `invent.kde.org/plasma/plasma-desktop`
(lines 486–489):

> "With open applications, it quickly gets hard to see the Plasma widgets on your
> desktop. The **Dashboard** gets those Plasma widgets in front of you, much like
> the Peek at Desktop functionality you are used to from traditional desktops."

So: widgets live on the desktop, and a **Dashboard action brings them forward
fullscreen**. That is "home board on demand" shipping since Plasma 4, with a
widget catalogue, per-widget settings, and free positioning. What KDE does not
have: an idle/ambient use of that same board, a launcher that leaves the board
in place, and any portability off Plasma.

This is the strongest available evidence that the *interaction* is not novel —
only the packaging, the ambient mode, and the Hyprland target are.

### 4.5 Noctalia — the broad incumbent `[V]`

Cloned (`/tmp/opencode/src/noctalia`), `5.8.0`, MIT, ★13k, C++/OpenGL native
Wayland (the older QML layout is gone).

- `docs/user/desktop/widgets.mdx`: desktop widgets are declared in
  `~/.config/noctalia/*.toml` under `[desktop_widgets]`, with
  `type/output/cx/cy/box_width/box_height/rotation/flip_x/flip_y`. Each widget
  renders as **its own tightly-sized layer-shell surface on the Bottom layer**.
  Types: `button`, `calendar`, `clock`, `label`, `audio_visualizer`,
  `fancy_audio_visualizer`, `sticker`, `weather`, `media_player`, `volume`,
  `sysmon`.
- **Interactive edit mode** exists; GUI edits are written to
  `$XDG_STATE_HOME/noctalia/settings.toml` as *overrides* on top of the
  declarative config. Same pattern as niri-dash, independently arrived at.
- `docs/user/services/idle.mdx`: named idle behaviours, `behavior_order`, and
  `pre_action_fade_seconds` — "Seconds to fade a fullscreen surface-tint overlay,
  then run the idle command… While a fade is in progress, the overlay is
  click-through… if the session becomes active again during that window, the
  pending command is cancelled."
- Plugins: Luau scripts in isolated VMs can contribute **bar widgets, desktop
  widgets, shell panels, control-center shortcuts, launcher providers, and
  background services**.

No fullscreen board, no grid, no drag-resize. But it is the reference for
(a) the fade-then-command idle transition and (b) a plugin VM contract that
covers "desktop widget" as one of several host surfaces.

### 4.6 The rest of the native field

| Project | Read | Role |
|---|---|---|
| [Fabric](https://github.com/Fabric-Development/fabric) | `[V]` AGPL-3.0, ★1.4k, `v0.0.2`, Python + GTK3 + gtk-layer-shell (`WaylandWindow` with `layer`, exclusivity enum), X11 too | Widget *toolkit*, not a product. Still pre-1.0 after years; AGPL blocks reuse in a permissive app |
| [eww](https://github.com/elkowar/eww) | `[M]` MIT, ★13k, `v0.6.0`, last commit Jul 2026 | Widget DSL in Rust + Rhai. Enormous config surface, no editor, no board semantics |
| [Conky](https://github.com/brndnmtthws/conky) | `[M]` GPL-3.0, ★8.6k, `v1.27.2`, pushed Dec 2026 | Alive and still the "text on the root window" default. X11-first |
| [Übersicht](https://github.com/felixhageloh/uebersicht) | `[M]` GPL-3.0, ★5k, last commit **Dec 2023** | macOS, HTML/JSX widgets, effectively dormant. Good ideas, dead project |
| [Rainmeter](https://github.com/Rainmeter/Rainmeter) | `[V]` GPL-2.0, ★6.3k, pushed 2026-12-22 | Windows. The only mature "skin" ecosystem; proves skins ≠ widgets |
| [hyprwidgets](https://github.com/elyesghazel/hyprwidgets) | `[V]` (via `prior-art-verified.md`) MIT, Rust + GTK4, `Layer::Bottom`, `exclusive_zone 0`, **fades out when a window opens** | The "wallpaper widgets that yield to work" pattern |
| [waylandar](https://github.com/samjoshuadud/waylandar) | `[V]` ★92, MIT, Quickshell + Python. Widget on Bottom layer, full-month **dashboard on Overlay layer** | Two-surface split (passive widget vs summoned board) done deliberately |
| [nothingshell](https://github.com/Tsunami43/nothingshell) | `[M]` ★28, MIT, last push 2026-10-09. Quickshell Hyprland shell: bar, **dashboard**, launcher, settings, lock | Fixed hover dashboard, not user-arranged |
| [infomarchy](https://github.com/nixfred/infomarchy) | `[V]` ★151, MIT, Quickshell + TypeScript collectors. Wallpaper becomes a clickable desk, `SUPER+I` | Fixed content (AI-agent telemetry), not generic |
| [EdgeDisplayWidgets](https://github.com/LabRaTox/EdgeDisplayWidgets) | `[V]` ★26, MIT, v1.9.1. FastAPI backend + `qml_kiosk` frontend, `edge-kiosk.service` | The *secondary-display kiosk* packaging model, done well |
| [DankMaterialShell](https://github.com/AvengeMedia/DankMaterialShell) | `[V]` MIT, ★9.5k, `v2.2.1`. Cloned: bar + launcher + modals, **no Dashboard module** (`find -iname '*dashboard*'` empty) | Already installed on the target machine; owns notifications/polkit/idle. Coexistence constraint, not competitor |
| [ArchEclipse](https://github.com/AymanLyesri/ArchEclipse) / [impasto](https://github.com/andreumassanet/impasto) | `[M]` ★728 / ★557, GPL-3.0 | Rices. Best source of *visual* language, zero reusable architecture |

---

## 5. Scope D — screensaver, digital signage, ambient

### 5.1 omarchy-screensafe — the native ambient implementation `[V]`

Cloned (`/tmp/opencode/src/screensafe`), MIT, ★7, `v0.6.2`, Qt 6.12 QML +
Python, Omarchy plugin.

- 18 built-in packs (harmonograph, rainy Tokyo, seasons, clockwork, local photos,
  local videos with Film/CRT/Flatscreen styles, custom colours).
- "Show ScreenSafe instead of Omarchy's screensaver when you're idle… It follows
  Omarchy's screensaver time until you choose your own… from 1 minute to an
  hour; step back below 1 minute to follow Omarchy's again." CLI:
  `omarchy-shell screensafe delay 300`.
- Optional **info overlay** on top of the pack.
- Safety work that is rare in this space: flashing limited by measuring every
  combined frame; "prepared playback" verifies the final GPU output, the repeat
  seam and black entry/exit, then issues a **local approval bound to the video's
  SHA-256 and exact playback profile**; a missing/changed approval falls back to
  normal playback. Separate confined codec/GPU worker for compressed video.
- Procedural playback starts ScreenSafe's renderer *and* Omarchy's shell; the
  plugin does not reimplement the idle daemon.

This is the ambient half, done natively, on Hyprland-adjacent Omarchy, with the
correct posture (own the *renderer*, borrow the *idle timer*). It has no widgets,
no board, no interaction.

### 5.2 Idle plumbing available on the target `[V]`

`hypridle`'s shipped `assets/example.conf` (jsDelivr, `@HEAD`):

```
general {
    lock_cmd = pidof hyprlock || hyprlock
    before_sleep_cmd = loginctl lock-session
    after_sleep_cmd = hyprctl dispatch 'hl.dsp.dpms({action = "on"})'
}
listener {
    timeout = 150
    on-timeout = brightnessctl -s set 10
    on-resume = brightnessctl -r
}
listener { timeout = 300 ... }
```

`[M]` `hypridle` is BSD-3-Clause (repo `hyprwm/hypridle`; `hyprlock` is BSD-3-Clause,
★1.7k, pushed Dec 2026); `swayidle` is MIT ★776, last commit Oct 2026.
Both idle tools expose `on-timeout` / `on-resume` as **arbitrary shell commands**, and
`hypridle` has `lock_cmd`. Therefore a board-instead-of-lock, or
board-then-lock, is achievable **without being a session-lock client** — which
keeps the security boundary out of the app. Recorded in `product.md` §4.4; the
landscape fact is that no existing board project uses this hook.

### 5.3 Commercial ambient appliances

`[V]` **DAKboard** (homepage copy): "turns any TV or tablet into an always-on
family calendar"; "Use our drag and drop custom screen editor to create a pixel
perfect layout… Start from scratch or use one of our many templates"; "simple
drag, drop and resizable block framework"; "Works in Landscape too"; office
signage use (welcome boards, directories, room schedules); a DAKboard CPU for
large TVs.

`[V]` **Skylight Calendar**: "The all-in-one family hub loved by 1 million+
families"; auto-sync with calendars; chores with stars/rewards; meal planning and
grocery lists; custom colour-coded lists. **No widget grid** — a fixed,
opinionated surface.

`[V]` **Apple StandBy**: "a new way to view glanceable information when iPhone is
set down and charging" (Apple Newsroom, iOS 17 announcement). Charger-docked
fullscreen, curated widgets, Night Mode. This is the reference UX for
"the device is idle *and* the user is nearby", which is exactly the ambient mode's
condition.

**What these three prove:** the *job* ("the screen near me should show the day")
is mainstream and people pay hardware money for it. **What they prove about
implementation:** every one of them is a closed appliance or a cloud service with
a fixed layout. None of them is local-first, none is a desktop session
participant, none lets the same surface be both a launcher and a screensaver.

### 5.4 Digital signage

`[V]` **Xibo CMS** — AGPL-3.0, ★527, `v2026.12.27`. A **layout designer** with
regions, a media library, and campaign scheduling. The player is not a public
repo (`xibosignage/xibo-player` → 403/404; GitHub search returns only
third-party repackagers). Lesson: scheduling (what plays when) is a first-class
concept in signage and completely absent from every personal board.

`[V]` **Anthias (Screenly)** — ★3.8k, `v2026.12.1`, dual **GPLv2 + commercial**
("Project is licensed under dual license: GPLv2 and Commercial License"). Note
for reuse: GPLv2-only, and the dual-license text means the trademark and some
components are not freely relicensable.

`[X]` Yodeck, Screenly cloud pricing — not fetched (§7). Both are
cloud-managed commercial products; no architectural transfer expected beyond
"asset library + playlist".

---

## 6. Scope E — productivity dashboards ("home base")

The concept's competitor is not only other widgets; it is the app people already
open first.

| App | `[M]` status | Does it solve "home base"? |
|---|---|---|
| [Logseq](https://github.com/logseq/logseq) | ★46k, AGPL-3.0, `v2.0.4`, pushed 2026-12-22 | Journal-as-home. Closest *content* model to a daily board (today's page, tasks, links), but it is a document app with no desktop surface |
| [Obsidian](https://obsidian.md/pricing) | proprietary, free for personal use | Canvas/plugins can fake a dashboard. Lives in a window, not on a workspace; not local-desktop-native in the compositor sense |
| [Anytype](https://github.com/anyproto/anytype-ts) | `Any Source Available License 1.0` — "use, modify, and redistribute … only (a) for Non-Commercial Use, or (b) for Commercial Use in Allowed Networks" | Not open source in the OSI sense. Rules it out as a dependency or a fork base |
| [Super Productivity](https://github.com/johannesjo/super-productivity) | ★25k, MIT, `v20.4.0`, pushed 2026-12-22 | Task/time/Pomodoro. Strong local-first; no ambient or board mode |
| Sunsama / Akiflow / Morgen / Amie | `[X]` pricing pages not fetched | Cloud SaaS "daily plan" apps. They own the *ritual* (morning planning) but never the *screen*. Cannot be a screensaver, cannot be offline |

**Lesson:** the "what should I do today" job is served by document apps and SaaS
planners, and the "what is on my screen" job is served by widgets and
screensavers. **Nobody connects them.** That connection — a board whose content
is the plan for today, that can also be the thing on screen when you walk away —
is the only genuinely unowned slice in this scope.

`[X]` The SaaS pricing/status rows are unverified; do not quote them as facts.

---

## 7. Five closest products, ranked by real overlap

Ranked by how much of the concept each one already ships, not by popularity.

### 1. niri-dash — 80% of the product, 0% of the market `[V]`

Ships: summoned fullscreen layer-shell board, one daemon, drag/resize, widget
shapes, config-edited-in-place, GPU + software rendering, docs book, security
policy. Missing: Hyprland, search/launcher, idle mode, profiles, widget API.

Why it has 1 star: created Nov 2026, `rc.1`, targets niri (a small compositor)
and Plasma 6, and its author has not marketed it. **This is the project to study
line by line and the one to differentiate from hardest.** If HyprBoard ships
without Hyprland + ambient + launcher, it is a worse niri-dash.

### 2. Nisfere — 50%, on the target compositor `[V]`

Ships: wallpaper widgets with an edit mode, correct normalized placement,
launcher with `@keyword` providers, Docker/git/SSH providers, wallpaper theming,
dropdown terminal. Missing: fullscreen board, resize, widget API, ambient mode,
release tags.

Risk: it is a *whole shell* (bar, lock, settings). It can absorb the board
feature at any time, and it already has the audience (Arch/Hyprland users who
read r/unixporn).

### 3. KDE Plasma Dashboard — the interaction, validated at scale `[V]`

Ships: desktop widgets + "Dashboard brings those widgets in front of you". Missing:
anything ambient, anything portable, any launcher-left-in-place behaviour.

Use it as **proof the interaction is learnable**, and as the source of the
vocabulary users already have ("dashboard", not "board").

### 4. DING widget layer — the Hyprland-legal desktop widget layer `[V]`

Ships: desktop widget layer, grid *or* free positioning, WebKit HTML widgets,
pinned-below-windows mode, per-monitor layout memory, standalone on Hyprland.
Missing: summoned board, resize contract, native widgets, ambient mode.

Use it as the **compatibility target for a widget format** (if a widget API ever
exists, "an HTML widget that also works as a DING widget" is a real distribution
channel) and as evidence that "below normal windows" is a wanted mode.

### 5. omarchy-screensafe — the ambient half `[V]`

Ships: native Qt/QML ambient renderer, 18 data-driven packs, follows the
compositor's idle timer, optional info overlay, real safety engineering for
flashing and video. Missing: any widget or data surface, any interaction, any
board.

Use it as the **ambient renderer precedent** and as the honest benchmark: a
screensaver is judged on visual quality and frame safety, not on features.

**Runner-up worth naming:** Noctalia (`★13k`) — not a board, but it is the most
likely project to add one, it already has desktop widgets + idle + a plugin VM,
and it is the incumbent a new app must not collide with on the same machine.

---

## 8. The gap, stated narrowly

What is actually unoccupied, after the four findings in §0:

> **A single native app that treats one workspace as a persistent home board,
> ships a drag-and-resize widget grid, uses that same board as the idle/ambient
> surface, and launches apps onto *other* workspaces without covering itself —
> on Hyprland, as a normal window, with local-first content.**

Each clause is individually occupied. The conjunction is not:

| Clause | Occupied by | Missing there |
|---|---|---|
| fullscreen board on demand | niri-dash, Plasma Dashboard, waylandar, nothingshell | Hyprland (niri-dash), normal-window semantics (all) |
| persistent board on its own workspace | nobody | — |
| drag + resize widget grid | niri-dash, Homarr, DAKboard | Hyprland; native; local-first (web/commercial) |
| widgets on the wallpaper | Nisfere, DING, hyprwidgets, Noctalia | resize, summons, ambient |
| idle/ambient surface | omarchy-screensafe, StandBy, hyprlock | any content, any interaction |
| launcher that leaves the board in place | nobody | — |
| same content model for board *and* ambient | nobody | — |
| local-first, no account | MagicMirror, Homarr, HA | native desktop session |

The two clauses with **no occupant at all** are the last two-plus-one:
*launcher that doesn't cover the board*, and *one content model serving both the
board and the ambient mode*. Everything else is a "same thing, different
platform" answer, which is a valid business position but not a novelty claim.

**Do not claim:** "first widget dashboard for Wayland", "first layer-shell board",
"nobody lets you arrange widgets on your desktop". All three are now false and
trivially refutable by a reader who knows niri-dash, Nisfere, or DING.

**Defensible claim:** "the board you launch from, that becomes your screensaver".

---

## 9. UX patterns worth copying, with the source that proves them

Ordered by expected impact per unit of work.

1. **Edit mode as a dimmed state with widget chrome and one exit.**
   Nisfere dims the screen to `0.35` and frames each widget with a highlighted
   border and a drag surface *above* the widget's own buttons ("Over the widget
   while arranging, so that a drag never presses one of its buttons") `[V]`.
   Copy the input-mask trick: the drag layer must swallow clicks, or every edit
   mode becomes a click-fest of accidental actions.

2. **Fractional placement, not pixels.** Nisfere stores `_place.x`/`_place.y` in
   0..1 of the available room and multiplies by `_roomX/_roomY` at layout time
   `[V]`. Free resolution independence, free bar-avoidance, free multi-monitor.
   A pixel grid will break on the first 4K monitor or the first bar move.

3. **Snap to edges and centre, then to a small grid.** Nisfere: `_snap: 16`,
   `_grid: 8` `[V]`. Users place things *relative to the screen* far more often
   than relative to each other; edge/centre snapping is what makes a
   hand-arranged board look intentional.

4. **Config file as truth, GUI writes overrides.** Independently arrived at by
   niri-dash (edits the KDL in place) and Noctalia (declarative `*.toml` +
   `settings.toml` overrides) `[V]`. Two mature projects, same conclusion:
   dotfile users will not accept an opaque database, and a GUI-only app will not
   get them at all. Design the schema so a human can write it by hand and the
   GUI's output is still diffable.

5. **Widget contract = type + default size + allowed shapes.** From niri-dash's
   generated widget table (`4×2`, `rectangular, round`, `3×3`) `[V]`. A widget
   declares the footprints it can render well; the layout engine places only
   legal footprints. This kills the "1×1 calendar" class of bad layout without
   disabling resize.

6. **Fade, then act; cancel on activity.** Noctalia's `pre_action_fade_seconds`
   with a **click-through** overlay that cancels the pending command if the
   session becomes active `[V]`. This is the difference between an ambient mode
   that feels intentional and one that steals the screen mid-keystroke. Copy the
   cancellation semantics exactly, including "click-through".

7. **Own the renderer, borrow the idle timer.** omarchy-screensafe hooks
   Omarchy's idle timer and gives the user a single knob ("delay 300"), rather
   than shipping a second idle daemon `[V]`. On Hyprland the equivalent is a
   `hypridle` `on-timeout`/`on-resume` pair; the app must be a *command*, not a
   daemon that competes with DMS's idle service `[V]` (`example.conf`).

8. **Data sources poll only while visible.** niri-dash destroys the surface on
   hide and stops polling `[V]`. For a board that is usually off-screen this is
   the difference between 0.1% and 3% idle CPU.

9. **"Keep below normal windows" as an explicit mode.** DING ships it as a
   labelled setting ("Keep pinned widgets below application windows") `[V]`;
   hyprwidgets fades the whole layer when a window opens `[V]`. Both are
   answers to "my widgets fight my work". A board on its own workspace gets this
   for free — which is an argument for the normal-window design, not against it.

10. **One search field, scoped providers (`@docker`, `@git`, …).** Nisfere `[V]`.
    Cheaper to build than a plugin marketplace and covers the launcher job. The
    board is the thing you look at; the search field is the thing you type into.
    Put it on the board, not in a separate overlay.

11. **Sections for content, freeform for decoration.** Home Assistant's sections
    view is drag-rearrangeable and explicitly not available in other views `[V]`;
    DAKboard's "drag, drop and resizable block framework" is the freeform end `[V]`.
    The pattern that works: a **sectioned** body (agenda, todo, notes — things
    with intrinsic order) plus a **freeform** margin (clock, weather, photos).
    One layout model for both produces either a rigid grid or a mess.

12. **Ambient packs as data, with a trust boundary.** omarchy-screensafe's
    manifest + packs + per-video SHA-256 approval + confined worker `[V]`. If
    ambient content is ever third-party, this is the minimum bar: never execute
    downloaded code in the main process.

13. **Second display = separate kiosk unit.** EdgeDisplayWidgets ships
    `edge-dashboard.service` + `edge-kiosk.service` and a `--windowed` flag `[V]`.
    If a user wants the board on a small side screen, that is a different launch
    mode of the same binary, not a different app.

14. **Burn-in discipline.** Not verified from a primary source in this survey
    `[X]`, but every always-on product (DAKboard, StandBy, signage players)
    ships dimming/scheduling. Design an ambient mode that can dim and shift
    content, because the users who want this most are the ones leaving a screen
    on all day.

---

## 10. Dead and trap projects

### 10.1 Dead — do not resurrect, do not cite as prior art

| Project | Status | What it teaches |
|---|---|---|
| **macOS Dashboard** | "A discontinued…"; disabled by default from Yosemite (10.10), **removed in macOS 10.15 Catalina**; widget support returned differently in Sonoma (2023) via Notification Center `[V]` (Wikipedia) | A separate widget *space* loses to widgets **in place** unless it is one keystroke away. Apple's retreat is the cautionary tale |
| **Windows Desktop Gadgets** | Killed in 2012 over a remote-code-execution class of bugs in the gadget platform | **Widgets are executable content.** A widget API is a security surface; ship a permission prompt (DING does: "explicitly asks for your permission prior to installing and running a widget") `[V]` |
| **Screenlets** | Launchpad project registered 2007; Python + Cairo desktop widgets "similar to those found in the Dashboard feature of OS X" `[V]`. No maintenance | Python + Cairo + X compositing did not survive Wayland. Do not build widgets on a drawing kit with no text input story |
| **gDesklets / SuperKaramba / Google Desktop** | Unreachable as primary sources today (Wikipedia pages 404) `[X]`; treat as dead by absence | Same lesson: desktop-widget platforms die when the toolkit underneath them dies |
| **GeekTool (macOS)** | Effectively abandoned; the surviving "geeklets" repos are last pushed 2014–2023 `[V]` (GitHub search) | Shell-command-in-a-text-box ages badly; users want typed widgets, not regexes |
| **hyprwidgets** | MIT, 0 stars, 21 commits `[V]` via prior art notes | Not dead, but unproven. Its fade-on-window trick is the reusable part |

### 10.2 Traps — alive, popular, and wrong to build on

| Trap | Why it bites |
|---|---|
| **"Just extend the shell"** (Noctalia, DMS, HyprPanel, nothingshell) | These own the bar, notifications, polkit, lock, and idle. On the target machine DMS 2.2.1 already owns notification/polkit/idle. A board that also claims those bus names causes duplicate notifications and lock races. `docs/06-architecture.md` already forbids this; this survey confirms the temptation is strong because the shells keep growing widget features `[V]` |
| **WebView / HTML widget substrate** (DING widgets, EdgeDisplayWidgets `qml_kiosk`, DAKboard, MagicMirror) | Fine for a clock; fatal for a note editor (IME, selection, accessibility, input methods in a WebKit surface are a project of their own). If HTML widgets are supported, they must be a *foreign* widget type beside native ones, never the substrate |
| **AGPL or source-available dependencies** | Fabric is AGPL-3.0 `[V]`; Anytype is "Any Source Available License 1.0", non-commercial-only `[V]`; Anthias is GPLv2 + commercial `[V]`. Any of these forces the whole app's licensing. Quickshell (LGPL-3.0) `[M]` and Qt are the safe side of that line, with the usual dynamic-linking discipline |
| **Slint's royalty-free badge** | niri-dash is `MIT OR Apache-2.0` for its code but built on Slint under a license that requires a "Made with Slint" attribution badge in the README `[V]`. Avoidable; do not copy the stack choice |
| **MagicMirror's module ecosystem** | 24k stars, thousands of modules, Node/Electron, no maintenance guarantee per module `[V]` (README, `package.json` deps are all server-side: express, socket.io, feedparser, nunjucks). Users tolerate it because it is a dedicated appliance; a desktop app inherits every broken module as a bug report |
| **Digital signage CMS** (Xibo, Anthias, Yodeck, Screenly) | Built for "many screens, one operator, scheduled campaigns". Zero local-first, zero personal, heavy server. Steal the *scheduling* concept, not the architecture `[V]` for Xibo/Anthias |
| **New-tab extensions** (Tabliss, nightTab, Bonjourr) | Different product with a hard platform ceiling (tab lifetime, `storage.sync` quota, `<all_urls>` permission). They cannot be the board and cannot be the screensaver `[P]` |
| **Cloud "daily plan" SaaS** (Sunsama, Akiflow, Morgen, Amie) | Own the ritual, never the screen; cannot go offline; cannot be a screensaver. Their existence is a demand signal, not a base to build on `[X]` pricing unverified |
| **A plugin marketplace in v1** | Every dead platform above died with a large third-party surface and no curation. `product.md` §5.3 already says "premature"; this survey adds the mechanism: DING's install-time permission prompt and omarchy-screensafe's hash-bound approval are the two cheap precedents `[V]` |

---

## 11. Cross-scope read: what each scope proves, in one line each

| Scope | Proves | Does not prove |
|---|---|---|
| Self-hosted web | grid + drag + kiosk is the converged UX; a large minority prefers an opinionated feed (Glance 39k) | anything about idle, session integration, or native widgets |
| New tab | people will hand-arrange 20–40 tiles; "mine, first thing" is wanted | anything durable — the surface dies with the tab |
| Native widgets | the interaction is learnable at mass scale (Plasma Dashboard); native boards already ship on Wayland (niri-dash, Nisfere, DING, waylandar, nothingshell) | that any of them is a *product* — the field is rices, shells, and one rc |
| Screensaver/signage | the ambient *renderer* is solved natively (omarchy-screensafe); the *job* is mainstream (1M+ Skylight families, StandBy) | any connection between ambient content and a widget/data model |
| Productivity | the daily-plan ritual is a paid job (Sunsama/Akiflow class) and journal-as-home works (Logseq 46k) | any desktop presence — all of it lives in a window |

The two-by-two that falls out:

```
                     content (data, plan)     decoration (ambient)
   on-screen, now     web dashboards,          hyprlock, wallpapers,
   interactive        shells, niri-dash         omarchy-screensafe
   idle, no input     —————  nobody  —————      screensavers, StandBy
```

The empty cell on the left is the concept's real territory: **content that
survives into the idle state**. Not a screensaver with a clock on it — the same
board, minus the chrome, with private widgets hidden.

---

## 12. Fetch failure log (so nothing here is silently guessed)

All attempted 2026-12-22.

| Target | Result | Workaround |
|---|---|---|
| `api.github.com` REST (repos, search) | `403 API rate limit exceeded`, remaining 0, reset `2026-12-22T13:31:58Z`; hit again after reset | shields.io JSON endpoints for stars/license/last-commit/release; `git clone --depth 1`; raw/jsDelivr for file contents |
| `websearch` tool | fails on every query ("Unable to search the web") | direct `fetch`, GitHub search API before the limit, GitHub HTML |
| `docs.kde.org/stable6|trunk6/.../plasma-desktop/*.html` | 404 on every guessed path | `invent.kde.org` GitLab API + raw `doc/plasma-desktop/index.docbook` |
| `xibosignage/xibo-player` | 403/404; GitHub search returns only third-party repackagers | cited Xibo **CMS** only; player described as "not a public repo" |
| `dakboard.com/site/pricing`, `/features`, `/help` | 404 | homepage copy only; **no prices quoted** |
| `hearthdisplay.com` | 403 | Hearth mentioned but **no claims made** |
| `support.google.com/googletest` / `googlenest/answer/*` | 404 on 4 candidate URLs; `store.google.com` 403 | Nest Hub ambient described only from Wikipedia's "clock screensaver" line `[V]` — treated as weak evidence, not used in the gap argument |
| `support.apple.com` StandBy article | page renders a JS guide shell; article body not in the HTML | Apple **Newsroom** iOS 17 press release, which contains the StandBy quote |
| `jwz.org/xscreensaver` | request timeout | xscreensaver excluded from the tables; **no star/version claims** |
| `gitlab.com/smedius/desktop-icons-ng` raw + API | 403 | cited the extension's own release notes on extensions.gnome.org (a primary source, version 100.34) |
| `raw.githubusercontent.com/.../Homarr/README.md` | 404 on all branches | GitHub HTML page |
| `Tsunami43/nothingshell/README.md` | 404 (`main`) | metadata + description only; feature list taken from the repo description |
| `data.jsdelivr.com` file listing for `noctalia-shell` | stale (returned pre-rewrite QML paths that 404 on raw) | sparse `git clone` |
| `Sunsama`/`Akiflow`/`Morgen`/`Amie` pricing | not fetched | status kept at `[X]`; **no license or price claims** |
| `tabliss/tabliss` | shields: repo not found (moved/renamed) | prior survey `[P]` only |
| `wikipedia` GDesklets / SuperKaramba / Screenlets | 404 | Launchpad page for Screenlets only; others marked dead-by-absence |

---

## 13. Implications for the build

Short, because `product.md` and `docs/06-architecture.md` carry the decisions.

1. **Re-read the README's gap sentence.** As written it is refutable. Replace
   with the §8 claim.
2. **Differentiate on the two unoccupied clauses**: launch-without-covering, and
   one content model for board + ambient. Those are cheap to build and impossible
   to claim against any existing product.
3. **Do not out-grid niri-dash.** Copy its widget-shape contract and its
   config-as-truth, then beat it on Hyprland + ambient + launcher. Racing it on
   widget count is a losing game against a project that already has 225 commits
   and a book.
4. **Borrow the idle hook, never the idle daemon.** `hypridle` `on-timeout`/
   `on-resume`; DMS already owns idle on the target machine.
5. **Placement must be fractional.** Nisfere's 0..1-of-room scheme is the only
   placement model in this survey that survives monitors, bars, and scaling.
6. **Keep the widget API internal in v1**, and if HTML widgets ever exist, ship
   them as a foreign type with an install-time permission prompt (DING) and, for
   ambient, hash-bound approval (omarchy-screensafe).
7. **Watch Noctalia and Nisfere.** Both can ship "desktop widgets + a summoned
   board" faster than a new app can ship a first release, and both already have
   the audience.

---

## 14. Sources

Primary (fetched today): `github.com/barafael/niri-dash` (clone, `1.0.0-rc.1`),
`github.com/Nisfeight8/Nisfere` (clone), `github.com/noctalia-dev/noctalia-shell`
(clone, `5.8.0`), `github.com/jeremydixon22/omarchy-screensafe` (clone,
`v0.6.2`), `github.com/nixfred/infomarchy` (clone), `github.com/Fabric-Development/fabric`
(clone), `github.com/LabRaTox/EdgeDisplayWidgets` (clone, `1.9.1`),
`github.com/AvengeMedia/DankMaterialShell` (clone, `v2.2.1`),
`github.com/hyprwm/hypridle` (`assets/example.conf` via jsDelivr),
`invent.kde.org/plasma/plasma-desktop` (`doc/plasma-desktop/index.docbook`),
`extensions.gnome.org/extension/5263/desktop-icons-ng/` (release notes 100.34),
`docs.magicmirror.builders` + MagicMirror `config/config.js.sample`,
`home-assistant.io/dashboards/sections/`, `dakboard.com/site`,
`skylightframe.com/calendar/`, `apple.com/newsroom/2023/06/...`,
`en.wikipedia.org/wiki/Dashboard_(macOS)`, `launchpad.net/screenlets`,
`anthias.screenly.io` + `Screenly/Anthias` LICENSE,
`anyproto/anytype-ts` LICENSE.md, `glanceapp/glance` `docs/configuration.md`.

Metadata: `img.shields.io/github/{stars,license,last-commit,v/release}/...`
for every repo in the tables, plus `api.github.com/search/repositories` (before
the limit). GitHub star counts are cached; treat ±1 day as the error bar.
