# Decisions

Architecture decision record for the project. Each entry states the decision, why it was made, and
what it supersedes. Entries are binding until a later entry reverses them; do not silently edit an
old one.

The earlier documents in this repository describe two different products. Read the status line at the
top of each document before trusting its stack or architecture claims:

| Document | Status |
| --- | --- |
| 00 - Executive summary | rewritten for the workspace-app concept (2026-12-22) |
| 01 - Native landscape | evidence about shells and toolkits, still valid as survey |
| 02 - Web dashboards | evidence about web dashboards, still valid as survey |
| 03 - Hyprland projects | evidence about Hyprland ecosystem, still valid as survey |
| 04 - Comparison | rewritten: scores dashboard apps, not shells |
| 05 - Recommendation | rewritten for the workspace-app concept |
| 06 - Architecture | rewritten for a normal Qt application |
| 07 - Sources | extended |
| 08 - Decisions | this file |

---

## ADR-001: The product is a normal application, not a shell

**Status:** accepted, 2026-12-22. **Supersedes:** the layer-shell dashboard architecture in the
first revision of 05 and 06.

The application is an ordinary desktop window. It is fullscreen on a workspace it is assigned to, it
can be minimized and restored, it appears in the task switcher, it accepts IME input, and it can
host an editor for notes and todos. It does not replace the bar, the launcher, the notification
daemon, Polkit, or the lock screen.

Why:

- The requirement is a starting point and a board you visit, not a permanent overlay on every
  workspace.
- A normal window keeps ordinary desktop semantics, which the existing projects give up. Every
  dashboard in this space is a layer-shell surface: hyprwidgets (`Layer::Bottom`), waylandar
  (`WlrLayer.Bottom` + `Overlay`), omarchy-dashboard, niri-dash (overlay, with an `xdg-shell` path
  only for its standalone widget mode). None of them is a normal workspace window.
- A normal window is the only shape that can later run on KDE and X11 without a compositor-specific
  surface protocol.

Cost accepted: a normal window cannot draw on the wallpaper, cannot sit beside windows on other
workspaces, and cannot appear over the current workspace without a compositor action. Those are
addressed by ADR-002, not by changing the surface type.

Evidence: `research/dashboard-prior-art.md`, `docs/06-architecture.md`.

---

## ADR-002: Two roles, two workspaces, one binary

**Status:** superseded in part by ADR-008 (ambient deferred from v1) and ADR-009 (one process, one
window per role, no second instance). Kept for the reasoning about named versus special workspaces.
Original status: accepted, 2026-12-22.

| Role | Surface | Workspace | Trigger |
| --- | --- | --- | --- |
| **Home board** | normal window, fullscreen, no chrome | persistent named workspace (`name:home`) | login, keybind, `app show` |
| **Ambient board** | same binary, second instance, normal window, fullscreen | `special:ambient` | idle timeout, keybind |

A normal window on a **special** workspace is rendered over the current workspace without switching
to a numbered workspace, because `Monitor::getCurrentWorkspace()` returns the active special
workspace first. Toggling it off restores focus to the last focused normal window. So the
"summon the board over my work" gesture is possible without layer-shell.

Why not one special workspace for both roles: a special workspace only exists while it has a mapped
window (`misc:close_special_on_empty` defaults to true), and it has no number, so the home board
would be unreachable by `SUPER+1` and would vanish whenever the app exited.

Why not a numbered workspace 1: the dominant Hyprland workflow uses workspace 1 for work. A named
workspace keeps the numbers intact and is reachable by name.

Evidence: `research/hyprland-integration.md` §1, `docs/06-architecture.md`.

---

## ADR-003: Qt 6 LTS + QML, C++ models, KF6 services

**Status:** accepted, 2026-12-22. **Supersedes:** Quickshell/QML as the implementation runtime.
**Narrowed by ADR-008/009:** KF6 is optional; `KIdleTime` is not a v1 dependency. `KCoreAddons`
(`KDBusService`) and `KCalendarCore` remain.

| Layer | Choice |
| --- | --- |
| UI | Qt Quick (QML) |
| State and logic | C++20 `QObject` models |
| Qt floor | 6.8 LTS for distribution builds; Flatpak remains deferred and unbuilt |
| Services | `KIdleTime`, `KCoreAddons`, `KCalendarCore` (KF6) |
| Build | CMake |
| Persistence | JSON for layout and settings, SQLite for notes/todo/event cache |

