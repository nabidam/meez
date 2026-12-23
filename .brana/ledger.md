# Ledger — cycle 001-m3

Planned 2026-12-23. Verify command: `cmake -S . -B build -G Ninja && cmake --build build &&
ctest --test-dir build --output-on-failure`. A row becomes terminal only in the unit's commit; the
commit subject carries `[001-m3/Ux]`.

| Unit | Status | Date | Outcome |
| --- | --- | --- | --- |
| U1 | planned | 2026-12-23 | Walking skeleton: note, event, Persian board |
| U2 | planned | 2026-12-23 | Notes lifecycle and editor |
| U3 | planned | 2026-12-23 | Calendar ingest |
| U4 | planned | 2026-12-23 | Agenda card |
| U5 | planned | 2026-12-23 | Calendar month card |
| U6 | planned | 2026-12-23 | Persian translation and digits |
| U7 | planned | 2026-12-23 | RTL pass |
| U8 | planned | 2026-12-23 | Migration, hardening, doc truth |

## Measurement

- Planning words: `wc -w specs/001-m3/PLAN.md` (to be recorded at the first unit commit).
- Units: 8 planned. Fix units: none yet.
- Active risk modules: UI-heavy, Migration. Hard stops fired: none.
