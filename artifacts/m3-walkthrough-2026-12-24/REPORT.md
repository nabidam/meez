# M3 release walkthrough — 2026-12-24

Build: `cmake -S . -B build-rel -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-rel`
Binary: `/mnt/data/projects/hyprboard/build-rel/meez`
Session: Hyprland 0.57.2, board on `name:home`, `[0,0] 2560x1440` fullscreen.
Isolation: temporary `XDG_CONFIG_HOME` / `XDG_DATA_HOME` under `/tmp/opencode/m3check`;
the real `~/.config/meez/config.json` was never opened for writing.
UI driving: AT-SPI actions for buttons; a uinput pointer for card/picker hits.

## Fixture note

`tests/fixtures/calendar/*.ics` are dated January 2027. Today is 24 Dec 2026, so
those files fall outside the agenda's 24–30 Dec window. For steps 4, 9 and 12 the
walkthrough therefore used derived copies dated 24–31 Dec (`current-week.ics`,
`current-week-b.ics`: Design review 24 Dec 10:00, Standup weekly from 24 Dec 14:00
count 3, all-day Offsite day 24 Dec, Retro 28 Dec 16:30), plus the unmodified
`weekly.ics` and `all-day.ics` for January month navigation. This is a deviation
from "add the fixture files verbatim" and is stated here rather than hidden.

## Steps

1. **PASS** — Launched the release binary with the temp roots. Board appeared on
   `name:home`, fullscreen `[0,0] 2560x1398`, English LTR, M2 layout (clock, Todo,
   Apps), 24h clock. Evidence: `shots/step1-kj1.png`.
2. **PASS** — `F2` then Add widget listed Clock, Todo, Shortcuts, Notes, Calendar,
   Agenda (`shots/step2-picker.png`, `shots/step4-picker.png`). Added Notes: one
   new `w_notes_2b369cf1bd73453abbadb3d43c33efc5.md` appeared, 0 bytes, card showed
   `This note is empty.` / `Write`. Evidence: `shots/step2-notes.png`.
3. **PASS** — Typed `# Today`, `- [ ] review M3`, saved. Preview rendered a heading
   and a list. File 23 bytes, sha256
   `8187dcc81e4898201f7bb0c10302d0b9b44aad793418397103fdd492ff3256a2`.
   After a stop/relaunch the same bytes render the same preview and the hash is
   unchanged (the relaunch capture re-created the recorded 23 bytes exactly after
   the temp root had been cleaned). Evidence: `shots/step3-typed.png`, `shots/step3-preview.png`,
   `shots/step3-relaunch.png`, `logs/step3-note.txt`.
4. **PASS** — Added the three event kinds (one timed, one weekly recurring, one
   all-day) and an Agenda card. Badge `4`: Thu 24 Dec shows `Offsite day` first
   (all-day), then `10:00 Design review`, `14:00 Standup`; Mon 28 Dec `16:30 Retro`.
   A byte-identical duplicate `.ics` left the agenda pixel-identical (image diff
   bbox `None`). Evidence: `shots/step4-agenda.png`,
   `shots/step4-duplicate.png`.
5. **PASS** — Added Calendar, navigated December 2026 and January 2027. December
   dots: 24 (`· 3`), 28, 31; today 24 is outlined. Selecting 24 shows
   `Offsite day`, `10:00 Design review`, `14:00 Standup`. January dots: 4, 7, 8,
   11, 18, 25; selecting 4 Jan shows `12:30 Weekly sync`. Evidence:
   `shots/step5-calendar.png`, `shots/step5-dec24.png`,
   `shots/step5-january.png`, `shots/step5-jan4.png`,
   `logs/step5-calendar.txt`.
6. **PASS** — Removed the Notes card with `F2` → select → `Delete`. The `.md` file
   survived untouched (same 23 bytes, same sha256). Adding Notes again created a
   second file `w_notes_456d849d732948baa08b90eaae82f5aa.md` (0 bytes) while the
   first note stayed on disk. Evidence: `shots/step6-removed.png`,
   `shots/step6-second-note.png`, `logs/step6-before.txt`,
   `logs/step6-after-remove.txt`.
