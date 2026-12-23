# M3 — Notes, read-only calendar, and the Persian pass

Cycle: `001-m3`. Planned 2026-12-23. Milestone M3 of Meez.
Baseline: M1 and M2 are code-complete and live-verified (`docs/10-m1-notes.md`,
`docs/11-m2-notes.md`). ADR-011's 14-day dogfood gate remains a **soft** check: its written verdict
is due 2027-01-05, is deferred past this plan at the owner's direction, and is not a blocker for M3.
A failed gate pauses M4 and new milestone scope; it does not retroactively cancel M3.

## 1. Goal and kernel journey

**Core promise:** the board holds the owner's local notes and the next real calendar events, and it
works in Persian as a first-class language, not a translation bolted on afterwards.

Kernel features (3): one Markdown note per Notes card; read-only `.ics` calendar with an agenda; a
Persian/Jalali/RTL board. Weather, the command widget, packaging and `doctor` are not M3.

**Kernel journey** (the human script, repeated in §8, shortened here):

- **KJ1** Launch the board on `name:home`. English, LTR, the M2 layout is intact.
- **KJ2** `F2` → **Add widget** → **Notes**. A new `.md` file appears in the notes directory; the card
  shows its empty state.
- **KJ3** Write `# Today` and a checklist item, save. The card renders the Markdown. Quit and relaunch;
  the note and its file are unchanged.
- **KJ4** Put a fixture `.ics` containing one timed event and one weekly recurring event in the
  configured calendar directory. Add an **Agenda** card; the next 7 days show each occurrence once,
  with correct local times.
- **KJ5** Remove the Notes card. Its file remains on disk. Add Notes again; a second, empty note file
  appears, and the first note is still readable in a text editor.
- **KJ6** In edit mode, choose **فارسی**, restart. The board mirrors, the clock shows Persian digits
  and the Persian Jalali date, and the agenda labels are Persian.
- **KJ7** In Persian, drag, resize and use arrow keys. Cards move where the pointer and the visual
  arrow say, not one column the other way.
- **KJ8** Switch back to **English**, restart. The board is LTR again; KJ3's note and KJ4's events are
  unchanged.

U1 must make KJ1–KJ5 pass in the real app. U2–U5 deepen the same slice; U6 closes KJ6 (the full
translation), U7 closes KJ7–KJ8 (gesture mirroring and the switch back). The final walkthrough runs
all eight steps.

## 2. Scope

**In**

- A Notes widget: one card, one Markdown file in a notes directory; preview, modal editor, atomic
  save, external-change reload. Adding a card creates a new note; duplicating copies its content to a
  new note; removing a card never deletes a file.
- A read-only calendar service over local `.ics` files or directories, including recurrence,
  exceptions, time zones and all-day events. KCalendarCore does the parsing.
- An Agenda widget for the next 1–14 days, grouped by day, all-day first.
- A Calendar month widget for Gregorian and Jalali months, with event markers, day selection and
  month navigation.
- Config schema v3: `locale`, `notes.directory`, `calendar.paths`. v1/v2 files load and migrate in
  memory; layouts, settings and unknown keys survive.
- A complete Persian UI translation, Persian digits, Jalali month/weekday names, automatic RTL
  mirroring of the board and its widget contents, and a language switch that applies after restart.

**Out**

- SQLite for notes, task list or event cache (unscheduled; Markdown and in-memory parsing are enough).
- CalDAV, accounts, sync, event writing, reminders, notifications, event details/editing.
- Weather, command widget, `doctor`, packaging, the Orca/v1 accessibility pass, font bundling.
- A manual per-board "mirror layout" override; M3 follows the locale.
- Iran holidays, moon-sighting labels, a notes directory browser, note rename/file picker UI, a
  global settings window, a default-board change, or a preset JSON loader.
- Registry/manifest/loader/`WidgetHost`, third-party widgets, built-in migration to the v1.1 contract.

**Backlog**

- Manual mirror override in config, note titles that rename files, notes folder browser, calendar
  file picker in the UI, event details, holiday overlays, SQLite, multi-monitor layouts.

## 3. Requirements

