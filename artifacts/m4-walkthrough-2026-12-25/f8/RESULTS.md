# Check 5 re-walk on F8 tarball — 2026-12-25

Tarball: `build/meez-0.1.0.tar.gz`
sha256 `47e46126177953b40b5f5b58e658a966c03bfd3c29fa454d5206604d382fa891`
md5 `42d49911cf17d20df2fe6c265a8fc656`

Temp root `/tmp/m4f8.0ffK`, isolated `XDG_CONFIG_HOME`, `XDG_DATA_HOME`,
`XDG_CACHE_HOME`, `XDG_STATE_HOME`. Board on `home` / HDMI-A-1, DP-1 active.

## Verdict: PASS (all five)

| # | Check | Result |
| --- | --- | --- |
| 1 | `home` off-screen first (workspace `8`) | PASS |
| 2 | Command card configured while `home` visible, then quit | PASS (provisioned via saved layout, see note) |
| 3 | Launch on `8`, wait 60 s hidden | PASS — no tick file, no child, no weather write |
| 4 | Show `home` | PASS — first tick in 3 s, then 30 s cadence, one weather fetch |
| 5 | Step 4 regression | PASS — `build ok`, one run per interval |

## Setup note

The fresh default board filled the 12x8 grid, so the live catalog answered
`No free space for this widget.` (`03-command-added.png`). The Command and Weather
cards were therefore provisioned in the saved layout and verified on screen while
`home` was visible: `build ok`, `Succeeded`, live weather
(`02-cards-visible.png`). The board was then quit, the weather cache removed and
`/tmp/m4tick` deleted. This does not affect the startup-gating check: the card is
an ordinary saved card in the same config the board loads.

## 3. Hidden launch — PASS

HDMI-A-1 on workspace `8`, DP-1 on `3`, `home` hidden by the window rule.
Launched `"$T/meez-0.1.0/bin/meez"`; board client `meez ws=home mapped=True`,
neither monitor showing `home` (`03-still-workspace8.png`).

- launch 20:15:24; checked at 20:16:55 (91 s)
- `/tmp/m4tick`: `No such file or directory` (never created)
- weather cache directory: 0 files (removed before launch, never written)
- children of board PID: none; no `sh -c echo tick` process
- only process: board itself (PID 971831)

This is the F8 fix: `evaluateExposure` now returns not-exposed when a successful
capture has no board client, instead of the old startup default of exposed.

## 4. Show `home` — PASS

Focus `home` at 20:17:21.

- t+3 s: 1 tick (`20:17:24`)
- t+11 s: still 1
- t+41 s: 2 (`20:18:02`)
- t+71 s: 3 (`20:18:32`)
- weather: exactly one cache file,
  `weather-tehran-35.700-51.420.json`, `fetchedAtIso` `2026-12-25T20:17:22`

## 5. Step 4 regression — PASS

`04-home-shown.png`: Command shows `build ok`, `Succeeded`, `Last run 20:18`;
weather shows `Fetched 20:17`, `Just now`, Open-Meteo. Tick counts show the
initial run plus one per 30 s interval, no double run at activation.

## Files

`02-cards-visible.png`, `03-still-workspace8.png`, `03-hidden-launch.log`,
`04-home-shown.png`, `04-show-t0.txt`, `05-final-config.json`,
`05-final-weather-cache.json`, `05-usage.jsonl`, `00-tarball-sha.txt`.
Temp prefix removed; board and screen reader stopped.
