# Recommendation

Status: rewritten 2026-12-22 for the normal-application concept. The previous revision recommended a
Quickshell layer-shell dashboard; that recommendation is withdrawn. See [08 - Decisions](08-decisions.md).

## Decision

**Build a small native application, and keep the ambition small.** Not a shell, not a plugin, not a
marketplace. One Qt 6 binary that puts a user-arranged board on one workspace and the same board on a
special workspace when the machine goes idle.

This is a **personal tool with a public repository**, not a product launch. The evidence for that
framing is in §3 and it is not comfortable.

## 1. Why build at all

The attainable gap is narrow but real, and it is not "a nicer dashboard":

| Job | Who owns it today | Status |
| --- | --- | --- |
| Bar, tray, notifications, lock | Waybar, DMS, Noctalia, Omarchy | crowded, do not enter |
| App launcher | rofi, fuzzel, DMS, Noctalia | crowded, do not enter |
| Summoned dashboard overlay | DMS, Noctalia, Caelestia, end-4, niri-dash | crowded |
| Widgets painted on the wallpaper | hyprwidgets, Omarchy widgets, Plasma | crowded and fragmented |
| A board that lives on its **own workspace** as a normal window | nobody | **unoccupied** |
| A pre-lock ambient board that is not a screensaver toy | Omarchy's ASCII art, hand-rolled scripts | thin and buggy |

Two facts make the first row true:

1. Every implemented dashboard in this space is a layer-shell surface: hyprwidgets and Nisfere
   (bottom-layer wallpaper widgets), waylandar (`Bottom` widget plus `Overlay` dashboard),
   omarchy-dashboard, niri-dash (overlay), omarchy-screensafe (ambient overlay). None is a normal
   workspace window. A layer-shell surface cannot be minimized, does not appear in the task
   switcher, and cannot host an editor with ordinary IME and accessibility semantics.
2. A normal window on a **special** workspace *is* rendered above the current workspace without a
   workspace switch, because `Monitor::getCurrentWorkspace()` returns the active special workspace
   first. So the "summon the board" gesture does not require layer-shell after all.

That combination — ordinary window semantics for the home board, special-workspace overlay for
ambient — is the unoccupied square. It is small. It is defensible. It is not a business.

Be precise about what is not claimed. Widget grids exist (niri-dash, Plasma Dashboard, Homarr,
Nisfere with drag only). Wallpaper widgets exist (Nisfere, DING, hyprwidgets). Ambient overlays exist
(omarchy-screensafe). What has no occupant is the conjunction: a persistent board on its own
workspace, a launcher that leaves the board in place, and one content model serving both the board
and the ambient screen.

> The board you launch from, that becomes your screensaver.

Do **not** claim "first widget dashboard for Wayland" or "nobody lets you arrange widgets on your
desktop". Both are refuted by niri-dash and Nisfere.

## 2. Why not adopt

**Adopt** means: run Glance or Homepage in a browser, open it from a Hyprland workspace, and wire
`hypridle` to it. That is the incumbent answer, it costs ten lines of config, and for most people it
is the correct answer. The app has to beat it on a specific axis, not on taste.

It also has to beat the shells. DMS is at roughly 9.4k stars with 230+ plugins; Noctalia at 12.8k
after a full C++ rewrite; end-4 at 16.9k; Omarchy at 48.9k as a distro. A standalone dashboard has no
precedent above roughly 150 stars in this ecosystem.

So the honest answer is **not** "adopt". It is "adopt unless you specifically want a normal window
that owns a workspace and an ambient board that is not a toy". That is a narrow user, and the author
is one of them.

## 3. The case against, stated plainly

This section exists so the decision is made with the counter-evidence in view.

- `elyesghazel/hyprwidgets` is the concept, implemented, MIT-licensed, with a polished README,
  themes, a `curl | sh` installer and working iCal/weather/reminders widgets. 21 commits. **0 stars.**
- `barafael/niri-dash` is a near-exact dashboard with edit mode, a full mdBook manual, a browser
  demo and dual licensing, targeting niri *and* Plasma 6. **1 star.**
- The dominant Hyprland workflow puts work on workspace 1 ("workspace 1 → VS Code, 2 → Zen").
  A board on workspace 1 fights that.
- Users who carve out an empty workspace often want it **empty** — "an empty workspace to see the
  wallpaper".
- The target audience calls the concept maximalist: "the very concept of a large dashboard with all
  sorts of generic 'maybe useful right now' information is inherently maximalist".
- Retention is the known killer: "Building my 4th personal dashboard after killing the first 3 …
  died inside a month. Nice to look at, never used."

Conclusion: build it because the author wants it and it is small. Do not build it expecting an
audience.

## 4. Positioning

> A home board and away screen for Wayland desktops. One key to bring it up, one idle timeout to let
> it take over. A normal app, not a shell.

What the positioning deliberately does **not** claim: better than your shell, cross-desktop today,
a plugin ecosystem, a replacement launcher. Those claims are what get the project dismissed.

