VERDICT: GO WITH CHANGES

ONE LINE: Meez has a legitimate niche, but its biggest risk is not technical: building and maintaining a sophisticated desktop surface that its creator eventually stops opening.

## **A. Premise**

P1: PARTLY — It is a good personal tool and potentially a useful niche open-source project, not yet a demonstrated product category. The strongest argument against it is that dashboards have a recurring adoption problem: users enjoy configuring them more than using them. The brief itself acknowledges weak traction among comparable standalone projects. [Source: §6]

09-expert-review-brief.md

P2: DISAGREE with contributing to niri-dash as the default. Build a deliberately smaller Hyprland implementation. Forking introduces inherited architecture and maintenance obligations without demonstrated benefit. First inspect whether niri-dash has reusable concepts or code. [judgement]

P3: PARTLY — The gap is real at the interaction level, but not necessarily at the product level. A persistent workspace, launcher and ambient display are three capabilities, not automatically three reasons to adopt another application. The meaningful distinction is continuity: the user returns to the same personal environment after launching applications. [judgement]

P4: **Home board.** It is the product. Ambient is a secondary presentation mode; launcher is a convenience. If the board isn't worth visiting while actively working, neither of the other two features rescues it. [judgement]

P5: AGREE — English default with genuine Persian support is sensible. Persian is a differentiator, not a reason to restrict the product's audience. However, RTL must be architectural rather than cosmetic. Calendar navigation, grid ordering, text alignment, keyboard navigation and mixed-direction content all matter. [judgement]

## **B. Architecture**

A1: PARTLY — Keep normal `xdg-shell` windows for both roles initially. Do not introduce layer-shell merely because ambient resembles a screensaver. The special-workspace approach is plausible, but the brief's source inspection does not prove reliable overlay rendering, focus restoration or lock coexistence. These require live tests. The distinction between rendering order and focus behaviour is critical. [Source: §5.2, §7]

09-expert-review-brief.md

A2: The first problems I would investigate:

- **Window-rule overlap:** Both instances match the same class. The home rule also matches the ambient window unless rule precedence and matching are handled correctly.
    
- **Instance identity:** A single-instance D-Bus application and a separately launched ambient instance need explicit role-aware activation. Otherwise the lifecycle model contradicts itself.
    
- **Focus restoration:** `no_initial_focus` does not establish that subsequent show/hide operations preserve the user's previous focus.
    
- **Fullscreen transitions:** Test monitor changes, workspace switches, window recreation and lock activation.
    
- **Idle ownership:** DMS already owns idle management. Adding another idle observer introduces lifecycle and timing questions.
    

The first four are engineering risks; the last is an integration risk. [judgement]

A3: AGREE — Qt 6/QML is a reasonable choice. It provides native desktop integration, mature rendering and a credible route to RTL. KF6 is useful where it provides actual functionality, but avoid making every KDE Framework a mandatory architectural dependency. Qt-only core, optional KF6 integrations. GTK would sacrifice some of the stated Persian and animation advantages. [judgement]

A4: Keep the 12×8 grid initially. It gives predictable snapping and collision detection. However, don't confuse logical grid coordinates with resolution independence: widget minimum sizes, text scaling and aspect ratios still create layout problems. Use per-width layout variants as already proposed. Avoid freeform positioning. [judgement]

A5: One process, two windows. Separate processes complicate D-Bus activation, state ownership, configuration reloads and shutdown. Two windows with explicitly different roles provide the isolation needed without duplicating application infrastructure. Separate processes only if a demonstrated compositor or security requirement demands them. [judgement]

A6: Explicitly refuse multi-monitor in v1. Support one configured target monitor and fail visibly if the configuration is ambiguous. Mirroring sounds simpler than it is: focus, fullscreen ownership and ambient visibility become monitor-specific problems. [judgement]

## **C. Ambient and security**

S1: PARTLY — Ambient is worth experimenting with, but it should not be a launch requirement. Putting it on the lock screen is not equivalent: the lock screen is an authentication surface, whereas ambient is an unlocked application. Do not compete with DMS for lock ownership. Ship the home board first. [judgement]

S2: Default-deny privacy allowlist.

- Public: clock, date, weather.
    
- Explicitly permitted: aggregate todo count.
    
- Private by default: notes, todo contents, calendar titles, command output.
    
- Calendar should show availability without event titles.
    
- Never expose command output in ambient.
    

Blur is not a privacy boundary. Hiding titles unless alone is also insufficient: presence, meeting times and other metadata can be sensitive. [judgement]

S3: I would call it a security failure if ambient creates the impression that the machine is protected when it isn't, interferes with lock activation, reveals information the user reasonably expects to remain private, or can be dismissed by someone who should not have access. Even without a software bug, misleading security expectations are unacceptable. [judgement]

## **D. Scope and sequence**

M1: DISAGREE with the sequencing, not the general scope. Move compositor spikes to the very beginning, before building the application skeleton. Keep the static grid, clock and shortcuts. Remove theme infrastructure until the first actual interface exists. Test D-Bus activation and focus independently. [judgement]

