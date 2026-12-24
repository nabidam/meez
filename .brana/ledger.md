# Ledger — cycle 001-m3

Planned 2026-12-23. Verify command: `cmake -S . -B build -G Ninja && cmake --build build &&
ctest --test-dir build --output-on-failure`. A row becomes terminal only in the unit's commit; the
commit subject carries `[001-m3/Ux]`.

| Unit | Status | Date | Outcome |
| --- | --- | --- | --- |
| U1 | done | 2026-12-23 | Walking skeleton: note, event, Persian board |
| U2 | done | 2026-12-23 | Notes lifecycle and editor |
| U3 | done | 2026-12-23 | Calendar ingest |
| U4 | done | 2026-12-23 | Agenda card |
| U5 | done | 2026-12-23 | Calendar month card |
| U6 | done | 2026-12-23 | Persian translation and digits |
| U7 | done | 2026-12-23 | RTL pass |
| U8 | done | 2026-12-23 | Migration, hardening, doc truth |
| F1 | done | 2026-12-23 | Calendar merge dedupe, local time zones, no second clock (U1 review) |
| F2 | done | 2026-12-23 | Config read guard, notes error channels, symlink refusal, watcher truth (U1 review) |
| F3 | done | 2026-12-23 | Link contrast, autolinks, editor recreate, agenda day dependency, locale traps (U1 review) |
| F4 | done | 2026-12-23 | Calendar range honesty: monthView names its materialized window and flags unseen months (branch review) |
| F5 | done | 2026-12-23 | Chevron glyphs, unreadable-note editor, notes watch re-arm, R5 card coverage, four nits (branch review) |
| F6 | done | 2026-12-23 | ctest fails when lupdate extracts a source string the catalogue lacks (branch review) |
| Release | done | 2026-12-23 | M3 shipped: live §8 walkthrough recorded in `docs/14-m3-notes.md`; `main` fast-forwarded and pushed |
| Walkthrough | done | 2026-12-24 | Full §8 re-run on the Release build: all 14 steps pass, including the Persian drag and an event-day selection; report and evidence in `artifacts/m3-walkthrough-2026-12-24/` |

## Measurement

- Planning words: 4631 (`wc -w specs/001-m3/PLAN.md`).
- Units: 8 planned; U1–U8 done. Fix units: F1–F3 from the U1 review, F4–F6 from the branch review, all done.
- Verification: 15 ctest binaries green; `tst_kernel` 21 slots incl. offscreen KJ1–KJ8; v1/v2/no-layouts config fixtures round-trip; `tst_locale` re-runs `lupdate` into a scratch file and fails on drift.
- Active risk modules: UI-heavy, Migration. Hard stops fired: none.
