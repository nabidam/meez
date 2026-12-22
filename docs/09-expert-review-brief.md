# Meez — expert review brief

**Version:** 1.0, 2026-12-22
**Status:** answered 2026-12-22. Reviews: [`research/expert-a.md`](../research/expert-a.md) (GO WITH
CHANGES) and [`research/expert-b.md`](../research/expert-b.md) (RECONSIDER). The disposition of every
question is in [08 - Decisions](08-decisions.md#expert-review-outcomes-2026-12-22). This brief is kept
as sent; do not edit the questions after the fact.
**Purpose:** give an independent expert enough context to review the concept, the architecture and the
first milestone, and to answer specific open questions.
**How to use it:** read it end to end, then answer in the fixed format in §11. Do not write code.
Do not assume access to the repository; everything needed is here.

---

## 0. What I am asking for

A skeptical review of a small open-source Linux desktop application, before implementation starts.

I am **not** asking for encouragement, a feature list, or a rewrite of the plan. I am asking:

1. Is the premise right, or is this a worse version of something that already exists?
2. If the premise is right, are the architecture and the first milestone the right ones?
3. What would you cut, change, or test first?

If you think the project should not be built as described, say so first and then explain the cheapest
alternative. A clear "do not build this, contribute to X instead" is a valid and useful answer.

Assume you are reviewing for a solo developer with strong Linux skills, moderate Qt experience, and
limited free time. Optimise your advice for that person, not for a funded team.

---

## 1. The product in one page

**Meez** (Persian: میز, "desk" or "table") is a native Linux application that turns one workspace
into a personal **home board**.

- A fullscreen grid of widgets: clock and date, weather, calendar, agenda, todo, notes, app
  shortcuts, and a command-output card.
- The user arranges the widgets by dragging and resizing them. The layout persists.
- Clicking a shortcut launches that app on **another** workspace, leaving the board in place.
- It is an **ordinary window**: it can be minimized, restored, alt-tabbed, and it accepts IME input.
- After an idle timeout, the same board can become an **ambient** screen with private widgets hidden.
- Local-first: Markdown todo/notes, read-only `.ics` calendars, no account, no telemetry.

It is **not** a shell. It does not provide a bar, launcher replacement, notification daemon, Polkit
agent, or lock screen. Those stay with whatever desktop the user already runs.

Working tagline: *the board you launch from, that becomes your screensaver.*

Interface language is **English by default**. Persian is a complete translation with RTL layout,
Persian digits, and the Jalali calendar; Jalali is also selectable in an English UI.

---

## 2. Who it is for

One person, to start: a Hyprland user who wants a deliberate place to land at login, and a calm board
to leave on screen when away, without adopting a whole shell or opening a browser tab.

The author is that user. The board is expected to be visited occasionally, not monitored constantly.

Open question for you: is that a real user segment, or is the author an outlier?

---

## 3. Scope

### In v1

- Fullscreen board on a persistent named workspace.
- Grid with drag, resize, snapping, collision rejection, per-width layouts.
- Built-in widgets: clock/date, weather, calendar, agenda, todo, notes, shortcuts, command card.
- Shortcuts that launch apps on another workspace.
- `meez doctor` / `meez setup --print`: print the compositor config the app needs; never edit it.
- Ambient mode behind a privacy allowlist.
- English default; Persian/RTL/Jalali supported.

### Out of v1

- Bar, tray, notifications, Polkit, lock screen.
- Third-party plugin API or marketplace.
- CalDAV write, accounts, sync, mobile.
- Cross-desktop parity. Hyprland first; KDE and X11 later.
- Multi-monitor boards beyond mirroring.
- Search box (rofi/fuzzel already win).

---

## 4. Modes, and what "ambient" means here

Three things are often conflated. This project keeps them separate.

| Mode | What it is | Security | Interaction |
| --- | --- | --- | --- |
| **Home** | The board on its own workspace. The normal case. | Normal unlocked session | Full: click, type, edit |
| **Ambient** | The same board, after idle, with private widgets hidden and larger type | Still unlocked; it is **not** a lock | Dismiss on input |
| **Locked** | The session lock client (hyprlock, DMS) | Authentication | None until auth |

**Ambient** is the "away screen": when the machine has been idle for N minutes, the board takes over
the display with the calm subset of itself — time, date, next meeting as "Busy until 15:00" rather
than a title, weather, a todo count. It is not an animation, not a photo slideshow, and not a lock.
At a longer timeout the existing lock policy runs and covers it.

If ambient cannot be made safe and unsurprising, the fallback is to drop it and ship only the home
board.

Question for you: is a pre-lock ambient surface worth building at all, or is it better to put this
content on the lock screen (as iOS StandBy and lock-screen widgets do), or to skip it?

---

## 5. Architecture as currently planned

### 5.1 Stack

- **Qt 6 LTS + QML**, C++20 `QObject` models, CMake.
- KF6 for `KIdleTime` (idle), `KCoreAddons`/`KDBusService` (single instance, D-Bus activation),
  `KCalendarCore` (`.ics`).
- JSON for layout and settings; SQLite later for notes/todo search.
- Qt floor 6.8 for distribution; 6.11 inside Flatpak; 6.12 on the development machine.
- Licence: MIT OR Apache-2.0.

Rejected, with reasons: Quickshell (shell runtime, layer-shell-centric), GTK4 (`GtkGridView` has no
spans; no native Jalali; weaker animation), Qt Widgets (no declarative animation), Slint (no bidi
editing, fails Persian), Electron/Tauri (browser floor).

### 5.2 Window and workspace model

Two roles, two workspaces, one binary:

| Role | Surface | Workspace |
| --- | --- | --- |
| Home board | normal window, fullscreen, no chrome | persistent named workspace `name:home` |
| Ambient board | second instance, normal window, fullscreen | `special:ambient` |

The claim that matters: a normal window on a **special** workspace is rendered above the active
workspace without a workspace switch, because Hyprland's `Monitor::getCurrentWorkspace()` returns the
active special workspace first, and hiding it restores focus to the last focused normal window. This
was read from the Hyprland 0.57.2 source; **it has not been run on a live session**.

Sketch of the compositor config the user would paste:

```lua
hl.window_rule({
  name = "meez-home",
  match = { class = "^(meez)$" },
  workspace = "name:home silent",
  fullscreen = true, no_initial_focus = true,
  suppress_event = "activate activatefocus",
  no_blur = true, no_dim = true, no_shadow = true, no_border = true, decorate = false,
})
hl.window_rule({
  name = "meez-ambient",
  match = { class = "^(meez)$", title = "^Meez Ambient$" },
  workspace = "special:ambient silent",
  fullscreen = true, no_initial_focus = true, idle_inhibit = "none",
  no_blur = true, no_dim = true, no_shadow = true, no_border = true, decorate = false,
})
hl.workspace_rule({ workspace = "name:home", persistent = true, gaps_in = 0, gaps_out = 0,
                    no_border = true, no_rounding = true, no_shadow = true, decorate = false })
hl.bind("SUPER + 1", hl.dsp.focus({ workspace = "name:home" }))
hl.bind("SUPER + grave", hl.dsp.workspace.toggle_special("ambient"))
```

Launching a shortcut elsewhere:

```lua
hl.dispatch(hl.dsp.exec_cmd(app_command, { workspace = "emptyn silent" }))
hl.dispatch(hl.dsp.focus({ workspace = "emptyn" }))
```

`empty` / `emptym` / `emptyn` are source-supported "first free workspace" selectors but are
**undocumented on the wiki**, so the app probes them and falls back.

### 5.3 Grid

- Fixed 12×8 logical grid. Widgets store `col,row,colSpan,rowSpan`.
- Because the grid is fixed, a span is a fraction of the usable area, so the layout survives
  resolution, scale and bar-height changes.
- Drag with `DragHandler`, snap on drop, reject collisions and animate back.
- Edit mode dims the board, puts the drag surface above widget buttons, and has one exit.
- Widgets declare allowed shapes so a calendar cannot become 1×1.

### 5.4 Data

Clock from `QDateTime`; weather from Open-Meteo (no key); calendar from `KCalendarCore` over
read-only `.ics` (`vdirsyncer` handles sync); todo from Markdown checkboxes; notes from Markdown;
shortcuts from `.desktop` files; command card runs a user command on an interval and renders stdout.

---

## 6. Prior art, and what each one proves

This is the part I most want challenged.

| Project | What it is | Stars | Relevance |
| --- | --- | ---: | --- |
| **niri-dash** | Summoned fullscreen dashboard overlay, drag/resize, widget shapes, own KDL config, mdBook, niri + Plasma 6 | 1 | Closest implementation. No Hyprland, no ambient, no launcher-left-in-place |
| **Nisfere** | Hyprland shell (Quickshell + Python) with draggable wallpaper widgets, edit mode, `@keyword` launcher | 61 | Closest on the target compositor. Wallpaper widgets, drag only, no board, no ambient |
| **hyprwidgets** | GTK4 bottom-layer widgets that appear on empty workspaces | 0 | The concept as widgets; polished; no traction |
| **DING / Adw Desktop Icons NG** | GNOME widget layer, grid or free, WebKit widgets, "below normal windows"; standalone app runs on Hyprland/Sway | n/a | Proves a widget layer can be compositor-portable |
| **omarchy-screensafe** | Qt/QML ambient renderer, 18 packs, follows idle, frame-safety work | 7 | The ambient half, already native |
| **KDE Plasma Dashboard** | "Brings desktop widgets in front of you" | n/a | Proves the interaction is learnable at scale |
| **DMS / Dux Shell** | Full Quickshell + Go shell, 230+ plugins, owns idle/lock on this machine | 9.4k | The "just use a shell" incumbent |
| **Noctalia** | Native C++ shell with desktop widgets, idle, plugin VM | 12.8k | Most likely to ship a competing board |
| **MagicMirror²** | Ambient display for a dedicated screen | 24.3k | Proves ambient demand; different job |

**The author's own view:** niri-dash is the exact concept. If that is right, the honest options are
(a) build Meez anyway for Hyprland + ambient + normal-window semantics, (b) contribute Hyprland and
ambient support to niri-dash, or (c) fork it. This is one of the central questions for you.

**Claimed gap:** every clause is occupied separately, but nobody combines: a persistent board on its
own workspace, a launcher that leaves the board in place, and one content model serving both the
board and the ambient screen.

**Demand evidence:** the surface is wanted (MagicMirror, always-on dashboards, Omarchy ships a
screensaver), but standalone dashboards have no traction, and the dominant Hyprland workflow uses
workspace 1 for work. The honest verdict from prior research is "niche: a good personal tool, not a
market".

---

## 7. Environment facts

- **Hyprland 0.57.2**, configuration in Lua (`hyprland.lua`), on Arch.
- **DMS / Dux Shell 2.2.1** owns notifications, Polkit, idle and lock. `hypridle` is **not**
  installed.
- `hyprlock` 0.9.8 is installed.
- Qt 6.12.1, `qt6-declarative`, KF6 `kirigami` present; Quickshell 0.3.2 present but being abandoned
  for this project.
- No live compositor session was available during research. All Hyprland behaviour above is from the
  0.57.2 source and generated Lua stubs, not observation.
- Single developer, no funding, no deadline.

---

## 8. Milestone 1, as planned

M1 is the first usable skeleton, roughly 1-2 weeks:

1. CMake project, `QGuiApplication`, single-instance via D-Bus.
2. One window, fullscreen, `meez show|toggle|hide|doctor` CLI.
3. JSON config store with atomic writes; theme tokens.
4. Static 12×8 grid rendering a fixed layout.
5. Clock widget and shortcuts widget (reading `.desktop` files).
6. **Spike A:** confirm a normal window on `name:home` lands there with `silent` and fullscreen,
   and that a restart does not steal focus.
7. **Spike B:** confirm ambient on `special:ambient` coexists with the DMS lock — one lock screen, no
   double fade, focus restored on dismiss.

Not in M1: editing, drag/resize, calendar, weather, Persian UI, ambient UI.

---

## 9. Assumptions I already know are risky

1. A normal window on a special workspace really behaves like an overlay, and stays reliable.
2. Users will accept a **named** workspace instead of workspace 1, and a keybind that is not
   `SUPER+1`.
3. A pre-lock ambient board is wanted, and is not a security mistake.
4. Qt Quick accessibility on Wayland is good enough for a keyboard-first board.
5. A solo developer can hold Hyprland rule churn and Qt churn at the same time.
6. The command card is a sufficient escape hatch instead of a plugin API.
7. English default with a Persian RTL layout does not create grid-mirroring bugs.

---

## 10. Questions for you

Answer each by ID. Where a question is a premise, answer agree/disagree before the detail.

**Premise and product**

- **P1.** Is "a normal app that owns a workspace, with an ambient mode" a real product, a good
  personal tool, or neither? What is the strongest argument that it should not exist?
- **P2.** Given that niri-dash is the same concept, should this be built at all, contributed to
  niri-dash, or forked? What would you do?
- **P3.** Is the claimed gap (persistent board + launcher-left-in-place + one content model for
  ambient) actually a gap, or is it a distinction without a difference?
- **P4.** If you had to choose one of these as the product's centre, which: the home board, the
  ambient screen, or the launcher? Why?
- **P5.** Is "English default, Persian first-class" the right call for an open-source release, or
  does it dilute both?

**Architecture**

- **A1.** Normal window on `name:home` plus a second instance on `special:ambient` — is this the
  right model, or is layer-shell still the better tool for the ambient half?
- **A2.** What breaks first in that model that I have not listed?
- **A3.** Qt 6 + QML + KF6: right call for a solo developer? What would you pick instead, and what
  would you give up?
- **A4.** Fixed 12×8 spans vs fractional 0..1 placement vs freeform: which storage model would you
  choose, and why?
- **A5.** Is a second process for ambient justified, or should it be one process with two windows?
- **A6.** Should v1 support multi-monitor at all, or explicitly refuse it?

**Ambient and security**

- **S1.** Is a pre-lock ambient board worth the risk, or should this content live on the lock screen?
- **S2.** What is the minimum privacy model that is actually safe (allowlist, blur, "hide titles
  unless alone", nothing)?
- **S3.** What would make you call ambient a security failure even if no bug is found?

**Scope and sequence**

- **M1.** Is the M1 scope right? What would you cut or move earlier?
- **M2.** Which of the two spikes is more likely to kill the project, and what should the spike
  actually measure?
- **M3.** What is the smallest version that would make *you* use it daily?
- **M4.** What should be explicitly refused for the first year, to prevent this becoming a shell?

**Distribution and sustainability**

- **D1.** AUR + tarball first, Flatpak later with documented degradation. Agree?
- **D2.** MIT OR Apache-2.0, no plugin API, command card as the escape hatch. Any objection?
- **D3.** What single maintenance decision now saves the most pain in 12 months?

**Naming**

- **N1.** "Meez" (میز) — any obvious collision or comprehension problem you would flag? No clearance
  has been performed.

---

## 11. Fixed response format

Use exactly this structure. Keep the whole answer under ~1500 words. No code. Cite a URL or source
for factual claims where you can; write `judgement` when it is your opinion.

```
VERDICT: GO | GO WITH CHANGES | RECONSIDER | STOP

ONE LINE: <the single most important thing about this project>

## A. Premise
P1: AGREE | DISAGREE | PARTLY — <reason, ≤80 words>
P2: ...
P3: ...
P4: ...
P5: ...

## B. Architecture
A1: ...
A2: ...
A3: ...
A4: ...
A5: ...
A6: ...

## C. Ambient and security
S1: ...
S2: ...
S3: ...

## D. Scope and sequence
M1: ...
M2: ...
M3: ...
M4: ...

## E. Distribution, licence, naming
D1: ...
D2: ...
D3: ...
N1: ...

## F. Top three changes
1. <change> — because <reason>
2. ...
3. ...

## G. Stop doing / do not build
- ...

## H. New risks I see that the brief missed
- <risk> — <why it matters> — <cheapest mitigation>

## I. What I would do in week one
1. ...
2. ...
3. ...

## J. Confidence and gaps
- Overall confidence: HIGH | MEDIUM | LOW
- I could not judge: ...
- I assumed: ...
```

Rules for the response:

- If the premise is wrong, fill §A first and let it change the rest.
- Do not soften a disagreement to be polite. Label it.
- Do not propose features outside the stated scope without marking them `[out of scope]`.
- If a question cannot be answered without information that is not in this brief, say what is
  missing instead of guessing.

---

## 12. How I will use the answer

- Any `STOP` or `RECONSIDER` verdict triggers a rewrite of §1-§3 and a re-read of the alternatives.
- §F and §I become the next action list; disagreements in §A-§E are recorded in the decision log with
  the reviewer's reason, not silently adopted.
- Answers that contradict the evidence in §6 must cite better evidence.

---

## Appendix A — Document map (for reference, not required reading)

| Document | Contents |
| --- | --- |
| `docs/00-executive-summary.md` | Decision, findings, sequence |
| `docs/04-comparison.md` | Weighted matrix, per-option notes, gap statement |
| `docs/05-recommendation.md` | Positioning, v1 scope, kill criteria, naming |
| `docs/06-architecture.md` | Full architecture, Hyprland rules, grid, services, roadmap |
| `docs/08-decisions.md` | ADR-001..007 |
| `research/hyprland-integration.md` | Hyprland 0.57.2 source-level mechanics |
| `research/stack-survey.md` | Toolkit comparison, measured Qt facts |
| `research/product-and-demand.md` | Demand evidence, naming, kill criteria |
| `research/dashboard-landscape.md` | 15-project landscape and UX patterns |

## Appendix B — Glossary

- **Home board:** the fullscreen widget grid on its own workspace.
- **Ambient:** the idle mode of the same board; not a lock, not a screensaver animation.
- **Special workspace:** a Hyprland workspace rendered above the active normal workspace.
- **Named workspace:** a normal workspace addressed by name (`name:home`) rather than a number.
- **Layer-shell:** the wlroots protocol shells use to draw panels and overlays. This project avoids
  it for the board.
- **normal window:** an ordinary `xdg-shell` toplevel: minimizable, in the task switcher.
