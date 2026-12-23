# Ledger — cycle 001-m3

Planned 2026-12-23. Verify command: `cmake -S . -B build -G Ninja && cmake --build build &&
ctest --test-dir build --output-on-failure`. A row becomes terminal only in the unit's commit; the
commit subject carries `[001-m3/Ux]`.

| Unit | Status | Date | Outcome |
| --- | --- | --- | --- |
| U1 | done | 2026-12-23 | Walking skeleton: note, event, Persian board |
| U2 | done | 2026-12-23 | Notes lifecycle and editor |
| U3 | planned | 2026-12-23 | Calendar ingest |
| U4 | planned | 2026-12-23 | Agenda card |
| U5 | planned | 2026-12-23 | Calendar month card |
| U6 | planned | 2026-12-23 | Persian translation and digits |
| U7 | planned | 2026-12-23 | RTL pass |
| U8 | planned | 2026-12-23 | Migration, hardening, doc truth |
| F1 | done | 2026-12-23 | Calendar merge dedupe, local time zones, no second clock (U1 review) |
| F2 | done | 2026-12-23 | Config read guard, notes error channels, symlink refusal, watcher truth (U1 review) |
| F3 | done | 2026-12-23 | Link contrast, autolinks, editor recreate, agenda day dependency, locale traps (U1 review) |

## Measurement

- Planning words: 4631 (`wc -w specs/001-m3/PLAN.md`).
- Units: 8 planned; U1–U2 done. Fix units: F1–F3 done (from the U1 review).
- Active risk modules: UI-heavy, Migration. Hard stops fired: none.
