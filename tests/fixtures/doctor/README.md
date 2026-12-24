# Doctor fixtures

The doctor check model never calls `hyprctl` in `ctest`; these files are the values
a probe returns. They are scrubbed captures from the live Hyprland session on
2026-12-24, taken with `hyprctl -j monitors` and `hyprctl -j clients` (both exit 0,
two monitors, nine clients), with the case edits named in the table below. No
field shape is invented: every key comes from that capture, including the ones the
parser ignores (`visible`, `acceptsInput`, `fullscreenHandler`, `stableId`,
`physicalWidth/Height`, `mirrorOf`, `directScanout*`, `colorManagementPreset`,
`sdr*`, `hardwareDetails`).

Scrubbing rule: monitor `name` is `MONITOR-n`, and `description`, `make`, `model`
and `serial` are generic constants. Client `address` is `0x…01`/`0x…02`, `title`
and `initialTitle` are an app name only, `pid` is a small constant and `stableId`
is a sequential handle. No real window title, panel model or machine string is
left. Workspace ids/names and window `class` are the compositor's own and identify
nobody, so they are kept where the case does not need them changed.

| File | Case edits on the capture |
| --- | --- |
| `monitors-one.json` | The 2560x1440 panel alone, renumbered `id: 0` and `focused: true`; `reserved` stays the captured `[0, 42, 0, 0]` |
| `monitors-two.json` | The capture as is: 1280x1024 at x=2560 (focused) plus 2560x1440 at 0,0, both with a 42 px reserved bar |
| `monitors-no-reserved.json` | The 2560x1440 panel alone with `reserved` set to all zero |
| `clients-board-maximized.json` | A captured maximized client turned into the board: `class`/`initialClass` `meez`, scrubbed address/title/pid, `monitor: 0`, `fullscreen: 1` |
| `clients-board-fullscreen.json` | The same board, `fullscreen: 2`, geometry covering the output (`at [0, 0]`, `size [2560, 1440]`) |
| `clients-no-board.json` | A captured Konsole client, scrubbed, moved to `monitor: 0`; no `meez` window (board stopped) |
| `clients-two-monitors.json` | The captured Telegram client on monitor 0 plus the board on monitor 1, `fullscreen: 1` |
| `no-hyprland.txt` | The stderr of `hyprctl -j monitors` with `HYPRLAND_INSTANCE_SIGNATURE` unset, byte for byte |

`fullscreen` follows Hyprland's client integer: 0 none, 1 maximized, 2 fullscreen,
3 maximized fullscreen. `reserved` is the monitor's four-sided bar exclusive area,
captured as 42 px at the top; the check only sums it, so the side order does not
affect the result.

`no-hyprland.txt` is the no-session answer. The other experiment, running with
`HYPRLAND_INSTANCE_SIGNATURE=does-not-exist` while a compositor is up, prints
`Couldn't connect to /run/user/<uid>/hypr/does-not-exist/.socket.sock. (4)` instead;
it is not used because the file models a machine with no session, and the check
never reads stderr.
