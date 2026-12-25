# Executive summary

**Date:** 2026-12-22 (third revision, after two external reviews); updated 2026-12-23 after the
plugin-platform review and again after M3 was built.
**Question:** should a normal desktop app turn one workspace into a personal home board, and should
it be built?
**Answer:** yes, build the **home board** as a small personal tool. Ambient mode is deferred until
the board is used daily and the ambient-specific risks are measured.

> This revision replaces the first one (Quickshell layer-shell dashboard) and narrows the second
> (home board plus ambient in v1). Read [08 - Decisions](08-decisions.md) for ADR-001 to ADR-013 and
> the review outcomes. The two v1.0 expert reviews are in
> [`research/expert-a.md`](../research/expert-a.md) (GO WITH CHANGES) and
> [`research/expert-b.md`](../research/expert-b.md) (RECONSIDER). The v1.1 pluggable-widget design
> was reviewed separately on 2026-12-23: both reviewers returned GO WITH CHANGES, and the settled
> scope is [13 - Plugin platform](13-plugin-platform.md) and ADR-013.

## The concept

A native application that behaves like an ordinary desktop window:

- on a dedicated named workspace, minimizable, alt-tabbable, maximized by default so the bar stays
  visible (ADR-012);
- a grid of user-placed widgets: clock and date, weather, calendar, agenda, todo, notes, app
  shortcuts, and a command card;
- clicking a shortcut opens the app on **another** workspace, leaving the board in place;
- local-first: no account, no telemetry, notes and todos on disk.

**v1 is the home board only.** Ambient — the same board taking over after idle with private widgets
hidden — is a post-v1 mode with a separate admission test (ADR-008). It is not a launch requirement,
and it is not promised in v1.

It is not a bar, launcher, notification daemon, Polkit agent, or lock screen. Those stay with the
desktop the user already runs.

## What the research and reviews changed

The first revision asked "which dashboard can we build on top of a Wayland shell surface". The
second asked "does anyone want a board that owns a workspace, and what is the honest shape". The
reviews asked "will you still open it, and what breaks first".

1. **Every implemented dashboard is a layer-shell surface.** hyprwidgets and Nisfere (bottom layer),
   waylandar (bottom widget plus overlay dashboard), omarchy-dashboard (Quickshell), niri-dash
   (overlay layer), omarchy-screensafe (ambient overlay). None is a normal workspace window. The
   requested shape is genuinely unoccupied — not the widget grid, which several projects have, but
   the conjunction of a persistent board on its own workspace and a launcher that leaves it in place.
2. **A normal window can overlay the current workspace only by living on a special workspace.** That
   is read from Hyprland 0.57.2 source, not observed on a live session. It is the mechanism the
   deferred ambient mode would use. It is no longer load-bearing for v1.
3. **Demand exists for the surface, not for the product.** MagicMirror² has 24.3k stars; the
   "always-on wall dashboard" idea recurs on Hacker News; Omarchy ships a screensaver by default.
   But standalone dashboards have no traction: niri-dash (weeks old, 225 commits) has 1 star,
   hyprwidgets has a polished release and 0 stars, Nisfere has 61 as part of a larger shell.
4. **The away screen is where the bugs are.** Omarchy's tracker has screensaver-killed-at-launch,
   blanking-without-opt-out, and inhibit-portal bugs. Reviewer B adds three more failure modes for a
   pre-lock overlay on a special workspace: wake input reaches the window underneath, one special
   workspace cannot cover multiple monitors, and it duplicates DMS's idle/lock policy. Deferring it
   is the cheap decision.
5. **The top risk is abandonment, not code.** Both reviewers put "the author stops opening the
   board" above every compositor bug. M1 therefore runs a 14-day daily-use gate; it is a **soft**
   gate (ADR-011), measured while M2 and M3 were built, with the verdict written before M4 or new
   scope.

## What was asked for, and what it costs

