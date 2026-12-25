# M4 — Weather, command card, doctor, packaging and the accessibility pass

Cycle: `002-m4`. Planned 2026-12-24. Milestone M4 of Meez, the last v0.1 milestone.
Baseline: M1, M2 and M3 are code-complete and live-verified (`docs/10-m1-notes.md`, `docs/11-m2-notes.md`, `docs/14-m3-notes.md`); `main`
at `efc2e98` is green on 15 ctest binaries.

ADR-011's 14-day dogfood verdict is still due 2027-01-05. At the owner's direction on 2026-12-24 the
gate stays **soft** and M4 proceeds before the verdict, by the same amendment pattern M3 used. A
failed verdict pauses scope **after** M4 and does not revert M4; U9 records it and is a hard stop.

## 1. Goal and kernel journey

**Core promise:** the board is trustworthy enough to be the daily v1.0: it shows real weather and runs
your own status command, it tells you exactly what is wrong with your setup, and it installs, reads
and navigates like a finished application.

Kernel features (3): a weather card over Open-Meteo with an honest offline cache; a command card with
the v1.0 execution limits; `meez doctor`. Packaging, calendar range and accessibility are in scope
and verified, but they are quality gates, not kernel.

**Kernel journey** (repeated as the §8 script):

- **KJ1** Install the release tarball into a clean prefix; `bin/meez doctor` prints one line per check
  and exits 0 on the live session.
- **KJ2** Launch on `name:home`; add a **Weather** card with label «Tehran» and 35.70 / 51.42. It
  shows a real temperature, condition and the time it was fetched.
- **KJ3** Take the network away and relaunch. The same reading appears with its fetch time and an
  offline line; no blank card, no crash. Restore the network; a new reading replaces it.
- **KJ4** Add a **Command** card with `printf 'build ok'` and interval 30. It shows `build ok`. Hide
  the board for a minute: no new process runs (a visible board would have run it twice).
- **KJ5** `F2`: move and resize both cards; quit and relaunch. Layout and settings survive, weather
  reuses its cache, the command runs once.
- **KJ6** فارسی: the weather condition, labels and digits are Persian; the command stdout is
  byte-identical; the age and fetch time use Persian digits.
- **KJ7** Orca reads the board; `Tab` visits each card once; the calendar day grid is one tab stop and
  arrows move it; `Tab` cannot leave the open settings form.

U1 makes KJ1–KJ2 pass in the real app. U2 adds KJ4 and KJ5's command half, U3 closes KJ3 and KJ6's
weather half, U4 completes KJ1's nine checks and the broken-config run, U6 closes KJ1's install and
KJ2/KJ6 in a packaged tree, U7 closes KJ7, U8 runs all seven steps live.

## 2. Scope

**In**

- A Weather card: one card, one configured location (label + latitude + longitude), current
  temperature and condition from Open-Meteo, a cached last-good reading, fetch age, and honest
  offline, error and "set a location" states. Persian labels, conditions and digits.
- A Command card: one user-configured command per card, text or single-line-JSON output, the
  execution limits in `docs/06-architecture.md` §7.1 (timeout, process-group kill, output cap, interval floor,
  hidden-board stop, no newline, no shell added by Meez).
- `meez doctor`: read-only setup reporting with stable check ids, one line per check, and exit codes
  0/1/2. It never writes config or compositor files and never parses Hyprland configuration; it
  compares live compositor state and local files.
- On-demand calendar expansion for a month outside the materialized window, replacing M3's "outside
  the loaded range" message.
- Packaging: complete `cmake --install` set (binary, desktop entry, AppStream metainfo, icon, licence
  texts, Vazirmatn OFL licence), a CPack `TGZ` release tarball, and an AUR release `PKGBUILD` template.
- Bundled Vazirmatn (Regular + Bold) embedded in the binary under its OFL-1.1 licence, so Persian
  renders without a system font.
- Accessibility pass: roles and names on every interactive element, roving focus for the 42 day
  cells, a Tab trap for the settings dim, an in-process accessible-tree test, and a live Orca run.
- The ADR-011 verdict recorded on 2027-01-05 and its follow-through (U9).

**Out**

- Flatpak, Nix flake, other distro packages, an install script, auto-update (ADR-006 stands).
- Weather geocoding, city search, forecast, hourly data, icons, other units, multiple locations per
  card, alerts. Metric °C only; the location is typed in settings.
