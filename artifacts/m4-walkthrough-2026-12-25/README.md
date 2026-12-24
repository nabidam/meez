# M4 release preflight — 2026-12-25

No-GUI checks run from the Release build on branch `002-m4`, at version `0.1.0`.

- `tarball-listing.txt`: `tar -tzf build-rel/meez-0.1.0.tar.gz`. The archive root is
  `meez-0.1.0/`; it contains `bin/meez`, the desktop entry, AppStream metainfo, icon and the
  MIT/Apache/Vazirmatn OFL texts.
- `meez-version.txt`, `meez-version-exit.txt`: `bin/meez --version` from the extracted temporary
  prefix, with temporary `XDG_CONFIG_HOME`/`XDG_DATA_HOME`.
- `meez-doctor.txt`, `meez-doctor-exit.txt`: `bin/meez doctor` in the same roots. No Hyprland
  session, so compositor checks are skips; missing config/data dirs are warns; fonts is ok; exit 0.
- `appstreamcli-validate.txt`: validation of the installed metainfo.
- `tst_kernel.txt`: Release `tests/tst_kernel`, 36 passed, 0 failed (KJ1–KJ7 included).
- `tst_doctor-perfBudget.txt`, `tst_calendar-perfBudget.txt`: Release budget functions.
- `prefix-path.txt`, `xdg-root.txt`: the temporary roots used above (scratch, not a user config).

Not run here: the live Hyprland §8 walkthrough and the Orca/AT-SPI pass. Both need the owner's live
session; this desk has no display. They remain the owner gate, and U9's ADR-011 verdict is due
2027-01-05. No Flatpak, Nix, `v1.0.0`, or Orca-pass claim is made.