| Requirement | Consequence |
| --- | --- |
| Normal window, not a shell | Qt, not Quickshell. No shell responsibilities. |
| Fullscreen on a dedicated workspace | Compositor rule, printed by `setup --print`, never edited silently. |
| Shortcuts open apps elsewhere | Compositor dispatch behind one `Platform` adapter, focused only after the app maps (ADR-010). |
| Widgets rearrangeable | Real grid model with integer spans, snap, collision policy, per-breakpoint layout. |
| Persian / RTL / Jalali first-class | Drives the toolkit choice: Qt has native Jalali and shaping. |
| Single machine, single monitor | v1 refuses ambiguous monitor setups instead of guessing. |
| Away mode | Post-v1, gated by ADR-008. Do not use it to justify v1. |

## Closest existing work

Star counts verified 2026-12-22.

| Project | Status | Why it is not this |
| --- | --- | --- |
| **DankMaterialShell (DMS)** | 9.4k, active, 230+ plugins | A whole shell. Dashboard is one panel; adopting it means adopting a desktop. Owns idle and lock. |
| **Noctalia** | 12.8k, active, C++ rewrite | Polished shell plus desktop widgets. Not a workspace board, not an ambient path. |
| **end-4 / dots-hyprland** | 16.9k | A starting dotfiles package. Dashboard is a bonus, not a product. |
| **Omarchy** | 48.9k distro | Opinionated OS. Its screensaver is ASCII art; its plugins colonise this niche. |
| **waylandar** | 92 | Calendar widget plus dashboard overlay. Calendar only. |
| **niri-dash** | **1**, 225 commits | Near-exact concept, excellent docs, overlay model, no users. Read it; do not fork it. |
| **hyprwidgets** | **0**, 21 commits | Near-exact concept as bottom-layer widgets. No users. |
| **Nisfere** | 61, Hyprland shell | Draggable wallpaper widgets with edit mode and a good placement model. A shell, not a board; no ambient. |
| **omarchy-screensafe** | 7, Qt/QML | The ambient half, already native: 18 packs, idle-following, frame-safety work. No content model, no board. |
| **MagicMirror²** | 24.3k | Dedicated-screen product, different job. Module ecosystem is the moat. |
| **Glance / Homepage** | 38.7k / 34.2k | Web dashboards. No desktop integration. The incumbent workaround. |

The incumbent for this exact use case is **Glance or Homepage in a browser, opened by an idle
hook**. A normal browser window on a workspace plus `hypridle` reproduces much of the loop in ten
lines of config. Any app must beat that, not beat nothing.

## Recommendation

**Build, small.** Concretely:

1. **Qt 6.8+ LTS + QML**, C++20 models, CMake. Native Jalali, native Persian shaping, a real
   toplevel window. KF6 is optional: `KCoreAddons` (`KDBusService`) and `KCalendarCore` only when
   they are used. No `KIdleTime` in v1.
2. **One process, one window.** The home board on a persistent named workspace. No second instance.
   Ambient, if admitted later, is a second window in the same process (ADR-009).
3. **Built-in widgets in v1.0.** A command widget is the escape hatch; no third-party loading before
   v1.0 ships and the dogfood gate passes. v1.1 adds Tier 2 QML packages under ADR-013, with local
   install, concrete permissions and no sandbox claim; Tier 1 and the index are v1.2. The command
   widget keeps its timeout, output cap and explicit configuration (06 §7.1).
4. **v1 is the home board.** Ambient is deferred behind a five-point safety gate (ADR-008).
5. **Single monitor, Hyprland only.** Other compositors and multi-monitor boards are post-v1.
6. **MIT OR Apache-2.0**, AUR and tarball first. Flatpak stays deferred and unbuilt.
7. **Persian, RTL and Jalali as first-class**: `tr()` plumbing from M1, the full RTL pass and a
   complete Persian catalogue in M3. English remains the default UI; Persian ships in the same
   binary.

## Sequence

