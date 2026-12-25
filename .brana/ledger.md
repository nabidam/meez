# Ledger — cycle 002-m4

Planned 2026-12-24. Verify command: `cmake -S . -B build -G Ninja && cmake --build build && ctest
--test-dir build --output-on-failure`. A row becomes terminal only in the unit's commit; the commit
subject carries `[002-m4/Ux]`. Branch: `002-m4`. Units with no row have not started; `git log
--grep "\[002-m4/Ux\]"` is the authority.

| Unit | Status | Date | Outcome |
| --- | --- | --- | --- |
| U1 | done | 2026-12-24 | Walking skeleton: live weather card and doctor verdict |
| U2 | done | 2026-12-24 | Command card and service |
| F1 | done | 2026-12-24 | Weather: total timeout, shared expectCurrent suite with canary, superseded reply honesty (U1 review) |
| F2 | done | 2026-12-24 | Command: hidden board kills the running group; byte-capped validation is visible (U2 review) |
| U3 | done | 2026-12-24 | Weather hardening, aging, honest states, per-card cache ownership |
| U4 | done | 2026-12-24 | Doctor complete: live checks, probe deadline, read-only config |
| F3 | done | 2026-12-24 | Doctor fixtures re-derived from scrubbed live hyprctl captures (U4) |
| U5 | done | 2026-12-24 | Calendar on-demand expansion with cache and invalidation |
| U6 | done | 2026-12-24 | Complete install set, CPack TGZ, AUR template, embedded Vazirmatn, fonts check |
| U7 | done | 2026-12-24 | Accessibility: named controls, roving day grid, settings focus trap, accessible-tree test |
| F4 | done | 2026-12-25 | Boundary grid expansion for R9; tarball path truth (branch review) |
| U8 | done | 2026-12-25 | KJ1–KJ7 offscreen, Release preflight evidence, docs corrected; live §8 + Orca pending owner |
| F5 | done | 2026-12-25 | M4 notes state the 5 s command timeout the code enforces (U8 doc truth) |
| F6 | done | 2026-12-25 | Accessible weather summary and Persian event counts pinned (owner walkthrough) |
| F7 | done | 2026-12-25 | Services gated on workspace exposure; stale-tarball rule (live step 5) |
| F8 | done | 2026-12-25 | Startup exposure race closed; command quoting documented (live step 5) |
| Release | done | 2026-12-25 | M4 walked live on the Release tarball after F6–F8; step 5 clean; merged to `main` |
| F9 | done | 2026-12-25 | Doc truth: README, 00, 06, ROADMAP and the 08/10/14 notes record the passed live walkthrough |

## Measurement

- Planning words: 5092 (`wc -w specs/002-m4/PLAN.md`).
- Units: 9 planned; U1–U8 done. U9 (ADR-011 verdict) is due 2027-01-05 and has not run.
- Fix units: 9. F1/F2 from the immediate weather and command reviews, F3 plan-conformance
  (live doctor fixtures), F4/F5 from the batched branch review and doc truth, F6–F8 from the live
  walkthrough (accessible summary, workspace exposure, startup exposure race), F9 the walkthrough
  doc-truth pass.
- Agent invocations: 18 — 8 unit implementers, 3 reviewers, 7 fix implementers; F5 was a controller
  edit.
- Active risk modules: UI-heavy, External system (Open-Meteo), Operator surface (doctor).
  Hard stops fired: none. Exceptional: the first walked archive was stale (built before U7/F4/U8),
  so CONVENTIONS "Packaging" now requires a tarball built from the release commit with its hash
  recorded.
