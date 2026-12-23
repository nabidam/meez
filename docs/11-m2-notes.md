# M2 notes

Working notes for edit mode. Decisions live in [08 - Decisions](08-decisions.md); the grid rules are
in [06 §6](06-architecture.md#6-grid-model). This file records what is built, what is not, and what
still needs a live check.

## What M2 adds

| Area | State |
| --- | --- |
| Edit mode | `F2` toggles; cards dim, get a selection border, and an overlay takes the pointer. `Esc` exits. |
| Move | Drag a card; the ghost follows, the drop snaps to a cell, collisions are rejected and the ghost animates back. |
| Resize | Bottom-right handle, snapped on release, minimum spans from the widget catalogue, collisions rejected. |
| Keyboard | Arrows move, `Alt`+arrows resize, `Tab`/`Shift+Tab` cycle cards, `Delete` removes, `Ctrl+D` duplicates. |
| Picker | Toolbar → **Add widget**; built-ins come from `WidgetCatalog`. A card is added at the first free cell or a toast explains there is no room. |
| Persistence | Every accepted mutation debounces 300 ms and writes `config.json` atomically through `QSaveFile`. Quit flushes again. |
| Breakpoints | Narrow boards use a 6×8 layout, wide boards 12×8. Layouts are stored under `"12x8"` and `"6x8"`. |

The board is dimmed and the overlay sits **above** the widget contents, so a drag never presses a
button inside a card. That is the Nisfere pattern recorded in 06 §6.2.

## Config shape and migration

`config.json` now carries layouts keyed by column count:

```json
{
  "version": 2,
  "window": { "mode": "maximized" },
  "layouts": {
    "12x8": [ { "id": "clock", "type": "clock", "col": 0, "row": 0,
                "colSpan": 6, "rowSpan": 2, "settings": {} } ],
    "6x8":  [ ]
  }
}
```

`version: 1` files with one `"layout"` array are migrated in memory on load and rewritten in the new
shape on the next save. The file stays hand-editable; the UI never owns state the file cannot express.

The 6×8 layout is normally absent until the board is actually narrow. When it is first needed it is
derived from the wide layout in reading order at each widget's **minimum** span, then stored, so
switching back and forth is stable. A curated default 6×8 preset is not written yet; derivation is
deliberately minimal, not a claim that the narrow board is well composed.

## What is not in M2 yet

- **Widget descriptors as a model.** `WidgetCatalog` is a static list; the picker reads
  `BoardModel::catalog()`. It is enough for three built-ins and has no extension point. That stays
  for v1.0; the v1.1 registry replaces it behind the same picker interface (ADR-013).
- **Tidy / auto-arrange.** Collision is reject-only, as decided.
- **Edge and centre snapping.** Drops snap to the grid only; the "snap to edges first" note in
  06 §6.2 is not implemented, and with zero workspace gaps an "edge" is the grid edge anyway.
- **Tab order by geometry.** Tab follows model order, which is layout order after a reset but not
  after every move. A geometry sort is a later polish item.
- **RTL editing.** `GridGeometry` mirrors cell rects and the drag column conversion honours
  `grid.mirrored`, but M2 had no locale plumbing to turn mirroring on. M3's `Locale` and language
  switch do (R5), so this gap is closed there, not here.
- **Automated drag/resize tests.** The model's move/resize/collision rules are unit-tested; M2 checked
  the QML gesture path by rendering edit mode offscreen and by hand. M3's `tst_kernel` now drives
  drag, resize and arrow keys offscreen in both languages (KJ7).

## Testing

- `ctest` ran ten binaries when M2 shipped (`tst_board` covers collision rejection, clamping,
  minimum spans, duplication, insertion, removal, breakpoint switching, settings replacement and the
  layouts object); M3 adds five more, for 15.
- `tst_settings` covers the schema subset: parsing every type, rejected types and bad defaults,
  non-mutating defaults, required values, invalid enum/colour/number input, unknown-key preservation
  through `BoardModel::setWidgetSettings`, and that each built-in schema is valid and still defaults
  to the M1 output.
- `tst_clock` pins the default 24h-with-seconds, 12h, Gregorian and Jalali strings, and that one tick
  advances the single shared timer. `tst_todo` adds the per-card filter: hidden rows, no file write,
  and that a tick or an add still maps to the right source row.
- `tst_config` covers the legacy `layout` migration and a two-key layouts round trip, now with a
  settings object that keeps an unknown key.
- Offscreen renders at 1920×1080 were inspected for the wide board and for edit mode. A 796×796
  render exercised the 6-column breakpoint and the derived minimum layout.

## Live walkthroughs, 2026-12-23

The board owner exercised the editor on the live Hyprland session, then re-ran the edges that the
first pass did not cover.

| Check | Result |
| --- | --- |
| `F2` toggles edit mode | **pass** |
| `Esc` leaves edit mode; title stays `Meez` and the `^Meez$` rule keeps matching | **pass** |
| Resize handle changes a card's span | **pass** |
| Resize stops at the catalogue minimum (clock 2×1, todo 3×3, shortcuts 3×2) | **pass** |
| Adding a widget from the picker works | **pass** |
| Removing a card works | **pass** |
| Dragging a card by its body does not press anything inside it | **pass** |
| A colliding drop is rejected, the ghost animates back, and the layout is unchanged | **pass** |
| Narrow window: the 6×8 layout appears and widening restores the 12×8 arrangement | **pass** |
| Layout survives quit and restart | **pass** |

All M2 gesture and persistence checks are now observed, not assumed.

## Settings forms, 2026-12-23

Built. `WidgetDescriptor` carries a `settingsSchema` (06 §7) and `WidgetCatalog::schemaFor(type)`
parses it once into a `SettingsSchema` (`src/widgets/SettingsSchema.*`), holding only the
[13 §7](13-plugin-platform.md#7-settings-schema-lite) subset: `type`, `title`, `description`,
`default`, `required`, `minimum`, `maximum`, `maxLength`, `values`. One parser and one validator serve
both the model and the form; a bad schema is refused, not guessed at.

- **Defaults are read-only.** `BoardModel::settingsValues()` and the new `settings` role return the
  schema defaults merged over the stored object. Nothing is written by opening the form or loading
  the board. Keys the schema does not know stay on the instance and survive a save.
- **One write path.** `BoardModel::setWidgetSettings(index, values)` replaces the whole settings
  object, validates through the same schema, rejects a bad index or value without changing anything,
  keeps `id`/`type`/rect and every other card, and emits `dataChanged` for that row plus
  `layoutEdited`, so the existing 300 ms debounce still owns the file write. Duplication and
  breakpoint switching copy settings exactly as before.
- **One generated form.** `qml/SettingsPanel.qml` renders `settingsFields(index)`: text/number field,
  boolean toggle, enum pills, and a hex field with a preview swatch for `color`. Errors come from
  `settingsErrors(index, values)` per key and show inline. It is created only while open, sits above
  the overlay (10), toolbar (300) and picker (400) at z 500, keeps Tab inside its `FocusScope`, scrolls
  when tall, and `Esc`/`Cancel` discard the working copy. `Esc` order is settings → picker → edit mode.
  `Enter` on the selected card and the gear badge both open it; every control carries
  `Accessible.name`.
- **Per-card behaviour.** Clock: `format` (24h/12h), `seconds`, `calendar` (both/gregorian/jalali),
  formatted per card while one host timer still ticks every clock (`clock.revision` plus
  `clock.timeText()`/`dateText()`). Todo: `title` and `showCompleted`, filtered through a per-card
  `TodoFilterModel` proxy so ticking and adding still write the right todo line. Shortcuts: `title`
  and `columns` 2–6, which affects only that card's tile grid; leaving `columns` unset keeps the
  width-based automatic count.
- **Defaults reproduce M1**: 24h with seconds, both calendars, `Todo`, `Apps`, automatic columns.
  `tst_clock` and `tst_settings` pin that.

Trimmed on purpose: no colour-dialog dependency (hex + swatch), text fields trim surrounding
whitespace, and clearing an optional non-string field means "unset", so its default applies again.
Field order follows `QJsonObject`'s key order, so a form lists fields alphabetically ("Calendar"
before "Time format"); a per-field `order` key is not in the subset.
The form labels are the schema titles; `SettingsPanel.qml` has no widget-specific code, so a fourth
built-in with a schema needs no QML here. Still true: no registry, no `QQmlComponent` package
loading, no custom settings QML, and settings stay inside layout entries. Config stayed version 2
through M2; M3's version 3 adds `locale`, `notes` and `calendar` beside the layouts.

Observed offscreen (software backend, 1280×800): the panel for a clock (enum pills + toggle), for
shortcuts (empty integer = automatic, description shown) and for todo; a bogus enum value shows the
inline message and Save refuses to write; `Save` then updates the card live (the clock gained
seconds without reopening); `title` and `showCompleted` retitled the todo card and hid its completed
row; `columns: 6` redrew only the shortcuts grid.

### Live walkthrough, 2026-12-23 (settings)

The board owner ran the form on the live Hyprland session. Every check passed:

| Check | Result |
| --- | --- |
| `F2` → select → both the gear badge and `Enter` open the form | **pass** |
| `Esc` closes the form, then the picker, then edit mode; `F2`/`Delete` do nothing while open | **pass** |
| `Tab`/`Shift+Tab` wrap inside the panel and never reach the board | **pass** |
| Gear is reachable by mouse on every card, including the clock under the toolbar | **pass** |
| Save survives a restart; Cancel discards; opening a form leaves `config.json` untouched | **pass** |
| Clock 12h/24h, seconds and per-card Gregorian/Jalali; two clocks tick together | **pass** |
| Todo `showCompleted` off, ticking a visible row and adding keep `todo.md` honest | **pass** |
| Shortcuts `columns` 6 vs empty changes only that card's grid | **pass** |
| Screen reader reads the gear, field titles and Save/Cancel | **pass** |

M2 is now complete in code, docs and on the live session; the ADR-011 gate remains open.

## Plugin-platform decision, 2026-12-23

Two external reviews of the v1.1 platform are in: [review A](../research/plugin-review-a.md) and
[review B](../research/plugin-review-b.md), both **GO WITH CHANGES**. The settled scope is
[13 - Plugin platform](13-plugin-platform.md) and [ADR-013](08-decisions.md#adr-013-third-party-widgets-tier-2-first-no-sandbox-claim):
Tier 2 only in v1.1, `apiVersion: 0`, concrete permissions, local install, no index, no secrets, no
`runCommand`, and a shared `QQmlEngine`. v1.1 does not start until v1.0 ships and the ADR-011 gate
passes plus 30 days of use.

The settings unit was the next implementation step after the platform decision. It implements the
schema-lite in [13 §7](13-plugin-platform.md#7-settings-schema-lite) and generated forms for clock,
todo and shortcuts, without touching the registry or loader — see **Settings forms** above. That keeps
M2 independent of v1.1 while leaving one schema format for both built-ins and future manifests.