Each acceptance example is observable in the app or a named test.

- **R1 — Config v3 migrates without data loss.** A v2 `config.json` loads with its `"12x8"`/`"6x8"`
  layouts, widget settings, `window` object and unknown top-level keys intact; missing `locale`,
  `notes` and `calendar` receive defaults; a save writes `"version": 3`. A missing or empty `layouts`
  block defaults only `layouts` and never discards the rest of the parsed file. A v1 `"layout"` file
  still migrates.
  *Acceptance:* `tst_config` loads the v2 fixture, saves, reloads, and compares every widget id, rect
  and settings object plus `window` and an unknown key; it also loads a fixture with no `layouts` and
  asserts the unknown key and `window` survive. It repeats the round trip from the v1 `"layout"`
  fixture. A config that exists but cannot be parsed leaves `isLoaded()` false, and `save()` refuses
  to overwrite it.
- **R2 — Locale is a persisted setting.** `locale` is `"en"` or `"fa"`; an unknown value falls back to
  English. The edit toolbar's language button writes the key and shows "Restart Meez to apply".
  *Acceptance:* switch to Persian, restart, `locale.code` is `fa`, `locale.rtl` is true, and the UI is
  Persian; switch back, restart, English and LTR return.
- **R3 — Persian is a complete translation.** Every user-facing QML string and every C++ string that
  reaches the UI (widget names, schema titles/descriptions, errors) has a non-empty `fa` translation.
  Persian digits are used at render time only; stored JSON/`.md`/`.ics` content is never
  digit-converted.
  *Acceptance:* `tst_locale` loads the built `meez_fa.qm` into a `QTranslator` and asserts a named
  sample of QML and C++ strings translate with no empty result; it also fails on any empty or
  `unfinished` `<translation>` in `translations/meez_fa.ts`, and on a source string that `lupdate`
  reports as untranslated. A Persian widget picker shows «یادداشت»، «تقویم»، «برنامه» and the
  settings form labels in Persian.
- **R4 — Jalali is correct and native.** 2026-12-22 shows as 1405-10-01. Persian weekday names,
  month names and digits render under `fa`. Jalali months use their real lengths; 1403 is leap,
  1404-12-30 does not exist, 1405-12-29 is the last day. `fa` weeks start Saturday; English is
  locale-defined.
  *Acceptance:* `tst_locale` pins all four edge cases; `tst_calendar` pins month lengths and asserts
  `firstDayOfWeek() == 6` for `fa` and that the first month cell falls on a Saturday. The live clock
  shows a Persian weekday, not only a numeric Jalali date.
- **R5 — RTL mirrors once, correctly.** In `fa`, `GridGeometry` mirrors logical columns; board
  contents mirror through `LayoutMirroring`; the board root is not mirrored. Drag column conversion,
  resize-handle placement and arrow keys use the same visual-to-logical mapping. English is LTR.
  *Acceptance:* `tst_grid` proves mirrored `rect()` is the horizontal flip and the mapping is an
  involution; `tst_kernel` drags a card in Persian and asserts the logical column is the visual one,
  then asserts each card's content anchors are mirrored once (inline-start controls on the right in
  `fa`), so no double-mirroring is possible without a failure.
- **R6 — One Notes card, one note file.** Adding Notes creates `<notes.directory>/<widget-id>.md`
  without overwriting an existing file. New widget ids are never reused, including after a card is
  removed and the app restarts, so re-adding Notes cannot reopen the old note. Duplicating copies the
  source note to the new id. Removing a card leaves the file. The card renders Markdown headings,
  lists, emphasis, links and code; a modal editor saves raw UTF-8 atomically through `QSaveFile` and
  preserves a missing trailing newline.
  *Acceptance:* `tst_board` proves a removed id is not regenerated after a reload; `tst_notes` covers
  create in a missing directory, write, read, duplicate-copy, remove-and-read, UTF-8 and
  no-overwrite; the live card survives a restart with byte-identical content.