- Command features beyond §7.1: a Meez-added shell, secrets, environment, graphical output,
  background runs, layout import (and its confirmation prompt, which lands with import).
- A global settings window, new tokens, light theme, multi-monitor, ambient, plugins, config v4.
- Doctor auto-fix, compositor-config parsing, other desktops.

**Backlog**

- Weather icons, forecast rows, geocoding with a cached city, Fahrenheit.
- `doctor --json`, a bar-exclusive-zone probe beyond the reserved-area warning.
- Richer command output schema, per-card environment, import confirmation; Nix flake; Flatpak.

## 3. Requirements

Every acceptance example is observable in the app, in `meez doctor`, or in a named test.

- **R1 — Weather is real and cached.** The card requests current conditions for its configured
  coordinates from Open-Meteo and renders temperature, condition and fetch time. A reading younger
  than 10 minutes is reused without a request; a successful reading is cached under
  `~/.cache/meez/weather/<cardId>-<lat>-<lon>.json` (coordinates rounded to three decimals). The
  request sends the coordinates and an identifying `meez/<version>` User-Agent and nothing else. No
  request runs while the board is hidden. `setLocation()` hydrates that card's cache synchronously
  before any request, so a relaunch shows the last reading immediately.
  *Acceptance:* `tst_weather` starts a local HTTP fixture server, points the injectable base URL at
  it, and covers a fresh fetch, reuse inside the TTL, HTTP 500, malformed JSON and a 10 s timeout;
  it asserts the query carries exactly `latitude`, `longitude`, `current` and `timezone`, and that a
  `setLocation()` on an offline cache returns the reading before the first request. The same parser
  assertions run against the real host only in `tst_weather canary`, never in `ctest`.
- **R2 — Weather is honest offline.** With a cached reading and a failed request the card shows that
  reading, its fetch time and an offline line; with no cache and no network it shows an error with a
  retry affordance; it never blocks the UI and never presents a failed fetch as a fresh reading.
  *Acceptance:* `tst_weather` pins stale-if-error, no-cache error, retry after recovery and
  malformed cache; the tarball walkthrough shows a stale reading after the network is stopped.
- **R3 — Weather location is per-card and validated.** Settings are `label` (≤40 chars), `latitude`
  (−90…90) and `longitude` (−180…180), defaults empty. An absent or invalid location shows "Set a
  location in settings" and issues no request. Config stays version 3; no new global key.
  *Acceptance:* `tst_settings` shows the three fields; `tst_weather` rejects 91 / 181 / empty and
  asserts zero requests; `tst_config`'s v1/v2/v3 round trips are unchanged.
- **R4 — Weather is localized without rewriting data.** Condition keys map to translated strings;
  temperature, fetch time and age use `Locale` digits. The cache file is never digit-converted and
  survives a locale switch byte-identically.
  *Acceptance:* `tst_weather` compares the cache hash across a locale switch; `tst_locale` covers the
  new QML strings and the Persian card shows Persian digits.
- **R5 — Command runs only what the user configured, inside the §7.1 limits.** One command string per
  card (≤1024 bytes, no newline, no NUL); Meez adds no shell, splits the string into program and
  arguments, and expands a leading `~`. `QProcess` runs it with a 5 s timeout and a process-group
  kill; the first 64 KiB of stdout are retained and a truncation marker is shown while bytes past
  the cap are read and discarded, so a flooding child can never block on a full pipe; stderr is
  captured and never rendered; the interval floor is 30 s; nothing runs while the board is hidden.
  *Acceptance:* `tst_command` covers a normal run, newline/NUL/empty rejection, `~` expansion, a
  timeout that kills a forked child, a 100 KiB flood, stderr-only failure, interval clamping and
  `setActive(false)` refusing a run.
- **R6 — Command output is data with visible failure.** Text mode renders stdout verbatim as plain
  text; JSON mode requires one object with an `output` field (string, number or boolean) and renders
  it, or shows a format error. A non-zero exit shows available stdout plus the exit code; timeout and
  truncation each show their own line. Output is never digit-converted.
  *Acceptance:* `tst_command` pins all six states and a Persian run whose stdout is byte-identical;
  `tst_kernel` shows the card states offscreen.