M2: Spike A is more likely to kill the central product premise. If the persistent home workspace behaves unpredictably, Meez loses its defining interaction. Spike B should measure whether ambient can coexist with DMS without stealing focus, interfering with lock activation or revealing private content. Both need real-session tests, not source inspection. [judgement]

M3: A fullscreen board with:

- Reliable workspace placement and restoration.
    
- Clock and date.
    
- Useful application shortcuts.
    
- One genuinely useful personal information widget.
    
- Persistent configuration.
    

I would use that daily if it saved me from opening several applications just to establish my working context. I would not need ambient, drag-and-drop or weather initially. [judgement]

M4: Refuse for the first year:

- Bar, tray and notification replacement.
    
- Lock screen and idle-manager ownership.
    
- Plugin marketplace.
    
- Arbitrary widget scripting.
    
- Cloud synchronisation and accounts.
    
- Freeform desktop icon management.
    
- General-purpose application launcher.
    

The command card must not become an excuse to build an extensibility platform. [judgement]

## **E. Distribution, licence, naming**

D1: AGREE — AUR and tarball first. Flatpak later. Document compositor integration limitations honestly. Do not promise equivalent Hyprland behaviour inside every packaging environment before testing it. [judgement]

D2: AGREE with the licence and no plugin API. MIT OR Apache-2.0 is a reasonable permissive licensing choice. However, the command card needs strict execution boundaries, timeout handling, output limits and clear user-controlled configuration. Arbitrary command execution is a security-sensitive feature, not just another widget. [judgement]

D3: Establish a compositor compatibility boundary. Keep Hyprland-specific behaviour behind a small integration layer, with tested version assumptions and documented fallbacks. Do not scatter compositor commands and configuration assumptions throughout QML and C++. This will save more maintenance time than choosing another toolkit. [judgement]

N1: No obvious collision can be established from this brief. But **Meez is not a particularly distinctive name**: it is a transliteration of a common Persian word, and pronunciation and spelling may vary internationally. Search package repositories, GitHub, domains and existing software trademarks before committing. No naming clearance has been performed. [Source: §1, §6]

09-expert-review-brief.md

## **F. Top three changes**

1. Make the home board the only launch-critical product. Ambient must earn its place through testing, not enthusiasm.
    
2. Prove the workspace and focus model before implementing widgets. Otherwise you risk building a polished application around an unreliable compositor interaction.
    
3. Use one process with two role-specific windows and isolate compositor integration. Reduce lifecycle and maintenance complexity.
    

## **G. Stop doing / do not build**

- Stop treating source-code inspection as equivalent to observing compositor behaviour.
    
- Do not build ambient and home as separate application processes without a compelling reason.
    
- Do not build a plugin system.
    
- Do not implement multi-monitor support in v1.
    
- Do not build a sophisticated layout editor before proving that the fixed board is useful.
    
- Do not make Persian support a final translation exercise.
    
- Do not implement weather simply because dashboards traditionally have weather.
    

## **H. New risks I see that the brief missed**

- **Board abandonment** — Users may stop visiting after the novelty wears off — Track actual daily use for several weeks before expanding scope.
    
- **Shortcut launching** — Applications may already have workspace rules, startup delays or existing instances — Test with real applications, not just a successful process launch.
    
- **Command card security** — User commands can expose secrets, hang or generate enormous output — Strict execution limits and explicit configuration.
    
- **Grid usability** — A fixed logical grid does not guarantee readable widgets at different scaling factors — Test realistic layouts at multiple resolutions and fractional scales.
    
- **Calendar privacy** — Even event metadata can expose sensitive information — Default to availability-only display.
    
- **Compositor version churn** — Hyprland configuration APIs and behaviour can change — Maintain a small tested compatibility matrix rather than promising universal support.
    

## **I. What I would do in week one**

1. Build the smallest possible Qt window and test named-workspace placement, fullscreen behaviour, restart, focus and workspace switching on the actual Hyprland 0.57.2 session.
    
2. Test a second role-specific window on `special:ambient`, including interaction with DMS idle and hyprlock. Record actual behaviour, including failures and focus transitions.
    
3. Put a static clock and a handful of real application shortcuts on the board. Use it as the daily landing workspace for a week. Decide whether the board itself deserves further development before implementing the remaining widgets.
    

## **J. Confidence and gaps**

- Overall confidence: MEDIUM
    
- I could not judge:
    
    - Whether the special-workspace overlay and focus restoration claims work reliably in a live Hyprland session.
        
    - Whether the proposed DMS integration is achievable without conflicts.
        
    - Whether niri-dash's implementation is reusable or technically superior without examining its code and maintenance activity.
        
    - Whether Meez has naming or trademark conflicts.
        
    - Whether the proposed Qt accessibility experience is sufficient for keyboard-first use.
        
    
- I assumed:
    
    - Hyprland 0.57.2 and the stated DMS configuration are the actual target environment.
        
    - The developer is building primarily for personal use and is willing to maintain a Hyprland-specific application.
        
    - The objective is a useful, sustainable personal tool rather than commercial adoption.