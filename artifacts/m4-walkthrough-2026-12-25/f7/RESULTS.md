# Step 5 re-walk on F7 tarball — 2026-12-25

Tarball: `build/meez-0.1.0.tar.gz`
sha256 `990601ed133674796417bec745893157f86d0df7ff4e697ef293d01ad894b7be`
md5 `b1e5b11918313e6b01184daf6f71cf54`

Temp root: `mktemp -d /tmp/m4f7.XXXX` (`/tmp/m4f7.siuj`), isolated
`XDG_CONFIG_HOME`, `XDG_DATA_HOME`, `XDG_CACHE_HOME`, `XDG_STATE_HOME`.
Board window `[2560,42] 1280x982` on `home` / HDMI-A-1, DP-1 2560x1440.

## Verdict

| # | Check | Result |
| --- | --- | --- |
| 1 | Command ticks on `home`, interval 30 | **PASS for cadence; the literal recipe string FAILS** (quoting, see below) |
| 2 | 100 s off-screen: ticks frozen, no child, weather unchanged | **PASS** (board on workspace `3`, not displayed) |
| 3 | Return: command resumes; weather refetches after TTL | **PASS** |
| 4 | Relaunch: runs once, no double-run | **PASS** |
| 5 | Bonus: launch while hidden, nothing until `home` shown | **FAIL (one startup run)** — then gated |

## 1. Command

Literal recipe entered as the card command:

```
sh -c 'echo tick >> /tmp/m4tick; printf "build ok"'
```

Card shows `Exited with code 2`, `/tmp/m4tick` stays empty after 62 s
(`02-home.png`, `03-runA-config.json`, `03-runA-launch.log`). Cause: the card
splits with `QProcess::splitCommand` and adds no shell (PLAN §U2). Qt does not
treat single quotes as grouping; the split is
`[sh] [-c] ['echo] [tick] [>>] [/tmp/m4tick;] [printf] [build ok']`, so `sh -c`
receives `'echo` and exits 2. Verified with a Qt6 test program using the same
call.

Equivalent command in the card's supported quoting:

```
sh -c "echo tick >> /tmp/m4tick; printf 'build ok'"
```

split is `[sh] [-c] [echo tick >> /tmp/m4tick; printf 'build ok']`. On `home`:
1 tick by 8 s, 2 by 40 s (≈2 per 60 s), card renders `build ok`, `Succeeded`
(`04-runB-config.json`, `05-home-before-away.png`, `08-home-resumed.png`).

This is a recipe/documentation mismatch, not an F7 gating regression: the card
never claimed single-quote support. It is still a usability trap for copied
shell commands and needs a decision (document double quotes, or accept single
quotes in the splitter).

## 2. Off-screen 100 s — PASS

Board moved to workspace `3`; DP-1 then switched to `dpaway`, HDMI-A-1 stayed on
an empty `home`, so workspace `3` is not shown on any monitor. Board client:
`meez ws=3 mapped=True` (`11-ws3-hdmi-empty.png`, `11-ws3-dp1.png`).

- ticks: 3 before → 3 after 100 s (`11-ws3-ticks-start.txt`)
- children of the board PID: none
- weather cache mtime: `1798214743` before and after; `fetchedAtIso` unchanged
- only process: board itself (`887160`)

A previous 115 s pass on a hidden special workspace gave the same result
(11 → 11, cache mtime unchanged).

## 3. Return — PASS

- Command: 3 ticks at return, 4 after 35 s — resumed on the next 30 s interval.
- Weather: in the earlier hidden window the cached reading's TTL crossed at
  19:35:11 while the board was hidden (`fetchedAtIso` stayed `19:25:11`, file
  mtime unchanged). On returning to `home` at 19:35:43 it refetched:
  `08-cache-before-return.json` → `08-cache-after-return.json`
  (`fetchedAtIso` `19:25:11` → `19:35:43`, temperature 4.3 → 2.4).
- A return with a still-fresh cache (19:41) did not refetch, as expected.

## 4. Relaunch — PASS

12 ticks before kill. Killed, `/tmp/m4tick` cleared, relaunched on `home`:
1 tick at 10 s, 2 at 35 s, no double run (`09-relaunch.log`).

## 5. Bonus — FAIL (strict)

HDMI-A-1 on workspace `8`, DP-1 on `3`, then launched. The Hyprland rule put the
board on `home silent`; it was not displayed (`10-bonus-launch.log`).
`/tmp/m4tick` already had 1 tick 8 s after launch and still 1 at 38 s. Only the
startup run leaked: `Platform::evaluateExposure` returns exposed while no board
client exists yet (documented startup race), so services start once before the
`openwindow` event can gate them. After focusing `home`, no immediate rerun; the
next tick came on the interval (1 at 6 s, 2 at 36 s).

Strictly "nothing runs until home shown" is false by one run. If one startup run
is acceptable, this is a pass with that caveat; otherwise F7 does not cover the
launch-while-hidden case.

## Files

`env-f7.sh`, `04-runB-config.json`, `03-runA-config.json`,
`06-away-*`, `07-away-*`, `08-cache-*`, `09-relaunch.log`,
`10-bonus-*`, `11-ws3-*`, screenshots `02`, `05`, `08`, `10`, `11`.