- **R7 — Notes fail closed.** A missing file shows an empty state. An unreadable or unwritable file
  shows the error and keeps the previous text; no write is attempted over an unreadable path. A
  widget id that is not `[A-Za-z0-9_-]+` is refused instead of escaping the notes directory. External
  changes reload the preview when the editor is closed; an open editor owns the file until Save or
  Cancel.
  *Acceptance:* `tst_notes` covers `../escape`, a read-only directory, and an external rewrite while
  the card is idle; the live app shows the error state rather than a blank card.
- **R8 — Calendar ingest is read-only and honest.** Each configured path may be an `.ics` file or a
  directory scanned for `*.ics`. Multiple paths merge. Recurring events expand once per occurrence;
  `EXDATE`, `RECURRENCE-ID`, all-day events, multi-day events and time zones are honoured. A broken
  file is reported and does not discard events from good files. Files and directories are watched;
  a 5-minute refresh is a fallback and stops while the window is hidden.
  *Acceptance:* `tst_calendar` uses fixtures for weekly recurrence, an excluded date, an all-day
  event, a multi-day event and a bad file; `agenda()` returns the expected day/title set with no
  duplicate. The live app picks up an added `.ics` without a restart.
- **R9 — Agenda answers "what is next".** The next `days` (1–14, default 7) are grouped by local day,
  all-day events first, then timed events sorted by start. Days with no events are omitted. An empty
  calendar or no upcoming events has a distinct sentence; an unreadable path shows an error, not an
  empty agenda.
  *Acceptance:* `tst_calendar` pins the grouping and ordering; the live card updates after a fixture
  file changes and after the language switch changes its labels.
- **R10 — Calendar month is real, not decorative.** The month card renders a 42-cell grid for the
  selected Gregorian or Jalali month, marks today, marks days with events, supports previous, next
  and today, and shows up to three event titles for the selected day. The card's `system` setting is
  `auto`, `gregorian` or `jalali`; `auto` resolves to `jalali` when `locale` is `fa` and `gregorian`
  otherwise. Month lengths, first weekday and leap days come from `QCalendar`, not JavaScript date
  arithmetic.
  *Acceptance:* `tst_calendar` checks a Gregorian February, a Jalali 1404 Esfand and a month crossing
  a year boundary; the live card navigates from December 2026 to January 2027 and from دی ۱۴۰۵ to
  بهمن ۱۴۰۵ without a wrong day number.
- **R11 — Calendar parsing stays cheap.** Parsing a 2,000-event fixture and building one month view
  plus a 7-day agenda takes under 250 ms median on the reference machine.
  *Acceptance:* `./build/tst_calendar perfBudget -v1` reports a QBENCHMARK median below 250 ms.
- **R12 — The board owns no files it did not create.** Removing a Notes, Calendar or Agenda card
  deletes nothing. Card removal, config migration and locale switches leave every pre-existing note
  and `.ics` file byte-identical; a newly created note file after re-adding a card is allowed.
  *Acceptance:* `tst_kernel` hashes each pre-existing note and fixture `.ics` before and after
  remove/add/switch operations and compares; it also asserts the removed card's note still exists.

## 4. Active risk modules and UX flows

**UI-heavy** is active. `DESIGN.md` holds the tokens and the contrast table; this section holds the
screen flows. **Migration** is active for `config.json` v2→v3; its obligations are at the end of this
section. No money, external-service, auth/user-data, operator-surface or deployment module applies:
the data is local and single-user, and `.ics` parsing is a library, not a wire contract.

**Board, default state.** Regions: full-window grid, optional edit toolbar, toast. States: normal;
edit (dimmed cards, overlay above card contents); empty board (picker still reachable via `F2`).
Focus: board root owns arrows/Tab only in edit mode.

**Notes card.** Regions: header (title, edit button), scrollable preview. States: empty (one sentence
and a **Write** button); preview; read error (message and **Retry**); loading is synchronous and shown
as the empty frame for at most one frame. Focus: click or `Enter` opens the editor, `Ctrl+E` is not
used because text fields own it.

