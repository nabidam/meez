# M3 notes: notes, calendar and the Persian board

M3 landed on 2026-12-23 from [the plan](../specs/001-m3/PLAN.md) as eight units plus six fix units
from two reviews. This page records what it built, how it was verified, and what the live walkthrough
covered.

## What M3 built

- **Notes.** `NotesLibrary` owns one Markdown file per card, named after the card id
  (`w_notes_<32 hex>.md`). The board creates, reads and writes it, never deletes it, refuses symlinks
  and reports a failed write instead of silently keeping the draft. `NoteEditor` is a modal with a
  live preview; Save is disabled while the draft is clean or the file is unreadable, and a read error
  opens a read-only draft instead of a blank editor that Save would overwrite.
- **Calendar.** `CalendarService` reads `.ics` files or directories read-only, merges multiple paths,
  expands recurrences, and collapses duplicates by `uid` plus `recurrenceId` (all-day by date). Timed
  events are materialized in system local time. Materialization is bounded; M3's `monthView()`
  reported the window it actually covers (`rangeStartIso`, `rangeEndIso`, `outsideRange`) and the
  card named it instead of drawing a month it had not read. M4/U5 replaced that sentence with
  on-demand expansion of a far month (see `docs/06-architecture.md`).
- **Cards.** `AgendaCard` lists 1–14 days with all-day rows first and no time on them; `CalendarCard`
  draws a Gregorian or Jalali month, event dots, the selected day's titles, today's outline, and
  mirrored chevrons.
- **Locale and direction.** `Locale` carries `en`/`fa`, Persian digits, the Jalali date line with a
  Persian weekday, and the translator. The app window stays `Qt::LeftToRight`; `GridGeometry` owns
  mirroring (`visualColumn`, `logicalColumn`, `logicalStep`) and each surface mirrors once, so card
  drags, arrow keys, resize handles and note-preview links follow the visual direction.
- **Config v3.** `locale`, `notes.directory` and `calendar.paths` are M3's shape. A v1 `"layout"` file
  and a v2 keyed-layouts file migrate in memory; the next save writes version 3 without dropping a
  layout, a setting or an unknown top-level key, and absent v3 keys are resolved with defaults rather
  than written just to be read.
- **Build truth.** `tst_locale` re-runs `lupdate` into a scratch file and fails when the catalogue and
  the sources disagree in either direction, so a new string cannot ship untranslated.

## Verification

- The cycle verify command builds clean and 15 ctest binaries pass, in the default build and again in
  a `Release` build: `config`, `grid`, `board`, `usage`, `platform`, `settings`, `clock`, `locale`,
  `snippet`, `calendar`, `kernel`, `a11y`, plus the rest.
- `tst_kernel` walks the M3 journey offscreen against the real `Config`, `BoardModel`, services and
  qrc QML (the slots are now named `m2…`/`m3…`; M4 adds `kj1…`–`kj7…`), including the Persian
  drag/resize/arrow direction and the English restart that leaves notes and `.ics` files
  byte-identical.
- `tst_calendar` pins dedupe, local time, the bounded window and its honesty flags, all-day ordering,
  and invalid input returning empty instead of today. `tst_notes` pins the error channels and the
  symlink refusal; `tst_config` round-trips the v1/v2/no-layouts fixtures; `tst_grid` pins the
  mirroring involution.
- R11's parse budget holds: the fixture corpus parses in 43 ms against the 250 ms budget.

## Live walkthrough, 2026-12-24

Re-run to completion on the live Hyprland 0.57.2 session, against a `Release` build
(`build-rel/meez`) with temporary `XDG_CONFIG_HOME`/`XDG_DATA_HOME` roots. All fourteen PLAN §8
steps passed. Full report and evidence, 38 screenshots and 9 logs:
[artifacts/m3-walkthrough-2026-12-24/REPORT.md](../artifacts/m3-walkthrough-2026-12-24/REPORT.md).

