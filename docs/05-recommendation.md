# Recommendation

Status: rewritten 2026-12-22 for the normal-application concept, then narrowed after two external
reviews. The previous revision recommended a Quickshell layer-shell dashboard; that is withdrawn.
The second revision shipped home and ambient together; ambient is now deferred (ADR-008). See
[08 - Decisions](08-decisions.md).

> **Update 2026-12-23.** The plugin-API position below is superseded for releases after v1.0 by
> [ADR-013](08-decisions.md#adr-013-third-party-widgets-tier-2-first-no-sandbox-claim): v1.1 adds
> Tier 2 QML widgets after the dogfood gate, and v1.2 adds Tier 1. v1.0 itself still ships built-ins
> only. Kill criterion 5 is kept as a historical discipline note, not as a current gate.

## Decision

**Build a small native application, and keep the ambition small.** Not a shell, not a plugin, not a
marketplace. One Qt 6 binary that puts a user-arranged home board on one workspace, as an ordinary
window, and launches apps elsewhere without covering itself.

This is a **personal tool with a public repository**, not a product launch. The evidence for that
framing is in §3 and it is not comfortable. The away/ambient mode is a post-v1 idea with a safety
gate, not part of the first release.

## 1. Why build at all

The attainable gap is narrower than the first revision claimed, and it is not "a nicer dashboard":

| Job | Who owns it today | Status |
| --- | --- | --- |
| Bar, tray, notifications, lock | Waybar, DMS, Noctalia, Omarchy | crowded, do not enter |
| App launcher | rofi, fuzzel, DMS, Noctalia | crowded, do not enter |
| Summoned dashboard overlay | DMS, Noctalia, Caelestia, end-4, niri-dash | crowded |
| Widgets painted on the wallpaper | hyprwidgets, Omarchy widgets, Plasma | crowded and fragmented |
| A board that lives on its **own workspace** as a normal window | nobody | **unoccupied** |
| A launcher that leaves that board in place | nobody | **unoccupied** |
| A pre-lock ambient board that is not a screensaver toy | Omarchy's ASCII art, hand-rolled scripts | thin and buggy; **deferred** |

Two facts make the first unoccupied row true:

1. Every implemented dashboard in this space is a layer-shell surface: hyprwidgets and Nisfere
   (bottom-layer wallpaper widgets), waylandar (`Bottom` widget plus `Overlay` dashboard),
   omarchy-dashboard, niri-dash (overlay), omarchy-screensafe (ambient overlay). None is a normal
   workspace window. A layer-shell surface cannot be minimized, does not appear in the task
   switcher, and cannot host an editor with ordinary IME and accessibility semantics.
2. A normal window on a **special** workspace is *rendered* above the current workspace without a
   workspace switch, because `Monitor::getCurrentWorkspace()` returns the active special workspace
   first. That is source-read, not observed, and it is no longer needed for v1. The home board uses
   an ordinary **named** workspace, which is documented and boring.

So the v1 claim is:

> A normal application that owns a workspace: the board stays put while the apps you launch from it
> open somewhere else.

Be precise about what is **not** claimed in v1. Widget grids exist (niri-dash, Plasma Dashboard,
Homarr, Nisfere with drag only). Wallpaper widgets exist (Nisfere, DING, hyprwidgets). Ambient
overlays exist (omarchy-screensafe). The conjunction of a persistent board, launch-in-place and a
shared ambient model remains the longer-term idea, but only the first two ship now. Do **not** claim
"first widget dashboard for Wayland" or "nobody lets you arrange widgets on your desktop". Both are
refuted by niri-dash and Nisfere.

## 2. Why not adopt

**Adopt** means: run Glance or Homepage in a browser, open it on a Hyprland workspace, and use a keybind.
That is the incumbent answer, it costs ten lines of config, and for most people it is the correct
answer. The app has to beat it on a specific axis, not on taste.

It also has to beat the shells. DMS is at roughly 9.4k stars with 230+ plugins; Noctalia at 12.8k
after a full C++ rewrite; end-4 at 16.9k; Omarchy at 48.9k as a distro. A standalone dashboard has no
precedent above roughly 150 stars in this ecosystem.

So the honest answer is **not** "adopt". It is "adopt unless you specifically want a normal window
that owns a workspace and stays put when you launch from it". That is a narrow user, and the author
is one of them. Both reviewers agreed the demand is for a personal tool, not a category.

## 3. The case against, stated plainly

This section exists so the decision is made with the counter-evidence in view.

- `elyesghazel/hyprwidgets` is the concept, implemented, MIT-licensed, with a polished README,
  themes, a `curl | sh` installer and working iCal/weather/reminders widgets. 21 commits. **0 stars.**
- `barafael/niri-dash` is a near-exact dashboard with edit mode, a full mdBook manual, a browser
  demo and dual licensing, targeting niri *and* Plasma 6. **1 star.**
- The dominant Hyprland workflow puts work on workspace 1 ("workspace 1 → VS Code, 2 → Zen").
  A board on workspace 1 fights that. A named workspace avoids the number, not the habit.
- Users who carve out an empty workspace often want it **empty** — "an empty workspace to see the
  wallpaper".
- The target audience calls the concept maximalist: "the very concept of a large dashboard with all
  sorts of generic 'maybe useful right now' information is inherently maximalist".
- Retention is the known killer: "Building my 4th personal dashboard after killing the first 3 …
  died inside a month. Nice to look at, never used."
- Reviewer B would not use a workspace-bound dashboard daily over a fast launcher and a bar. A grid
  of shortcuts does not beat fuzzel on speed; the board has to win on restored context.
- Reviewer A's warning: the failure mode is not technical, it is building a sophisticated surface
  that the creator eventually stops opening.

Conclusion: build it because the author wants it and it is small. Do not build it expecting an
audience. The 14-day gate in ADR-011 is the test of whether the author is the user.

## 4. Positioning

> A home board for Wayland desktops. A normal app that owns a workspace, not a shell, not an
> overlay. Launch from it and it stays where it is.

Ambient is deliberately absent from the v1 sentence. The longer-term line stays available — "the
board you launch from, that becomes your away screen" — but it is a roadmap statement, not a v1
promise. Reviewer B's objection is that the away screen is security theater on an unlocked session;
the answer is a measured admission gate, not a slogan.

What the positioning deliberately does **not** claim: better than your shell, cross-desktop today,
a plugin ecosystem, a replacement launcher, a lock screen.

The differentiators that survive scrutiny in v1:

1. **Normal window semantics.** Minimize, restore, alt-tab, IME, accessibility.
2. **It owns a workspace instead of covering one.** The board is a place you go, not an overlay that
   interrupts.
3. **Launch-in-place.** Shortcuts open elsewhere only after the app maps, so the board is never
   replaced by a blank workspace.
4. **Persian, RTL and Jalali are first-class**, which no competing dashboard offers.
5. **Hyprland-aware launching** with graceful degradation, behind one adapter.

## 5. What v1 is

Deliberately boring, under roughly 5k lines:

- One binary, one process, one window, one JSON config, one `.desktop` entry.
- Home board: fullscreen normal window on `name:home`, reachable by keybind, pinned to one monitor.
- Widgets: clock/date (Jalali + Gregorian), weather (Open-Meteo), next events (read-only `.ics`),
  todo from a Markdown file, notes, shortcuts from `.desktop` files, command widget. Search is cut.
- Grid: 12×8 integer cells, drag and resize, snap, collision-reject, layout per column count.
- `doctor` and `setup --print`: the app prints the Hyprland config it needs and never edits it.
- Light and dark palettes, one accent, Vazirmatn and Inter bundled.

Explicitly out of v1:

- **Ambient/away mode, idle timers, `special:ambient`.** Deferred by ADR-008.
- Multi-monitor boards or mirroring. One configured monitor; `doctor` fails visibly if ambiguous.
- Search box (it loses to rofi/fuzzel), CalDAV write, accounts, sync, plugin API in v1.0, themes
  editor, animations beyond fades, Flatpak-first distribution.
- Freeform positioning and fractional 0..1 layout storage. Spans are integer cells.

The command widget is the v1.0 escape hatch. It gets strict execution limits (06 §7.1). It is not a
substitute for the v1.1 widget platform, and the platform does not replace it.

## 6. Stack

Qt 6.8+ LTS + QML, C++20 models, CMake. KF6 is optional: `KCoreAddons` for `KDBusService` and
`KCalendarCore` for `.ics`; no `KIdleTime` in v1. Details and the rejected alternatives are in
[06 - Architecture](06-architecture.md).

The two facts that settle it:

- Qt's Jalali calendar, Persian locale formatting, and text shaping are native. Slint cannot do bidi
  editing at all; GTK has no Jalali calendar.
- Qt Quick is the only option with declarative per-property animation *and* a real toplevel window
  *and* mature RTL.

Reviewers agreed. The build rule is Qt **6.8 LTS APIs** even though the development machine has
6.12: distro builds must stay green.

## 7. Naming

The working name is **Meez** (میز, "desk" or "table" in Persian). The binary is `meez`, the
application id `org.meez.Board`.

`HyprBoard` was retired: it collided with `shashstormer/HyprBoard`, a Codeberg Go project, an RP2040
keyboard and a hoverboard SKU, and the `Hypr` prefix read as upstream Hyprland branding while the
plan is cross-desktop.

**The name is kept (user decision, 2026-12-22).** Post-review checks found:

- [`getmeez.com`](https://getmeez.com) — an active recipe-management and food-costing software
  company, 1,200+ kitchens. Different product class, same name, first search result.
- [`mise`](https://mise.jdx.dev/) — a ubiquitous developer tool explicitly pronounced "meez", the
  same audience as this project.

Reviewer A independently called the name undistinctive and uncleared. Keeping it means accepting
search noise and possible confusion, not claiming clearance: no exclusivity, no trademark claim, and
a rename before 1.0 stays allowed if a real conflict appears. Development paths are `meez`.

Conventions while the name is provisional: binary `meez`; app id `org.meez.Board`; config
`~/.config/meez`; package `meez` or `meez-git` on the AUR. The interface is **English by default**,
with Persian as a complete translation (RTL, Persian digits, Jalali calendar).

## 8. Cheap tests before real code

These were the cheap tests proposed before investing months. They cost days.

**Status (2026-12-22, post-review):** both reviewers said the compositor spikes must come before
scaffolding. **Spike A** is now day one of M1: a bare titled Qt window on `name:home`, fullscreen,
`silent`, restart without focus theft, one monitor, and a shortcut launch against an already-running
app. **Spike B** (ambient vs the DMS lock) is no longer in M1; it is the ADR-008 re-entry test for a
post-v1 ambient mode.

1. **Build the 200-line version first.** One window, `name:home`, clock, todo, twelve shortcut tiles.
   Does it survive two weeks of the author's own daily use? This is M1 plus ADR-011.
2. **Time the ambient path** only if ambient is scheduled. If it cannot coexist with the DMS lock
   without double fades, wake-input leaks or a stolen focus, ambient is not viable and the answer is
   "configure DMS/hyprlock".
3. **Measure actual screen time.** Log how often the board is visible for a week. Under ~10 minutes
   a day means it is decoration. This is part of the ADR-011 gate, not a separate experiment.
4. **Post one mockup, not the code.** If the top reply is "just use DMS/Glance", that is the answer.
5. **Ask one shell maintainer** whether they would take it as a plugin. If yes, that is a better
   distribution path than a standalone app and it changes the architecture.

## 9. Kill criteria

Stop the product ambition and keep the personal build if any of these is true at T+6 months:

1. The board is on screen fewer than four days a week on the author's own machine, or the ADR-011
   gate fails.
2. Fewer than 50 stars, fewer than three strangers reporting regular use, and no shell maintainer
   offering integration.
3. More than 30% of commits are "fix after Hyprland/Qt update" for two consecutive months.
4. More than three runtime dependencies are needed to run.
5. Anyone argues for a plugin API before there are 20 regular users. *(Historical: the owner decided
   to build the platform after v1.0; ADR-013 gates it on the dogfood result instead.)*
6. One credible report of private content appearing on a screen the user believed was locked. This
   applies to ambient if it ever ships, and to the board's own privacy defaults.

And the positive criterion: **five or more strangers posting their own layouts within three months**
means the project found an audience and should be treated as a product.

## 10. What would change this recommendation

- **Adopt instead** if the only goal is a pretty dashboard today. DMS or Noctalia already ship one.
- **Build a plugin instead** if a shell maintainer wants it. That is cheaper and reaches more users.
- **Schedule ambient** only if the board passes ADR-011 and ADR-008's five checks pass on a live
  session. Never schedule it because the roadmap has a slot.
- **Stop** if the cheap tests in §8 fail.

The two reviews are in [`research/expert-a.md`](../research/expert-a.md) and
[`research/expert-b.md`](../research/expert-b.md); the disposition of every point is in
[08 - Decisions](08-decisions.md).