- **R7 — Doctor reports setup truth.** `meez doctor` prints a header (version, Qt, config path), then
  one `<status> <id> <message>` line per check with status `ok`, `warn`, `fail` or `skip`, then a
  summary. The ids are fixed: `hyprland`, `monitors`, `placement`, `window-mode`, `config`,
  `data-dirs`, `fonts`, `bar-space`, `locale`. It compares live `hyprctl clients/monitors` state for
  `placement`/`window-mode`/`bar-space` and never parses Hyprland configuration. `fonts` is a
  packaging-integrity check: the embedded Regular/Bold resources exist and the installed OFL licence
  is found beside the binary; it never opens a GUI font database.
  *Acceptance:* `tst_doctor` drives the check model with committed fixtures for one monitor, two
  monitors, no Hyprland, board absent, maximized vs fullscreen, zero reserved area, an unparseable
  config and an unwritable notes directory.
- **R8 — Doctor is read-only, bounded and scriptable.** It writes no file, not even on a first run:
  it reads the config through a non-seeding path. It spawns only `hyprctl`, with a 750 ms per-command
  timeout and a 1500 ms overall deadline, and returns 0 when no check fails, 1 when any check fails,
  2 on a bad invocation. Warnings and skips do not fail the run.
  *Acceptance:* `tst_doctor` hashes config/data trees before and after, including a missing config
  tree that must still be missing, asserts exit codes and a 2 s ceiling with a hanging runner; the
  live run in §8 shows 0 with a good config and 1 after the config is broken.
- **R9 — Calendar months outside the window expand on demand.** `monthView()` for a month beyond the
  materialized ±365/730-day window expands that month once, from the same files, and returns real
  cells; a month inside the window behaves as before. A parse failure keeps the existing error state.
  Expansion is cached, invalidated by the existing revision/watcher path, and performs one bounded
  expansion per requested month.
  *Acceptance:* `tst_calendar` generates a scratch `.ics` with one event three years out (never a
  committed date-pinned fixture), navigates to that month and back, asserts its event markers,
  asserts a second view of the same month does no re-parse, and asserts invalidation after a file
  rewrite. `perfBudget`'s measured run grows a month three years out as well as the current month,
  and the median stays under 250 ms.
- **R10 — Packaging installs a complete, runnable application.** `cmake --install` and the CPack
  `TGZ` tarball both yield `bin/meez`, `share/applications/meez.desktop`,
  `share/metainfo/org.meez.Board.metainfo.xml`, the hicolor icon, `share/licenses/meez/{MIT,Apache-2.0}`
  and `share/licenses/meez/Vazirmatn-OFL-1.1`. The AppStream file validates. The binary carries the
  Vazirmatn fonts and the Persian `.qm`; a tarball install runs `meez --version` without the source
  tree. The AUR `PKGBUILD` installs the same set and passes `makepkg --printsrcinfo`.
  *Acceptance:* `tst_packaging` installs into a temporary prefix and asserts the file set, validates
  metainfo when `appstreamcli` exists, and checks the embedded font families load; the tarball and
  AUR steps run in §8.
- **R11 — Keyboard and screen-reader navigation.** Every interactive QML element declares an
  `Accessible.role` and non-empty `Accessible.name`. The calendar day grid is one tab stop;
  arrows move the selected day in the visual direction (mirrored under `fa`), Enter selects it. While
  the settings form is open, `Tab` cannot reach board controls behind it. An in-process accessible
  tree exposes each card and control with its name; Orca reads the board on the live session.
  *Acceptance:* `tst_a11y` keeps its source check (roles and names only); `tst_kernel` owns the
  behavioural half — it walks `QAccessible` over the real offscreen board, asserts the card names and
  a non-empty name on every focusable item, drives roving focus with key events, and proves `Tab`
  stays inside the open settings form; §8 records the Orca run.
- **R12 — Existing data and idle behaviour are untouched.** Config stays version 3 and v1/v2 fixtures
  round-trip unchanged; removing any card deletes no note, `.ics` or cache needed by another card;
  weather and command cards own only their cache entries; the hidden board starts no weather timer
  and no command process, and the clock stays the only visible timer.
  A weather card's cache entry is its own file, keyed by card id and rounded coordinates; removing
  the card removes only that entry, and a location change removes the previous one.
  *Acceptance:* `tst_kernel` hashes pre-existing notes/`.ics` across remove/add/switch, asserts a
  second card's cache file is untouched by a removal, and asserts inactive services do no work;
  `tst_config` is green; §8 checks `ps` while hidden.