Why not Quickshell: it is a shell runtime built around layer-shell surfaces. This application is a
normal window, and Quickshell buys nothing that Qt does not provide directly. It is also LGPL-3 and
Hyprland-centric.

Why not GTK4: `GtkGridView` is a scrolling index view with no span model, so the grid, hit-testing
and drag/resize would be rebuilt anyway; the animation model is weaker; there is no native Jalali
calendar.

Why not Slint: it has no base text direction and no bidi editing support, which fails the Persian
requirement. Its licence also requires attribution.

Why not Electron/Tauri: a browser engine contradicts the native pitch and adds 150-300 MB.

Verified wins:

- Jalali is native: `QCalendar::System::Jalali` converts `2026-12-22` to `1405-10-01`.
- `QLocale(Persian, Iran)` gives Persian digits and month names.
- `QTextLayout` shapes Persian correctly; Markdown rendering covers notes preview.
- Memory floor: empty QML window ~59 MB, a 60-card 4K grid ~123 MB.

Evidence: `research/stack-survey.md`.

---

## ADR-004: Ambient mode is not a lock screen

**Status:** policy retained; **schedule superseded by ADR-008** (ambient is not in v1). If ambient
returns, every rule below applies unchanged. Original status: accepted, 2026-12-22.

The board never claims to lock the session, never draws over a lock surface, and never calls a
compositor or shell command that pretends to lock. Locking stays with the existing lock client.

On this machine the idle and lock owner is DMS/Dux Shell (`dms ipc call lock ...`,
`Quickshell.Wayland.IdleMonitor`); `hypridle` is not installed. Installing `hypridle` beside DMS
would create two idle policies and two lock callers.

The intended chain:

```
idle 10 min  -> board enters ambient (special:ambient), private widgets hidden
idle 20 min  -> existing lock policy runs unchanged
input        -> ambient dismissed, or covered by the lock surface
```

Security rules:

- Ambient mode hides notes, todo text and calendar titles by default; each widget can opt in.
- The app suspends ambient when the session is locked (`LockedHint`).
- The app never inhibits idle or DPMS from ambient mode.
- When the session locks, `misc:session_lock_xray = false` means the board is not even rendered
  underneath.

Evidence: `research/hyprland-integration.md` §5.

---

## ADR-005: Built-in widgets only in v1; a command widget is the escape hatch

**Status:** accepted, 2026-12-22. **Amended 2026-12-23:** still binding for v1.0; third-party widgets
are scheduled for v1.1/v1.2 by ADR-013. The "no plugin API" clause applies to v1.0 only.

v1 ships a fixed widget set with a shared manifest describing id, name, minimum size, default size,
QML source and default settings. There is no third-party plugin API, no marketplace, and no sandbox
promise.

The escape hatch is a **command widget**: run a shell command on an interval, render its stdout as
text or one line of JSON. That covers most "put my thing on the board" requests without inventing an
API, a versioning policy, or a security boundary that does not exist (QML plugins are unsandboxed by
construction).

Evidence: `research/product-and-demand.md` §5.3, `research/stack-survey.md`.

---

## ADR-006: Licence, packaging and distribution

**Status:** accepted, 2026-12-22.

- Code: **MIT OR Apache-2.0** dual licence. Documentation: CC BY 4.0.
- Distribution order: AUR, release tarball, Nix flake, then Flatpak.
- Flatpak is a reach channel, not the primary one. It sandboxes compositor IPC, idle notification
  and host app launching, so some features degrade. Do not use `flatpak-spawn --host` in v1.
- Do not advertise a distribution matrix that has not been built.
- As built and preflighted at M4/U8 (2026-12-25): the CPack `TGZ` release tarball and an AUR release
  `PKGBUILD` template in `packaging/aur/`. The AUR `-git` package, Nix flake and Flatpak are not
  built and are not advertised; the AUR source URL is a comment until the repository is public.

Evidence: `research/product-and-demand.md` §5.4, `research/stack-survey.md` §8.

---

## ADR-007: The name is Meez

**Status:** accepted, 2026-12-22. **Confirmed by user:** keep **Meez** after review; the collision risk
is accepted for a personal open-source tool. **Supersedes:** the earlier "drop HyprBoard, final name
open" entry.

