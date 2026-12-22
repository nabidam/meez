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

- **Settings forms.** The schema described in 06 §7 is not implemented, so `settings` is preserved
  and duplicated but not editable. That is the next M2 unit.
- **Widget descriptors as a model.** `WidgetCatalog` is a static list; the picker reads
  `BoardModel::catalog()`. It is enough for three built-ins and has no extension point.
- **Tidy / auto-arrange.** Collision is reject-only, as decided.
- **Edge and centre snapping.** Drops snap to the grid only; the "snap to edges first" note in
  06 §6.2 is not implemented, and with zero workspace gaps an "edge" is the grid edge anyway.
- **Tab order by geometry.** Tab follows model order, which is layout order after a reset but not
  after every move. A geometry sort is a later polish item.
- **RTL editing.** `GridGeometry` mirrors cell rects and the drag column conversion honours
  `grid.mirrored`, but no locale plumbing turns mirroring on yet.
- **Automated drag/resize tests.** The model's move/resize/collision rules are unit-tested; the QML
  gesture path is checked by rendering edit mode offscreen and by hand.

## Testing

- `ctest` now runs eight binaries; `tst_board` covers collision rejection, clamping, minimum spans,
  duplication, insertion, removal, breakpoint switching and the layouts object.
- `tst_config` covers the legacy `layout` migration and a two-key layouts round trip.
- Offscreen renders at 1920×1080 were inspected for the wide board and for edit mode. A 796×796
  render exercised the 6-column breakpoint and the derived minimum layout.

## Live walkthrough, 2026-12-23

The board owner exercised the editor on the live Hyprland session.

| Check | Result |
| --- | --- |
| `F2` toggles edit mode | **pass** |
| Resize handle changes a card's span | **pass** |
| Adding a widget from the picker works | **pass** |
| Removing a card works | **pass** |
| Layout survives quit and restart | **pass** |

Still unrecorded, so not claimed:

1. `Esc` leaves edit mode; the title stays `Meez` and the `^Meez$` rule keeps matching.
2. Dragging a card by its body does not press anything inside it (todo checkbox, shortcut tile).
3. A rejected (colliding) drop animates the ghost back and leaves the layout untouched.
4. Resize stops at the catalogue minimum (clock 2×1, todo 3×3, shortcuts 3×2) rather than 1×1.
5. Narrow the window when unmaximized: the 6×8 layout appears, and widening restores the 12×8 one
   with the original arrangement.

Items 1-4 are the risky edges: they cover the parts a quick walkthrough is least likely to hit. Item 5
is only reachable on a small or portrait window because the board is maximized by default.
