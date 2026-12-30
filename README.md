# Meez

A home board for Wayland desktops. One workspace holds a board of user-placed widgets — clock,
weather, calendar, agenda, todo, notes, app shortcuts and single-app launchers — as an ordinary
window you can return to.
Launch from it and the board stays put while the app opens elsewhere, or comes forward if that app
is already running.

It is a **normal application**, not a shell: it can be minimized, it appears in the task switcher,
it accepts IME input, and it does not replace your bar, launcher, notifications, Polkit agent or lock
screen.

> **Status:** research, design, two external reviews and Spike A complete. M1 is implemented and
> passed its live checks on Hyprland 0.57.2: config, 12×8 grid, clock/date, `.desktop` shortcuts,
> Markdown todo, `setup --print` and the launch-elsewhere flow. M2 edit mode is verified live end to
> end: `F2`/`Esc`, move/resize with rejection, add/remove, both breakpoints, schema-generated settings
> forms and restart persistence. M3 is done: one Markdown note per Notes card, a read-only `.ics`
> calendar with a Gregorian/Jalali month card and a 1–14 day agenda, and a complete Persian UI with
> Persian digits, Jalali dates and RTL. M4 is implemented and its release preflight is green on 19
> `ctest` binaries and the offscreen kernel journey KJ1–KJ7: doctor, weather with an offline cache,
> the hardened command card, on-demand calendar expansion, packaging and the accessibility pass. The
> live §8 walkthrough and its Orca pass passed all twelve steps on 2026-12-25 on the release
> tarball; the version stays `0.1.0` until U9's dogfood verdict on 2027-01-05. M3's kernel journey
> slots (now named `m2…`/`m3…`) are still green, and its live
> Hyprland walkthrough passed all fourteen PLAN §8 steps on 2026-12-24, including the Persian card
> drag and an event-day selection — see the [M3 notes](docs/14-m3-notes.md).
> The 14-day dogfood gate runs as a soft gate (ADR-011).
> The v1.1 widget platform was reviewed on 2026-12-23: Tier 2 QML widgets first, local install only,
> concrete permissions, no sandbox claim; Tier 1 and the index are v1.2 (ADR-013). Read the
> [executive summary](docs/00-executive-summary.md), then the
> [decisions](docs/08-decisions.md) and the [architecture](docs/06-architecture.md).

## Why

Existing Hyprland dashboards are layer-shell surfaces: bottom-layer desktop widgets, or an overlay
summoned over your work. That means no minimize, no task-switcher entry, and a weaker story for
editing notes or typing in Persian. Existing web dashboards (Glance, Homepage, Homarr) have the
widget model but no desktop integration. Shells (DMS, Noctalia, Omarchy) bundle a fixed dashboard
inside a much larger desktop.

This project's bet is narrow: **a normal window that owns a workspace**, and a launcher that does not
replace it. An ambient/away mode on a special workspace is designed but **deferred** until the board
is used daily and its safety checks pass.

## Scope

In v1:

- A board on a persistent named workspace, launched at login or by keybind. Maximized by default so
  the bar stays visible; `"window": { "mode": "fullscreen" }` covers it instead.
- Grid of user-placed widgets with drag, resize, snap, collision rejection and per-column-count
  layouts. `F2` opens edit mode; the layout is written back to `config.json`.
- Shortcuts that open apps on another workspace, leaving the board in place, focused only after the
  app maps.
- A single-app launcher tile: one installed app or one command, a custom icon and label, a chosen
  workspace, an optional terminal, working directory and confirmation.
- One configured monitor. Ambiguous setups fail visibly instead of guessing.
- Notes and calendar as local files: one Markdown note per Notes card, a read-only `.ics` calendar
  with a month card and an agenda for the next 1–14 days.
- Persian, RTL and Jalali as first-class.
- Local-first data: Markdown todo/notes, read-only `.ics`, no account.

Deferred:

- Ambient/away mode and idle handling. Post-v1, gated by ADR-008.
- Multi-monitor boards, Flatpak, cross-desktop parity.
- Third-party widgets: Tier 2 QML packages in v1.1 after v1.0 ships and the dogfood gate passes;
  Tier 1 declarative widgets and a static index in v1.2 (ADR-013). Local install, no sandbox claim.

