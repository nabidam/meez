# Concept research: fullscreen "home board" + idle/screensaver mode for Linux

> Historical note: this research was written while the working name was `HyprBoard` / `hyprboard`.
> The project is now **Meez**, and identifiers in new code are `meez` / `org.meez.Board` (ADR-007).


Researched 2026-12-22. Subject: an open-source native Linux app — fullscreen dashboard on a
dedicated workspace, plus a screensaver-like idle mode, with editable widgets (clock, weather,
calendar, todo, notes, app shortcuts, search). Hyprland first, other desktops deferred.

Method: web search, GitHub repo pages, GitHub search API (partial, rate-limited), AUR RPC,
package-registry probes, primary project docs (Omarchy manual, Noctalia docs, project READMEs).
Reddit thread bodies were mostly unreachable directly (transport errors / blocks); quotes below
marked "(snippet)" come from search-result excerpts of those threads, not from a full read.
Labels: **[E]** = observed evidence, **[I]** = inference, **[S]** = speculation.

Star counts are snapshots from 2026-12-22 and several come from third-party star aggregators
(gitgenius, gstars, alternativeto, fossatlas) rather than GitHub itself. Treat as ±10%.

---

## 0. Bottom line (details in §7)

- Demand for the *surface* exists and is old. Demand for an installable *product* is unproven. **[I]**
- The closest things are not competing apps, they are **shells and shell plugins** with 5k–17k stars,
  and an Omarchy plugin ecosystem that is colonising exactly this concept right now. **[E]**
- The half of the idea that is genuinely underserved is the **idle/away board**, not the
  **home workspace**. The home-workspace half fights the dominant Hyprland mental model
  ("Super+1 is my browser"). **[E] + [I]**
- Verdict: **NICHE**. Build it as a personal tool with a public repo; do not plan a product,
  a plugin API, or a community until a specific signal fires (§11).

---

## 1. Demand signals

### 1.1 Direct asks (the good news)

**r/hyprland — "It is possbile to have a 'Homepage'?"** (thread 1pgexvo, Dec 2025-ish)
https://reddit.com/r/hyprland/comments/1pgexvo/it_is_possbile_to_have_a_homepage

OP (snippet): *"I've always wanted to have like a home page in Hyprland to go chill while I do
other stuff like read a book, journal or study. I was wondering if any of you have found a work
around to achieve…"*

Top reply (snippet): *"If I were to do it personally, I'd go with the lowest effort and just find a
configurable online dashboard, then have hypridle or some other idle manager trigger a script that
opens your dashboard in [a browser]"*

Read this pair carefully. The ask exists. But the accepted answer is **Glance/Homepage in a browser
+ hypridle**, i.e. two existing pieces and ten lines of config. Any native app has to beat
"lowest effort", not beat "nothing". **[E]** then **[I]**

**r/hyprland — "hyprwidgets: interactive desktop widgets that show up when the workspace is empty"**
https://www.reddit.com/r/hyprland/comments/1xocnf4/
Author (snippet): *"I wanted something on my empty workspaces that's more useful than a wallpaper, so
I wrote hyprwidgets in Rust with GTK4 and layer-shell."*

Same person's repo: https://github.com/elyesghazel/hyprwidgets — 0 stars, 21 commits, MIT, polished
README, `curl | sh` installer, config TOML, themes shared with their other tool (zunder).
Widgets: clock, weather, calendar (iCal), Apple Reminders, Find My, now-playing, "Pulse" health.
**"They show up on empty workspaces and fade out when a window opens."** **[E]**

This is the concept, implemented, by an unaided individual, in a weekend-to-weeks scale of work. It
has zero adoption. That is the single most important data point in this report: **the idea is
already cheap to build, and cheap to build is not the same as wanted.**

**r/hyprland — "finally.. a google calendar widget"** (1ua9b24): a read-only calendar that "can also
be a pop up dashboard if you just want to open it periodically". Note the framing: *periodically*,
*pops up*. People want glances, not a room. **[E]**

**r/hyprland — "Using special workspaces to turn any app into a waybar widget"** (1uf5dil): the
community's idiom for this whole class of want is *special workspace + window rule + toggle*. **[E]**

**r/hyprland — "How to create a special default workspace?"** (1gubtww): answer is ironbar with a
panel that "only appears when i press super-i". **[E]**

### 1.2 Counter-evidence (the bad news) — read this twice

**The dominant workflow uses workspace 1 for work.** (r/hyprland 1kpn4r9, snippet)
*"I use each workspace for specific things/application. i.e. workspace 1, 2, & 6: are for neovim,
cmd line, & a web browser for whatever project I'm working on, and workspace 5 is for spotify."*
Also 1so8c26: *"Workspace 1 → VS Code, 2 → Zen, 3 → Brave, 4 → Terminal."* **[E]**

**When people carve out an empty workspace, they want it empty.** (1jr98ki, snippet)
*"In the script, if I press Tab and no workspace is in use, it creates workspace 2. I did this to
have an empty workspace to see the wallpaper or hide something from workspace 1."* **[E]**

That is the opposite of the premise. The empty workspace is used as a *blank*, a reset, a
"screensaver by hand". Filling it with widgets removes the reason it existed.

