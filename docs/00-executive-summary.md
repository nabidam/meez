# Executive summary

**Date:** 2026-12-22 (second revision)
**Question:** should a normal desktop app turn one workspace into a personal home board, and should
it be built?
**Answer:** yes, build it — as a **small personal tool**, not a shell and not a product launch.

> This revision replaces the first one, which proposed a Quickshell layer-shell dashboard. That
> architecture is withdrawn. Read [08 - Decisions](08-decisions.md) for what changed and why.

## The concept

A native application that behaves like an ordinary desktop window:

- fullscreen on a workspace it is assigned to, minimizable, alt-tabbable;
- a grid of user-placed widgets: clock and date, weather, calendar, agenda, todo, notes, app
  shortcuts, and a command card;
- clicking a shortcut opens the app on **another** workspace, leaving the board in place;
- after an idle timeout, the same board can take over as an **ambient** screen, with private widgets
  hidden;
- local-first: no account, no telemetry, notes and todos on disk.

It is not a bar, launcher, notification daemon, Polkit agent, or lock screen. Those stay with the
desktop the user already runs.

## What the research changed

The first revision asked "which dashboard can we build on top of a Wayland shell surface". The
second asked "does anyone want a board that owns a workspace, and what is the honest shape".

Four findings did the work:

1. **Every implemented dashboard is a layer-shell surface.** hyprwidgets and Nisfere (bottom layer),
   waylandar (bottom widget plus overlay dashboard), omarchy-dashboard (Quickshell), niri-dash
   (overlay layer), omarchy-screensafe (ambient overlay). None is a normal workspace window. The
   requested shape is genuinely unoccupied — not the widget grid, which several projects have, but
   the conjunction: a persistent board on its own workspace, launching apps without covering
   itself, sharing one content model with the ambient screen.
2. **A normal window can still overlay the current workspace.** A window on a **special** workspace
   is rendered above the active workspace without switching to another numbered one. So ambient
   mode does not require layer-shell after all. This is the key technical finding of the revision.
3. **Demand exists for the surface, not for the product.** MagicMirror² has 24.3k stars; the
   "always-on wall dashboard" idea recurs on Hacker News; Omarchy ships a screensaver by default.
   But standalone dashboards have no traction: niri-dash (weeks old, 225 commits) has 1 star,
   hyprwidgets has a polished release and 0 stars, Nisfere has 61 as part of a larger shell.
4. **The away screen is the underserved half, and it is where the bugs are.** Omarchy's own tracker
   has screensaver-killed-at-launch, blanking-without-opt-out, and inhibit-portal bugs. A solo
   developer can lose a month there and ship nothing visible.

## What was asked for, and what it costs

| Requirement | Consequence |
| --- | --- |
| Normal window, not a shell | Qt, not Quickshell. No shell responsibilities. |
| Fullscreen on a dedicated workspace | Compositor rule, printed by `doctor`, never edited silently. |
| Shortcuts open apps elsewhere | Compositor dispatch behind one `Platform` adapter. |
| Screensaver-like board | Special-workspace overlay plus an idle timer. Never a lock surface. |
| Widgets rearrangeable | Real grid model with spans, snap, collision policy, per-breakpoint layout. |
| Persian / RTL / Jalali first-class | Drives the toolkit choice: Qt has native Jalali and shaping. |

## Closest existing work

Star counts verified 2026-12-22.

| Project | Status | Why it is not this |
| --- | --- | --- |
| **DankMaterialShell (DMS)** | 9.4k, active, 230+ plugins | A whole shell. Dashboard is one panel; adopting it means adopting a desktop. |
| **Noctalia** | 12.8k, active, C++ rewrite | Polished shell plus desktop widgets. Not a workspace board, not an ambient path. |
| **end-4 / dots-hyprland** | 16.9k | A starting dotfiles package. Dashboard is a bonus, not a product. |
| **Omarchy** | 48.9k distro | Opinionated OS. Its screensaver is ASCII art; its plugins colonise this niche. |
| **waylandar** | 92 | Calendar widget plus dashboard overlay. Calendar only. |
| **niri-dash** | **1**, 225 commits | Near-exact concept, excellent docs, overlay model, no users. |
| **hyprwidgets** | **0**, 21 commits | Near-exact concept as bottom-layer widgets. No users. |
| **Nisfere** | 61, Hyprland shell | Draggable wallpaper widgets with edit mode and a good placement model. A shell, not a board; no ambient. |
| **omarchy-screensafe** | 7, Qt/QML | The ambient half, already native: 18 packs, idle-following, frame-safety work. No content model, no board. |
| **MagicMirror²** | 24.3k | Dedicated-screen product, different job. Module ecosystem is the moat. |
| **Glance / Homepage** | 38.7k / 34.2k | Web dashboards. No desktop integration. The incumbent workaround. |