| Milestone | Scope | Estimate |
| --- | --- | --- |
| **Spike A** | Bare Qt window on `name:home`: rule with exact title, fullscreen, `silent`, restart without focus theft, single-monitor binding, shortcut launch with an already-running app | **done, 2026-12-22** |
| M1 | Config, static 12×8 grid, clock/date, shortcuts, Markdown todo, `setup --print`; race-safe launch-elsewhere | **implemented; live checks pass 2026-12-22; dogfood gate running; see [M1 notes](10-m1-notes.md)** |
| **Gate** | 14 days of daily use, visibility log, written verdict (ADR-011, soft, in progress) | 2 weeks |
| M2 | Edit mode, drag/resize/snap/collision, widget picker, settings, breakpoints | **done: gestures, picker, persistence, breakpoints and schema-generated settings forms; the live walkthroughs passed on 2026-12-23, see [M2 notes](11-m2-notes.md)** |
| M3 | Notes, calendar + agenda (`.ics`), Jalali and RTL pass | **done 2026-12-23: notes, read-only `.ics` calendar, month and agenda cards, complete Persian/Jalali/RTL pass; `ctest` (15 binaries) and the offscreen M2/M3 kernel slots green; the live walkthrough passed all fourteen PLAN §8 steps on 2026-12-24, see [M3 notes](14-m3-notes.md)** |
| M4 | `doctor`, weather, hardened command widget, AUR/tarball, accessibility pass | **implemented and walked live on 2026-12-25: KJ1–KJ7 offscreen, the Release preflight (tarball, temp-prefix install, doctor, AppStream, perf budgets) and all twelve PLAN §8 steps including the Orca pass are green on 19 `ctest` binaries; version stays 0.1.0 until U9's verdict on 2027-01-05, see [M4 notes](14-m4-notes.md)** |
| **v1.1** | Tier 2 QML widgets: manifest, loader, `WidgetHost` v0, permissions, local install, safe mode. After v1.0 + gate + 30 days | 5-8 weeks, planning number |
| **v1.2** | Tier 1 declarative widgets, index, custom settings UI, translations, authenticated HTTP, contract harness | not scheduled |
| M5 (post-v1) | Ambient, idle, privacy allowlist — only if ADR-008's gate passes | gated |

A usable v0.1 is M1 through M4. Ambient is not in v1 and does not block any of it. v1.1 and v1.2 are
post-v1.0; the platform is not a substitute for the dogfood gate.

## Honest risk

The most likely failure is not technical. It is that the author stops using the board, the repo
rots, and it becomes the fourth dashboard that died inside a month. Reviewer B is blunt: a grid of
shortcuts will not beat fuzzel or rofi on speed, so the board has to win on context, not launch
speed. Reviewer A's version: people enjoy configuring dashboards more than using them.

The second risk is compositor and toolkit churn. Both are written down as kill criteria in
[05 - Recommendation](05-recommendation.md), and the first is measured by ADR-011's soft gate while
M2 and M3 were built.

## Naming

The project is **Meez** (میز, "desk" or "table"). `HyprBoard` was retired because it collided with
an archived project for the same audience and implied Hyprland-only.

Reviewer B found that `getmeez.com` is an active culinary software company and that `mise` is a
developer tool pronounced "meez"; both collide in search and speech. **The name is kept by user
decision (2026-12-22)** as accepted risk for a personal open-source tool: no exclusivity is claimed,
no trademark clearance has been performed, and a rename before 1.0 remains allowed. See ADR-007.

The interface is **English by default**. Persian ships as a complete translation with RTL and the
Jalali calendar; Jalali is also selectable in an English UI.

## Limits of this research

- GitHub's unauthenticated API rate-limits aggressively; star counts come from `ungh.cc` snapshots.
- Reddit thread bodies were largely unreachable; quotes are search-result excerpts.
- No live Hyprland session existed during the code-level research, so compositor behaviour was read
  from the 0.57.2 source. **Spike A has since passed on a live session (2026-12-22).**
- Qt accessibility on Hyprland has not been tested with Orca.
- The two reviews are one person each, with different confidence (A MEDIUM, B HIGH on scope and
  Wayland failure modes). They are evidence, not consensus.

## Decisions taken (2026-12-22)

1. **Approved:** the normal-window home board on `name:home` (ADR-001).
2. **Approved:** Qt 6.8+ and QML, with KF6 optional (ADR-003).
3. **Resolved:** the name is **Meez** as a working name (ADR-007), re-opened for publication after
   the review's collision evidence.
4. **Changed after review:** ambient is deferred from v1 (ADR-008); one process, one window
   (ADR-009); launches focus only after the app maps (ADR-010); M1 runs a soft 14-day dogfood gate
   (ADR-011).
5. **Changed after review:** Spike A runs before any application scaffolding. Spike B (ambient vs
   DMS lock) is no longer part of M1; it is the ADR-008 re-entry test.