**The concept is called maximalist by the very community that would install it.**
r/unixporn 1sv7kuv, "Minimal Dashboard integrated in end-4 dots" — top comment (snippet):
*"like the very concept of a large dashboard with all sorts of generic 'maybe useful right now'
information is inherently maximalist."* **[E]**

Note also that the dashboard in question was *integrated into end-4 dots* — i.e. it shipped as a
feature of a 16.9k-star dotfiles package, not as an app. That is the competitive shape.

**Retention is the known killer of this product category, and people say so out loud.**
r/SideProject 1v96dgo: *"Building my 4th personal dashboard after killing the first 3. Sharing what
actually kills them. … The first 3 all died inside a month. Nice to look at, never used."* (snippet)
r/macapps 1qyie4j: *"I have rarely stuck to using these kinds of landing pages, but Bonjourr changed
that."* (snippet — note that even the praise is framed as an exception) **[E]**

**"Home dashboard" as a phrase mostly means a *different* product.** The big search volume for
"home dashboard", "personal dashboard", "start page" resolves to: browser new-tab pages, homelab
dashboards on a server, and wall-mounted/iPad always-on displays. All three have a screen whose only
job is the board. A workstation's screen has a better job. **[E] + [I]**

### 1.3 Where the want actually concentrates

Ranked by strength of evidence, not by loudness:

