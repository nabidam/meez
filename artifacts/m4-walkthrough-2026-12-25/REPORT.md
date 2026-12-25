# M4 release walkthrough — 2026-12-25

Tarball: `/mnt/data/projects/hyprboard/build/meez-0.1.0.tar.gz`
Final (F8) sha256 `47e46126177953b40b5f5b58e658a966c03bfd3c29fa454d5206604d382fa891`
md5 `42d49911cf17d20df2fe6c265a8fc656`
Steps 1–12 were walked on the post-packaging rebuild
sha256 `4a3fa4429d4763e6740d944c586863dab5b30c28ce1dcbf612aaddf18a200106`;
step 5 was then re-walked on F7 and F8.
Compositor: Hyprland 0.57.2, DP-1 2560x1440, HDMI-A-1 1280x1024 (board on `home`)
Evidence: this directory, `live/`, `f7/` and `f8/`.

## Verdict

| Step | Result |
| --- | --- |
| 1 KJ1 install/doctor | PASS on rebuilt tarball |
| 2 KJ2 weather | PASS |
| 3 KJ3 offline honesty | PASS (offline line appears after the first failed attempt; see note) |
| 4 KJ4 command | PASS |
| 5 hidden board | **PASS on F8** — hidden launch writes no tick, starts no child and fetches no weather; reveal runs within 3 s then on the 30 s interval (`f8/RESULTS.md`) |
| 6 KJ5 layout/relaunch | PASS |
| 7 KJ6 Persian | PASS after one fix (event-count digit) |
| 8 KJ7 Orca/a11y | PASS after one fix (weather summary was not in the tree) |
| 9 R9 calendar 3 years | PASS |
| 10 doctor truth | PASS |
| 11 packaging checks | PASS |
| 12 real config | PASS (one harness caveat: real dogfood log was written by temp runs) |

## Release-artifact finding (fixed)

The dropped `build/meez-0.1.0.tar.gz` was built at 23:50, immediately after commit
`5ba1a12` (packaging) and **before** `ffbe5e6` (U7 accessibility), `73683e4` (F4
calendar expansion), `8b6384e` (U8) and `9433b73` (F5). Live behaviour matched the
older tree: settings form never took focus, all 42 day cells were Tab stops, arrows
did not rove, and far months still needed expansion code. Old archive kept as
`live/meez-0.1.0-stale-2350.tar.gz` (md5 `25766a80582b19dbb53ffc86fa1ab629`).

Fix: rebuilt `build-rel` from HEAD, `cmake --build build-rel --target package`,
copied the new archive to `build/meez-0.1.0.tar.gz`. All steps below were re-walked
on the rebuilt archive. `tst_kernel` 36 passed, `tst_a11y` 6 passed on it.

## Step detail

1. **PASS.** `meez 0.1.0`, exit 0 (`live/01b-version.txt`); doctor header, nine ids
   in fixed order, `6 ok, 1 warn, 0 fail, 2 skip` with no board
   (`live/10-doctor-restored.txt`); share set has desktop, metainfo, icon and
   MIT + Apache-2.0 + Vazirmatn-OFL-1.1 (`live/01-share-listing.txt`).

2. **PASS.** «Tehran» 35.70/51.42 fetched live: temperature, condition, `Fetched`,
   `Just now`, `Weather data by Open-Meteo` (`live/02-weather-card.png`). A card
   with no location shows the settings sentence and issues no request
   (`live/02-weather-nolocation.png`, one cache file only).

3. **PASS, with timing note.** Blocking `api.open-meteo.com` via `/etc/hosts` and
   pressing refresh keeps the cached value and fetch time and adds
   `Offline — showing the last reading.` (`live/03-offline-final.png`). A relaunch
   at age 9 min shows the cached reading + age but no offline line
   (`live/03-offline-relaunch.png`): the service reuses a sub-TTL cache without a
   request, so the line appears only when the 10-minute TTL attempt fails
   (`live/03-offline-after-refresh.png`, age 10 min). Restoring `/etc/hosts` and
   Retry gives 5.2 °C, `Just now`, line gone (`live/03-recovered.png`).
   Cache snapshot: `live/03-cache.json`.

4. **PASS.** `printf "build ok"` rendered `build ok`
   (`live/04-cmd-quoted.png`); failing command shows `با کد 3 خارج شد` / `exited
   with code 3`, not a traceback (`live/04-cmd-all.png`, `live/03-recovered.png`);
   JSON output renders `۱۲` unchanged (`live/07b-picker.png` bottom-left card).
   CommandService did not change between the packaged tree and HEAD.

5. **FAIL.** Hyprland has no minimise action; the user-visible hide is switching to
   another workspace. With the board left on `home` and the compositor on workspace
   `3`, the 30 s command kept running: log 281 → 285 lines in 100 s
   (`live/05-cmd-log-tail.txt`, `live/05-hidden-dp1.png`), weather timer likewise
   still active. `hyprctl clients` keeps `mapped=true`/`hidden=false`, so
   `Main.qml servicesActive = visible && visibility !== Minimized` stays true.
   `meez hide` is not a command (`live/05-hide.txt`, exit 2). Moving the window to
   `special:minimized` also left it mapped and running. The offscreen KJ4 test
   (`window.hide()` → `setActive(false)`) still passes; the live workspace case is
   not covered. Fix unit open (see below).