**Note editor.** A modal overlay above the board, created only while open, with title, raw Markdown
`TextArea`, inline error line, **Save** and **Cancel**. States: clean, dirty, saving, save error,
external-change notice. `Esc` cancels; `Ctrl+Enter` saves; Tab stays inside; while open `F2`,
`Delete` and card drags do not reach the board. Cancel discards the working copy. Save recreates a
file that disappeared; an unreadable or unwritable path stays read-only with its error and is never
overwritten.

**Calendar month card.** Regions: header (month label, previous/today/next), weekday row, 6×7 day
grid, selected-day footer. States: normal; no calendar configured; no events this month; error path;
loading on first parse. Focus: buttons are keyboard reachable; day cells are mouse/Enter selectable;
today has an outline, selected has a fill, event days carry a dot and count.

**Agenda card.** Regions: header (title, count), scrollable day groups. States: empty calendar, no
upcoming events, error, normal. Each group is a day label and its events; all-day events render first
without a clock time. Timed events use 24-hour time, matching the clock card's default. Focus: rows
are read-only and not tab stops; the list scrolls with the wheel or arrow keys while hovered.

**Edit toolbar and picker.** The existing toolbar gains a **Language** button (English/فارسی) and
the picker gains Notes, Calendar and Agenda entries. The language button writes config immediately
and shows the restart toast. RTL mirrors the toolbar order and badge positions; it never mirrors the
grid root. Focus: the toolbar's buttons are tab stops; the picker is opened from the toolbar and
`Esc` closes it.

**Settings panel.** The generated form remains the only per-card settings UI. Notes exposes a title;
Calendar exposes a calendar-system choice (`auto`, Gregorian, Jalali); Agenda exposes a title and
1–14 days. All labels, enum values and errors arrive through the same schema, in the active language.
Focus: Tab wraps inside the panel; `Esc` cancels; `Enter` submits the focused field.

**Accessibility in verify.** `ctest -R a11y` runs a deterministic source check that every new
interactive QML element (notes editor controls, month navigation, day cells, agenda rows, language
button) declares `Accessible.role` and a non-empty `Accessible.name`. The full Orca pass stays M4.

**Migration obligations.** Up: v2 loads, missing keys are defaulted in memory without replacing the
parsed root, the next save writes version 3, and `layouts`/`window`/unknown keys are preserved. The
current `Config::load()` replaces the whole root with defaults when `layouts` is absent; U8 must
default only the missing key instead. Rehearsal: `tst_config` performs v2→v3→v2→v3 on a fixture, where
the down step removes only `locale`, `notes` and `calendar` and sets `"version": 2`; layouts and
settings must survive every step. Rollback is that down edit, not `git revert`. The app never stores a
backup; the config is hand-editable and the fixture is the contract.

## 5. Stack and dependencies

- Qt 6.8 floor, C++20, CMake, QML as plain qrc resources (unchanged).
- **`KF6CalendarCore` ≥ 6.8** (strategic, approved 2026-12-23): correct `.ics`, recurrence and time
  zones. It is a required build dependency of the calendar service — not the full KF6 framework set,
  and not an optional dlopen at runtime — so a distro that lacks it cannot build M3. ADR-003 already
  lists it as a service; M3 makes that binding and declares it in the README build requirements.
  Locally verified against 6.33.
- **Qt Linguist tools** (`lupdate`, `lrelease`) at build time to produce `meez_fa.qm`; no runtime
  dependency beyond Qt.
- No network, database, font binary or new dependency beyond `KF6CalendarCore` and the Qt Linguist
  build tools. Vazirmatn is used when the system has it and falls back to the Qt font stack; bundling
  is M4 packaging.

## 6. Units

U1 is the walking skeleton. Contracts are stated once, in U1, because U1 introduces the three shared
services; later units deepen behaviour behind those signatures.

### U1 — Walking skeleton: a note, an event, a Persian board
- **Outcome:** the real app adds a Notes card that creates and edits a file, an Agenda card that lists
  real `.ics` events, and a Persian locale mode that mirrors the board and renders Jalali dates.