1. **Ambient always-on display on a *separate* or *idle* screen.** MagicMirror² 24.3k stars / 4.6k
   forks since 2014, MIT (https://github.com/MagicMirrorOrg/MagicMirror). HN "Turning an old iPad
   into an always-on wall dashboard" — 119 points, 60 comments, 2026-12-12
   (https://news.ycombinator.com/item?id=50863119). This is real, durable, mass demand.
2. **Shell-bundled dashboards.** end-4 dots (16.9k), Noctalia (12.7k), DMS (7k), Caelestia (4.8k).
   People want the *whole desktop* to look coherent; the dashboard is a feature of the look.
3. **Omarchy plugin widgets.** A live ecosystem with competitions and prize money
   (https://omarchy.org/ — "575 of you voted on 100 plugins in the second plugin competition").
4. **Browser start pages.** Bonjourr ~300k users, 4.9 stars / 23.9k ratings; Momentum ~2M users.
   Tabliss last main-branch change Jan 2024 (effectively unmaintained).
5. **Explicit "home workspace" asks.** A handful of threads over years, each answered with a
   workaround, none with a dedicated app. **This is the weakest bucket.** **[E] + [I]**

### 1.4 What people ask *for* instead

Consistently, asks are for **parts**, not for a board:
- a calendar widget (multiple threads)
- a weather/quotes widget
- "something useful on an empty workspace"
- a keybind that hides everything (bar/gaps toggle — Omarchy ships `Super+Ctrl+Alt+F` "full screen desktop")
- a screensaver that isn't just ASCII

Nobody in the sampled threads asks for "a dashboard with editable widgets, plus a screensaver mode".
They ask for one widget, or for a way to get out of the way. **[E]**

---

## 2. Adjacent projects and their traction

Snapshot 2026-12-22. "Kind" is what the user is actually choosing.

| Project | Kind | Traction | License | Why users pick it |
|---|---|---|---|---|
| **omarchy/omarchy** | Hyprland distro + Quickshell shell + plugin shop | 48.9k stars; 1.48M ISO downloads in year 1 (secondhand: grokipedia citing project site); 100k downloads in one week Aug 2026 (https://omarchy.org/news/2026/08/100000-downloads-in-a-week); 100-plugin competition | MIT-ish (per repo) | Opinionated, complete, DHH-blessed; one install, looks good, plugins for the rest |
| **end-4/dots-hyprland** | dotfiles + shell (Quickshell/AGS) | 16.9k stars, 1.4k forks, +263 stars/30d, GPL-3.0 | GPL-3.0 | "Usability-first" complete rice; dashboard is a bonus; one `git clone` |
| **noctalia-dev/noctalia** | native Wayland shell (v5: C++/OpenGL ES; v4: Quickshell) | 12.7k stars; v5 is a ground-up rewrite, "fresh install, not an automatic upgrade" (https://docs.noctalia.dev/noctalia/v5.2.0/getting-started/faq) | MIT | Polished, low RAM, one-stop bar+launcher+notifications+lock+dashboard |
| **DankMaterialShell (DMS)** | Quickshell+Go shell, big plugin ecosystem | 4.3k stars at v1.4 → 7k+ stars, 200+ contributors, 230+ plugins at v1.5 (https://duxlabs.dev/blog/v1-5-release) | — (check) | Material You look, multi-distro packaging (Arch/Fedora/Debian/Ubuntu/openSUSE/Gentoo), plugins |
| **caelestia-dots** | shell + dotfiles | 4.8k stars (caelestia-dots/caelestia), 393 forks | — | "Fluid, morphing" animations; bar, launcher, dashboard |
| **MagicMirror²** | modular ambient display (Electron, browser) | 24.3k stars, 4.6k forks, since 2014 | MIT | The reference implementation of "modular info board"; huge MMM-* module ecosystem; runs on a Pi behind a mirror |
| **glanceapp/glance** | self-hosted web dashboard | ~38.3k stars | AGPL-3.0 | Feeds in one place; server-side; open from any device |
| **gethomepage/homepage** | self-hosted web dashboard | ~33.7k stars | GPL-3.0 | Service links + widgets, YAML, homelab standard |
| **homarr** | self-hosted web dashboard | ~11.7k stars | — | Drag-and-drop, OIDC, no YAML |
| **Tabliss / Bonjourr** | browser new-tab page | Bonjourr ~300k users, 4.9/23.9k; Tabliss stale since Jan 2024 | MIT-ish | A calm page instead of a search box; zero install friction |
| **nixfred/infomarchy** | Omarchy plugin: wallpaper-as-desk + fullscreen overlay | 151 stars, 26 forks, 268 commits, active (pushed 2026-12-20) | MIT | AI-agent telemetry on the desk; "the desk itself" |
| **nothingshell** | Quickshell shell for Hyprland | 28 stars | — | bar + dashboard + launcher + lock in one process |
| **samjoshuadud/waylandar** | calendar widget + dashboard, Hyprland+Sway | 92 stars | — | Google Calendar sync |
| **ivanimmanuel-dev/Hypr-Dashboard** | bash script tiling btop/glava/fastfetch/tty-clock | 6 stars, 14 commits; AUR `hypr-dashboard` 0 votes | MIT | Pretty terminal soup on workspace 1 |
| **barafael/niri-dash** | fullscreen widget dashboard overlay, niri + Plasma 6 | **1 star**, 225 commits, full mdBook manual, web demo, edit mode | MIT OR Apache-2.0 | **Nobody.** See §6. |
| **shashstormer/HyprBoard** | Hyprland config GUI editor | 23 stars, 10 commits, **archived 2026-08-23** | — | Dead. See §6 and §8. |

**Pattern [I]:** the projects with communities are *whole-desktop packages* (distro, dotfiles,
shell) that include a dashboard. The projects that are *just a dashboard* top out in the low
hundreds of stars, and most are in the single digits. Nobody has built a standalone dashboard with a
real community in this space. Either the product is a shell, or the audience is thin.

---

## 3. Five closest products, and why users actually choose them

1. **DankMaterialShell (DMS)** — chosen because it is *one* install that replaces bar + launcher +
   notifications + lock + settings + dashboard, looks like Material You, packages on 7 distros, and
   has 230 plugins. Users are not choosing a dashboard; they are choosing to stop assembling a
   desktop. **[E]** (duxlabs.dev release posts, Arch/Fedora/Ubuntu announcement threads)
2. **Noctalia** — chosen for polish and performance: v5's C++/OpenGL ES rewrite is marketed as
   ~6x less memory and no Qt (https://noctalia.dev/blog/noctalia-v5). The dashboard is one panel
   among many.
3. **end-4 dots-hyprland** — chosen as a *starting configuration* for a new Hyprland install;
   16.9k stars is a distribution fact, not a dashboard fact.
4. **Omarchy (distro) + its plugin shop** — chosen as an OS. The dashboard-shaped want is served by
   plugins inside it (infomarchy's wallpaper desk, omarchy-dashboard's system cards,
   omarchy-pulse-theme's live wallpaper).
5. **MagicMirror²** — chosen for a *dedicated* screen (mirror, hallway, kitchen). The job is
   "glanceable public information", and the ecosystem (thousands of MMM-* modules) is the moat.

Honourable mention, because it defines the default answer: **Glance/Homepage in a browser, opened by
hypridle**. That is the incumbent for this exact use case on a personal machine, and it costs zero
development. **[E]**

---

## 4. Differentiation: is "normal app on a workspace + screensaver mode" different?

### 4.1 The honest version of the objection

A Hyprland user reading the pitch says: *"DMS/Noctalia/end-4 already have a dashboard. Plasma has
desktop widgets. I can put Glance in a special workspace in four lines. Why install this?"*

That objection is correct for most users. It needs an answer that is not "mine is nicer". **[I]**

### 4.2 What is actually unowned

| Job | Who owns it today | Gap |
|---|---|---|
| Bar / panel / tray | Waybar, DMS, Noctalia, Omarchy shell | crowded, unwinnable |
| App launcher | rofi/wofi/fuzzel, DMS, Noctalia, Omarchy menu | crowded |
| Toggleable dashboard | DMS, Noctalia, Caelestia, end-4, niri-dash | crowded |
| Desktop widgets on the wallpaper | hyprwidgets, desk-widgets, Omarchy widgets, Plasma | crowded but fragmented |
| **The away screen (2–60 min idle, before lock)** | hypridle + a browser hack; Omarchy's ASCII art screensaver | **thin and buggy** |
| **The "where was I?" landing after login** | nothing standard; Hyprland does not restore windows | **unowned, but low demand** |
| **One board that is also the launcher, the day's plan, and the away screen** | nobody; each shell does one of the three | plausible, unproven |

**Screensaver/idle is the real differentiator, and it is also the hardest part.** Evidence that it is
underserved: Omarchy's own screensaver is *"ASCII art running through random text effects, one
instance per monitor"* (https://omarchy.org/manual/toggles-idle-screensaver) — decoration, zero
information. Evidence that it is hard: Omarchy's tracker is full of idle/screensaver bugs —
screensaver killed ~2s after launch by the lock command (#6234), lock-time blanking not opt-out-able
(#7507), screensaver interrupting video because the Inhibit portal "routes to a backend that cannot
work on Omarchy" (#10407), lock/screensaver state machine bugs (#15897). **[E]**

### 4.3 The inversion worth taking seriously

Instead of "home workspace + screensaver mode", build **"the away board, with an optional
on-demand fullscreen mode"**:

- runs when idle (ext-idle-notify), before/without lock
- holds exactly the information you'd want a stranger NOT to see, so it must be lock-aware and
  configurable about what it shows (next meeting title vs "Busy until 15:00")
- one keybind brings the same board up while working
- **does not** claim a numbered workspace; if it needs a workspace, use `special:home` so Super+1
  keeps meaning "browser"

This survives the "just use DMS" objection because DMS/Noctalia/end-4 do *not* own the away screen,
and it survives the "empty workspace should be empty" objection because it does not squat on one.
It also matches the author's own usage: *"may barely use the workspace during the day"* — a surface
you barely use is a surface that must earn its keep passively, i.e. as ambient, not as a dashboard
you visit. **[I]**

### 4.4 Security is a product constraint, not a footnote

A screensaver that shows today's calendar, todos and notes on an unlocked screen is an information
leak in any shared room. The correct framing is already written down in the wild:

*"The screensaver is a picture, and the lock is somewhere else … not an ext-session-lock-v1 client,
and it deliberately never asks for anything. Locking stays swaylock, run separately at its own
timeout."* — https://alpymist.org/docs/adr/0009-screensaver-and-idle

Design rules that follow: never draw over a lock surface; never inhibit DPMS forever; drop to nothing
when a lock is engaged; make every widget individually "hide when idle" toggleable; assume the screen
is visible to other people. Getting this wrong is a security bug that will be reported as one. **[I]**

### 4.5 Verdict on differentiation

- "Normal app instead of a shell" — **not** differentiation by itself. It is a packaging choice.
- "Screensaver mode" — **is** differentiation, if it is the centre of the product rather than a
  feature bolted on.
- "Editable widgets" — **not** differentiation. Every competitor has it.
- "Cross-desktop later" — a *promise* that costs credibility now and buys nothing until Hyprland
  works. niri-dash already ships niri + Plasma 6 and has 1 star. **[E]**

---

## 5. Product shape

### 5.1 Personal tool vs product

Evidence says personal tool. Concretely:
- The winning shape in this space is a distro, dotfiles, or a shell — i.e. a package that changes
  the whole desktop. A dashboard-only app has no precedent above ~150 stars. **[E]**
- The idea is cheap enough that anyone who wants it can have it in a weekend (hyprwidgets: 21
  commits, 0 stars; Hypr-Dashboard: 14 commits; niri-dash: 225 commits, 1 star). **[E]**
- Retention is the known failure (r/SideProject "first 3 died inside a month"). **[E]**

Recommendation: **start as a personal tool with a public repo and excellent README/screenshots.**
Treat stars as a byproduct. Only convert to product mode if a §11 signal fires.

### 5.2 License

- **MIT OR Apache-2.0** (dual) — matches niri-dash, maximises reuse, no friction for packaging or for
  someone vendoring a widget. Recommended. **[I]**
- GPL-3.0 only if the goal is to force downstream shells to stay open (end-4 is GPL-3.0 and has
  1.4k forks — worked there, but that project is a rice, not a library). Not recommended here.
- **Avoid Slint** unless you accept its royalty-free licence's attribution requirement; niri-dash
  ships a "Made with Slint" badge and a paragraph of licence explanation because of it. Avoid
  dependencies whose licence needs explaining in the README of a small app.
- Watch out: linking Qt/Quickshell brings LGPL/GPL questions. A GTK4 + gtk4-layer-shell stack
  (hyprwidgets' choice) or raw wlr-layer-shell keeps licensing boring. Boring is good.

### 5.3 Plugin system: premature, with one exception

- DMS has 230 plugins — at 7k stars, 200+ contributors, and a shell that already existed. A new app
  with 3 users and a plugin API is all API and no users. **[I]**
- Plugin ecosystems are a maintenance liability: Noctalia's v5 dropped Quickshell entirely and is
  *"a fresh install, not an automatic upgrade"*, orphaning v4 configs and QML plugins. **[E]**
- The exception worth building in v1: **a "command" widget.** Run a shell command on an interval,
  render its stdout (text or one line of JSON) in a card. That is a plugin system with no API
  promise, no sandbox question, and it covers 80% of "I want my thing on the board". hyprwidgets'
  "Pulse" widget (runs a command, reads one JSON line) and niri-dash's approach are precedent. **[E]**

### 5.4 Packaging

- **AUR first** (`name-git` + a release tarball PKGBUILD). Hyprland users live on Arch; the AUR is
  the distribution channel that actually converts. hyprwidgets' `curl | sh` works but is a smell.
- **Static-ish binary or a small Rust/Go/GTK build** so AUR packages don't drag in a Qt runtime.
- **Flathub: probably not, and say why.** A layer-shell app that talks to the compositor
  (hyprctl/IPC, idle-notify, inhibit) fights Flatpak sandboxing. Shipping a Flatpak that cannot
  see the compositor produces a broken app and bad reviews. Defer Flathub until the app is
  portal-only and cross-desktop. **[I]**
- Also produce a plain tarball + install script for non-Arch, and a Nix flake (the NixOS share of
  this audience is large enough to matter).
- Naming of packages matters more than the brand: keep the binary short (`sill`, `sill --toggle`).

### 5.5 Documentation

The one thing niri-dash got unambiguously right: an mdBook manual, a browser demo, a widget
reference, a security policy, and screenshots per feature — and it still has 1 star. Conclusion:
docs are necessary hygiene, not a growth strategy. Write a great README with one killer screenshot
and a 60-second quickstart; skip the manual until there are users.

### 5.6 Smallest lovable v1

Must be *lovable*, which in this niche means: looks composed on a real wallpaper, appears instantly,
never steals focus, never moves your windows, and exits cleanly.

Scope (deliberately boring):

- One binary, one TOML config, no daemon manager beyond `exec-once`.
- One window: fullscreen layer-shell surface on the `special:home` workspace **and** the same surface
  as an idle overlay. Same code path, two triggers.
- Widgets, fixed set, no plugin API:
  1. clock + date (large, the visual anchor)
  2. weather (Open-Meteo, no key)
  3. next 3 calendar events (read-only iCal URL — .ics, not OAuth)
  4. todo (a plain markdown/text file with `- [ ]` lines; edit in place, no sync)
  5. shortcuts (a grid of .desktop entries; the launchpad half)
  6. command card (stdout/JSON on an interval) — the escape hatch
- Layout: a grid, drag + resize, positions in the config file. No layout "engine".
- Trigger: `sill toggle` bound to a key; `sill idle` wired to hypridle's `on-timeout`.
- Look: one accent colour + opacity + wallpaper-derived tint if cheap. Catppuccin-ish default theme
  because that is what the audience expects to see in a screenshot.
- Idle safety: `--privacy` mode hides calendar titles/todo text when idle; exit on any input;
  never run over a lock surface; never inhibit DPMS.
- Search box: **defer.** A search field that is worse than rofi/fuzzel/Omarchy menu is a liability.
  If included, make it *launch* an existing launcher rather than reimplement one.

Explicitly out of scope for v1: todo/calendar write-back, accounts, sync, plugin API, multi-compositor,
themes editor, per-monitor layouts beyond mirroring, packaging beyond AUR + tarball, animations beyond
fades.

Target: under ~5k lines. If it grows past that before it has users, the scope is wrong.

---

## 6. Two cautionary implementations (read before writing code)

**niri-dash** — https://github.com/barafael/niri-dash
Fullscreen widget dashboard, one key to bring up over everything, drag/resize edit mode, Plasma-style
sidebar, KDL config, widgets for time/activity/media/system/devices/controls, keyboard-driven,
browser demo, mdBook manual, security policy, dual MIT/Apache. **1 star, 1 fork.**
Lessons: (a) engineering quality does not create demand; (b) an *overlay* is not a *place* — a board
you summon competes with the launcher you already have; (c) cross-compositor support from day one is
possible, so "Hyprland first" is a choice about focus, not a technical necessity; (d) Slint's licence
forced a paragraph in the README.

**HyprBoard (shashstormer)** — https://github.com/shashstormer/HyprBoard
Rust/Iced GUI config editor for Hyprland/Waybar/Hyprlock. Posted to r/unixporn and r/hyprland
(1q0ine7, 1q0int6). 23 stars, 10 commits, then: *"This project supports only hyprland 0.52 with no
plans for future support"*, **archived 2026-08-23**, README redirects users to the author's web-based
successor `arch-board`. It died of a Hyprland config-format change (0.52 `.conf` → 0.53/`.lua`).
Lessons: (a) coupling to compositor versions is fatal; (b) a screenshot-friendly tool can still fail
in nine months; (c) **the name is gone** — see §9.

---

## 7. Verdict

**Demand: NICHE. Not "yes". Not "no".**

- **Yes** for: "a nice thing on my idle screen that tells me my day" — evidenced by MagicMirror's
  24k stars, the HN always-on-dashboard thread, Omarchy shipping a (decorative) screensaver by
  default, and repeated widget asks.
- **No** for: "a dedicated home workspace with editable widgets" as a standalone product — the
  dominant workflow says workspace 1 is for work, empty workspaces are wanted empty, the concept is
  called maximalist by the target audience, shells already bundle a dashboard, and the cheapest
  workaround (Glance + hypridle) is ten lines.
- **Conditional** for the combination: it becomes a real product only if the *away screen* is the
  centre and the *workspace* is one of its triggers. That is a different, smaller, harder product.

The uncomfortable summary: this is a **beautiful personal tool with a plausible small audience**, and
the honest reason to build it is that the author wants it and it is fun. That is a legitimate reason.
It is not a market.

---

## 8. Failure modes: what kills this in six months

Ranked by probability, with the evidence behind each.

1. **Self-use decays and the repo rots.** You barely use the workspace (your own words). If the board
   is not on the idle path, you will see it twice a week. Compare r/SideProject: "the first 3 all died
   inside a month. Nice to look at, never used." **Most likely cause of death. [E]+[I]**
2. **Compositor churn.** Hyprland moves fast; HyprBoard died at 0.52→0.53; infomarchy pins
   "Hyprland-0.5x"; niri-dash warns "the IPC is only versioned with niri itself". If you build on
   hyprctl JSON + layer-shell + idle-notify, budget for breakage every few months. **[E]**
3. **The framework under you is replaced.** Noctalia v5 dropped Quickshell for hand-written C++ and
   is a "fresh install, not an automatic upgrade". Anyone building on Quickshell inherits that risk.
   GTK4 + gtk4-layer-shell has the same class of risk, lower amplitude. **[E]**
4. **Scope creep into five products.** "Editable widgets" implies a layout engine, a data layer
   (iCal, weather, todos), a settings UI, a theme system, and eventually a plugin API. DMS needed
   200+ contributors to get there. **[I]**
5. **Screensaver security incident.** Showing calendar/todo/notification content on an unlocked idle
   screen in a shared room; or a screensaver that draws over/behind a lock and leaks; or one that
   inhibits DPMS and burns a panel. One credible report of "this showed my meeting titles on the
   office TV" ends the project's reputation. **[I]**
6. **Idle plumbing eats the schedule.** The bugs are all in the boring part: inhibit portal (Omarchy
   #10407 — screensaver interrupts video), lock ordering (#6234, #15897), DPMS opt-out (#7507).
   A solo dev can lose a month here and ship nothing visible. **[E]**
7. **Rice, not utility.** unixporn upvotes are not installs. Hypr-Dashboard: a pretty script, 6 stars.
   hyprwidgets: gorgeous README, 0 stars. If success is measured in screenshots, the project is
   already successful and already dead. **[E]**
8. **"Just use DMS" and no counter-argument.** Every release note from a shell adds a dashboard
   feature. You are competing with 12.7k-star projects that ship weekly. **[E]**
9. **Nobody can install it.** AUR-only + a build from source + GTK4-layer-shell version pinning means
   the curious non-Arch user bounces. Flatpak probably cannot work (compositor IPC). Distribution is
   a real constraint, not a chore. **[I]**
10. **The name.** Already burned: see §9.

---

## 9. Naming

### 9.1 "HyprBoard" collisions (all observed 2026-12-22)

| Hit | What | Status |
|---|---|---|
| github.com/shashstormer/HyprBoard | Rust/Iced Hyprland config editor; posted to r/unixporn + r/hyprland | **Archived 2026-08-23**, 23 stars, 1 fork. README says Hyprland 0.52 only, points to `arch-board` |
| codeberg.org/miketth/hyprboard | Go project with `pkg/layoutstore/sqlite` — a *layout store* | active enough to appear in pkg.go.dev import graphs |
| github.com/abjoru/hyprboard | appears in Rust crater reports | unknown, low profile |
| github.com/FaizeenHoque/HyprboardV2 | "A better Hyprboard, Minimal RP2040" — a keyboard | unrelated but first-page for the name |
| HYPR X-Series "Hypr Board" hoverboard, SKU `HYPRBOARD-BLURED` | skateamerica.com product | a *hardware* brand using HYPR + BOARD |
| AUR | **`hyprboard` is currently free**; `hypr-dashboard` is taken (0 votes, a btop/glava script) | free on AUR |

Verdict: **drop the name.** Three independent technical projects, one archived predecessor with the
same audience, one hardware SKU, and a `Hypr` prefix that (a) signals Hyprland-only while the plan is
cross-desktop and (b) sits inside hyprwm's naming space, where `hypr*` reads as official
(hyprpaper, hypridle, hyprlock, hyprsunset are upstream). Using it invites confused bug reports to
Hyprland and looks like an endorsement you don't have. **[E] + [I]**

Not trademark advice. No clearance performed. Verify before publishing.

### 9.2 Shortlist (8), with rationale and the checks that matter

Note: **npm is useless as an availability filter** — probed 2026-12-22 and every single English word
tried (`sill`, `veranda`, `porch`, `alcove`, `perch`, `roost`, `lintel`, `oriel`, `loggia`,
`inglenook`, `belvedere`, `ambry`, `settle`) is already an npm package. Judge on: GitHub org, AUR,
crates.io (if Rust), domain, and — most important — **does a search for the name return a different
product?**

| # | Name | Why | Collision notes (probed) |
|---|---|---|---|
| 1 | **Sill** | The ledge you look out from; quiet, one syllable, ambient, not technical. Reads well as `sill toggle`. | AUR free, crates **taken**, npm taken. Likely small unrelated software elsewhere — check GitHub org. |
| 2 | **Veranda** | The half-inside/half-outside place you sit and watch from. Best metaphor for an ambient board. | AUR free, crates taken, npm taken. Several unrelated apps named Veranda (property/retail). Memorable, low confusion in a Linux search. |
| 3 | **Northlight** | A painter's studio window — flat, even, ambient light. Signifies "a surface made for looking at". | AUR free, crates free, npm taken. Compound names read as *products*, not configs. |
| 4 | **Inglenook** | The seat beside the fire. Warm, domestic, zero software associations. | AUR free, crates free, npm taken. Long; bad as a verb/binary. Good as brand with short binary. |
| 5 | **Loggia** | Open-sided gallery; short, architectural, slightly chic. | AUR free, crates free. Some hotel/venue uses; low software collision. |
| 6 | **Oriel** | A bay window that projects out toward the view. | AUR free, crates taken. Oriel is a common college/company name (Oriel College). |
| 7 | **Dooryard** | The yard at your door — literally the first surface you cross. | npm **free**, crates free, AUR free. Near-zero software collision; slightly archaic word. |
| 8 | **Lintel** | The beam over the doorway; "threshold" without the cliché. | AUR free, crates taken, npm taken. Sounds technical/hardware. |

Recommended three, in order: **Sill** (best brand: short, warm, ownable), **Northlight** (best
"product" feel, clean registries), **Veranda** (best metaphor, most explanatory). If the product
stays a personal tool, pick the word you'd enjoy typing — the binary name is what you'll live with.

Naming rules to adopt regardless:
- Product name ≠ package name ≠ binary name is fine and normal. `sill` binary, `sill-board` AUR
  package, "Sill" in the README.
- No `hypr`, no `way`, no `-dash`, no `-board` in the brand. `-board`/`-dash` puts you in a
  commodity namespace with 20 other repos.
- Check: GitHub org name + `gh repo view`, AUR RPC, crates.io, PyPI/npm if relevant, `.dev` and
  `.org` DNS, and a plain web search for "<name> linux desktop" to see what you'd be confused with.

---

## 10. Positioning statement (draft, to be falsified)

> **Sill is the quiet surface of your desktop.** The board that's there when you sit down and still
> there when you walk away: today's next few things, your shortcuts, the time, nothing else.
> One key to bring it up, one idle timeout to let it take over, gone the instant you start working.
> A single app with a single config file — not a shell, not a panel, not a browser tab.

Short form for a README subtitle: *"A home board and away screen for Wayland desktops. Not a shell."*

What the statement deliberately does **not** claim: better than your shell; cross-desktop today;
plugin ecosystem; replaces your launcher. Those claims are the ones that get the project mocked on
r/hyprland.

---

## 11. What would change my mind (cheap tests before writing real code)

Run these first; they cost days, not months.

1. **Post the concept, not the code.** A single r/hyprland post with one mockup image: "home board on
   a special workspace + takes over when idle. Would you use it, and what would have to be on it?"
   Success bar: 100+ upvotes and at least 10 comments describing *their* widget list. Failure bar:
   top comment is "just use DMS/Glance". **[decisive]**
2. **Ship a 200-line version in a week.** `special:home` + layer-shell + clock/weather/next-event
   from an .ics + 12 shortcut tiles. If it does not survive two weeks of your own daily use, that is
   the answer. hyprwidgets and Hypr-Dashboard are the scale of thing this should be at first.
3. **Measure your own idle time.** Log how often the board is actually on screen for a week. If it's
   under ~10 minutes a day, the value is decoration, and decoration does not justify a product.
4. **Ask one shell maintainer** (DMS or Omarchy plugin shop) whether they'd take it as a plugin.
   If yes, that is a far better distribution answer than a standalone app, and it changes the
   architecture (Quickshell/QML, not GTK).
5. **Check the lock story early.** Build the idle overlay and the lock interaction in week one, not
   month three. If it can't coexist cleanly with hyprlock on your machine, the product's core is
   not viable on Hyprland today.

If (1) fails and (4) succeeds, build the plugin. If both fail, keep it as a personal config and
publish the config, not an app.

---

## 12. Kill criteria (write these into the README's CONTRIBUTING or a DECISIONS file)

Stop product ambitions — keep the personal build — if any of these is true at **T+6 months**:

1. **Self-use:** the board is on screen fewer than 4 days a week on the author's own machine.
   (This is the one that actually predicts death. Everything else is cosmetic.)
2. **Adoption:** fewer than 50 GitHub stars **and** fewer than 3 strangers reporting regular use,
   **and** no shell/plugin maintainer has offered to integrate it.
3. **Maintenance tax:** more than 30% of commits are "fix after Hyprland/framework update" rather
   than product work, for two consecutive months.
4. **Scope:** the repo needs more than 3 runtime dependencies (Qt/Quickshell/Node/WebKit) to run.
   At that point it is a distribution problem, not a product.
5. **Pressure:** anyone (including the author) argues for a plugin API before there are 20 regular
   users. Ship the command widget instead and close the issue.
6. **Incident:** any report of the idle board showing private content on a screen the user thought
   was locked or in front of other people. Fix or withdraw the feature; do not argue.

And one positive criterion, so this isn't only a list of ways to quit: **if 5+ strangers post their
own layouts in the first 3 months**, the project has found a real audience and should be treated as a
product, with packaging and docs investment justified.

---

## 13. Open questions / not resolved here

- How many Hyprland users are there at all? Omarchy's 1.48M ISO downloads is secondhand and counts
  downloads, not users. Star counts are a poor proxy. **[S]**
- Whether Omarchy's shell will grow a proper dashboard/idle-context surface and foreclose the niche.
  Its screensaver is ASCII today, but the shell already owns idle timing. High risk. **[S]**
- Whether GTK4-layer-shell or Quickshell is the better bet for the next 18 months. Noctalia's
  abandonment of Quickshell is one data point against; DMS's 230 plugins is one for. **[S]**
- Whether "the away screen" is better sold as a *lock screen* feature (context on the lock itself)
  rather than a separate pre-lock surface. Apple does this (widgets on the lock screen); Linux lock
  clients are a security-sensitive place to innovate. **[S]**
- Real demand for launchpad-style app grids on Wayland. Nobody in the sampled threads asked for one;
  the audience uses keyboard launchers. Possibly cut it from v1. **[I]**

---

## 14. Sources

Primary / product:
- https://omarchy.org/manual/toggles-idle-screensaver — idle timings, ASCII screensaver, branding
- https://omarchy.org/news/2026/08/100000-downloads-in-a-week
- https://omarchy.org/ — stars, plugin competition
- https://docs.noctalia.dev/noctalia/v5.2.0/getting-started/faq — v5 rewrite, fresh install
- https://noctalia.dev/blog/noctalia-v5
- https://duxlabs.dev/blog/v1-5-release — DMS 7k stars, 200+ contributors, 230+ plugins
- https://github.com/elyesghazel/hyprwidgets — concept implemented, 0 stars
- https://github.com/barafael/niri-dash — concept implemented well, 1 star
- https://github.com/nixfred/infomarchy — "the desk itself", Omarchy plugin, 151 stars
- https://github.com/shashstormer/HyprBoard — archived 2026-08-23, name collision
- https://github.com/ivanimmanuel-dev/Hypr-Dashboard — 6 stars; AUR `hypr-dashboard`
- https://github.com/MagicMirrorOrg/MagicMirror — 24.3k stars
- https://github.com/glanceapp/glance — ~38k stars
- https://alpymist.org/docs/adr/0009-screensaver-and-idle — screensaver ≠ lock, by design

Omarchy issue evidence for idle/screensaver pain:
- https://github.com/basecamp/omarchy/issues/6234 — screensaver killed ~2s after launch
- https://github.com/omacom/omarchy/issues/7507 — no opt-out of lock-time blanking
- https://github.com/omacom/omarchy/issues/10407 — Inhibit portal broken, screensaver interrupts video
- https://github.com/omacom/omarchy/issues/15897 — lock/blank state machine

Community threads (snippets via search results; full bodies blocked at time of research):
- https://reddit.com/r/hyprland/comments/1pgexvo/it_is_possbile_to_have_a_homepage
- https://www.reddit.com/r/hyprland/comments/1xocnf4/ — hyprwidgets
- https://www.reddit.com/r/unixporn/comments/1sv7kuv/ — "inherently maximalist"
- https://reddit.com/r/hyprland/comments/1jr98ki/ — empty workspace to see the wallpaper
- https://www.reddit.com/r/hyprland/comments/1kpn4r9/ — workspace 1 = code/browser
- https://reddit.com/r/hyprland/comments/1uf5dil/ — special workspace as widget
- https://reddit.com/r/hyprland/comments/1gubtww/ — special default workspace
- https://reddit.com/r/hyprland/comments/1ua9b24/ — google calendar widget
- https://reddit.com/r/SideProject/comments/1v96dgo/ — "first 3 died inside a month"
- https://reddit.com/r/macapps/comments/1qyie4j/ — "rarely stuck to these landing pages"
- https://reddit.com/r/unixporn/comments/1q0int6/ — HyprBoard announcement
- https://news.ycombinator.com/item?id=50863119 — always-on iPad wall dashboard, 119 pts
- https://news.ycombinator.com/item?id=50873017 — "New Page" start page, 5 comments (low traction)
- https://www.reddit.com/r/hyprland/comments/1xwuqbr/ — hyprdesk, desktop layer for widgets

Traction/aggregator sources (treat as approximate):
- https://gitgenius.co/repos/end-4/dots-hyprland — 16.9k, GPL-3.0, +313/30d
- https://gstars.dev/repo/caelestia-dots/caelestia — 4.8k
- https://alternativeto.net/software/noctalia/about/ — 12.7k
- https://hostly.sh/blog/best-homelab-dashboard — Glance/Homepage/Homarr/others star counts
- https://taboverview.com/compare/tabliss — Tabliss last change Jan 2024
- https://tooltivity.com/extensions/compare/bonjourr-minimalist-new-tab-vs-humble-new-tab-vs-tabliss — Bonjourr 300k users / 24k reviews
- https://grokipedia.com/page/omarchy — 1.48M ISO downloads year one (secondhand)

Registry probes run 2026-12-22 (availability only, not trademark):
- AUR RPC v5: `hyprboard` free, `hypr-dashboard` taken (0 votes), `hyprwidgets` absent
- npm/crates: every single English word tested already published; `dooryard` free on npm+crates
- GitHub users API: rate-limited (403) for the second batch; first batch showed all common words taken