6. **PASS.** Moved Weather col 1 → 0, quit, relaunch: geometry persisted
   (`col=0 row=2 3x3` before and after, `live/06b-edited.png`,
   `live/06b-relaunch.png`); a second relaunch 3 minutes later reused the cache —
   file mtime and `fetchedAtIso` unchanged, age 3 min — and the command ran once
   (log 326 → 327, `live/06c-relaunch.png`).

7. **PASS.** Condition `صاف`, `۵.۲°`, `دریافت شد ۱۶:۵۷`, `همین حالا`,
   `داده‌های هوا از Open-Meteo` (`live/03-recovered.png`); picker lists «آب‌وهوا»,
   «فرمان» and the other widgets in Persian (`live/07b-picker.png`); command stdout
   is the same UTF-8 bytes (`db b1 db b2` = `۱۲`) and renders as `۱۲`
   (`live/07b-picker.png`); event count in the accessible day name is now
   `۱ رویداد`, not `1 رویداد` (`live/09-event-day.png`).

8. **PASS after fix.** Orca reads
   `Tehran, ۵.۹°, صاف, ۱ دقیقه پیش panel` when the weather card is reached
   (`live/08c-orca-weather.png`, `live/orca-c.log`). Tab order:
   weather, weather, command ×3, calendar prev/today/next, one grid stop, wrap
   (`live/08c-tab-order.txt`). Arrows rove visually: Right → `پنجشنبه, ۳ دی`,
   Left → `جمعه, ۴ دی, امروز`, Down → `جمعه, ۱۱ دی`, Up back
   (`live/08c-cal-roving.png`). Settings Tab ×10 wraps over
   label/lat/long/Cancel/Save and never reaches a card
   (`live/08c-settings-tab.txt`, panel shape in `live/08b-widget-settings.png`).

9. **PASS.** 36 × `ماه بعد`: `دی ۱۴۰۸` shows `این ماه رویدادی ندارد.`
   (`live/09-three-years.png`); one month back `آذر ۱۴۰۸` has the dot and footer
   `Release review 2029` on `شنبه, ۲۵ آذر, ۱ رویداد`, no range message
   (`live/09-event-day.png`); `نمایش امروز` returns to `دی ۱۴۰۵`, `۴ دی`
   (`live/09-back-today.png`).

10. **PASS.** Invalid JSON → `fail config … fix the JSON or remove the file.`,
    exit 1, file hash unchanged (`live/10-doctor-badconfig.txt`). Restored →
    exit 0, `ok config`, `ok fonts`, and with the board stopped both
    `skip placement` and `skip window-mode`
    (`live/10-doctor-restored.txt`).

11. **PASS.** `appstreamcli validate` exit 0, `Validation was successful:
    pedantic: 1` (`live/11-appstream.txt`); `makepkg --printsrcinfo` exit 0
    (`live/11-srcinfo.txt`).

12. **PASS (caveat).** Real config backed up first to `real-backup/`
    (`config.json`, `usage.jsonl`, `todo.md`). Doctor on the real config: exit 0,
    `7 ok, 2 warn, 0 fail`; `ok placement Board is on HDMI-A-1 at workspace home.`,
    `ok fonts`, config hash unchanged (`live/12-doctor-real3.txt`,
    `live/12-real-board3.png`). Caveat: the first temp `env.sh` did not set
    `XDG_STATE_HOME`, so temp boards wrote launch/focus lines into the real
    `~/.local/state/meez/usage.jsonl` (39 lines dated 2026-12-25 at the end); they
    were not removed. `env.sh` now exports `XDG_STATE_HOME="$T/state"`. The
    temporary prefix was removed (`temp removed: …/live/tmp-m4walk`).

## Fix units at HEAD

1. **Done** — rebuild the release tarball after U7/F4/U8/F5 (hashes above);
   keep the stale archive only as evidence.
2. **Done** — `qml/widgets/WeatherCard.qml`: `Accessible.name` now carries the
   reading summary (`label, temperature, condition, age`) instead of only the
   location, so KJ7's "reads the weather summary" is true.
3. **Done** — `qml/widgets/CalendarCard.qml`: localize the `%n` event count with
   `locale.digits` in the day-cell accessible name (Persian digits everywhere).
4. **Done (F7 + F8, re-walked)** — `servicesActive` now also requires
   `platform.boardExposed`, driven by Hyprland workspace/event state. F7 froze
   command ticks, left no child and did not touch weather for 100 s off-screen,
   and resumed correctly on return. F8 removed the last startup leak: a launch
   while `home` was hidden created no tick file, started no child and wrote no
   weather cache for 91 s; revealing `home` produced the first tick in 3 s, then
   one per 30 s, with exactly one weather fetch (`f8/RESULTS.md`). The earlier
   F7 caveat about the literal `sh -c '…'` recipe is a quoting/documentation
   issue, not gating; the supported form is used in the F8 re-walk.
5. **Done (harness)** — isolate `XDG_STATE_HOME` in `live/env.sh`; the real
   dogfood log already contains additive walkthrough entries from today.