Out:

- Bar, tray, notification daemon, Polkit, lock screen.
- Plugin API in v1.0. The command widget is the v1.0 escape hatch, with execution limits.
- CalDAV write, accounts, sync, mobile.
- Search box: it loses to rofi/fuzzel.

## Build and run

Requires Qt 6.8+ development packages, **KF6CalendarCore 6.8+** (the KDE Frameworks 6 calendar core
that parses `.ics`; the calendar service does not build without it), the Qt Linguist tools
(`lupdate`/`lrelease`, build-time for the Persian catalogue), CMake 3.21+ and a C++20 compiler.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure

./build/meez setup --print   # paste the block into the Hyprland config
./build/meez doctor          # read-only setup report; exit 0 clean, 1 failed, 2 bad invocation
./build/meez                 # start or show the board
```

Install into a prefix, or build the release tarball:

```sh
cmake --install build --prefix ~/.local
cmake --build build --target package   # build/meez-0.1.0.tar.gz
```

Both produce the same `bin/meez` and `share/` set: the desktop entry, AppStream metainfo, hicolor
icon, the MIT/Apache texts and the Vazirmatn OFL text. The tarball keeps CPack's toplevel directory,
so it extracts to `meez-0.1.0/` and the binary is `meez-0.1.0/bin/meez`, not `bin/meez` at the
archive root; check the listing with `tar -tzf build/meez-0.1.0.tar.gz`. The AUR release template in
`packaging/aur/PKGBUILD` copies from `"$srcdir/$pkgname-$pkgver/bin"` and `share` for the same
reason; it is a template, not a published package, and its source comment notes that the repository
URL arrives when the project is public. No Flatpak or Nix channel is built.

The printed rule follows `~/.config/meez/config.json` (`window.mode`). Change the mode, then re-print
and re-paste: the rule and the app have to agree.

Weather data comes from [Open-Meteo](https://open-meteo.com/) under the
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) licence; the weather card names the
source in its footer.

Current state and known gaps: [M1 notes](docs/10-m1-notes.md),
[M2 notes](docs/11-m2-notes.md) and [M4 notes](docs/14-m4-notes.md). M3's built scope is in
[06 §4](docs/06-architecture.md#4-repository-layout); its verification (M2/M3 kernel slots) is
recorded in the 2026-12-23 amendment in [08 - Decisions](docs/08-decisions.md). M4's offscreen
KJ1–KJ7 and release preflight are green on 19 `ctest` binaries, and the live §8 walkthrough and the
Orca pass passed on 2026-12-25 on the tarball built from the release commit; U9's verdict is due
2027-01-05.

## Command card

The command card runs one line on an interval. It splits the line exactly like
`QProcess::splitCommand`: **double quotes group words, single quotes do not**, and Meez adds no
shell. Write shell syntax with double quotes — `sh -c "echo tick >> /tmp/tick"`; the
`sh -c '…'` form reaches `sh` with the quote characters and exits 2.

## Documents

| Document | Contents |
| --- | --- |
| [00 - Executive summary](docs/00-executive-summary.md) | Decision, findings, sequence |
| [01 - Native landscape](docs/01-native-landscape.md) | Quickshell, AGS, eww, Waybar, shells (survey) |
| [02 - Web dashboards and new tabs](docs/02-web-dashboards.md) | Glance, Homarr, Homepage, Tabliss, Bonjourr |
| [03 - Hyprland projects and community](docs/03-hyprland-projects.md) | HyprPanel, nothingshell, Waylandar, ecosystem pain |
| [04 - Comparison](docs/04-comparison.md) | Weighted matrix for dashboard apps |
| [05 - Recommendation](docs/05-recommendation.md) | Build vs adopt, positioning, kill criteria, naming |
| [06 - Architecture and plan](docs/06-architecture.md) | Stack, repo layout, Hyprland rules, grid, roadmap |
| [07 - Sources](docs/07-sources.md) | Every URL consulted, plus fetch notes |
| [08 - Decisions](docs/08-decisions.md) | Architecture decision record; supersedes the shell plan |
| [09 - Expert review brief](docs/09-expert-review-brief.md) | Self-contained brief and fixed response format for external review |
| [10 - M1 notes](docs/10-m1-notes.md) | Spike A result, what M1 contains, build and run, known gaps |
| [11 - M2 notes](docs/11-m2-notes.md) | Edit mode, config migration, breakpoints, what is still open |
| [12 - Plugin platform brief](docs/12-plugin-platform-brief.md) | Self-contained v1.1 review brief and fixed response format (answered) |
| [13 - Plugin platform](docs/13-plugin-platform.md) | Settled v1.1/v1.2 widget contract: tiers, manifest, permissions, install, distribution, tests |
| [14 - M3 notes](docs/14-m3-notes.md) | Notes, calendar, agenda and the Persian/Jalali pass: what was built and verified |
| [14 - M4 notes](docs/14-m4-notes.md) | Doctor, weather, command, packaging and the M4 release preflight |

### Research artifacts

| File | Contents |
| --- | --- |
| [`research/native-shell-survey.md`](research/native-shell-survey.md) | Runtimes, shells, launchers, plugin models |
| [`research/widget-dashboards-survey.md`](research/widget-dashboards-survey.md) | Web dashboards and new-tab extensions |
| [`research/dashboard-prior-art.md`](research/dashboard-prior-art.md) | Source-level comparison of dashboards that exist; every one is layer-shell |
| [`research/dashboard-landscape.md`](research/dashboard-landscape.md) | 15-project landscape, five closest products, gap analysis, UX patterns, dead projects |
| [`research/hyprland-integration.md`](research/hyprland-integration.md) | Hyprland 0.57.2 source-level notes: rules, workspaces, idle, launching |
| [`research/stack-survey.md`](research/stack-survey.md) | Qt vs GTK vs Slint vs web; grid, idle, packaging, risks |
| [`research/product-and-demand.md`](research/product-and-demand.md) | Demand evidence, positioning, licensing, naming, kill criteria |
| [`research/expert-a.md`](research/expert-a.md) | External review A: GO WITH CHANGES |
| [`research/expert-b.md`](research/expert-b.md) | External review B: RECONSIDER |
| [`research/plugin-review-a.md`](research/plugin-review-a.md) | Plugin platform review A: GO WITH CHANGES |
| [`research/plugin-review-b.md`](research/plugin-review-b.md) | Plugin platform review B: GO WITH CHANGES |
| [`docs/RESEARCH.md`](docs/RESEARCH.md) | Local environment, stack matrix, launchers, weather, Jalali, RTL |

## Name

**Meez** (میز, "desk" or "table" in Persian). The binary is `meez`, the application id is
`org.meez.Board`.

The previous working name `HyprBoard` was dropped: it collided with
[`shashstormer/HyprBoard`](https://github.com/shashstormer/HyprBoard) (archived 2026-08-23), a
Codeberg Go project, an RP2040 keyboard and a hoverboard SKU, and the `Hypr` prefix implied
Hyprland-only while the plan is cross-desktop. See
[the naming decision](docs/08-decisions.md#adr-007-the-name-is-meez).

No trademark or registry clearance has been performed for *Meez*. The name is **kept by user
decision**: `getmeez.com` is an active recipe-software company and `mise` is a developer tool
pronounced "meez", so expect search noise. No exclusivity is claimed; a rename before 1.0 remains
possible. See [the naming decision](docs/08-decisions.md#adr-007-the-name-is-meez).

The interface is **English by default**. Persian is a **complete shipped translation** with RTL
layout, translated widget names, schemas and errors, Persian digits and the Jalali calendar — not a
later add-on. Jalali months are also selectable in an English UI.

## License

Code: MIT OR Apache-2.0. Documentation: CC BY 4.0. Weather data: Open-Meteo, CC BY 4.0. The
bundled Vazirmatn fonts are SIL OFL 1.1. Third-party assets keep their own licenses; see
[07 - Sources](docs/07-sources.md).
