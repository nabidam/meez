# M3 notes: notes, calendar and the Persian board

M3 landed on 2026-12-23 from [the plan](../specs/001-m3/PLAN.md) as eight units plus six fix units
from two reviews. This page records what it built, how it was verified, and what the live walkthrough
did and did not cover.

## What M3 built

- **Notes.** `NotesLibrary` owns one Markdown file per card, named after the card id
  (`w_notes_<32 hex>.md`). The board creates, reads and writes it, never deletes it, refuses symlinks
  and reports a failed write instead of silently keeping the draft. `NoteEditor` is a modal with a
  live preview; Save is disabled while the draft is clean or the file is unreadable, and a read error
  opens a read-only draft instead of a blank editor that Save would overwrite.
- **Calendar.** `CalendarService` reads `.ics` files or directories read-only, merges multiple paths,
  expands recurrences, and collapses duplicates by `uid` plus `recurrenceId` (all-day by date). Timed
  events are materialized in system local time. Materialization is bounded; `monthView()` reports the
  window it actually covers (`rangeStartIso`, `rangeEndIso`, `outsideRange`) and the card says so
  instead of drawing a month it has not read.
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
- `tst_kernel` walks KJ1–KJ8 offscreen against the real `Config`, `BoardModel`, services and qrc QML,
  including the Persian drag/resize/arrow direction and the English restart that leaves notes and
  `.ics` files byte-identical.
- `tst_calendar` pins dedupe, local time, the bounded window and its honesty flags, all-day ordering,
  and invalid input returning empty instead of today. `tst_notes` pins the error channels and the
  symlink refusal; `tst_config` round-trips the v1/v2/no-layouts fixtures; `tst_grid` pins the
  mirroring involution.
- R11's parse budget holds: the fixture corpus parses in 43 ms against the 250 ms budget.

## Live walkthrough, 2026-12-23

Run on the live Hyprland 0.57.2 session with temporary `XDG_CONFIG_HOME`/`XDG_DATA_HOME` roots and a
throwaway `.ics` corpus, then repeated on a `Release` build for the two visual gates.

| PLAN §8 step | Result |
| --- | --- |
| 1. KJ1: board renders the M2 layout in English and LTR | **pass** — 12×8 board with clock, notes, todo, calendar and agenda |
| 2. Picker → Notes, one `w_notes_<suffix>.md`, empty state | **pass** — picker listed clock/todo/shortcuts/notes/calendar/agenda; the card was created with a 32-hex id and its file appeared |
| 3. Editor writes `# Today` and `- [ ] review M3`; quit/relaunch | **pass** — saved 25 bytes, preview showed the heading and a checkbox row; after relaunch the file hash was unchanged (`ccdbdc7a…`) |
| 4. Fixture `.ics` (timed, weekly, all-day) into the directory, Agenda | **pass** — 24 December "Design review" 10:00, 25 December "Standup" 10:00, 26 December "Offsite day" all-day with no time, each once; within-day ordering is pinned by `tst_calendar` |
| 5. Calendar dots match the agenda, today outlined, day titles | **dots and today pass** — 24/25/26/29 dotted, 23 outlined, day caption present; selecting a specific event day was not repeated live, `tst_calendar` covers the title list |
| 6. KJ5: remove Notes, file survives, re-add makes a second file | **pass** — the card left `config.json`, the file stayed, the second card got its own file and the first remained |
| 7. فارسی + restart → KJ6: Persian UI, digits, Jalali, mirrored board | **pass** — Persian toolbar and labels, Persian digits, `دی ۱۴۰۵`, Persian weekdays, agenda labels Persian, board mirrored |
| 8. In Persian: drag, resize from the inline end, arrows; KJ7 | **arrows and handle pass; drag not re-run live** — `Left` moved the todo card one column to the visual left and the layout saved; the resize handle sits at the inline end (left in `fa`); the drag itself is covered by `tst_kernel`'s Persian drag, and by M2's live gesture pass |
| 9. Unreadable then deleted `.ics`; restore | **pass** — the agenda showed an error row while the other file rendered, deleting both left "No calendar events yet." with no crash, restoring brought the four occurrences back |
| 10. Note in a read-only directory | **pass** — Save failed with "Could not write w_notes_….md: Permission denied", the draft stayed open for retry, and the file on disk kept its hash; Cancel discarded the draft |
| 11. KJ8: back to English, restart, note and events unchanged | **pass** |
| 12. v2 fixture: move a card, version becomes 3, v2 shape loads again | **pass** — the v2 settings (Jalali clock, 12h, seconds, todo title, apps columns) rendered, a keyboard move saved `"version": 3` with `unknownFromM2` and every setting intact, and removing the key back to `"version": 2` loaded the same layout |
| 13. Hidden for two minutes: no polling, clock is the only timer | **pass** — 0.34 % CPU over 120 s and no child processes |
| 14. Clean up the temporary roots | **pass** |

The live session used a synthetic pointer. Card and toolbar clicks, the picker rows and the editor's
Edit button all landed, but the press needed for the §8 drag could not be delivered reliably by the
test session's pointer device, so the drag half of step 8 was not repeated live. Everything the drag
would prove — mirroring, the saved layout, the inline-end handle — is asserted by `tst_kernel`, and the
arrow-key half was verified live.

## Open after M3

- Calendar materialization stays bounded; on-demand expansion for a month outside the window is M4
  work. The card now names the window instead of pretending the month is empty.
- M4 deferrals from the branch review: roving focus across the 42 tab stops, Tab reaching cards behind
  the settings dim, and the full Orca pass.
- ADR-011 is unchanged: the soft 14-day dogfood gate's verdict is still due **2027-01-05**, and M3's
  walkthrough does not replace it.