- **R13 — Doctor meets its time budget.** With the compositor unreachable or hanging, `meez doctor`
  returns a full report in under 2 s median on the reference machine.
  *Acceptance:* `./build/tst_doctor perfBudget -v1` reports a QBENCHMARK median below 2000 ms using
  a probe whose runner sleeps past both the per-command timeout and the overall deadline.

## 4. Active risk modules and UX flows

**UI-heavy** is active. `DESIGN.md` holds the tokens and contrast table; this section holds the card
flows and focus rules. **External system** is active for Open-Meteo: the wire contract is in U1 and
the fake/real contract suite is R1. **Operator surface** is active for `meez doctor`: one note, below.
No money, migration, auth/user-data or deployment module applies: config stays version 3, data stays
local and single-user, and the app is still one process without containers or workers. Command
execution is a security boundary, not a module: its diff is reviewed immediately per §Review.

**Weather card.** Regions: header (title, refresh), body (temperature, condition, location), footer
(fetch time, source line). States: no location (one sentence and a **Settings** hint); loading (the
last value stays visible); current; stale/offline (value, fetch time, offline line); error (message
and **Retry**); invalid location (message, no request). Focus: header refresh is a tab stop with a
name; the body is read-only text. Temperature is the largest text in the card; condition and fetch
time are secondary. Persian uses `LayoutMirroring` and Persian digits.

**Command card.** Regions: header (title, refresh), scrollable output area, footer (last run time,
exit state). States: no command (sentence and **Settings** hint); idle; running (footer line, previous
output stays); ok; non-zero exit (output plus exit code in `danger`); timeout; format error;
truncated (marker line). Focus: the output region scrolls with the wheel and arrows while hovered; the
refresh button is a tab stop; stdout is plain text, never rich text. Long output wraps, capped at the
card area with a scroll bar.

**Doctor (operator note).** Invocation `meez doctor`; output is the header, one line per check and a
summary on stdout, diagnostics on stderr; exit 0 no failure, 1 any `fail`, 2 bad invocation. It never
prompts, never writes, and runs without a display (compositor checks become `skip`). The message for a
failure names the check and the next action (`meez setup --print`, fix the file, install the font).

**Calendar roving focus.** The day grid is one tab stop on the selected day. Arrows move by one day or
one week in the visual direction, `PageUp`/`PageDown` move a month, `Enter` selects, `Home` goes to
today. Out-of-month cells keep their M3 look. The footer titles follow the selection.

**Settings form focus trap.** While open it owns the keyboard: `Tab`/`Shift+Tab` wrap inside, `Esc`
cancels, `Enter` submits, and no card behind it is reachable or activatable.

**Accessibility in verify.** `ctest -R a11y` keeps the deterministic source check; `tst_kernel` adds
the in-process accessible-tree walk, roving focus and the tab trap. The live Orca pass is a §8 step
with its evidence recorded, not a ctest.

## 5. Stack and dependencies

- Qt 6.8 floor, C++20, CMake, QML as plain qrc resources (unchanged). **Qt Network** is added (part
  of Qt, no new package) for the weather request.
- **Open-Meteo** (external boundary, no key): free non-commercial tier, CC-BY-4.0 data. One endpoint,
  current conditions only. Report its attribution in the card footer and README.
- **Vazirmatn** (strategic asset, approved with the M4 scope on 2026-12-24): Regular and Bold static
  TTFs, SIL OFL-1.1, embedded in the binary under `qrc:/fonts` with the licence text installed. No
  runtime font dependency; the system font stays the fallback.
- **CPack** (CMake built-in) for the release tarball; `makepkg` only for the AUR template check.
- **Orca + AT-SPI** (dev/verification tools, not build dependencies): installed on the reference
  machine for the §8 pass; `at-spi2-core` is already present.
- No Flatpak, no Nix flake, no new service, no paid key, no database.

## 6. Units

U1 is the walking skeleton. Contracts are stated once, in the unit that produces them.

### U1 — Walking skeleton: a live weather card and a doctor verdict
- **Outcome:** the real app adds a Weather card that fetches and caches current conditions for configured
  coordinates and renders them, and `meez doctor` prints a check report with a real exit code.