7. **PASS** — Switched to `fa` from the toolbar and restarted. UI is Persian,
   digits Persian, clock reads `پنجشنبه، ۳ دی ۱۴۰۵ · شمسی`, agenda title `برنامه`
   with `پنجشنبه، ۳ دی` / `دوشنبه، ۷ دی`, and the board is mirrored (clock right,
   calendar left, resize handles at the inline end). Evidence:
   `shots/step7-persian.png`, `shots/step7-toast.png`.
8. **PASS** — In Persian dragged the clock card from the right edge to the left:
   `col 0 → 6` (row 6). Resized from the inline end (bottom-left) 3 → 2 columns and
   the visual right edge stayed put (`col 5`). `Left` moved it visually left
   (`col 6`), `Right` moved it visually right (`col 5`); no mirror double-flip.
   `Done` persisted; the restart in step 11 kept `(5,6,2x2)`. Evidence:
   `shots/step8-dragging.png`, `shots/step8-resized.png`,
   `shots/step8-left.png`, `shots/step8-right.png`,
   `shots/step8-done.png`, `logs/step8-layout.txt`.
9. **PASS** — `chmod 000 current-week.ics`: agenda showed
   `فایل تقویم خوانده نشد: /tmp/.../current-week.ics` while the other file still
   rendered `۱۶:۳۰ Retro`; no crash. Deleting that file cleared the error and kept
   Retro. Deleting both gave the empty state `در روزهای پیشرو چیزی نیست.` with
   badge `۰`. Restoring both brought all four events back (badge `۴`). Evidence:
   `shots/step9-error.png`, `shots/step9-partial.png`,
   `shots/step9-empty.png`, `shots/step9-restored.png`.
10. **PASS** — Made the empty note file read-only, typed a draft, pressed Save.
    Editor showed `ذخیره نشد: Existing file /tmp/.../w_notes_456d….md is not writable`,
    the draft stayed in the editor, and the file stayed 0 bytes
    (`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`).
    Cancel discarded the draft and the card returned to the empty state. Evidence:
    `shots/step10-error.png`, `shots/step10-cancelled.png`,
    `logs/step10-hash.txt`.
11. **PASS** — Switched back to English and restarted. LTR and English returned,
    the persisted Persian layout survived, note hashes are still
    `8187dcc8…` / `e3b0c442…`, and the agenda still shows 4 events. Evidence:
    `shots/step11-english.png`, `shots/step11-toast.png`.
12. **PASS** — Launched once with `tests/fixtures/config-v2.json`: 12h clock
    `03:15:39 PM`, Jalali-only date line, `Today's tasks`, 4-column Apps. Moving a
    card saved `"version": 3` while keeping `unknownFromM2` and
    `future_key: 42`. Stopped, removed `locale`/`notes`/`calendar` and set
    `"version": 2`; relaunch loaded the same v2 shape (the save omits defaulted
    keys, so those three were already absent). Evidence: `shots/step12-v2.png`,
    `shots/step12-v3-saved.png` (screenshot of the saved board),
    `shots/step12-v2-reload.png`, `logs/config-v3-migrated.json`.
13. **PASS** — Moved the board to `special:hidden` for 120 s. `ps`/`/proc`:
    0 child processes, 12 threads before and after, CPU 35 ticks / 120 s =
    0.29 %, i.e. the clock ticks and nothing polls. Evidence:
    `logs/step13-idle.txt`.
14. **PASS** — Stopped the app and removed the temporary XDG roots
    (`/tmp/opencode/m3check/{config,data}`, `/tmp/opencode/m3check2`). The real
    config is untouched: `/home/navid/.config/meez/config.json`, 2474 bytes,
    mtime `2026-12-23 23:37:02`, sha256 `0cb339b6…`, dogfood log still present.
    Evidence: `logs/step14-cleanup.txt`.

## Observations (not checklist failures)

- A v3 save drops `locale`, `notes` and `calendar` when they hold default values;
  the reload applies the same defaults, so the board round trips.
- AT-SPI day names mix scripts (`پنجشنبه, ۳ دی, امروز, 3 رویداد`); the rendered UI
  itself is fully Persian.
- Calendar month dots after deleting the December files still showed January
  fixture days; the agenda error and empty states were the step-9 criteria.
- Clicking a card body while *not* in edit mode opens the note editor, so card
  selection was done by entering `F2` mode first (or with Tab).