The incumbent for this exact use case is **Glance or Homepage in a browser, opened by an idle
hook**. It costs ten lines of config. Any app must beat that, not beat nothing.

## Recommendation

**Build, small.** Concretely:

1. **Qt 6 LTS + QML**, C++ models, KF6 for idle, D-Bus and `.ics`, CMake. Native Jalali, native
   Persian shaping, real toplevel window. See [06 - Architecture](06-architecture.md).
2. **Two roles, one binary.** Home board on a persistent named workspace; ambient board as a second
   instance on `special:ambient`.
3. **Built-in widgets only.** A command widget is the escape hatch; no plugin API before users.
4. **Ambient is not a lock screen.** It hides private widgets, suspends when the session locks, and
   never inhibits idle or DPMS.
5. **MIT OR Apache-2.0**, AUR and tarball first, Flatpak later with documented degradation.
6. **Persian, RTL and Jalali as first-class**, not a later translation pass.

## Sequence

| Milestone | Scope | Estimate |
| --- | --- | --- |
| M1 | Window, CLI/D-Bus, config, theme, static grid, clock, shortcuts; plus the two design spikes | 1-2 weeks |
| M2 | Edit mode, drag/resize/snap, picker, settings, breakpoints | 1-2 weeks |
| M3 | Todo, notes, calendar, agenda, Jalali, RTL, `.ics` | 2-3 weeks |
| M4 | `doctor`, Hyprland adapter, launch-on-workspace, weather, command widget | 1-2 weeks |
| M5 | Ambient, idle, privacy allowlist, packaging, accessibility pass | 1-2 weeks |

A usable v0.1 is M1-M3 plus `doctor`. Ambient ships in 1.0, because it carries the security and idle
risk and should not block the first usable board.

## Honest risk

The most likely failure is not technical. It is that the author stops using the board, the repo
rots, and it becomes the fourth dashboard that died inside a month. The second most likely is that
compositor or toolkit churn consumes the schedule. Both are written down as kill criteria in
[05 - Recommendation](05-recommendation.md).

## Naming

The project is **Meez** (میز, "desk" or "table"). `HyprBoard` was retired because it collided with
an archived project for the same audience and implied Hyprland-only. No trademark or registry
clearance has been performed for *Meez*; check AUR, crates.io, npm, the GitHub org and a plain web
search before publishing.

The interface is **English by default**. Persian is a first-class translation with RTL and the
Jalali calendar; Jalali is also selectable in an English UI.

## Limits of this research

- GitHub's unauthenticated API rate-limits aggressively; star counts come from `ungh.cc` snapshots.
- Reddit thread bodies were largely unreachable; quotes are search-result excerpts.
- No live Hyprland session existed during the code-level research, so compositor behaviour is read
  from the 0.57.2 source, not observed. The probes to run are listed in
  [06 - Architecture](06-architecture.md) §17.
- Qt accessibility on Hyprland has not been tested with Orca.

## Decisions taken (2026-12-22)

1. **Approved:** the normal-window + special-workspace ambient architecture.
2. **Approved:** Qt 6 + QML as the stack.
3. **Resolved:** the name is **Meez** (ADR-007). English UI by default; Persian with RTL and Jalali.
4. **Resolved:** start **M1** rather than running a separate cheap-test gate. The two highest-risk
   probes — a real window on `name:home`, and ambient coexisting with the DMS lock — are pulled
   forward into M1 as spikes, because they can invalidate the design.

The remaining open item is an **external expert review** of the concept and architecture, briefed in
[09 - Expert review brief](09-expert-review-brief.md).