- **Deps:** none.
- **Files:** `CMakeLists.txt`, `src/core/Config.*`, `src/board/BoardModel.*`,
  `src/services/{NotesLibrary,MarkdownRenderer,CalendarService,Locale,ClockService}.*`,
  `src/main.cpp`, `src/widgets/WidgetCatalog.cpp`, `qml/{Main,Board}.qml`,
  `qml/widgets/{NotesCard,AgendaCard}.qml`, `qml/{NoteEditor,SettingsPanel}.qml`,
  `tests/{tst_kernel,tst_a11y}.cpp`, `tests/CMakeLists.txt`.
- **Criteria:** KJ1–KJ5 pass; R1 (v3 keys default in memory and save as version 3), R5 (basic mirror),
  R6 (create/write/remove keeps file), R8 (single file, recurrence via KCalendarCore), R9 (basic
  list), R4 (clock Jalali weekday) demonstrated. Engine loads and all existing tests stay green.
  The full v1/v2 round trip is U8; U1 only proves the v3 shape loads.
- **Contracts produced here:**

```cpp
// Config: ~/.config/meez/config.json, version 3. Missing values resolve; an invalid
// locale falls back to "en". Paths are absolute or start with "~"; relative paths
// are refused. notesDirectory() and calendarPaths() return resolved paths. A file
// that exists but cannot be parsed leaves isLoaded() false and save() refuses to
// overwrite it. setLocale() writes and saves; the language button uses it through
// the `config` context property.
Q_PROPERTY(QString locale READ locale NOTIFY localeChanged)
QString locale() const;                 // "en" | "fa"
QStringList calendarPaths() const;      // files or directories; XDG data/meez/calendar default
QString notesDirectory() const;         // XDG data/meez/notes by default
bool isLoaded() const;                  // false after a malformed existing config
Q_INVOKABLE bool setLocale(const QString &code); // writes + saves; false on save failure
QString todoPath() const;               // unchanged
signals: void localeChanged();

// BoardModel: emitted after a successful add or duplicate. sourceId is empty for
// addWidget() and the original id for duplicateWidget(). New ids combine the type
// with a random suffix and are checked against the current widget list, so a
// removed Notes id is not reused after a restart. Layout persistence is unchanged;
// this signal is for sidecar files, not for config writes. Board.qml is the single
// consumer: for type "notes" it calls notesLibrary.create(id, sourceId), which
// copies the source note on duplicate and makes an empty note on add.
signals:
    void widgetCreated(const QString &type, const QString &id, const QString &sourceId);

// NotesLibrary: one Markdown file per widget id. The constructor mkpaths
// notes.directory, and create() fails with an error if that is impossible.
// create() is idempotent and never overwrites; with copyFrom it copies the source
// bytes. write() uses QSaveFile, UTF-8, and refuses ids outside [A-Za-z0-9_-]+.
// read() returns empty for a missing file. The library watches the directory.
// changed() increments revision on every content change; notesChanged(id) fires
// only for an external change, never for this library's own write().
// lastErrorFor() is the per-card error text.
Q_PROPERTY(QString directory READ directory CONSTANT)
Q_PROPERTY(int revision READ revision NOTIFY changed)
Q_INVOKABLE QString pathFor(const QString &widgetId) const;
Q_INVOKABLE bool exists(const QString &widgetId) const;
Q_INVOKABLE QString read(const QString &widgetId) const;
Q_INVOKABLE bool write(const QString &widgetId, const QString &markdown);
Q_INVOKABLE bool create(const QString &widgetId, const QString &copyFrom = {});
Q_INVOKABLE QString lastErrorFor(const QString &widgetId) const;
signals: void changed();
         void notesChanged(const QString &widgetId);
         void error(const QString &widgetId, const QString &message);

// MarkdownRenderer: QTextDocument::setMarkdown(MarkdownDialectGitHub) to HTML,
// exposed as one invokable. The card renders the HTML as rich text; QML holds no
// parser. A malformed document returns escaped plain text rather than breaking
// the card.
Q_INVOKABLE QString toHtml(const QString &markdown) const;

// CalendarService: read-only, KCalendarCore. Event maps are
// {uid, title, startIso, endIso, allDay, dayIso}; ISO values are local time with
// offset, date-only for all-day. agenda() returns
// [{dayIso, events:[...]}], all-day first, then timed by start. monthView() returns
// {system, year, month, anchorIso, prevAnchorIso, nextAnchorIso,
// cells:[{iso, day, inMonth, isToday, eventCount}]} with exactly 42 cells. system
// is "gregorian" or "jalali"; weekStart is a Qt day number (Monday=1 … Sunday=7)
// and todayIso is passed in by the caller, both supplied by Locale, so the service
// has no second clock. A CalendarCard with system "auto" asks
// Locale::calendarSystem() first. Month text comes from Locale.
// paths() is loaded from Config at construction; the default directory is created
// with mkpath, and a refused relative path is exposed through lastError.
Q_PROPERTY(int revision READ revision NOTIFY eventsChanged)
Q_PROPERTY(QStringList paths READ paths CONSTANT)
Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)
Q_INVOKABLE QVariantList eventsForDay(const QString &isoDate) const;
Q_INVOKABLE QVariantList agenda(const QString &fromIso, int days) const;
Q_INVOKABLE QVariantMap monthView(const QString &anchorIso, const QString &system,
                                  int weekStart, const QString &todayIso) const;
Q_INVOKABLE void refresh();
Q_INVOKABLE void setActive(bool active);
signals: void eventsChanged(); void errorChanged();

// Locale: the QML-facing formatter. code is "en" or "fa"; rtl is true only for fa.
// digits() converts ASCII digits at render time and leaves other characters alone.
// dateLabel/weekdayLabel/monthLabel/dayLabel take "gregorian" or "jalali".
// firstDayOfWeek() returns the Qt day number for the active locale (fa = Saturday);
// todayIso() is the one source of today's date for the agenda and month cards.
// calendarSystem() resolves the card's "auto" setting to "gregorian" or "jalali"
// from the active locale, so CalendarService never holds a Locale.
// timeLabel() uses 24-hour time. number() uses QLocale(fa_IR) for Persian digits.
Q_PROPERTY(QString code READ code NOTIFY changed)
Q_PROPERTY(bool rtl READ rtl NOTIFY changed)
Q_PROPERTY(QString languageName READ languageName NOTIFY changed)
Q_INVOKABLE QString number(int value) const;
Q_INVOKABLE QString digits(const QString &text) const;
Q_INVOKABLE QString dateLabel(const QString &isoDate, const QString &calendar) const;
Q_INVOKABLE QString weekdayLabel(const QString &isoDate, const QString &calendar) const;
Q_INVOKABLE QString monthLabel(const QString &anchorIso, const QString &calendar) const;
Q_INVOKABLE QString dayLabel(const QString &isoDate, const QString &calendar) const;
Q_INVOKABLE QString timeLabel(const QString &isoDateTime, bool seconds = false) const;
Q_INVOKABLE int firstDayOfWeek() const;
Q_INVOKABLE QString todayIso() const;
Q_INVOKABLE QString calendarSystem() const;
signals: void changed();
```

