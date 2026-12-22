# Hyprland projects and community

> **Status:** survey evidence from the first revision (2026-12-22). The ecosystem facts still hold.
> Current architecture and the workspace/idle mechanics: [06 - Architecture](06-architecture.md) and
> [08 - Decisions](08-decisions.md).

This section looks specifically at the Hyprland ecosystem: what people run, what they complain about,
and which projects are alive. It is deliberately conservative about community claims: the web search
provider returned HTTP 403 and Reddit's JSON endpoints were blocked during this research, so this is
not a census of threads. It is based on GitHub search, repository source, READMEs, issue trackers,
and the Hyprland wiki.

## 1. The Hyprland context (2026)

- Hyprland is at **0.57.x** as of December 2026, with ~41k GitHub stars and daily merges
  (<https://github.com/hyprwm/Hyprland>).
- **0.57 drops the hyprlang `.conf` format.** Lua is the configuration language going forward.
  0.55 introduced it, 0.56 supported both, 0.57 is Lua-only. This is the single most important
  packaging fact for any Hyprland tool in 2026.
- Layer rules, `hyprctl`, dispatchers, and the plugin API remain, but the config surface moved.
- Official plugins live at <https://github.com/hyprwm/hyprland-plugins> (~1.5k stars).
- The wiki is versioned: <https://wiki.hypr.land/>. Documentation URLs must be checked against the
  version selector, because paths and options change between releases.

Implication: installation instructions that say "add this line to `hyprland.conf`" are already
wrong for a growing share of users. Meez's installer must detect `hyprland.lua` and
`hyprland.conf`, write the matching snippet, or print it for manual inclusion.

## 2. What people actually run

The practical Hyprland desktop in 2026 is assembled from:

| Layer | Common choices |
| --- | --- |
| Compositor | Hyprland |
| Bar | Waybar, or a Quickshell shell's own bar |
| Launcher | rofi, walker, anyrun, fuzzel, or the shell's launcher |
| Notifications | mako, dunst, SwayNotificationCenter, or the shell's daemon |
| Lock/idle | hyprlock + hypridle, or the shell's lock |
| Wallpaper/theming | hyprpaper/swaybg + matugen/wallust/pywal |
| Dashboard | **not a standard component** |
| Calendar | often a browser tab, GNOME Calendar, khal, or nothing |

The dashboard row is the gap. Users who want one usually choose between:

1. a browser dashboard (Glance/Homepage) in a dedicated tab or kiosk window;
2. a shell's built-in dashboard (nothingshell, Caelestia, end-4, DMS);
3. a custom Quickshell/AGS/eww config;
4. nothing.

There is no `hyprdashboard` package that people install the way they install Waybar. That absence is
the opportunity.

## 3. Project-by-project notes

### nothingshell

- <https://github.com/Tsunami43/nothingshell> - MIT, ~28 stars, last push 2026-10-09.
- One process: vertical bar, hover dashboard, launcher, overview, capture panel, settings, lock,
  greetd greeter.
- Explicitly tracks Hyprland 0.57 Lua config; `hypr/nothingshell.lua` and `install.sh` detect the
  format.
- Dashboard: fixed 720 px, three tabs, media + clock + calendar / performance / notifications.
- Why it matters: it is the cleanest small Quickshell codebase to learn layer-shell mechanics from,
  and its install script is a good model. It is not a widget board.

### Caelestia

- <https://github.com/caelestia-dots/shell> - GPL-3.0, ~13.8k stars.
- Quickshell shell with a strong visual identity, launcher, dashboard, notifications, lock.
- Why it matters: proves the demand for a polished, animated Hyprland shell. Its dashboard is fixed
  and GPL-3.0, so it is reference material, not a base.

### Noctalia

- <https://github.com/noctalia-dev/noctalia> - MIT, ~12.8k stars, v5.8.0.
- Native C++/OpenGL ES shell; v5 is a separate package from the Quickshell-based v4 line and does not
  migrate v4 settings.
- Desktop widgets: one tightly sized Bottom-layer surface per widget, per-output `cx/cy`, rotation,
  scale, grid snap, and a full edit mode (drag, resize, lasso, multi-select). Luau plugin system with
  official/community sources.
- Why it matters: the closest shipped product to the requested widget model, and proof that Wayland
  users accept an explicit "edit widgets" mode. It is still desktop widgets, not a full-screen
  dashboard with search, shortcuts, todo, and notes.

### end-4 / dots-hyprland

- <https://github.com/end-4/dots-hyprland> - ~16.9k stars.
- The most popular Hyprland dotfiles; Quickshell `ii` config with a sidebar/dashboard, launcher,
  lock, and a large widget collection. The tree already contains clock, weather, calendar, **todo**,
  **notes**, and search widgets, arranged as sidebars/background widgets rather than a grid.
- Why it matters: the visuals and widget set set user expectations. Its layout is authored, not
  user-managed.

### DankMaterialShell (DMS) / Dux Shell

- <https://github.com/duxlabs-dev/dux-shell> - MIT, ~9.4k stars, v2.2.1.
- Quickshell QML + Go daemon, cross-compositor (Hyprland, niri, sway, MangoWC, labwc, MiracleWM).
- Plugin registry with a lockfile pinning exact git commits; `dms plugins` CLI.
- Why it matters: the Go/QML split is a good pattern for system services, and it shows the dashboard
  is now table stakes for a shell. Its dashboard is fixed.

### Omarchy

- <https://github.com/basecamp/omarchy> - MIT, ~48.8k stars, v4.6.1.
- Hyprland distribution whose entire desktop is one long-lived Quickshell process (`omarchy-shell`):
  bar, panels, overlays, menu, lock, Polkit dialog, and services are plugins.
- Plugin model: `manifest.json` with `schemaVersion`, `kinds`, `entryPoints`; user plugins in
  `~/.config/omarchy/plugins/<id>/`; enable state in `shell.json`; CLI validation; capability-scoped
  QML facades; marketplace at <https://plugins.omarchy.org>.
- Why it matters: the best existing answer to widget packaging, discovery, and trust. It is
  distro-coupled and its plugins target bar sections/panels, not a desktop grid.

### Nisfere

- <https://github.com/Nisfeight8/Nisfere> - MIT, ~61 stars.
- Quickshell + Python daemon; Git/Docker/SSH tools, embedded terminal, wallpaper theming.
- Why it matters: evidence that a small daemon beside Quickshell is an accepted architecture when a
  widget needs real data. Meez can stay daemon-free longer by using Quickshell services.

### Waylandar

- <https://github.com/samjoshuadud/waylandar> - MIT, ~92 stars.
- Quickshell calendar widget + dashboard, multi-account ICS/CalDAV/Google/iCloud, read-only,
  Matugen theming, notifications.
- Why it matters: the calendar problem is solved. Meez should read `.ics` (including files
  synced by vdirsyncer) and can point users at Waylandar for full account sync.

### HyprPanel -> Wayle

- HyprPanel: <https://github.com/Jas-SinghFSU/HyprPanel> - ~2.2k stars, last push 2026-04-23,
  archived. Its README says it is moving to Wayle.
- Wayle: <https://github.com/wayle-rs/wayle> - Rust + GTK4, ~1.1k stars.
- Why it matters: the most popular GTK3/Astal panel is being replaced by a Rust/GTK4 rewrite,
  explicitly because of configurability, installation, dependency, and GJS pain. That is a warning
  against building a new product on AGS/Astal in 2026.

### Fabric

- <https://github.com/Fabric-Development/fabric> - ~1.4k stars, GTK3 + Python, AGPL-3.0.
- Desktop widgets, not a dashboard.
- Why it matters: it validates free placement and a Python widget API, and it is the main alternative
  if the user wants ambient desktop widgets instead of a toggled board.

### HyprBoard (previous working name; collision)

- <https://github.com/shashstormer/HyprBoard> - archived, Rust/Iced, Hyprland/Waybar/Hyprlock config
  manager, supports Hyprland 0.52 only.
- It is not a dashboard and not maintained. But it owns the name on GitHub and in search results.
- Several unrelated tiny repos use the same name (dotfiles, experiments).
- The project is now called **Meez**; the naming decision is in
  [08 - Decisions](08-decisions.md#adr-007-the-name-is-meez).

## 4. Recurring pain points in the ecosystem

These themes show up repeatedly in READMEs, issues, and migration notes. They are design constraints
for Meez, not just observations.

1. **Installation is the hard part.** HyprPanel's maintainer names installation headaches and too
   many dependencies as reasons for the rewrite. Any Hyprland tool that needs a dozen packages will
   lose users. Quickshell + Qt is a comparatively small dependency set, and an AUR package plus a Nix
   flake covers most users.
2. **Configurability is never enough.** Users want to move things, resize things, and turn things
   off. Fixed dashboards generate requests for exactly the widget grid this project proposes.
3. **Breaking changes from dependencies.** Hyprland's config format, Quickshell's API, GTK versions,
   and Astal's services all move. Pin versions, version-gate APIs, and keep the widget contract
   narrow.
4. **Theming is expected to be automatic.** Matugen/wallust/pywal integration is table stakes. A
   dashboard that ignores the wallpaper palette looks foreign.
5. **Multi-monitor is assumed.** A dashboard that only opens on one output is a bug report waiting to
   happen.
6. **RTL and non-Latin locales are underserved.** Persian/Arabic users routinely get broken
   directionality, wrong digits, and Gregorian-only calendars. This is a genuine differentiator, not
   a nice-to-have.
7. **Resource use matters.** A shell that idles at 300 MB is criticized. A dashboard that polls while
   closed is worse.

## 5. What the community evidence supports

- There is demand for a **native, polished Hyprland shell** (star counts, active forks, new shells
  every few months).
- There is demand for **customization** (the entire dotfiles culture, HyprPanel's rewrite rationale,
  Noctalia's desktop widgets).
- There is **no demand signal for another fixed dashboard** - there are already many, and they are
  good.
- The unserved request is a **dashboard the user composes**, with the widget set of a new-tab page
  and the integration of a shell.

## 6. Caveats

- Star counts are not usage. A 28-star shell can be better engineered than a 13k-star one.
- GitHub search is biased toward English-language, recently pushed repositories.
- Reddit/forum evidence could not be collected systematically in this pass. If the decision is close,
  a follow-up pass should search `r/hyprland`, `r/unixporn`, and the Hyprland Discord/Matrix for
  "dashboard", "widgets", and "start page" requests.
- Some projects have moved off GitHub or been deleted; dead links are reported as dead, not guessed.
