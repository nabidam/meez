VERDICT: RECONSIDER

  

ONE LINE: The home board is a viable personal tool, but strapping an untested, pre-lock ambient screensaver onto a Hyprland special workspace adds security theater and Wayland failure modes that will sink a solo project (judgement).

  

## A. Premise

P1: PARTLY — Viable personal tool, not a real product (judgement). Every standalone dashboard in §6 has near-zero traction while full shells dominate. The strongest argument against building it is habit decay: once setup novelty fades, Hyprland users launch apps via fuzzel/rofi and live on workspace 1, leaving a dedicated home workspace unvisited and abandoned (judgement). P2: DISAGREE with contributing to or forking niri-dash if Persian editing is mandatory. niri-dash is built in Rust and Slint using layer-shell ([https://github.com/barafael/niri-dash](https://github.com/barafael/niri-dash)), and §5.1 already disqualifies Slint for lacking bidi editing. If Persian is optional, contribute Hyprland support to niri-dash; if Persian is non-negotiable, build a stripped-down personal home board instead (judgement). P3: DISAGREE — Distinction without a difference for almost everyone (judgement). Overlay launchers already leave your workspace undisturbed, and sharing one content model between a workspace board and an unlocked away screen only solves a niche workflow you have not yet proven you will use daily (judgement). P4: Home board (judgement). A grid of shortcuts will not beat fuzzel or rofi on speed, and a pre-lock ambient screen duplicates DMS's idle/lock pipeline while creating real privacy and input-handling hazards (judgement). P5: PARTLY — Reasonable for a personal tool since Qt supports RTL and Jalali, but wrong for early milestones (judgement). Keep i18n hooks clean, but defer full Persian RTL grid mirroring until the English board proves daily utility (judgement).

  

## B. Architecture

A1: DISAGREE — A normal window on name:home is fine for the board, but special:ambient is the wrong primitive for ambient (judgement). Layer-shell can bind per output across every monitor and grab keyboard focus cleanly; a Hyprland special workspace is a single workspace that cannot display simultaneously across multiple monitors ([https://github.com/hyprwm/Hyprland/issues/1151](https://github.com/hyprwm/Hyprland/issues/1151)) (judgement). A2: Four things break first: (1) With no_initial_focus on meez-ambient, the wake keypress or click passes straight to the hidden focused window underneath (judgement). (2) The meez-home rule matches class "^(meez)$" with no negative title filter, colliding with meez-ambient and child dialogs, and static rules race Qt setting toplevel titles ([https://wiki.hypr.land/configuring/core/rules/window-rules/](https://wiki.hypr.land/configuring/core/rules/window-rules/)). (3) Spawning onto emptyn then immediately focusing emptyn races slow apps and strands you on a blank workspace when single-instance apps like Firefox raise an existing window elsewhere (judgement). (4) Running KIdleTime (ext-idle-notify-v1, [https://context7.com/kde/kidletime](https://context7.com/kde/kidletime)) beside DMS creates two uncoordinated idle timers (judgement). A3: AGREE on Qt 6 + QML for Persian bidi, Jalali, and animations, given moderate Qt experience (judgement). PARTLY on KF6: keep KCalendarCore, drop KIdleTime if ambient is cut, and note that KDBusService single-instance contradicts the two-process ambient design ([https://api.kde.org/kdbusservice.html](https://api.kde.org/kdbusservice.html)). GTK4 and Slint both fail your stated requirements. A4: Fixed 12×8 integer spans (judgement). Fractional 0..1 creates awkward overlaps and rounding drift on resize, while freeform invites layout rot; discrete spans keep snapping and collision rejection trivial across DPI and bar changes (judgement). A5: DISAGREE — Unjustified and directly contradicts KDBusService::Unique in §5.1 and §8 ([https://api.kde.org/kdbusservice.html](https://api.kde.org/kdbusservice.html)). A second process doubles Qt/QML memory, duplicates polling, and forces IPC for shared state. Use one process with two windows—or better, cut ambient entirely (judgement). A6: Explicitly refuse multi-monitor in v1 (judgement). Binding name:home to one monitor is clean for a personal board. For ambient, however, refusing multi-monitor makes the feature actively misleading on dual-head machines because secondary screens stay exposed (judgement).

  

## C. Ambient and security

S1: DISAGREE — Not worth the risk; drop pre-lock ambient and put calm glanceable info on the lock screen via hyprlock or DMS instead [out of scope] (judgement). An unlocked fullscreen overlay trains users to mistake "hidden" for "locked" while leaving an authenticated session one accidental keystroke away (judgement).

S2: Strict default-deny allowlist with zero free-text fields (only time, weather, free/busy blocks, and counts), paired with mandatory blanking on all outputs (judgement). Blur leaks shapes/text, and "hide unless alone" is unenforceable without hardware presence sensing absent from this brief (judgement).

S3: Three failures without any code bug: (1) Ambient covers one monitor while a second monitor displays private work (judgement). (2) A wake keystroke passes through an unfocused ambient window and triggers an action in the hidden app underneath (judgement). (3) A user walks away assuming the session is locked because the ambient screen looks like a lock screen (judgement).

  

## D. Scope and sequence

M1: DISAGREE — M1 buries the project-killing compositor spikes at steps 6 and 7 behind D-Bus, CLI, JSON config, theming, grid, and desktop-file parsing. Invert the sequence: run live Hyprland spikes on Day 1 with a bare window before writing any app scaffolding, and cut Spike B if you drop ambient (judgement). M2: Spike B is far more likely to kill the project (judgement). Measure: wake-input leakage to underlying windows, DMS lock/DPMS timing races under Wayland idle inhibitors (ext-idle-notify-v1 obeys zwp_idle_inhibitor_v1, [https://wayland.app/protocols/ext-idle-notify-v1](https://wayland.app/protocols/ext-idle-notify-v1); [https://github.com/omacom/omarchy/issues/5092](https://github.com/omacom/omarchy/issues/5092)), focus restoration after dismiss, and dual-monitor coverage (judgement). Missing from the brief: DMS 2.2.1's idle/lock D-Bus API or hook mechanisms, without which full coexistence cannot be judged. M3: Honestly, I would not use a workspace-bound dashboard daily over a fast launcher and a bar (judgement). The smallest version worth testing for your own habit: a static fullscreen window on name:home showing clock, read-only .ics agenda, and one Markdown todo list—configured in JSON, with no edit mode, no launcher, and no ambient (judgement). M4: Refuse ambient mode, layer-shell/bar/tray/notifications, CalDAV write or sync, plugin APIs, multi-monitor mirroring, KDE/X11 parity, and Flatpak support for year one (judgement).

  

## E. Distribution, licence, naming

D1: PARTLY — Ship AUR and source tarball first, and drop Flatpak entirely instead of maintaining a crippled build (judgement). Scanning host .desktop files, invoking Hyprland IPC, and executing arbitrary user shell commands in the command card fundamentally fight Flatpak's sandbox (judgement). D2: AGREE on MIT OR Apache-2.0 and refusing a plugin API (judgement). Caveat on the command card: it is arbitrary local code execution, so never import or share layouts containing command cards without stripping them or requiring explicit opt-in (judgement). D3: Isolate all compositor calls behind a tiny adapter and never auto-edit or parse Hyprland configs—Hyprland's rule syntax and Lua transition churn fast ([https://wiki.hypr.land/configuring/core/rules/window-rules/](https://wiki.hypr.land/configuring/core/rules/window-rules/)) (judgement). Also stick strictly to Qt 6.8 LTS APIs despite developing on 6.12 so distro builds stay green (judgement). N1: Yes—two clear collisions. "meez" is an established trademarked culinary/recipe software platform ([https://www.getmeez.com/terms-of-use](https://www.getmeez.com/terms-of-use)), and mise—a ubiquitous Linux/Arch developer tool—is explicitly pronounced "MEEZ" ([https://mise.jdx.dev/](https://mise.jdx.dev/)). Expect immediate search and spoken confusion in your target audience (judgement).

## F. Top three changes

1. Cut pre-lock ambient mode from v1 — because it duplicates DMS's idle/lock role, fails multi-monitor via special workspaces, risks wake-input leaks, and doubles solo maintenance for unproven value (judgement).
    
2. Run live Hyprland spikes before building M1 scaffolding — because zero Hyprland 0.57.2 behaviors in §5.2 have been tested on a live session, and static source reading routinely misses focus and timing bugs (judgement).
    
3. Collapse to one process and drop workspace-launching magic — because a second process contradicts KDBusService::Unique, and launching single-instance apps onto emptyn is inherently racy on Wayland (judgement).
    

## G. Stop doing / do not build

- Do not build pre-lock ambient mode on special:ambient; if you want away-screen glanceables, configure hyprlock or DMS instead [out of scope] (judgement).
    
- Do not build a second process or cross-process state sync (judgement).
    
- Do not invest in Flatpak packaging or cross-desktop abstractions in year one (judgement).
    
- Do not build drag/resize edit mode before proving you actually visit a static JSON-configured board for two weeks (judgement).
    

## H. New risks I see that the brief missed

- Wake-input leakage through unfocused ambient — dismissing an unfocused special:ambient window sends the first keypress/click to the hidden app underneath — drop ambient or use an exclusive-focus layer-shell overlay (judgement).
    
- Single-instance launcher race on emptyn — clicking Firefox or VS Code jumps you to a blank workspace while the app activates its existing window elsewhere — drop the workspace-spawning launcher or only dispatch focus after observing the actual window map event (judgement).
    
- Window-rule bleed on class "^(meez)$" — matching only class traps secondary windows and dialogs on name:home — assign distinct Wayland app_ids per window role instead of matching window titles (judgement).
    
- Idle-inhibitor mismatch between KIdleTime and DMS — Wayland idle inhibitors block ext-idle-notify-v1, and Hyprland's idle_inhibit = "none" rule cannot veto client protocol inhibitors ([https://github.com/omacom/omarchy/issues/5092](https://github.com/omacom/omarchy/issues/5092)) — do not run a second idle daemon alongside DMS (judgement).
    

## I. What I would do in week one

1. Spend two hours on a live Hyprland 0.57.2 session testing a bare Qt window on name:home with silent/fullscreen, process restart focus behavior, and emptyn launches against an already-running browser (judgement).
    
2. Cut ambient mode, the second process, and Flatpak from §1–§5; rewrite the brief around a single-window, single-monitor personal home board (judgement).
    
3. Build a hard-coded 12×8 static board with clock, read-only .ics agenda, and Markdown todo, then dogfood it for 14 days before touching drag/resize or Persian RTL (judgement).
    

## J. Confidence and gaps

- Overall confidence: HIGH on product scope cuts and Wayland/Hyprland failure modes; MEDIUM on exact Hyprland 0.57.2 Lua rule internals (judgement).
    
- I could not judge: exact coexistence with DMS 2.2.1's lock/idle daemon (DMS's D-Bus/hook API is missing from the brief); live behavior of Hyprland 0.57.2's undocumented emptyn selector; and Qt 6.12 Wayland keyboard accessibility (unmeasured in the brief).
    
- I assumed: shipping a daily-use personal tool matters more than building an extensible open-source platform; Persian bidi editing is a hard requirement; and any public Linux release will encounter multi-monitor setups.