### U2 — Notes lifecycle and editor
- **Outcome:** every Notes instance owns a durable Markdown note; preview, modal editor, duplicate,
  external reload, error and path-safety behaviour work.
- **Deps:** U1.
- **Files:** `src/services/{NotesLibrary,MarkdownRenderer}.*`, `src/board/BoardModel.*`,
  `qml/widgets/NotesCard.qml`, `qml/NoteEditor.qml`, `qml/Board.qml`, `tests/tst_notes.cpp`,
  `tests/tst_board.cpp`.
- **Criteria:** R6, R7, R12 (notes half). `tst_notes` covers create/write/read/copy/refuse
  traversal/read-only directory/external change and Markdown-to-HTML for headings, lists, emphasis,
  links and code; `tst_board` covers remove-then-re-add producing a fresh id and file. The live card
  survives restart and shows an error instead of overwriting an unreadable file.

### U3 — Calendar ingest
- **Outcome:** KCalendarCore loads every configured `.ics` file and directory, expands recurrences
  correctly, isolates bad files, watches changes and stays inside the parse budget.
- **Deps:** U1.
- **Files:** `src/services/CalendarService.*`, `src/main.cpp`, `qml/Main.qml`,
  `tests/tst_calendar.cpp`, `tests/fixtures/calendar/*.ics`, `CMakeLists.txt`.