- **Deps:** none.
- **Files:** `CMakeLists.txt`, `src/services/WeatherService.*`, `src/app/Doctor.*`, `src/main.cpp`,
  `src/widgets/WidgetCatalog.cpp`, `src/board/BoardModel.*`, `qml/widgets/WeatherCard.qml`,
  `qml/Board.qml`, `qml/Main.qml`, `translations/meez_fa.ts`, `tests/{tst_weather,tst_doctor}.cpp`,
  `tests/tst_kernel.cpp`, `tests/fixtures/weather/*.json`, `tests/CMakeLists.txt`.
- **Criteria:** KJ1–KJ2 pass; R1 (fetch, cache, TTL, hydration), R3 (settings and validation), R7 (the
  `hyprland`, `monitors`, `config`, `data-dirs` checks and text shape), R8 (exit codes); the exact
  catalogue-name lists in `tst_kernel` gain Weather in English and «آبوهوا» in Persian in the same
  commit. U4 completes the remaining checks and their fixtures; U3 hardens the weather states.
- **Contracts produced here:**

```cpp
// WeatherService: one board-level instance. Cards identify a location by their
// widget id; the card's settings carry label, latitude and longitude. Only those
// coordinates and a meez/<version> User-Agent leave the machine. The base URL is
// injectable so one parser suite runs against a local fake and the real host.
// A reading under 10 minutes old is reused; every successful reading is cached
// at ~/.cache/meez/weather/<cardId>-<lat3>-<lon3>.json, hydrated synchronously in
// setLocation() before any request, and shown with its fetch time when a later
// request fails. refresh() is a no-op while inactive. Board.qml calls setLocation()
// when a card is created and whenever its settings change.
Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)
Q_INVOKABLE void setLocation(const QString &cardId, const QString &label,
                             double latitude, double longitude);
Q_INVOKABLE QVariantMap readingFor(const QString &cardId) const;
// {label, hasData, temperatureC, code, conditionKey, fetchedAtIso, stale, error}
// The card formats fetchedAtIso through Locale; the service holds no Locale and
// no clock beyond the freshness comparison.
Q_INVOKABLE void refresh(const QString &cardId);
Q_INVOKABLE void setActive(bool active); // bound to board exposure, not focus:
                                    // window visible && not Minimized && Platform::boardExposed
                                    // (the board's workspace is shown on a monitor)
void setApiBase(const QUrl &base);   // tests and the canary only
signals: void readingsChanged(); void errorChanged();

// Wire contract: GET <base>?latitude=<lat>&longitude=<lon>
//   &current=temperature_2m,weather_code&timezone=auto
// Read: current.temperature_2m (number, C), current.weather_code (WMO int),
// current.time (ISO local). HTTP 2xx + JSON object required; anything else is
// an error state. Timeout 10 s. conditionKey is one of clear, mostlyClear,
// cloudy, fog, drizzle, rain, snow, thunder, unknown; the card translates it.
// Cache entries are written atomically with QSaveFile and never digit-converted.

// Doctor: a pure check model with injectable inputs, plus the CLI renderer.
// main.cpp's `doctor` subcommand constructs the real inputs and calls render().
enum class Status { Ok, Warn, Fail, Skip };
struct DoctorResult { QString id; Status status; QString message; };
// DoctorProbe owns every spawn: run(program, args) with a 750 ms timeout and a
// 1500 ms deadline across a whole report; tests inject a probe that hangs. It
// reads live hyprctl output and never parses Hyprland configuration. Doctor reads
// the config through a new non-seeding Config path (loadReadOnly(), below), so a
// missing config.json is reported, not created.
// runChecks(probe, config, paths); the ids and their order are fixed:
// hyprland, monitors, placement, window-mode, config, data-dirs, fonts,
// bar-space, locale.
QVector<DoctorResult> runChecks(const DoctorProbe &probe, const Config &config,
                                const DoctorPaths &paths);
QString renderText(const QVector<DoctorResult> &results); // header, lines, summary
int exitCode(const QVector<DoctorResult> &results);      // 0 clean, 1 any Fail
// A timeout is a Warn/Skip line, never a hang, and doctor writes no file. U1
// prints all nine ids in the fixed order, computing four and rendering the rest as
// Skip with a "later unit" message, so the output shape never changes; U4 fills
// all but fonts, and U6 fills fonts.
// Config gains `bool loadReadOnly();` — parse and resolve without seeding or
// saving, false when the file is missing or unparseable.
```

