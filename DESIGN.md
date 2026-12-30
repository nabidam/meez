# Design — Meez board

Direction: a calm, dense workspace board. Cards are quiet surfaces on a near-black field; hierarchy
comes from type scale and spacing, not from saturated colour. Persian is a first-class mode, not a
theme: it changes direction, digits, calendar names and typography without changing the visual system.

## Tokens

The dark palette is the only theme in v1. Cards use `card`; controls on a card use `cardAlt`; `line`
is a 1 px border, never a large fill. `accent` marks selection, today, focus and the primary action;
`danger` marks rejection and errors. `radius` is 22 px for cards, 14 px for picker rows, 10 px for
fields, 8 px for hover rows and 6 px for checkboxes.

| Token | Value |
| --- | --- |
| bg | #0b0b0f |
| card | #16161d |
| cardAlt | #1d1d26 |
| line | #2a2a35 |
| text | #f2f2f7 |
| muted | #9a9aa8 |
| accent | #8ab4ff |
| danger | #ff7b72 |

| Use | foreground (fg) | background (bg) | Contrast |
| --- | --- | --- | --- |
| Body text on the board | text | bg | 17.6:1 |
| Body text on a card | text | card | 16.13:1 |
| Secondary labels on a card | muted | card | 6.48:1 |
| Secondary labels on a control | muted | cardAlt | 6.02:1 |
| Accent label on a card | accent | card | 8.62:1 |
| Error label on a card | danger | card | 7.14:1 |
| Checkmark on an accent fill | bg | accent | 9.4:1 |

All pairs meet WCAG AA for normal text. `muted` is never rendered at reduced opacity and is not used
below 12 px; `danger` is never the only signal for an error (the message is text). A dimmed
out-of-month day uses `muted` at full strength and loses emphasis through weight, not alpha.

## Type and spacing

- Vazirmatn Regular and Bold ship inside the binary under `qrc:/fonts`; the app loads them before
  the QML engine starts and keeps the system families as the fallback for glyphs Vazirmatn lacks.
  M3 relied on an installed Vazirmatn; M4 packaging removed that runtime dependency.
- Clock: light weight, tabular numerals, 20–72 px depending on card size. Card titles: 16 px
  DemiBold. Body and list rows: 14 px. Labels and counts: 12–13 px. Month day numbers: 13 px;
  weekday headers: 12 px uppercase in English, 12 px normal in Persian.
- Card inner padding is `min(width, height) * 0.055 + 10`, matching M1/M2. Column gaps are 36% of the
  board margin. Do not introduce free-floating positions; every card sits on the 12×8 or 6×8 grid.
- Persian digits are applied when text is rendered, never stored. Mixed Persian/Latin strings keep
  their bidi order; do not reverse strings by hand.

## Direction

- `GridGeometry` mirrors logical columns in RTL. The board root is never mirrored.
- Each card's content root sets `LayoutMirroring.enabled` from `locale.rtl` and inherits it, so rows,
  icons and text blocks flow from the right. Text alignment follows the locale explicitly; do not
  rely on `Text.AlignLeft` to mirror.
- Board chrome follows the content: remove and settings badges sit at the inline start, the resize
  handle at the inline end, and arrow keys move the card in the visual direction. The toolbar and
  picker mirror their row order.
- English stays LTR even when the system language is Persian. The app's `locale` is the only switch.

## Focus and access

- The calendar day grid is one tab stop on the selected day. Arrows move one day or one week in the
  visual direction, `PageUp`/`PageDown` change month, `Home` returns to today, `Enter` selects.
- The settings form and the note editor trap `Tab` while open; no card behind them is reachable.
- Every interactive item has an `Accessible.role` and a non-empty `Accessible.name`; names are
  translated, never built by concatenating a value and a label.
- Decorative text (temperature, condition, output) is readable but not focusable.

## Components and states

**Notes card.** Header with title and an **Edit** button; scrollable Markdown preview. Empty: one
sentence plus **Write**. Error: message plus **Retry**; the previous preview stays visible when a
reload fails. Preview supports headings, lists, emphasis, links and code. A table may render as plain
text; no WYSIWYG promise.

**Note editor.** Modal card above the board: title, raw `TextArea`, inline error, Save and Cancel.
Dirty state is visible through the Save button; saving disables it. `Esc` cancels, `Ctrl+Enter` saves,
Tab stays inside, and the board's edit gestures are unreachable while open.

**Calendar month.** Header: month label, previous, today, next. Weekday row, then a 6×7 grid. Today is
an accent outline; selected is `cardAlt` with an accent border; event days carry an accent dot and a
count; out-of-month days are `muted` with a lighter weight, never at reduced opacity. Footer: up to
three titles for the selected day, then a
`+N more` line. Empty calendar and empty month are different sentences.

**Agenda.** Header with title and count; scrollable day groups. A day label, then all-day rows, then
timed rows. Timed rows show a 24-hour time and title; all-day rows show only the title. No event
location, attendees or editing.

**Weather.** Header: title and a refresh button. Body: the temperature at the card's largest type,
the translated condition beneath it at body size, and the location label in `muted`. Footer: the
fetch time and a one-line Open-Meteo attribution in `muted`. No icon, no forecast, no coloured sky.
A missing location is one sentence pointing at settings. A stale reading stays at full strength with
an `accent` offline line; an error is a `danger` message (the line, not the colour alone) and a
**Retry** button. Temperature and time use `Locale` digits; the condition uses the active language.

**Command.** Header: title and a refresh button. Body: a scrollable, left-aligned plain-text output
area in the monospace face, wrapping, never rich text and never digit-converted. Footer: the last run
time and the exit state in `muted`, or the exit code / timeout / truncation line in `danger`. An
empty command is one sentence pointing at settings. The previous output stays visible while a new
run is in flight; a running run is a footer line, not a spinner over the text.

**Application Launcher.** One centred icon and label, both from the chosen `.desktop` entry unless
the settings override them. A missing app says it is not installed; an empty target points at
settings. The tile stays a real card, so it can be edited. The app picker is searchable by name or
desktop id, and the **Workspace name or number** text box targets a workspace directly, overriding
**Open on**. If **Ask before launching** is on, an inline overlay names the target and offers Cancel
and Launch, and `Esc` cancels. A launch failure appears in place in `danger`, not as a dead tile. The
icon, label and confirmation row follow `LayoutMirroring`.

**Toolbar, picker and settings.** The existing glass-like toolbar gains a Language button. The picker
lists Clock, task list, Shortcuts, Application Launcher, Notes, Calendar, Agenda, Weather and Command
with the same rows and spacing as M2. Settings forms are generated; the shapes are the M2
string/boolean fields, an enum (calendar system, launcher workspace mode), integers (agenda days,
command interval) and two ranged numbers (weather latitude and longitude), plus the command string
and its output-format choice, and the launcher's installed-app picker. Focus rings are `accent`,
2 px, always visible when keyboard-focused.

**Motion.** Geometry changes use 180 ms `OutCubic`; selection and hover use 120 ms. No looping
animation. Respect reduced motion by keeping the final state and shortening transitions to 0 ms when
the platform requests it.