- **Criteria:** R8, R11. Fixtures pin weekly recurrence, `EXDATE`, `RECURRENCE-ID`, all-day,
  multi-day, time zone and a malformed file. `perfBudget` is under 250 ms. `Main.qml` calls
  `calendar.setActive(window.active)`; hidden `setActive(false)` stops the fallback timer, and watcher
  updates still arrive when visible.

### U4 — Agenda card
- **Outcome:** the Agenda card renders the next N local days from the service, grouped and ordered,
  with localized labels and honest empty/error states.
- **Deps:** U3.
- **Files:** `qml/widgets/AgendaCard.qml`, `qml/Board.qml`, `src/widgets/WidgetCatalog.cpp`,
  `tests/tst_calendar.cpp`, `tests/tst_settings.cpp`.
- **Criteria:** R9. Settings schema is `title` (default «Agenda») and `days` 1–14 (default 7). The live
  card updates after an `.ics` change; U6 verifies the Persian labels after the language restart.

### U5 — Calendar month card
- **Outcome:** the Calendar card renders a correct 42-cell Gregorian or Jalali month with event
  markers, today, navigation and selected-day titles.
- **Deps:** U3.
- **Files:** `src/services/CalendarService.*`, `qml/widgets/CalendarCard.qml`, `qml/Board.qml`,
  `src/widgets/WidgetCatalog.cpp`, `tests/tst_calendar.cpp`.
- **Criteria:** R10, R4 (month lengths/leap). `monthView()` is pinned for Gregorian February, Jalali
  1404 Esfand and a Gregorian→Jalali year boundary. The live card navigates months in both systems.

### U6 — Persian translation and digits
- **Outcome:** the whole UI speaks Persian when `locale=fa`, including widget names, schemas, errors
  and dates; English output is unchanged. C++ user strings are marked so `lupdate` extracts them.
- **Deps:** U2, U3, U4, U5 (all strings exist).
- **Files:** `translations/meez_fa.ts`, `src/services/{Locale,ClockService}.*`,
  `src/widgets/{WidgetCatalog,SettingsSchema}.cpp`, `src/main.cpp`, `CMakeLists.txt`,
  `qml/**`, `tests/tst_locale.cpp`, `tests/tst_clock.cpp`.
- **Criteria:** R2, R3, R4 (digits/weekday). `tst_locale` loads the built `.qm` and rejects an empty or
  unfinished translation; `tst_clock` keeps the exact English M1 strings and adds Persian equivalents.
  The live picker and settings forms are fully Persian; toggling back reproduces the old strings.

### U7 — RTL pass
- **Outcome:** Persian mirrors the board and widget contents exactly once, and every gesture follows
  the visual direction; English stays LTR.
- **Deps:** U2, U3, U4, U5, U6.
- **Files:** `src/board/GridGeometry.*`, `qml/Main.qml`, `qml/Board.qml`,
  `qml/widgets/*.qml`, `qml/{SettingsPanel,NoteEditor}.qml`, `tests/tst_grid.cpp`,
  `tests/tst_kernel.cpp`, `tests/tst_a11y.cpp`, `tests/CMakeLists.txt`.
- **Criteria:** R5, R12 (no data change). `GridGeometry` gains the visual-to-logical column mapping
  used by drag; arrow keys mirror; the resize handle sits at the inline end; contents use
  `LayoutMirroring`. `tst_grid` pins the involution, `tst_kernel` drags in Persian, and `ctest -R a11y`
  passes for the new controls.

### U8 — Migration, hardening and doc truth
- **Outcome:** v1/v2 configs upgrade and downgrade-rehearse without loss; every doc statement this
  cycle makes false is corrected; the full kernel e2e and walkthrough are green.
- **Deps:** U7.
- **Files:** `src/core/Config.*`, `tests/tst_config.cpp`, `tests/fixtures/config-v1.json`,
  `tests/fixtures/config-v2.json`, `tests/fixtures/config-no-layouts.json`,
  `tests/tst_kernel.cpp`, `README.md`,
  `docs/{00,06,08,10,11,13}-*.md`, `CONVENTIONS.md`, `.brana/ledger.md`.