### U2 — Command card and service
- **Outcome:** a Command card runs its configured command under the §7.1 limits and renders stdout in
  text or JSON mode with visible failure states.
- **Deps:** U1.
- **Files:** `src/services/CommandService.*`, `src/widgets/WidgetCatalog.cpp`, `qml/widgets/CommandCard.qml`,
  `qml/Board.qml`, `qml/Main.qml`, `translations/meez_fa.ts`, `tests/tst_command.cpp`,
  `tests/tst_kernel.cpp`, `tests/CMakeLists.txt`.
- **Criteria:** R5, R6, R12 (the command card writes no file, starts nothing while inactive, and
  leaves notes/`.ics` untouched); KJ4. The `tst_kernel` catalogue lists gain Command and «فرمان».
  Settings are `command` (string, ≤1024), `interval` (integer 30…86400, default 300) and `format`
  (`text`|`json`, default `text`).
- **Contracts produced here:**

```cpp
// CommandService: one entry per command card, keyed by widget id. configure()
// validates before storing: empty, a newline or a NUL is refused with an error.
// The string is split like QProcess::splitCommand (no shell is added), a leading
// "~" is expanded for the program, and arguments are passed verbatim. Each run
// is its own process group, times out at 5 s, is killed with the group, retains
// the first 65536 stdout bytes and keeps reading/discarding the rest so a flooding
// child never blocks on a full pipe, and captures stderr without rendering it. The
// interval floor is 30 s, and setActive() follows the same board exposure binding
// as WeatherService: the window is visible, not minimized, and the board's
// workspace is shown on a monitor. Board.qml calls configure() on creation and
// settings change. refresh() and the timer are no-ops while inactive. stateFor()
// returns {status: empty|idle|running|ok|error|timeout|formatError, output,
// exitCode, truncated, message}. Output is plain text; nothing is digit-converted.
Q_INVOKABLE void configure(const QString &cardId, const QString &command,
                           int interval, const QString &format);
Q_INVOKABLE QVariantMap stateFor(const QString &cardId) const;
Q_INVOKABLE void refresh(const QString &cardId);
Q_INVOKABLE void setActive(bool active);
static bool validateCommand(const QString &command, QString *error);
static int clampInterval(int seconds);
signals: void statesChanged(); void error(const QString &cardId, const QString &message);
```

### U3 — Weather hardening and honest states
- **Outcome:** the weather card handles every declared state without losing the last good reading, and
  a hidden board performs no weather work.
- **Deps:** U1.
- **Files:** `src/services/WeatherService.*`, `qml/widgets/WeatherCard.qml`, `qml/Board.qml`,
  `qml/Main.qml`, `src/services/Locale.*`, `translations/meez_fa.ts`, `tests/tst_weather.cpp`,
  `tests/tst_kernel.cpp`.
- **Criteria:** R1 (age/TTL edge), R2, R4, R12 (weather half); KJ3 and KJ6's weather half. Retry,
  stale-with-age, malformed cache, invalid location and visibility gating are pinned; the card never
  blanks a good reading because a refresh failed, and a visible-but-unfocused board still fetches.

### U4 — Doctor complete
- **Outcome:** every declared check runs against live state and fixtures, with the reserved-area
  warning and the full time budget.
- **Deps:** U1.
- **Files:** `src/app/Doctor.*`, `src/core/Config.*`, `src/main.cpp`, `tests/{tst_doctor,tst_config}.cpp`,
  `tests/fixtures/doctor/*.json`, `docs/06-architecture.md`, `README.md`.
- **Criteria:** R7, R8, R13; the `placement`, `window-mode`, `bar-space` and `locale` checks, the
  `DoctorProbe` deadline, and `Config::loadReadOnly()`. Fixtures are scrubbed live
  `hyprctl clients/monitors` captures. A missing config tree is still missing after a run. The `fonts`
  check is a `skip` until U6; `perfBudget` is under 2000 ms.

### U5 — Calendar on-demand expansion
- **Outcome:** navigating to a month outside the materialized window shows that month's real events
  instead of the range message, with one bounded expansion per month.