| PLAN §8 step | Result |
| --- | --- |
| 1. KJ1: board renders the M2 layout in English and LTR | **pass** — fullscreen on `name:home`, English LTR, M2 layout |
| 2. Picker → Notes, one `w_notes_<suffix>.md`, empty state | **pass** — picker listed all six cards; Notes created `w_notes_2b369….md`, 0 bytes, card read "This note is empty." |
| 3. Editor writes `# Today` and `- [ ] review M3`; quit/relaunch | **pass** — 23 bytes, sha256 `8187dcc8…`; relaunch rendered the same heading and list with the hash unchanged |
| 4. Fixture `.ics` (timed, weekly, all-day) into the directory, Agenda | **pass** — badge 4; 24 December "Offsite day" all-day first, then `10:00 Design review`, `14:00 Standup`; 28 December `16:30 Retro`; a duplicate `.ics` left the agenda pixel-identical |
| 5. Calendar dots match the agenda, today outlined, day titles | **pass** — December dots 24 (`· 3`), 28, 31, today 24 outlined; selecting 24 listed the three titles. January dots 4/7/8/11/18/25; 4 January listed `12:30 Weekly sync` |
| 6. KJ5: remove Notes, file survives, re-add makes a second file | **pass** — removed card, file untouched at 23 bytes and the same hash; re-add made `w_notes_456d….md` and the first note stayed |
| 7. فارسی + restart → KJ6: Persian UI, digits, Jalali, mirrored board | **pass** — Persian UI and digits, `پنجشنبه، ۳ دی ۱۴۰۵ · شمسی`, agenda `برنامه` with Persian weekdays, board mirrored |
| 8. In Persian: drag, resize from the inline end, arrows; KJ7 | **pass** — drag `col 0 → 6`; resize from the inline end 3 → 2 columns kept the visual right edge (`col 5`); `Left` → `col 6`, `Right` → `col 5`; no double flip, saved layout persisted through the step 11 restart |
| 9. Unreadable then deleted `.ics`; restore | **pass** — `chmod 000` showed `فایل تقویم خوانده نشد: …current-week.ics` while the other file rendered; deleting it cleared the error; deleting both showed `در روزهای پیشرو چیزی نیست.` and badge `۰` with no crash; restore brought the four events back |
| 10. Note in a read-only directory | **pass** — Save showed `ذخیره نشد: Existing file … is not writable`, draft stayed, file stayed 0 bytes (`e3b0c442…`); Cancel discarded the draft |
| 11. KJ8: back to English, restart, note and events unchanged | **pass** — LTR and English returned, the Persian layout survived, both note hashes unchanged, four events |
| 12. v2 fixture: move a card, version becomes 3, v2 shape loads again | **pass** — v2 fixture rendered the 12h clock (`03:15:39 PM`), `Today's tasks` and 4-column Apps; a move saved `"version": 3` keeping `unknownFromM2` and `future_key: 42`; `"version": 2` reloaded the v2 shape |
| 13. Hidden for two minutes: no polling, clock is the only timer | **pass** — on `special:hidden` for 120 s: 0 child processes, 12 threads throughout, 35 CPU ticks = 0.29 % |
| 14. Clean up the temporary roots | **pass** — app stopped, temp roots removed, real config untouched (2474 bytes, sha256 `0cb339b6…`, dogfood log present) |

One fixture deviation, stated rather than hidden: `tests/fixtures/calendar/*.ics` are dated January
2027, so they cannot appear in the 24–30 December agenda window. Steps 4, 9 and 12 used derived copies
dated 24–31 December, and the unmodified `weekly.ics`/`all-day.ics` drove the January month
navigation. Observations from the run, none of them checklist failures: a v3 save drops `locale`,
`notes` and `calendar` while they hold defaults (the reload applies the same defaults); AT-SPI day
names mix scripts while the rendered UI is fully Persian; January dots stayed after the December files
were deleted; and clicking a card body outside edit mode opens the note editor, so selection was done
in `F2` mode or with Tab.

This run supersedes the 2026-12-23 pass, which left the card drag and the event-day selection
unexercised; both are now checked live. The earlier pointer-injection limit did not recur.


## Open after M3

- Calendar materialization stays bounded; M4/U5 now expands a month outside the window on demand
  from the same files, caches it, and invalidates it through the existing watcher revision. The card
  no longer names the window.
- M4 deferrals from the branch review: roving focus across the 42 tab stops, Tab reaching cards behind
  the settings dim, and the full Orca pass. M4/U7 closed the first two offscreen and M4's live §8
  walkthrough ran the Orca pass on 2026-12-25.
- ADR-011 is unchanged: the soft 14-day dogfood gate's verdict is still due **2027-01-05**, and M3's
  walkthrough does not replace it.
