# Doctor fixtures

The doctor check model never calls `hyprctl` in `ctest`; these files are the values
a probe returns. They are shapes of Hyprland's documented IPC JSON, not a recorded
session: no Hyprland compositor was available in the build session on 2026-12-24
(`hyprctl version` printed `HYPRLAND_INSTANCE_SIGNATURE not set!`), so the fields
come from the `monitors`/`clients` objects documented in the Hyprland IPC page and
from the local source notes in `research/hyprland-integration.md`. On a session
with a compositor these are re-captured with `hyprctl monitors -j` and
`hyprctl clients -j` and scrubbed before commit.

Scrubbing rule: names, make/model, serial, address and pid are generic constants.
Nothing identifies the author's machine or a real window.

| File | Case |
| --- | --- |
| `monitors-one.json` | One monitor, 34 px reserved at the top for a bar |
| `monitors-two.json` | Two monitors, the second focused, one bar |
| `monitors-no-reserved.json` | One monitor, `reserved` all zero |
| `clients-board-maximized.json` | The board window on monitor 0, workspace `home`, `fullscreen: 1` |
| `clients-board-fullscreen.json` | The board window, `fullscreen: 2` |
| `clients-no-board.json` | A terminal, no `meez` window (board stopped) |
| `clients-two-monitors.json` | The board on monitor 1 plus one app on monitor 0 |
| `no-hyprland.txt` | The stderr `hyprctl` prints without a session |

`fullscreen` follows Hyprland's client integer: 0 none, 1 maximized, 2 fullscreen,
3 maximized fullscreen. `reserved` is the monitor's four-sided bar exclusive area;
the check only sums it, so the side order does not affect the result.