- **Deps:** U1 (board/QML patterns).
- **Files:** `src/services/CalendarService.*`, `qml/widgets/CalendarCard.qml`,
  `tests/tst_calendar.cpp`, `translations/meez_fa.ts`.
- **Criteria:** R9. `monthView()`'s signature is unchanged; `outsideRange` becomes true only when the
  files could not be read; the watcher/revision path invalidates expanded months; `perfBudget` expands
  a far month inside its measured run and stays under 250 ms; the far-future input is generated
  scratch data, never a committed fixture that fights the corpus date guard; the card's range
  sentence is removed and the docs say so.

### U6 — Packaging and bundled Vazirmatn
- **Outcome:** an install or tarball drops a complete, runnable application, including the Persian
  font and every licence.
- **Deps:** U1, U2.
- **Files:** `CMakeLists.txt`, `src/main.cpp`, `packaging/fonts/*`, `packaging/licenses/*`,
  `packaging/aur/PKGBUILD`, `data/org.meez.Board.metainfo.xml`, `LICENSE-MIT`, `LICENSE-APACHE`,
  `README.md`, `docs/06-architecture.md`, `docs/07-sources.md`, `tests/tst_packaging.cpp`,
  `tests/CMakeLists.txt`.
- **Criteria:** R10; KJ1's install and KJ2/KJ6 in the installed tree. The desktop file stays
  `meez.desktop` and the window class stays `meez`, because the shipped Hyprland rule matches them;
  only the AppStream id is `org.meez.Board`. The fonts load from `qrc:/fonts` before the QML engine
  starts, with the system font as fallback. U6 implements doctor's `fonts` check as the embedded
  Regular/Bold resources plus the installed OFL licence, and `tst_packaging` asserts both. The AUR
  `PKGBUILD` targets the CPack tarball and says in a comment
  that the published source URL arrives when the repo is public; no channel is advertised that was
  not built.

### U7 — Accessibility pass
- **Outcome:** the board is navigable by keyboard and screen reader: one tab stop in the day grid with
  visual-direction roving focus, a real focus trap in the settings form, and an accessible tree that
  names every card and control.
- **Deps:** U2, U3, U6 (all controls exist).
- **Files:** `qml/widgets/*.qml`, `qml/{Board,SettingsPanel,NoteEditor,Main}.qml`,
  `tests/tst_a11y.cpp`, `tests/tst_kernel.cpp`, `tests/CMakeLists.txt`, `DESIGN.md`,
  `CONVENTIONS.md`.
- **Criteria:** R11; KJ7. The M3 branch-review deferrals (42 tab stops, Tab behind the dim) close
  here. `tst_a11y` extends its source check only; `tst_kernel` owns the behaviour and walks
  `QAccessible` over the real board, drives roving focus with key events, and proves `Tab` stays
  inside the settings form. The Orca run is §8 evidence.

### U8 — Release: kernel e2e, doc truth and walkthrough
- **Outcome:** the cycle is demonstrated end to end on a release build; every doc statement M4 makes
  false is corrected; KJ1–KJ7 run offscreen and live.
- **Deps:** U3, U4, U5, U6, U7.
- **Files:** `tests/tst_kernel.cpp`, `README.md`, `specs/ROADMAP.md`, `docs/{00,05,06,08,10,11,14}-*.md`,
  `CONVENTIONS.md`, `DESIGN.md`, `CMakeLists.txt`.
- **Criteria:** R1–R13 demonstrated; `tst_kernel` walks KJ1–KJ7; the `Release` build and §8 are
  green with evidence under `artifacts/m4-walkthrough-<date>/`; version stays `0.1.0` (v1.0.0 waits for
  U9); ROADMAP and the docs/00 + docs/06 M4 lines match this plan; Flatpak is not claimed anywhere.

### U9 — Dogfood verdict (activates 2027-01-05)
- **Outcome:** ADR-011's written verdict is recorded from `meez usage` and the owner's log, and its
  consequence is applied.
- **Deps:** U8.
- **Files:** `docs/08-decisions.md`, `docs/14-m4-notes.md`, `README.md`, `specs/ROADMAP.md`.
- **Criteria:** the verdict states days used, visible minutes and launches against the thresholds
  (10 min/day, 4 days/week). A pass sets the v1.0.0 version and release in the same unit. A fail is a
  **hard stop**: M4 is not reverted; new milestone scope pauses and the owner decides (ADR-011). The
  unit may not be executed before its date; if M4 finishes earlier, U9 is the only open row.