Public name: **Meez** (میز, Persian for "desk" or "table"). Binary and package `meez`; application
id `org.meez.Board`; config `~/.config/meez`; data `~/.local/share/meez`; D-Bus name
`org.meez.Board`.

`HyprBoard` is retired. It collided with `shashstormer/HyprBoard` (same audience, archived
2026-08-23), `codeberg.org/miketth/hyprboard`, `abjoru/hyprboard`, an RP2040 keyboard project and a
hoverboard SKU, and the `Hypr` prefix read as upstream Hyprland branding while the plan is
cross-desktop.

No trademark or registry clearance has been performed. Before publishing: AUR RPC, crates.io, npm,
GitHub org availability, DNS, and a plain search for "<name> linux desktop". Known noise: `meez.com`
was a defunct avatar service.

**Update 2026-12-22 (post-review).** Reviewer B found two collisions that the earlier search missed:

- [`getmeez.com`](https://getmeez.com) is an active recipe-management and food-costing **software**
  company (1,200+ kitchens). It is not a Linux desktop app, but it is software, it owns the
  "meez" name, and it ranks first for the word.
- [`mise`](https://mise.jdx.dev/) is a widely used developer tool explicitly pronounced "meez", which
  is the exact audience this project targets.

Reviewer A independently found the name undistinctive and uncleared. **Decision (user, 2026-12-22):
keep Meez.** The collision is treated as accepted risk, not as clearance: no package, domain or
trademark claim should imply exclusivity, and a rename before 1.0 remains allowed if a real conflict
appears. The development identifiers stay `meez` / `org.meez.Board`.

Interface language: **English by default**. Persian ships as a complete translation with RTL
mirroring, Persian digits and the Jalali calendar; Jalali is also selectable in an English UI.

Evidence: `research/product-and-demand.md` §9.

---

## Expert review outcomes (2026-12-22)

Two reviewers answered [09 - Expert review brief](09-expert-review-brief.md). Full text:
[review A](../research/expert-a.md), [review B](../research/expert-b.md).

| Reviewer | Verdict | One-line reason |
| --- | --- | --- |
| A | **GO WITH CHANGES** | Legitimate niche; the risk is that the author stops opening the board. |
| B | **RECONSIDER** | The board is viable, but pre-lock ambient adds security theater and Wayland failure modes. |

Per §12 of the brief, the verdicts are recorded with the reviewer's reason. They are not adopted
silently; the tables below say what changed and what did not.

### Adopted because both reviewers agreed

| Point | A | B | Change |
| --- | --- | --- | --- |
| P2: do not contribute to or fork niri-dash as the default | DISAGREE | DISAGREE (conditional) | Build a smaller implementation. Read niri-dash for concepts only. |
| A3: Qt 6 + QML is the right toolkit | AGREE | AGREE | Unchanged. KF6 becomes optional, not architectural. |
| A4: fixed 12×8 grid with integer spans | AGREE | AGREE | Persistence stays integer cells; no 0..1 fractions, no freeform. |
| A5: one process | AGREE | AGREE | ADR-009. The second process in ADR-002 is withdrawn. |
| A6: refuse multi-monitor in v1 | AGREE | AGREE | Single configured monitor; `doctor` fails visibly if ambiguous. |
| S2: default-deny ambient privacy, no free text | AGREE | AGREE | Policy strengthened; calendar is free/busy only. |
| M1: compositor spikes before scaffolding | AGREE | AGREE | ADR-011 / roadmap: Spike A is day one, before CMake or CLI. |
| D2/D3: no plugin API; isolate compositor calls | AGREE | AGREE | ADR-005 stands for v1.0 (amended for post-v1.0 by ADR-013); `Platform` adapter is the only compositor caller. |
| Dogfood before expanding scope | AGREE | AGREE | ADR-011: 14-day gate after M1, before edit mode. |

### Deferred, narrowed, or adopted with a dissent

| Point | A | B | Decision and reason |
| --- | --- | --- | --- |
| Ambient in v1 | PARTLY: experiment, **not a launch requirement**; test it in week one | DISAGREE: **cut it from v1**; it duplicates DMS, fails multi-monitor, risks wake-input leaks | **Deferred from v1** (ADR-008). A's "not launch-critical" and B's concrete failure modes point the same way for scheduling. The requirement is preserved as a post-v1 mode with an admission test, not deleted. |
| Second process | DISAGREE with two processes | DISAGREE; contradicts `KDBusService::Unique` | One process (ADR-009). |
| Flatpak | AGREE: later, with documented degradation | PARTLY: drop it entirely | Stays **deferred and unbuilt**. Neither reviewer asked to build it now; A keeps the option, B's sandbox argument is recorded in ADR-006. |
| Persian sequencing | AGREE: architectural, not cosmetic | PARTLY: keep i18n hooks, defer RTL mirroring until the English board proves useful | Keep the first-class requirement. `tr()` plumbing and locale-aware formatting start in M1; the full RTL/Jalali pass stays in M3. |
| Minimum useful board (M1) | Clock, shortcuts, **one information widget**, persistence | Clock, read-only `.ics` agenda, Markdown todo, no launcher, no ambient | M1 ships clock, shortcuts and a Markdown todo (the information widget). `.ics` agenda moves to M3. |
| Name | No clearance; not distinctive | Two concrete collisions: `getmeez.com` and `mise` ("meez") | **Kept by user** (ADR-007). Collision accepted; no exclusivity claimed; rename allowed before 1.0. |

### Single-reviewer evidence adopted

- **B:** stick to Qt 6.8 LTS APIs even though the dev box has 6.12. Already policy in ADR-003; now
  explicit in the build rules.
- **B:** window rules must not match `class` alone. The home rule also catches the ambient window,
  settings, and dialogs. Adopted as exact-title matching in ADR-009.
- **B:** `emptyn` launching is racy for single-instance apps. Adopted as ADR-010.
- **B:** never auto-edit or parse Hyprland configs. Already ADR-006/`doctor`; restated.
- **A:** remove theme infrastructure until there is an interface to theme. M1 keeps only palette
  tokens the first board needs.
- **A:** test shortcut launches with real applications, not just process exit codes. Added to M1 and
  the test matrix.

### Not adopted

- **B's "drop ambient from the product"**: the user requirement includes an away mode. It is removed
  from v1 scope, not from the design backlog; ADR-008 sets the re-entry test.
- **B's "drop Flatpak from the product"**: no Flatpak work is scheduled, but closing the channel
  permanently is a distribution decision. B's sandbox evidence is recorded; it is not evidence about
  demand.
- **A's week-one ambient probe**: moved behind the home-board dogfood gate. Testing ambient before
  the board is used spends the risk budget on the secondary mode.

---

## ADR-008: V1 is the home board; ambient is deferred

**Status:** accepted, 2026-12-22. **Confirmed by user, 2026-12-22:** keep ambient deferred.
**Supersedes:** the two-role v1 scope in ADR-002 and the ambient schedule in ADR-004. **Narrows:**
ADR-004's security policy, which remains binding if ambient returns.

v1 ships **one role and one window**: the fullscreen home board on `name:home`. There is no idle
timer, no `--ambient` mode, no `special:ambient` window rule in `setup --print`, and no `KIdleTime`
dependency. The `special:ambient` design is kept in 06 §10 as a post-v1 proposal.

Why:

- Reviewer A: ambient is a secondary presentation mode, "not a launch requirement"; the home board is
  the product.
- Reviewer B: pre-lock ambient duplicates DMS's idle/lock role, cannot cover multiple monitors from
  one special workspace, and an unfocused overlay can pass the wake keypress to the hidden window
  underneath. Those are product-killing failure modes, not polish.
- Both put the home board first. Shipping ambient before the board is used daily spends the schedule
  on the mode with the most security surface and the least evidence.

Re-entry gate (all must pass on a live session before ambient is scheduled):

1. The first keypress or click on an unfocused ambient window cannot reach the window underneath.
2. Exact-title window rules keep home, ambient, settings and dialogs on their own workspaces; no
   rule bleed.
3. DMS 2.2.1 and the app do not run two idle policies; exactly one lock screen appears.
4. Privacy is default-deny with no free-text fields: clock, date, weather, aggregate counts and
   free/busy only. Notes, todo text, calendar titles and command output never appear.
5. Multi-monitor is either fully blanked on every output or ambient refuses to start. One covered
   monitor beside an exposed one is a failure.

If any check fails, the answer is "configure DMS or hyprlock", not "ship it anyway".

---

## ADR-009: One process, one window per role

**Status:** accepted, 2026-12-22. **Supersedes:** ADR-002's second-instance process model.

One process owns the application. In v1 it opens exactly one window. If ambient is admitted later,
it is a **second window in the same process**, with shared state, one config watcher and one
`KDBusService::Unique` registration. A second process is not the design and is only a documented
fallback if per-window identity proves impossible.

Why: two processes double the Qt/QML floor (~59 MB each measured), duplicate polling and config
reload, and force IPC for state that is already in memory. They also contradict single-instance
D-Bus activation unless a second service name is invented.

Window identity:

- Wayland `app_id` is set per process by Qt, not per window, so `class` alone cannot separate two
  windows in one process.
- Both the home and (future) ambient rules therefore match an **exact title** set in C++ before the
  window is shown, not `class` alone. The home rule also matches its exact title so settings and
  dialogs do not inherit fullscreen or `name:home`.
- Spike A verifies that the title is present when Hyprland evaluates the rule. If it is not, the
  fallback is a second process with a distinct desktop identity, recorded as a last resort.

The `KIdleTime` row is removed from ADR-003's v1 dependency list for the same reason: no idle source
is needed without ambient.

---

## ADR-010: Shortcut launches never pre-switch to an empty workspace

**Status:** accepted, 2026-12-22. **Supersedes:** the "exec on `emptyn`, then focus `emptyn`" flow in
06 §5.3.

Launching an app must not move the user before the app has a window. The flow is:

1. Launch with a PID-bound workspace rule (`exec_cmd` + `workspace = "emptyn silent"`), or a
   class-keyed fallback rule for apps that fork.
2. Observe the compositor until a window for that PID or class maps, with a short timeout.
3. Focus the target workspace **only after** the window maps there.
4. If the app instead raises an existing window (Firefox, VS Code, a single-instance app), focus that
   window's workspace; do not leave the user on a blank one.
5. If no window appears, stay on the board and report the failure. Never switch first.

The workspace must be created by the rule, not by focusing an empty selector. `misc:
initial_workspace_tracking` defaults to 1 with a ~10 s token, so every launch passes an explicit
workspace.

Test with real applications in M1, including one already running: browser, editor, terminal, and an
app with its own user workspace rule.

**Update 2026-12-22, first live session.** Step 4 did not fire for apps that are not single-instance:
clicking a shortcut while the app already had a window launched a second window or process, because
nothing in the app raised the old one. The adapter now checks for an existing window by
`StartupWMClass` (or the desktop id) **before** launching and focuses the most recently used match
(`focusHistoryID`). Steps 1-3 run only when no window exists. The post-launch class check stays as a
fallback for apps that hand off to an existing process.

Apps that map no window at all (tray apps) still end in the 5 s toast even though the process
started; the message now says the app may be running in the tray. That is acceptable for M1.

---

## ADR-011: M1 ends with a 14-day dogfood gate (soft)

**Status:** accepted, 2026-12-22. **Amended 2026-12-22: soft gate, in progress** (2026-12-22 to
2027-01-05). **Amended 2026-12-23: M3 planning proceeds before the verdict**, at the owner's
direction; the gate stays soft.

M2 may start while the gate runs, and M3 may be planned while it runs; implementation of a cycle
still follows its own plan. The gate is a **soft** gate: it measures whether the board earns
its place, and a failure triggers a scope review before the next milestone rather than an automatic
stop of work already underway.

The static M1 board is still measured as the author's daily landing workspace for **14 consecutive
days**, with:

- at least one useful shortcut launch per working day;
- a visibility log (the app already knows when its window is focused/visible);
- a written verdict: does it save opening several apps, or is it decoration?

Threshold: fewer than 10 minutes visible per day, or fewer than 4 days per week, triggers the kill
criterion in 05 §9. The project may continue as a personal build; it does not continue adding
features on the assumption that it will be used.

Why: both reviewers named abandonment as the top risk, above any compositor bug. Reviewer A: "users
enjoy configuring them more than using them"; Reviewer B: habit decay leaves the home workspace
unvisited. A gate is cheaper than discovering this after M5.

**Amendment, 2026-12-22.** The gate was written as a hard stop before M2. M1's live checks passed the
same day, and the first day of real use logged 35 focused minutes and 7 launches, so idling for two
weeks would produce no evidence that a running clock does not already produce. The author chose a
soft gate: M2 starts now, the 14-day log and the written verdict still land on 2027-01-05, and a
failure (below 10 minutes on fewer than 4 days a week) pauses **new milestone scope** for a review.
M2 that is already in the tree is not reverted on a failed gate; it is judged with the evidence.

The risk this accepts: M2 is built on the assumption the board is used. The mitigation is that the
gate still reports, `meez usage` is the measure, and the verdict is still written before M4.

**Amendment, 2026-12-23.** M3 is planned while the gate is still running, at the owner's direction.
The gate remains **soft**: its verdict is still due on 2027-01-05, M3 is not blocked by it, and a
failed gate pauses M4 and any further new milestone scope. This is the same trade as the M2
amendment, extended one milestone; the log is not replaced by M3's walkthrough.

**Amendment, 2026-12-24.** M4 is planned and built before the verdict, at the owner's direction. The
gate stays **soft** and the verdict date stays 2027-01-05. What changes is the consequence: a failed
verdict pauses new milestone scope **after** M4 and does not revert M4, which is judged with the
evidence like M2 and M3. M4's plan carries the verdict as its own final unit (`002-m4/U9`), which may
not run before 2027-01-05 and is a hard stop when the gate fails. The log is not replaced by M4's
walkthrough. This is the third and last extension of the same trade: v0.1 scope is completed first,
then the gate decides whether the project adds features.

---

## ADR-012: Bar-visible maximize is the default window mode

**Status:** accepted, 2026-12-22. **Supersedes:** the implicit "fullscreen covers the bar" default in
ADR-002 and 06 §5.2.

On the first live session the fullscreen rule covered the DMS bar on `name:home`. The board owner
prefers the bar visible, so the default is a **maximized window, not fullscreen**:

- the app calls `showMaximized()`;
- the printed rule sets `fullscreen_state = "1 1"` (internal + client maximize) instead of
  `fullscreen = true`;
- the workspace rule keeps `gaps_in`/`gaps_out` at 0 and `decorate = false`;
- maximize respects the layer-top bar's exclusive zone, so the board fills the work area below it.

`"window": { "mode": "fullscreen" }` in `config.json` restores the cover-bar behaviour. `meez setup
--print` reads that key, prints the matching rule, and the app calls `showFullScreen()` in that mode.
Changing the key requires re-printing the rule: the compositor rule applies the state at map, so a
snippet that disagrees with the app makes the two fight.

Why the app and the rule both change: `no_initial_focus` was dropped on 0.57.2 because it also
cleared the rule's state at map (06 §5.2), so the rule is what lands a silently spawned board
correctly. The app's request and the rule must agree.

Consequences:

- Spike A's fullscreen geometry checks describe the opt-in mode; they remain valid.
- The bar is part of the home workspace, so the usable grid area is the monitor minus the bar.
- Ambient, if admitted, keeps fullscreen: it must cover the screen (ADR-008).
- A bar that reserves no exclusive zone (floating overlay) would still be covered by a maximized
  window; `doctor` should report that once it exists.

---

## Plugin platform review outcomes (2026-12-23)

The owner reversed ADR-005 for post-v1.0 and asked for a pluggable widget platform. Two external
reviewers read [12 - Plugin platform brief](12-plugin-platform-brief.md). Full text:
[review A](../research/plugin-review-a.md), [review B](../research/plugin-review-b.md).

| Reviewer | Verdict | One-line reason |
| --- | --- | --- |
| A | **GO WITH CHANGES** | Viable, but the design confuses consent, permissions and isolation. |
| B | **GO WITH CHANGES** | Buildable only if Tier 1, index, security levels and extra APIs are cut. |

Both reviewers independently reached the same three conclusions: do not build Tier 1 in v1.1, do not
ship an unmoderated index in v1.1, and delete aggregate security levels. Those are adopted. Timing was
the main difference: A wanted the ADR-011 gate plus settings stability; B wanted 30–60 days of
post-v1.0 use. ADR-013 uses 30 days after a passing gate.

### Adopted because both reviewers agreed

| Point | Change |
| --- | --- |
| Tier 1 in v1.1 | Deferred to v1.2; Tier 2 first. Tier 1 becomes a constrained consumer of the same host data service, not a parallel runtime. |
| Aggregate security levels | Removed. Concrete permissions only; stored per package id; ignored by layout import; re-consent on expansion. |
| `runCommand`, clipboard, file writes, plaintext secrets | Deferred/refused in v1.1. The command card remains the only user-authored execution path. |
| `apiVersion` | `0` (experimental) for v1.1; `1` only after two independently authored widgets. |
| Settings schema | JSON-Schema-lite, in-house validator; generated forms only; custom `settingsUi` deferred. |
| Distribution | Local directory/tarball install only in v1.1; static index and optional signatures in v1.2. |
| Built-ins | Migrate onto the same contract during v1.1, one first, then the rest; not during M3. |
| Broken/missing widgets | Placeholder card preserving rect and settings; invalid packages never load; duplicate ids from different sources are refused. |
| Trust | No sandbox claim. Public wording in [13 §2](13-plugin-platform.md#2-public-trust-statement). |
| M2 | Unblock the settings unit now with schema-lite and generated forms; no registry or loading code. |

### Disagreements recorded

| Point | A | B | Decision |
| --- | --- | --- | --- |
| Engine | Per-widget engine first, prototype and measure | Shared engine with per-widget contexts | Shared engine for v1.1; prototype measures both; per-engine is not a security boundary either way |
| Index | Defer to v1.2 | Keep out indefinitely; documentation links only | Deferred to v1.2, not cancelled; not promised for a date |
| Wait after v1.0 | Gate plus settings stability | 30–60 days | 30 days after a passing gate |
| Contract harness | Worth 1–2 weeks | 2–3 days minimum; defer the CLI | 2–3 day minimum in v1.1; standalone harness in v1.2 |
| Estimate | 7–10 weeks for the full brief; host/API may double | 12–16 weeks full; ~4 trimmed | 5–8 weeks for the trimmed v1.1; planning number only |

### Not adopted

- **B's "no index ever"**: the owner wants discovery eventually; the index is deferred, and B's
  supply-chain reasoning is recorded in [13 §11](13-plugin-platform.md#11-distribution).
- **A's full security test harness before authors exist**: reduced to the minimum that catches host
  and migration failures.
- **Re-litigating whether plugins should exist**: the owner fixed the requirement; both reviewers
  confined their objection to timing and scope.

---

## ADR-013: Third-party widgets, Tier 2 first, no sandbox claim

**Status:** accepted, 2026-12-23. **Amends:** ADR-005's "no third-party plugin API" for releases
after v1.0 only. v1.0 still ships built-ins and the command card, with no package loading.
**Design:** [13 - Plugin platform](13-plugin-platform.md).

v1.1 adds **Tier 2 QML widgets** under a consent-only model:

- A package is a directory with `manifest.json` and a QML entry, installed locally with explicit
  consent. No curated gate, no mandatory signature, no auto-update.
- The host contract is `apiVersion: 0`, experimental, with `WidgetHost` v0: settings, theme, locale,
  clock, `openUrl`, `openApp`, `notify`, declared-host `http`, declared read-only files, per-instance
  storage.
- Permissions are **concrete strings**, not aggregate security levels. They are stored per package id,
  never in a layout, re-consented when expanded, and revoked immediately for host-mediated calls.
- Third-party QML runs in-process in one shared `QQmlEngine`, each widget in its own `QQmlContext`.
  Direct QML network is denied; network goes through the host allowlist. This is a disclosure and
  API-control boundary, **not** a sandbox.
- Built-ins migrate to the same contract during v1.1. Missing or broken widgets become placeholder
  cards; duplicate ids from different sources are refused; safe mode skips third-party widgets after
  an unclean start.
- v1.2 adds Tier 1 declarative widgets, the static index, custom settings UI, per-package
  translations, authenticated HTTP with keyring-backed secrets, opt-in `runCommand`, and the
  standalone contract harness.

**Why:** the owner wants maximum widget customization, and the two-tier shape was accepted as the
right long-term structure. The reviews showed that building both tiers, an index and a security-level
model before one external widget exists is scope and supply-chain risk with no evidence behind it.
The API is a long-term compatibility commitment; it should be proven by real packages, one tier at a
time.

**Consequences:**

- v1.1 does not start until v1.0 ships, ADR-011's gate passes, and 30 days of post-v1.0 use follow.
- No authenticated widgets in v1.1; public-data widgets only. Keyring and authenticated HTTP are v1.2.
- No per-package translations in v1.1; `QTranslator` is process-global and collides across packages.
- No aggregate level in config, UI or docs. A widget's consent screen lists its concrete permissions.
- The public statement in [13 §2](13-plugin-platform.md#2-public-trust-statement) is normative.
- The engine choice and network-denial feasibility are prototype gates, not settled facts.

---

## Open questions

1. **Resolved 2026-12-22:** Spike A passed on a live Hyprland session. A titled fullscreen normal
   window lands on `name:home`, keeps focus behaviour, and the exact-title rule works. Details and
   any caveats go in the M1 notes.
2. Is the board visited often enough to justify M2? ADR-011's 14-day log is the criterion.
3. Does ambient pass the ADR-008 re-entry gate, and is it worth the security surface? Deferred.
4. **Resolved 2026-12-22:** the name stays **Meez**; collision risk accepted (ADR-007).
5. Qt Quick accessibility is opt-in per item; an Orca pass on Hyprland is required before v1.
6. **Open:** does v1.1 start? It requires v1.0 shipped, ADR-011 passed, and 30 days of post-v1.0 use
   (ADR-013). Nothing in the plugin design overrides a failed gate.
7. **Open:** shared `QQmlEngine` with per-widget contexts vs one engine per widget. The v1.1 prototype
   measures 8-card cold start, RSS and drag frame time before the choice is final.
8. **Deferred:** Tier 1, the static index, authenticated HTTP, custom settings UI and per-package
   translations are v1.2. Revisit them only after v1.1 has real third-party packages.

---

## Amendment 2026-12-23: M3 is built

**Status note, not a new ADR.** M2 shipped with its settings forms, and M3's scope in
`specs/001-m3/PLAN.md` is code-complete. Evidence, reproducible in this tree:

- `cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
  --output-on-failure` is green on 15 binaries: grid, config, board, todo, shortcuts, usage,
  platform, snippet, notes, settings, clock, locale, calendar, kernel, a11y.
- `tst_config` proves R1 against committed fixtures: a v2 file loads and saves as version 3 with every
  widget id, rect and settings object plus `window` and an unknown key intact; the v3→v2→v3
  rehearsal removes only `locale`, `notes` and `calendar` and loses nothing; a v1 `"layout"` file
  migrates; a file with no `layouts` gets only that key defaulted; malformed or unreadable files are
  left untouched.
- `tst_kernel` walks the M3 journey offscreen against the real `Config`, `BoardModel`, services and
  qrc QML (the slots are now named `m2…`/`m3…`, with M4 adding `kj1…`–`kj7…`): English launch, Notes
  create/edit/remove, `.ics` agenda and month cards, the Persian mirror and Jalali rendering, the
  visual-direction drag/resize/arrows in `fa`, and the English restart that leaves every pre-existing
  note and `.ics` byte-identical (R12). It is an integration test, not a compositor test.
- `tst_calendar`, `tst_locale`, `tst_notes`, `tst_settings` and `tst_clock` cover R3–R11 as the plan
  specifies, including the R11 parse budget and the Jalali month edges.

Walkthrough record, added 2026-12-23, completed 2026-12-24: the live Hyprland walkthrough of M3's
PLAN §8 ran and is recorded in [the M3 notes](14-m3-notes.md), with a report, 38 screenshots and
9 logs under `artifacts/m3-walkthrough-2026-12-24/`. All fourteen steps passed on 2026-12-24,
including the Persian card drag, the inline-end resize and an event-day selection. A fixture
deviation is stated in the notes: the committed `.ics` fixtures are dated January 2027, so derived
24–31 December copies drove the agenda steps while the originals drove January month navigation.

Walkthrough record, completed 2026-12-25: the live Hyprland walkthrough of M4's PLAN §8 ran on the
tarball built from the release commit, and all twelve steps passed. The report, screenshots and logs
are under `artifacts/m4-walkthrough-2026-12-25/`; [the M4 notes](14-m4-notes.md) carry the detail,
including the workspace-exposure defect the walkthrough found and F7/F8 closed. ADR-011 is unchanged:
its verdict is still due **2027-01-05**, the gate is still soft, and neither walkthrough substitutes
for it. A failed gate pauses new milestone scope after M4; it does not revert M3 or M4 (2026-12-24
amendment).