The differentiators that survive scrutiny:

1. **Normal window semantics.** Minimize, restore, alt-tab, IME, accessibility, multi-monitor.
2. **It owns a workspace instead of covering one.** The board is a place you go, not an overlay that
   interrupts.
3. **Ambient is a mode of the same board**, with a privacy allowlist, not a separate toy.
4. **Persian, RTL and Jalali are first-class**, which no competing dashboard offers.
5. **Hyprland-aware launching** with graceful degradation, behind one adapter.

## 5. What v1 is

Deliberately boring, under roughly 5k lines:

- One binary, one JSON config, one `.desktop` entry.
- Home board: fullscreen normal window on `name:home`, reachable by keybind.
- Ambient board: second instance on `special:ambient`, toggled by an idle timeout, private widgets
  hidden by default.
- Widgets: clock/date (Jalali + Gregorian), weather (Open-Meteo), next events (read-only `.ics`),
  todo from a Markdown file, shortcuts from `.desktop` files, command widget.
- Grid: drag and resize, spans, snap, collision-reject, layout per column count.
- `doctor` and `setup --print`: the app prints the Hyprland config it needs and never edits it.
- Light and dark themes, one accent, Vazirmatn and Inter bundled.

Explicitly out of v1: search box (it loses to rofi/fuzzel), CalDAV write, accounts, sync, plugin
API, per-monitor boards, themes editor, animations beyond fades, Flatpak-first distribution.

The command widget is the escape hatch that makes a plugin API unnecessary. If someone needs more
than that, they need a different product.

## 6. Stack

Qt 6 LTS + QML, C++ models, KF6 services, CMake. Details and the rejected alternatives are in
[06 - Architecture](06-architecture.md).

The two facts that settle it:

- Qt's Jalali calendar, Persian locale formatting, and text shaping are native. Slint cannot do bidi
  editing at all; GTK has no Jalali calendar.
- Qt Quick is the only option with declarative per-property animation *and* a real toplevel window
  *and* mature RTL.

## 7. Naming

The name is **Meez** (میز, "desk" or "table" in Persian). It is short, pronounceable in both
languages, and describes the product rather than the compositor. The binary is `meez`, the
application id `org.meez.Board`.

`HyprBoard` was retired: it collided with `shashstormer/HyprBoard`, a Codeberg Go project, an RP2040
keyboard and a hoverboard SKU, and the `Hypr` prefix read as upstream Hyprland branding while the
plan is cross-desktop.

No trademark or registry clearance has been performed. Before publishing: check AUR, crates.io, npm,
the GitHub org name and a plain web search for "Meez". Known noise: `meez.com` was a defunct avatar
service.

Conventions: binary `meez`; app id `org.meez.Board`; config `~/.config/meez`; package `meez` or
`meez-git` on the AUR. The interface is **English by default**, with Persian as a complete
translation (RTL, Persian digits, Jalali calendar).

## 8. Cheap tests before real code

These were the cheap tests proposed before investing months. They cost days.

**Status (2026-12-22):** M1 was chosen over a separate test gate. Tests 1 and 2 are therefore pulled
into M1 as the first two spikes — a real window on `name:home`, and ambient coexisting with the DMS
lock — because either can invalidate the design. Tests 3 to 5 stay useful but are not blocking.

1. **Build the 200-line version first.** One window, `name:home`, clock, weather, next event from an
   `.ics`, twelve shortcut tiles. Does it survive two weeks of the author's own daily use?
2. **Time the ambient path in week one.** If ambient cannot coexist with the DMS lock without double
   fades or a stolen focus, the core is not viable and the answer is "config, not app".
3. **Measure actual screen time.** Log how often the board is visible for a week. Under ~10 minutes
   a day means it is decoration.
4. **Post one mockup, not the code.** If the top reply is "just use DMS/Glance", that is the answer.
5. **Ask one shell maintainer** whether they would take it as a plugin. If yes, that is a better
   distribution path than a standalone app and it changes the architecture.

## 9. Kill criteria

Stop the product ambition and keep the personal build if any of these is true at T+6 months:

1. The board is on screen fewer than four days a week on the author's own machine.
2. Fewer than 50 stars, fewer than three strangers reporting regular use, and no shell maintainer
   offering integration.
3. More than 30% of commits are "fix after Hyprland/Qt update" for two consecutive months.
4. More than three runtime dependencies are needed to run.
5. Anyone argues for a plugin API before there are 20 regular users.
6. One credible report of private content appearing on a screen the user believed was locked.

And the positive criterion: **five or more strangers posting their own layouts within three months**
means the project found an audience and should be treated as a product.

## 10. What would change this recommendation

- **Adopt instead** if the only goal is a pretty dashboard today. DMS or Noctalia already ship one.
- **Build a plugin instead** if a shell maintainer wants it. That is cheaper and reaches more users.
- **Build the ambient half only** if the home board turns out to be unused. It is the half with real
  demand and real risk.
- **Stop** if the cheap tests in §8 fail.