- **Criteria:** R1, R12. v2→v3→v2→v3 preserves layouts/settings/unknown keys; the kernel e2e covers
  KJ1–KJ8; docs describe M2 as complete and M3 as built, with no false M2-status lines. `docs/13`
  records that config v3 is M3's locale/notes/calendar shape and the plugin platform takes v4.

## 7. Verification contract

- **Verify command:** `cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
  --output-on-failure`.
- **Kernel e2e:** `tests/tst_kernel.cpp`, an offscreen QML integration test using the real `Config`,
  `BoardModel`, `NotesLibrary`, `CalendarService`, `Locale` and the real qrc QML. It walks KJ1–KJ8
  without a compositor; the live Hyprland walkthrough still checks placement, focus and gestures.
- **New tests:** `tst_notes`, `tst_calendar`, `tst_locale`, `tst_kernel` and `tst_a11y`. `tst_a11y` is
  registered in U1 and extended by every unit that adds an interactive control; the existing ten
  binaries remain green. Calendar fixtures live in `tests/fixtures/calendar/`.
- **Definition of done per unit:** verify is green; the unit's criteria are demonstrated by a test or
  the live app; the commit subject carries `[001-m3/Ux]`; the ledger row is terminal. A unit that
  only compiles is not done.
- **Final gate:** release build, live Hyprland walkthrough in §8, the R11 benchmark, and the a11y
  ctest. The walkthrough leaves four screenshots under `specs/001-m3/`: English board, Persian
  mirrored board, Jalali month with events, and the agenda's empty or error state. No NFR is claimed
  without its command's output; no visual claim is made without its screenshot.

## 8. Walkthrough script

Run on the live Hyprland session, release build, with a temporary `XDG_CONFIG_HOME` and
`XDG_DATA_HOME` first, then with the real config.

1. Launch. KJ1: board appears on `name:home`; M2 layout, English, LTR.
2. `F2` → Add widget: Notes, Calendar, Agenda are present. Add Notes. KJ2: one new
   `w_notes_<suffix>.md` exists in the notes directory and the card shows the empty state.
3. Open Notes, write `# Today`, `- [ ] review M3`, save. KJ3: preview renders a heading and a list.
   Quit, relaunch: same content and byte-identical file.
4. Add the fixture `.ics` (one timed, one weekly recurring, one all-day) to the calendar directory.
   Add Agenda. KJ4: next 7 days show the occurrences exactly once, all-day first; no duplicates.
5. Add Calendar. Navigate to the event month; event dots/counts match the agenda; today is outlined;
   select the event day and see its titles.
6. Remove the Notes card. KJ5: file survives. Add Notes again: a second file appears; the first note
   remains in a text editor.
7. `F2` → Language → فارسی. Restart. KJ6: UI is Persian, digits Persian, clock shows Jalali with a
   Persian weekday, agenda labels Persian, board mirrored.
8. In Persian, drag a card from the right edge to the left; resize from the inline end; press arrows.
   KJ7: movement follows the pointer and visual arrows; no mirror double-flip; the layout saved.
9. Make a `.ics` unreadable, then delete it. The agenda shows an error/empty state, not a crash; the
   good calendar file still renders. Restore the file: events return.
10. Try a note in a read-only directory: save shows an error and leaves the old text.
11. Switch to English, restart. KJ8: LTR and English return; note and events unchanged.
12. Migration: launch once with the v2 fixture, move a card so a save happens, confirm layout/settings
    survive and `version` becomes 3; stop the app, remove the three v3 keys and set `"version": 2`,
    launch again, confirm the v2 shape still loads.
13. Hidden-board check: minimize for two minutes; `ps` shows no calendar/notes polling and the clock
    is the only visible timer.
14. Clean up the temporary XDG roots. The real config keeps its dogfood log; the ADR-011 verdict is
    still written on 2027-01-05 and is not replaced by this walkthrough.
