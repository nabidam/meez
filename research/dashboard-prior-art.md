# Verified prior art: dashboard implementations

> Historical note: this research was written while the working name was `HyprBoard` / `hyprboard`.
> The project is now **Meez**, and identifiers in new code are `meez` / `org.meez.Board` (ADR-007).


Checked 2026-12-22 by cloning the repos and reading source. Complements
`landscape.md` and `product.md`, which are survey-level.

Purpose: answer two questions with code evidence, not README claims.

1. Does any project implement "a normal window that lives on a dedicated workspace"?
2. What surface type does each one actually use?

## Repro

```sh
mkdir -p /tmp/opencode/research/newconcept/repos
cd /tmp/opencode/research/newconcept/repos
git clone --depth 1 https://github.com/elyesghazel/hyprwidgets
git clone --depth 1 https://github.com/barafael/niri-dash
git clone --depth 1 https://github.com/samjoshuadud/waylandar
git clone --depth 1 https://github.com/fatjyc/omarchy-dashboard
```

## Surface types

| Project | Stack | Surface | Notes |
| --- | --- | --- | --- |
| hyprwidgets | Rust + GTK4 | `gtk4_layer_shell`, `Layer::Bottom`, `KeyboardMode::OnDemand`, `exclusive_zone 0` | Widgets sit under normal windows, above wallpaper. Shows only on empty workspaces, fades out when a window opens. MIT. 0 stars, 21 commits. |
| waylandar | Quickshell (QML) + Python backend | Widget: `WlrLayer.Bottom`. Dashboard: `WlrLayer.Overlay`, `keyboardFocus: OnDemand` | Two separate surfaces. Calendar only. 92 stars. |
| omarchy-dashboard | Quickshell (QML) + Rust collector | Quickshell layer-shell, empty-workspace triggered | Quote + system stats + AI usage. 0 stars. |
| niri-dash | Rust + Slint + smithay-client-toolkit | Fullscreen `wlr-layer-shell` on the **overlay** layer, created on show, destroyed on hide. Also supports a plain `xdg-shell` window for "standalone app" mode. | 225 commits, mdBook, security policy, edit mode, niri + Plasma 6. **1 star.** |
| infomarchy | Omarchy plugin | Wallpaper-as-desk + fullscreen overlay | 151 stars, active. AI-agent telemetry niche. |

**Every dashboard in this space is a layer-shell surface.** The bottom layer is used for
wallpaper-style widgets; the overlay layer for summoned dashboards. Nobody implements
"a normal window assigned to a workspace".

## What niri-dash proves about the overlay model

From `book/src/explanation/show-and-hide.md`:

- One daemon, one surface. The surface is created when the dashboard is shown and destroyed when
  it hides; the Slint component and its state stay alive.
- Data sources only poll while the surface exists.
- It is a **summoned overlay**, i.e. it competes with the launcher the user already has.

From `src/shell.rs`: the surface is created explicitly as a layer-shell overlay; the ordinary
`xdg-shell` window path exists only for the standalone-widget mode.

## The gap this leaves

The requested shape - "a normal native window, fullscreen on its own workspace, minimizable,
alt-tabbable, that stays open" - is **unoccupied**. That is both an opening and a warning:

- Opening: layer-shell dashboards cannot be minimized, do not appear in a task switcher, and vanish
  on workspace switch by design. A normal window has plain desktop semantics that users already
  understand, and it can host editors (notes, todo) with IME/accessibility for free.
- Warning: every existing project chose layer-shell for a reason. A normal window cannot sit under
  windows on other workspaces, cannot draw on the wallpaper, cannot be summoned over the current
  workspace without switching workspaces, and is subject to tiling rules unless explicitly floated.
  The "away screen" half of the idea is therefore *not* deliverable by a normal window alone - it
  needs a workspace switch (compositor hook) or a second surface.

This is the central architectural tension to resolve in the design doc:

| Want | Normal window | Layer-shell |
| --- | --- | --- |
| Fullscreen board on its own workspace | yes | yes, but no workspace of its own |
| Minimize / alt-tab / task switcher entry | yes | no |
| Appears over the current workspace on a keybind | no (must switch workspace) | yes |
| Wallpaper-style widgets beside windows | no | yes (bottom layer) |
| Idle/away screen without changing workspace | no | yes (overlay) |
| Editor-grade notes/todo/IME | yes | possible, weaker |
| Portable to KDE/X11 later | yes | compositor-specific |

Conclusion: the user's requirement fixes the primary surface as a **normal window**. Ambient mode
must then be built as "switch to the dashboard workspace and optionally focus it", not as an
overlay. A layer-shell overlay, if ever added, is a separate optional mode and must not be the
foundation.

**Correction, added after the Hyprland source review (see `research/hyprland-integration.md` §1):**
ambient mode *can* be an overlay without layer-shell. A normal window on a **special** workspace is
rendered above the active normal workspace, because `Monitor::getCurrentWorkspace()` returns the
active special workspace first. The normal-window requirement therefore does not cost the overlay
behaviour; it only costs a resident process, because `misc:close_special_on_empty` destroys the
special workspace with its last window.

## Licensing notes observed

- hyprwidgets: MIT (`LICENSE`).
- niri-dash: `MIT OR Apache-2.0` for its own code, but built on Slint under the Slint
  Royalty-free license, which requires the "Made with Slint" attribution badge in the README.
- waylandar: license file present; check before reuse.
- omarchy-dashboard: check before reuse.

Slint's attribution requirement is avoidable and should be avoided for a small app.