## 7. Verification contract

- **Verify command:** `cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
  --output-on-failure`.
- **Kernel e2e:** `tests/tst_kernel.cpp`, offscreen with the real `Config`, `BoardModel`, services and
  qrc QML, walking KJ1–KJ7. Weather and command run against local fixtures; no live network.
- **New tests:** `tst_weather` (fake server plus the opt-in `canary` argument), `tst_command`,
  `tst_doctor`, `tst_packaging`; `tst_kernel`, `tst_a11y`, `tst_calendar`, `tst_config` and
  `tst_locale` are extended. The existing 15 binaries stay green.
- **Fakes:** the weather fake is a local HTTP server in the test process serving committed JSON
  fixtures; the real adapter is the same parser with the real base URL. One `expectCurrent()` suite
  runs against both, the real side only in `canary`. Doctor tests use scrubbed `hyprctl` captures and
  a fake runner, so `ctest` never needs a compositor or a display.
- **Definition of done per unit:** verify is green; the unit's criteria are demonstrated by a test or
  the live app; every new user-facing string is in `translations/meez_fa.ts` with no empty or
  unfinished entry (the gate is live, so it is part of every unit, not a translation unit); the commit
  subject carries `[002-m4/Ux]`; the ledger row is terminal. A unit that only compiles is not done.
- **Final gate:** release build, the §8 walkthrough on the live Hyprland session with a tarball
  install, the Orca pass, `tst_doctor perfBudget`, `ctest -R a11y`, and the AppStream validation.
  Evidence (screenshots, doctor output, tarball listing, AT-SPI tree, Orca log) lives in
  `artifacts/m4-walkthrough-<date>/`. No NFR is claimed without its command's output.

## 8. Walkthrough script

Run on the live Hyprland session with temporary `XDG_CONFIG_HOME`/`XDG_DATA_HOME`, then with the real
config. Steps 1–2 use the release tarball, not the build tree.

1. Unpack the tarball into a temporary prefix. KJ1: `bin/meez --version`, then `bin/meez doctor` —
   header, nine ids, summary, exit 0. `ls` shows desktop, metainfo, icon and three licence files.
2. Launch. KJ2: add Weather, set «Tehran» / 35.70 / 51.42. Temperature, condition and fetch time
   appear; the footer names Open-Meteo. No location: a new card says "Set a location in settings".
3. Take the network away (or move the fixture base URL). KJ3: relaunch, the cached reading returns
   with its fetch time and the offline line. Restore: Retry replaces it with a fresh reading. No
   blank card, no crash.
4. Add Command with `printf 'build ok'` and interval 30. KJ4: `build ok` appears. A failing command
   shows its exit code, not a traceback; `{ "output": "۱۲" }` in JSON mode renders as written.
5. Hide the board for two minutes. Weather and command do nothing: `ps` shows no new child and no
   fetch; the clock is the only visible timer.
6. `F2`: move and resize both cards. KJ5: quit, relaunch — layout and settings survive, weather
   reuses its cache, the command runs once.
7. فارسی: KJ6 — condition, labels and fetch time are Persian with Persian digits; the command stdout
   is byte-identical. The picker lists «آبوهوا» and «فرمان».
8. Orca: focus the board. KJ7 — it reads the weather summary; `Tab` visits each card once; the
   calendar grid is one stop and arrows move it in the visual direction; opening settings and pressing
   `Tab` ten times never reaches a card.
9. Calendar: navigate three years forward. R9 — the month shows its events, not the range message;
   navigate back; the current month is unchanged.
10. Break the config (invalid JSON), run `meez doctor`: the `config` line fails, exit 1, and the file
    is untouched. Restore it: exit 0. Run with the board stopped: `placement` is a skip/warn, not a
    failure. The `fonts` line is `ok` and step 7's Persian render is its visible proof.
11. Read the metainfo with `appstreamcli validate`; `makepkg --printsrcinfo` on the AUR template
    succeeds.
12. Clean up the temporary roots. The real config and dogfood log are untouched. The ADR-011 verdict
    is still written on 2027-01-05 (U9), not by this walkthrough.
