# Conventions

Meez is Qt 6.8/C++20/QML, built with CMake. The board model is the single source of truth; `qml/`
holds no business logic and `src/` holds no visual constants.

**Build and verify.** `cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
--output-on-failure`. Every unit ends green. New test binaries are registered in
`tests/CMakeLists.txt` and run with `QT_QPA_PLATFORM=offscreen`. Tests that touch user files set
`XDG_CONFIG_HOME`/`XDG_DATA_HOME` to a `QTemporaryDir`.

**Naming.** C++ classes are PascalCase, functions and variables camelCase, members `m_`. Files match
the class (`NotesLibrary.h/.cpp`). QML files are PascalCase; widget cards live in `qml/widgets/` and
end in `Card.qml`. Config keys are camelCase inside lower-case objects (`"notes": { "directory": … }`).
Requirement IDs are `R1…`; units are `U1…`; kernel steps are `KJ1…`.

**Errors.** Never overwrite a file that could not be read or parsed. A user-visible failure returns
`false`/an empty value and sets a message on the service, which the card renders; a config that exists
but cannot be parsed is reported and left in place, and `save()` refuses while `isLoaded()` is false.
Writes are atomic (`QSaveFile`). Unknown config keys and unknown widget settings survive a save. Paths
from config are absolute or `~`-prefixed; relative and traversal paths are refused.

**Data ownership.** The board owns no file it did not create: removing a Notes, Calendar or Agenda
card deletes nothing, and a locale switch or config migration leaves every pre-existing note
byte-identical. `.ics` input is read-only — the app never writes, renames or deletes a calendar file.
A Notes id is `[A-Za-z0-9_-]+`; anything else is refused rather than resolved against the notes
directory.

**Language.** Every user-facing string goes through the catalogue: `tr()` in C++, `qsTr()` in QML, and
`QCoreApplication::translate()` with an explicit context where a descriptor stores the source text.
`lupdate` runs when a string is added, and `translations/meez_fa.ts` ships with no empty or
`unfinished` entry (`tst_locale` fails on one). Persian digits are converted at render time only:
stored JSON, Markdown and `.ics` content is never digit-converted. A locale change applies on restart,
and no widget keeps a translated string across it.

**Direction.** `GridGeometry` is the only mirror of logical columns; cards, toolbar, panels and editor
mirror their own contents with `LayoutMirroring`, and the application layout direction stays LTR so
nothing is flipped twice. Drag, resize and arrow keys convert visual to logical through
`GridGeometry::logicalColumn()`/`logicalStep()`.

**Tests.** One binary per unit. Pure math and formatting are static functions so they can be pinned
without a window. File services use temporary directories and QSignalSpy for watcher signals. The
kernel e2e is `tst_kernel` and uses the real QML resources offscreen. The full accessibility pass is
M4, but `tst_a11y` ships in U1: new controls declare `Accessible.role` and `Accessible.name` and
`ctest -R a11y` checks them from the unit that adds them.

**Commits.** One unit per commit, conventional subject with the cycle-qualified id, e.g.
`feat: notes lifecycle and editor [001-m3/U2]`. The ledger row is terminal in that commit; no SHA is
recorded. Never implement on `main` uninvited; the cycle branch comes first.

**Docs.** A change that makes a living doc false patches the statement in the same cycle. Decisions
are recorded in `docs/08-decisions.md`; a decision that needs more history goes to
`docs/adr/NNN-title.md`. Current truth stays in `README.md`, `docs/06-architecture.md` and
`DESIGN.md`.
