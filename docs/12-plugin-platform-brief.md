# Meez — pluggable widget platform: expert review brief

**Version:** 1.0, 2026-12-23
**Status:** answered 2026-12-23. Reviews: [A](../research/plugin-review-a.md) and
[B](../research/plugin-review-b.md), both **GO WITH CHANGES**. The disposition is in
[08 - Decisions](08-decisions.md#plugin-platform-review-outcomes-2026-12-23) and the settled design
in [13 - Plugin platform](13-plugin-platform.md). This brief is kept as sent; do not edit the
questions after the fact.
**Purpose:** get an independent, skeptical review of the v1.1 pluggable widget platform before any of
it is built, and before the last M2 unit (settings forms) locks in a schema.
**How to use it:** read it end to end, then answer in the fixed format in §17. Do not write code.
Everything needed is here; if you also have the repository, the file map is in Appendix A.

---

## 0. What I am asking for

Meez v1.0 is a normal Linux window that shows a user-arranged widget board. The first two milestones
are built and have been used live. v1.0 is deliberately **not** extensible: three built-in widgets
and a command card. That decision (ADR-005) was made with the previous reviewers' agreement and is
now being **reversed by the product owner** for v1.1: third-party widgets are the requested feature,
and the point of the product for its author is that the board can become whatever the user wants.

I am not asking whether third-party code on a personal desktop is a good idea in the abstract. The
owner has accepted that. I am asking:

1. **Is this platform design coherent enough to build**, or does it contain a contradiction that will
   surface as rework?
2. **Is the two-tier split (declarative data widgets + QML widgets) the right shape**, or is one tier
   doing all the work while the other doubles the contract?
3. **What should be cut, resequenced, or tested first**, given one solo developer and an existing
   v1.0 that must still ship?

If you believe the whole platform is a mistake at this point, say `STOP` or `RECONSIDER` in one
paragraph, then answer the design questions conditionally. Do not spend the review re-arguing a
requirement the owner has already made.

---

## 1. Where the project actually is

| Item | State |
| --- | --- |
| Product | Meez (میز), an open-source native Linux home board: one Qt/QML window on a dedicated Hyprland workspace |
| Stack | Qt 6.8 LTS API floor, C++20 + QML, KF6 optional, no GTK, no layer-shell |
| Window | Normal `xdg-shell` toplevel, title exactly `Meez`, class `meez`, maximized by default, fullscreen opt-in (ADR-012) |
| Layout | 12×8 integer grid, 6×8 narrow breakpoint, per-breakpoint layouts, collision = reject |
| v1.0 scope | M1–M4: clock, shortcuts, Markdown todo, notes, calendar/`.ics`, Jalali/RTL pass, `doctor`, packaging |
| Milestones done | M0 research + two reviews, Spike A (live Hyprland window rule), M1, M2 core |
| M2 open | Settings forms are the **last unstarted unit**, stopped on purpose until this review lands |
| Dogfood gate | ADR-011: 14 days of daily use; soft gate, in progress, M2 runs alongside; failure pauses new scope, it does not revert work |
| Team | One developer, no funding, no deadline, part-time |
| Users | One (the author) and whoever finds it. No telemetry, no accounts, no cloud |

What exists in code today:

- `BoardModel` owns layouts keyed `"12x8"` and `"6x8"`, each entry
  `{id, type, col, row, colSpan, rowSpan, settings}`.
- `WidgetCatalog` is a **static C++ list** of three descriptors: `type`, translated `name`, minimum
  span, default span. No entry QML path, no icon, no schema, no permissions.
- `qml/Board.qml` renders a card and picks its content with a hardcoded three-way `switch`.
- Settings are stored, preserved across moves and duplication, and never edited: there is no form and
  no schema implementation yet.
- Config is version 2, atomic writes, 300 ms debounce, hand-editable. v1 configs are migrated.

So the plugin platform is not a greenfield subsystem. It replaces the catalogue, the card delegate,
the picker's data source, and the settings story at the same time.

---

## 2. The requirement, stated precisely

Fixed by the owner; reviewers may challenge the *design consequences*, not the existence:

1. **Pluggable widgets are v1.1**, after v1.0. Not in v1.0.
2. **Two tiers, both supported:**
   - **Tier 1** — data/declarative widgets: no widget-authored QML or JavaScript. A manifest names a
     data source and a small presentation template; Meez renders it with built-in primitives.
   - **Tier 2** — QML widgets: a package containing QML, loaded in-process and given the widget API.
   - Tier 2 is the **primary** tier; Tier 1 is for people who will not write QML.
3. **Consent-only trust.** No curated allowlist as a gate, no mandatory signatures, no review before
   install. The user sees what a widget asks for and chooses.
4. **All widgets, including third-party, may use privileged APIs** — launching apps, opening URLs,
   network, files, notifications. The owner does not want a permanently crippled widget API.
5. **Per-widget security levels are acceptable but optional.** If they exist, they must do something
   real rather than decorate the consent dialog.
6. **Maximum customization and API availability for widget authors** is the goal; a deliberately
   minimal API that blocks obvious widgets is a failure.
7. **No native C++ plugins.** QML only. `dlopen` ABI churn is rejected.
8. **No auto-update.** Install and update are explicit. A static index plus checksums is the proposed
   discovery channel, not a store.
9. **One process, one window.** No per-widget helper process is planned (ADR-009). If you think that
   is wrong, say so, but treat it as a significant architecture change, not a detail.

Explicit non-goals: payments, ratings, hosted registry service, sandbox promise, Windows/macOS,
multi-monitor, cloud sync, telemetry, plugin-defined shell panels or layer-shell surfaces.

---

## 3. What a widget is, and what the host must provide

A widget is one card on the board. It has:

- a **type** (from a manifest) and an **instance id** (stable across moves, duplication and file
  edits; duplication creates a new instance id);
- a grid rect, clamped to the manifest's minimum and to the 12×8/6×8 board;
- **settings** (JSON, user-editable through a generated form or a custom settings UI);
- a lifecycle: visible, hidden/minimized, edit mode, active/inactive;
- access to host services through one object, `WidgetHost`.

Current built-in contract, which is the seed of the plugin API:

| Surface | Meaning |
| --- | --- |
| `settings` | live settings object; writes go through the host |
| `editing` | true in edit mode; cards must disable hover and launch actions |
| `active` | false when the window is hidden or minimized; timers should stop |
| `palette` | theme tokens: surface, on-surface, primary, radius, font sizes |
| `locale` / `isRtl` | `fa_IR` or `en_US`, plus mirroring |
| `host.set(key, value)` | persist a setting |
| `host.openApp(desktopId)` | launch/focus a `.desktop` application |
| `host.openUrl(url)` | validated `http`/`https` only |
| `host.now()` | clock, so widgets do not each own time |
| `host.refresh()` | request a data refresh |
| `host.notify(text)` | desktop notification |

The board's own rules — grid, collision, breakpoints, focus, theme — stay host-owned. Widgets never
touch Hyprland, the config file, or each other.

---

## 4. Tier 1 — declarative data widgets

### 4.1 Shape

A Tier 1 package is a manifest only. Sketch (not final):

```json
{
  "id": "com.example.gitlab-mrs",
  "tier": 1,
  "name": "Merge requests",
  "version": "1.0.0",
  "apiVersion": 1,
  "minSpan": [2, 1],
  "defaultSpan": [3, 2],
  "source": {
    "type": "http",
    "url": "https://gitlab.com/api/v4/merge_requests?scope=assigned_to_me",
    "refreshSeconds": 300,
    "headers": { "PRIVATE-TOKEN": "${secret.gitlab}" }
  },
  "value": { "path": "", "reduce": "count", "format": "integer" },
  "template": { "kind": "stat", "label": "Open MRs", "secondary": "assigned to you" },
  "permissions": ["network:gitlab.com", "secret:gitlab"]
}
```

Data sources under consideration: HTTP GET returning JSON, RSS/Atom, iCalendar, a local file, and
possibly a command. Value extraction is a **path plus a fixed reducer** (`count`, `first`, `sum`,
`last`), not an expression language. Templates are a closed set: `stat`, `list` (N rows, one
title + one secondary field), `text`, `progress`. Formatting is number/date/relative-time with the
active locale.

### 4.2 Why it exists

- It is the only tier a non-programmer can author, and the only one where a bad widget cannot hang
  the UI.
- It gives a large class of real widgets — counts, statuses, feeds, agendas, quotas — without QML.
- It is a place to put network/file policy that is easy to explain at install.

### 4.3 What worries me

- **Expressiveness creep.** The moment a user wants "red if the count is above 10", `template` grows
  conditions, then expressions, then a language. Where is the defensible line?
- **Duplicate rendering.** Tier 1 needs its own renderer, its own error states, its own RTL handling
  and its own docs. That is a second widget framework maintained by one person.
- **Not actually safer.** A Tier 1 card can still fetch a URL, read a file, or run a command if I
  allow those sources; the risk moves from QML to a parser and to the host.
- **Data-source mismatch.** Most interesting personal data is not a clean JSON GET: it needs auth,
  pagination, two requests, or a POST. A declarative tier that cannot do those is a demo tier.
- **Settings schema.** Tier 1 mostly needs `url`, `token`, `refresh`, `label` — which one generic
  "HTTP stat" built-in widget would cover without a package at all.

---

## 5. Tier 2 — QML widgets

### 5.1 Package

```
~/.local/share/meez/widgets/com.example.weather/
  manifest.json
  Weather.qml
  icon.svg
  translations/fa_IR.qm     (optional)
  settings/WeatherSettings.qml   (optional custom settings UI)
```

Built-ins would use the same contract inside `qrc:/widgets/<id>/`, so the API is dogfooded by the
three widgets that already exist. That migration is not free: `ClockCard.qml`,
`ShortcutsCard.qml` and `TodoCard.qml` currently receive ad-hoc context properties and assume they
are inside `Board.qml`.

### 5.2 Loading

Sketch:

1. Scan built-in `qrc`, `/usr/share/meez/widgets`, `~/.local/share/meez/widgets`, in that precedence.
2. Parse and validate every `manifest.json`; reject invalid packages with a log line, not a dialog.
3. Build a registry model consumed by the picker and the board.
4. For each card, create a `QQmlComponent` from the package entry and instantiate it with a
   per-instance context exposing `WidgetHost` and the read-only properties.
5. A load error becomes an in-card error state; the card keeps its rect and settings. The board never
   fails to open because one widget is broken.

### 5.3 Engine and isolation options

This is the decision I most want help with.

| Option | What it buys | What it costs |
| --- | --- | --- |
| **A. One shared `QQmlEngine`, one `QQmlContext` per widget** | Cheap, fast startup, shared component cache | Contexts are not a security boundary. A widget can reach engine-global singletons; one bad binding can still burn CPU. QML that creates its own `Window` or native menu is possible unless imports are blocked. |
| **B. One `QQmlEngine` per widget** | Separate JS heap, separate component cache, per-engine network manager and import policy; a crashing engine is still in-process but failures are more contained | Memory and startup multiply; shared C++ services must be registered per engine; unclear how much isolation is actually gained in one process; needs measurement on 6.8. |
| **C. Out-of-process host per widget** | Real crash and CPU isolation, real network denial | Wayland surface/texture plumbing, IPC for settings and services, 2–3× the work, contradicts ADR-009. Not proposed. |

Related facts I believe but have not measured: a second `QQmlEngine` loads its own copy of the
QtQuick type registry and JS engine; QML's `XMLHttpRequest` can make network requests without a host
API; `import QtQuick.Window` lets QML create a second toplevel; `import Qt.labs.platform` exposes
native menus/tray. An import allowlist can reject static imports, but `Qt.createQmlObject()` can
introduce imports at runtime, so a pre-scan is not a boundary. If any of these are wrong on Qt 6.8,
correct me with a source.

### 5.4 What a QML widget can do that the host cannot stop

Assuming a shared engine and no OS sandbox:

- block the GUI thread with a loop or a pathological binding;
- allocate until the process is killed;
- make network requests, including to hosts it did not declare, through `XMLHttpRequest`;
- read anything QML can reach through a registered type, if a type leaks a broader API than intended;
- open extra windows or native menus if the relevant module is importable;
- draw outside its card if it ignores clipping (host clips the delegate, but popups are separate
  surfaces).

The honest statement is: **a malicious Tier 2 widget is equivalent to a malicious program running as
the user.** Consent is informed permission, not containment. The platform's real controls are
provenance, visibility, no silent update, easy removal, and not lying to the user about safety.

If you think that statement is wrong, this is the most valuable correction you can give me.

---

## 6. Trust model: consent-only

### 6.1 Threat model

| Case | What happens today | What the design should do |
| --- | --- | --- |
| Buggy widget | Freezes or breaks its card | Per-card error state, watchdog? at minimum never corrupt layout; user removes it |
| Careless copy-paste widget | Reads more than it needs | Consent shows declared permissions; undeclared access is a bug or a lie |
| Malicious widget | Full user access | Consent, provenance, no auto-update, uninstall. No containment claim |
| Compromised upstream release | New code under a trusted id | Explicit update, permission diff, re-consent on new permissions, version visible |
| Malicious layout file | Adds a widget or command card | Layout import is untrusted: it cannot raise security level, cannot install packages, command cards require confirmation |

### 6.2 Consent sheet

At install, before the package is enabled, show: id, display name, author (free text), version,
source (path or URL), install location, requested permissions in plain language, requested security
level, and one sentence that the widget runs with the user's privileges. Require an explicit action;
no "install and enable" default.

Rules I propose:

- **No silent update.** Update is a command or a button; new permissions or a raised security level
  force a new consent screen.
- **The layout cannot grant privilege.** A `securityLevel` in a layout entry is ignored; the level
  comes from the manifest and the user's local override for that widget id.
- **Uninstall is one action** and leaves a placeholder card, not a deleted layout entry.
- **Signatures are optional metadata**, shown when present, never required. Checksums in the index
  protect against transfer corruption, not against a malicious index.

### 6.3 Why not curated or signed-only

The owner's position: a gate would be run by one person, would not scale, and would imply a review
that did not happen. Signing would exclude most authors and still not tell the user whether the
author is trustworthy. I agree with the conclusion but want the failure modes on record.

**Question I cannot answer alone:** without any gate, what stops the index from becoming the
attractive nuisance — a list of packages where the first malicious submission wins? Is "no index in
v1.1, local install only" the more honest launch, with the index a later, clearly-unmoderated
directory?

---

## 7. Privileged APIs and security levels

### 7.1 Candidate API surface

| API | Exposure | Default level | Enforceable by host? |
| --- | --- | --- | --- |
| `settings.get/set` | own settings only | all | yes |
| `theme`, `locale`, `isRtl`, `now` | read-only | all | yes |
| `openUrl` | `http`/`https` via `xdg-open` | standard | yes |
| `openApp` | validated `.desktop` id through `Platform` | standard | yes |
| `notify` | D-Bus notification | standard | yes |
| `http` | GET/POST to declared hosts | data/standard | host-mediated only; XHR bypass exists |
| `readFile` / `writeFile` | declared paths under the user's home | standard/trusted | host-mediated only |
| `runCommand` | one configured command, `QProcess`, timeout, capped output | trusted | host-mediated only |
| `secrets` | named secrets from `secrets.json` | trusted | yes |
| `clipboard` | read/write text | trusted | yes |

### 7.2 Security levels

Proposal: three levels, stored per widget **id** in config, not per instance.

- **`data`** — settings, theme, locale, clock, declared network reads. No app launch, no files, no
  process, no notifications.
- **`standard`** — adds `openUrl`, `openApp`, `notify`, declared file reads, declared secrets.
- **`trusted`** — adds `runCommand`, file writes, clipboard, undeclared network.

The manifest declares a requested level; install grants it only through consent. The user may lower
it (widget shows a degraded state) or raise it later behind a warning. Layout import resets to the
manifest level.

### 7.3 The uncomfortable part

Levels gate **host-mediated** calls, not QML itself. At `data`, a widget can still use
`XMLHttpRequest` to any host, burn CPU, or create a window unless the import/engine policy stops it.
So a level is a promise about the API surface, not about the process. Either:

- **(a)** say so plainly, and treat levels as a convenience/permission summary — not a security
  control; or
- **(b)** invest in real enforcement (per-engine network manager, import policy, possibly a separate
  process) so a level means something; or
- **(c)** drop levels and have one consent list of concrete permissions (`network:host`, `apps`,
  `files:/path`, `exec`), with no aggregate label.

My current lean is (c) plus a one-line summary derived from the permissions, because a level name
invites users to over-trust it. I am not confident.

---

## 8. Manifest and API design

### 8.1 Manifest fields (proposed)

| Field | Required | Rule |
| --- | --- | --- |
| `id` | yes | reverse-DNS, `[a-z0-9]+(\.[a-z0-9-]+)+`, globally unique in practice, not enforceable |
| `tier` | yes | `1` or `2` |
| `name` | yes | display name; translated via `name` map or translations |
| `version` | yes | semver of the widget |
| `apiVersion` | yes | integer host contract; host supports a range |
| `entry` | tier 2 | relative path, no `..`, must resolve inside the package |
| `icon` | no | relative path, SVG or PNG |
| `author`, `description`, `homepage` | no | free text, shown in consent and picker |
| `license` | no | SPDX string, shown |
| `minSpan`, `defaultSpan` | yes | integers, must fit 6×8 and 12×8 |
| `settingsSchema` | no | small schema, see §8.3 |
| `settingsUi` | no | tier 2 relative QML path for a custom settings panel |
| `permissions` | no | concrete strings: `network:host`, `apps`, `files:<path>`, `exec`, `notify`, `clipboard`, `secret:<name>` |
| `securityLevel` | no | requested aggregate level, see §7.2 |
| `translations` | no | locales with `.qm` files |

### 8.2 Versioning

- `apiVersion` is an integer, not semver. The host publishes a supported range and a capability
  list. A widget requiring a newer version is refused with a readable message, not half-loaded.
- v1.1 ships `apiVersion: 0` (experimental) if that keeps me honest, or `1` with a written
  deprecation policy. I lean to `0` plus a published stability note, then `1` after two real
  third-party widgets exist. The cost is that early authors must expect breakage.
- Widgets pin nothing; the host may add APIs in a minor release, never remove within a major.
- Built-ins use the same API, so a breaking host change breaks them first, in CI.

### 8.3 Settings schema

Existing plan (06 §7): a small schema with `string`, `number`, `bool`, `enum`, `color`, rendered as
a generated form. Questions:

- Custom subset vs JSON Schema? A subset is easier to render and validate but becomes a second,
  worse schema language and cannot be handed to editors. JSON Schema is standard but drags in a
  validator dependency and UI ambiguity.
- Where do defaults live: schema, manifest, or instance? Current plan fills missing values from
  defaults without rewriting the layout.
- Are generated forms enough, or does every real widget need `settingsUi`? If the latter, the schema
  is only for defaults and summary labels.
- How are secrets edited? A `secret` field type that writes to `secrets.json` (`0600`) and never
  renders the value, or plain strings in `config.json` with a warning? I lean to a typed `secret`
  field, no plain fallback.

### 8.4 Widget-private storage

Widgets need caches and small state (last fetch, scroll position, cached JSON). Proposal:
`~/.local/state/meez/widgets/<instanceId>/`, host-provided, size-capped (say 1 MiB), never part of
the layout, never exported. Settings that matter to the user stay in the layout file. Secrets never
go to either place except `secrets.json`.

---

## 9. Loading, lifecycle, errors

Rules I intend to implement:

- **Precedence:** user package overrides system package with the same id; a built-in id cannot be
  claimed by a third-party package (reserved unprefixed ids). Log the shadowing.
- **Invalid manifest:** skipped with a logged reason; visible in `meez widget list --invalid`; never
  loaded partially.
- **Duplicate ids:** higher precedence wins; both paths shown in `doctor`.
- **Missing widget** (uninstalled, typo, failed install): placeholder card with the id and a button
  to install/open the picker. Rect and settings are preserved. Never silently delete a card.
- **QML error at load:** in-card error with the first line of the error, full error to the log,
  "Remove" and "Reload" actions. The board stays usable.
- **Error after load** (timer throws, binding fails): QML warnings go to the log; the card remains.
- **Pending/uninstalled during a session:** do not tear down other cards.
- **Lifecycle:** `active` false when hidden/minimized; `editing` true in edit mode; no network or
  timers while inactive (enforced for host-mediated calls; advisory for QML timers).
- **Hot reload:** not in v1.1 except a developer flag that reloads one card. Avoid engine cache
  invalidation complexity.
- **Pick list:** only valid, supported-`apiVersion` packages; missing ones appear in a separate
  "not installed" section with an install hint.

Performance budget to protect: board opens to a usable frame in under 500 ms on the author's machine
with 8 cards; drag stays at 60 fps; idle CPU near zero when hidden. I do not have measurements for
plugin loading yet.

---

## 10. Persistence and layout compatibility

Current layout entry: `{id, type, col, row, colSpan, rowSpan, settings}`.

Changes needed:

- `id` becomes the stable instance id (today it often equals `type`). New cards get a UUID or a
  monotonic local id; duplicated cards get a new one.
- Add `type` for the manifest id (`com.example.weather`), keeping old built-in types readable.
- Keep unknown keys on load/save so a newer Meez does not destroy a user's file.
- Missing widget: keep the entry, keep settings, render placeholder.
- Config version 3 with migration from v2; v1 → v2 migration already exists.
- Layout export/import: strip local instance ids, reset security levels, never carry secrets,
  confirm command cards.
- Breakpoint derivation: if a plugin's `minSpan` is wider than 6 columns, the narrow layout cannot
  place it. Reject at install (`minSpan` must fit 6×8) or allow and hide it on narrow? I lean to
  reject at install; hiding a card silently is the worse surprise.

---

## 11. Settings forms — the M2 seam

The last M2 unit is the settings UI. It must not invent a schema that the plugin platform then
replaces. Options:

- **A.** Build the generated form now against the small schema, and use the same schema in manifests.
  Cheapest, but commits to the subset before seeing real widgets.
- **B.** Build a form that reads a JSON-Schema-lite document (types, defaults, min/max, enum, title,
  description), with a parser that can later accept a wider subset. Slightly more work now.
- **C.** Ship a minimal built-in form for the three widgets, and defer anything plugin-shaped to
  v1.1. Fastest to v1.0, but guarantees rework and leaves `settingsSchema` unimplemented.

I lean to **B**: one schema format, one validator, one form renderer, used by built-ins first. The
plugin manifest then embeds the same object. If you think the schema should be JSON Schema proper,
say which draft and which validator.

---

## 12. Distribution and discovery

Proposed, deliberately boring:

- **Local install:** `meez widget install ./com.example.weather/` or a `.tar.zst`; validate, show
  consent, copy into `~/.local/share/meez/widgets/<id>/`.
- **Index:** a static JSON file in a git repository, one record per package
  `{id, name, version, apiVersion, downloadUrl, sha256, author, homepage, permissions, minMeez}`.
  `meez widget install <id>` fetches, verifies the checksum, shows consent, installs.
- **No auto-update.** `meez widget update <id>` is explicit. New permissions re-consent.
- **No hosted service, no accounts, no ratings.** Index PRs are listing, not review.
- **Offline:** a package directory or tarball works without the index.
- **Optional signatures:** minisign key per author, verified when present, displayed as
  "signed by <key>" with no trust claim beyond continuity.

Open distribution questions:

- Is a checksum in the same index meaningful, or is it only corruption protection? (I think the
  latter; the index is the trust root.)
- Should v1.1 launch with **no index** and only local/path install, adding the index after real
  widgets exist? That reduces the "attractive nuisance" and the moderation question, at the cost of
  discoverability.
- Namespace enforcement: `org.meez.*` reserved for built-ins; must third-party ids be reverse-DNS,
  and what happens when two authors use the same id? Last-installed-wins is a supply-chain bug.
- Packaging: should distro packages be allowed to install widgets to `/usr/share/meez/widgets`
  without consent? I lean yes, treated as part of the distro package, listed in `doctor`.

---

## 13. Testing and QA

Planned:

- **Unit:** manifest parsing/validation, path traversal, precedence, duplicate ids, schema defaults,
  config v3 migration, missing-widget round trip.
- **Contract harness:** a headless `meez-widget-test` that loads a package offscreen at minimum,
  default and maximum spans, with a fake host; fails on QML errors, missing settings keys, or a
  load time over budget; checks `active`/`editing` transitions.
- **Hostile fixtures** (must not take the app down): QML syntax error, throw in `Component.onCompleted`,
  throw in a timer, infinite JS loop, 500 MB allocation, 1,000 timers, image bomb, network to an
  undeclared host, `../` in `entry`, duplicate id, manifest with a future `apiVersion`.
  Note: the infinite loop and the allocation **will** freeze or kill the process in-process. The test
  asserts recovery on next start, not graceful containment.
- **Manual matrix:** wide/narrow, Persian RTL, hiDPI, hidden/minimized, restart, uninstall while
  placed, upgrade with permission change, layout import, missing package.
- **Performance:** 8- and 16-card boards, cold start, idle CPU, drag frame time.

The harness is 1–2 weeks by itself if done properly. Is it worth it before there are third-party
widgets? I think yes for the host, no for every widget author.

---

## 14. Milestone impact

My current estimate, part-time solo, with high uncertainty:

| Work | Estimate |
| --- | --- |
| M2 settings schema + forms (plugin-shaped) | 3–5 days |
| Registry, manifest, loader, per-card errors, precedence | 1–1.5 weeks |
| `WidgetHost` API + permissions/storage + built-ins migrated | 1.5–2 weeks |
| Tier 2 package install/consent/uninstall CLI + UI | 1 week |
| Tier 1 renderer (sources, reducers, four templates, errors) | 2–3 weeks |
| Index + install-from-id + checksums | 0.5–1 week |
| Contract harness, sample widget, author docs | 1.5–2 weeks |
| **Total v1.1** | **~7–10 weeks** |

Consequences to decide:

- **v1.0 does not ship plugins.** The picker, settings and built-ins must not depend on a registry
  that only exists in v1.1. A static catalogue behind the same interface is acceptable.
- **M3 (notes/calendar/RTL) and M4 (doctor/packaging/accessibility)** are unaffected in scope, but
  built-ins migrating to the package contract touches them. Migrate built-ins *during* v1.1, not
  during M3.
- **The ADR-011 dogfood gate still applies.** If the gate fails, v1.1 scope pauses. Plugin work is
  new scope, not a rescue for a board nobody visits. If the gate passes, v1.1 is the reward.
- **Tier ordering.** I intend Tier 2 first (primary, exercises the API), Tier 1 second inside the
  same v1.1. The alternative — Tier 1 first — would let non-programmers contribute sooner but
  freezes a second contract before the main one is proven.
- **v1.1 vs v1.2 cut.** If the estimate is right, the index is the first thing I would move to
  v1.2. The Tier 1 renderer is the second candidate, if it turns out to be a framework of its own.

---

## 15. Risks I already see

1. **Two contracts, one maintainer.** Tier 1 and Tier 2 diverge in features and bugs; docs double.
2. **API freeze timing.** Freeze early and the API is wrong; freeze late and early widgets break.
3. **Security theater.** Level labels and consent imply protection the architecture cannot provide.
4. **Supply chain.** A static index plus consent-only is a known-dangerous combination at scale.
5. **Engine cost.** A shared engine may leak between widgets; per-widget engines may cost too much
   memory and startup time.
6. **Settings schema lock-in.** M2 is about to choose the format; a wrong choice is expensive.
7. **Built-in migration drag.** Three working widgets must be rewritten without regressing M2's
   live-verified behaviour.
8. **Broken-widget UX.** A board with an error card is ugly; silent removal is worse.
9. **Author support burden.** Every third-party widget bug becomes an issue on Meez.
10. **Qt upgrades.** QML module/type changes can break packages Meez does not control.
11. **i18n of widgets.** `tr()` inside loaded packages, `.qm` loading per package, RTL, and
    translation of the manifest are all unsolved in the sketch.
12. **Plugin API as a product promise.** Once published, authors expect stability and response.

---

## 16. Questions

Answer by number, in the format in §17. Keep each answer to a few sentences; cite where you can.

**Timing and premise**

1. Is v1.1 the right time for this platform, or should it wait for a fixed period of v1.0 use after
   the dogfood gate? What evidence would justify waiting?
2. Given one solo developer, is the 7–10 week estimate plausible, optimistic, or fantasy? Which line
   item is most likely to double?

**Tier split**

3. Keep both tiers? If yes, which first and what is the minimum useful Tier 1 vocabulary? If no,
   which one survives and what replaces the other?
4. Is a declarative tier that cannot do auth, pagination or conditionals worth building, or is it a
   demo that will be abandoned for QML?
5. Does the two-tier split create a second API that will drift, and is there a cheaper way to get
   non-programmer widgets (for example, one generic HTTP/stat built-in card)?

**Trust, privilege, isolation**

6. Is the plain statement "a malicious QML widget equals a malicious program as the user" acceptable
   as the public security position, or does it make the platform unpublishable? What would you write
   instead?
7. Consent-only: what must the consent screen contain to be honest, and what residual risk is
   acceptable? Would you add non-blocking signals (signature, index listing, author history) without
   turning them into gates?
8. Security levels: keep three aggregate levels, replace them with concrete permissions, or drop
   levels entirely? If kept, where is the level stored and what happens on layout import and update?
9. Which privileged APIs should not exist at all in v1.1, even behind consent? Specifically:
   `runCommand`, arbitrary file write, clipboard, secrets, undeclared network.
10. Shared engine with per-widget contexts, or one engine per widget? What should I measure before
    deciding, and what is the pass/fail threshold? Is `XMLHttpRequest` a real bypass on Qt 6.8, and
    can a per-engine network access manager actually enforce a host allowlist?
11. Is in-process QML acceptable for a consent-only platform, or is out-of-process hosting the only
    honest design? If out-of-process, what is the cheapest viable shape?

**API, manifest, lifecycle**

12. Which manifest fields are missing, wrong, or premature? Is reverse-DNS id enforcement worth it
    when it cannot be enforced?
13. `apiVersion: 0` experimental vs `1` with a deprecation policy for v1.1 — which, and why?
14. Settings schema: custom subset, JSON-Schema-lite, or full JSON Schema? Does every real widget
    need a custom settings UI, making generated forms mostly decorative?
15. Should built-ins use the same package contract from day one, or stay native until the third-party
    API settles? What breaks if they stay native?
16. Missing widgets, invalid packages, and QML errors: are the proposed behaviours right, or is a
    placeholder card worse than removing the card with a one-click undo?

**Persistence and distribution**

17. Instance ids, settings in the layout, private state under `~/.local/state`: is that split right?
    What breaks on export/import or on a future config migration?
18. Is a static index with checksums and no gate defensible at v1.1, or should v1.1 be local-install
    only? What is the minimum viable distribution channel?
19. Namespace collisions: last-installed-wins, first-installed-wins, or refuse to load a duplicate
    id? What happens to a layout that references the losing package?

**Milestones and testing**

20. What must M2's settings unit implement now so that v1.1 does not rewrite it? Is the M2 stop
    justified, or should settings forms ship before this design is settled?
21. What is the smallest contract-test suite that would catch the failures you expect? Is a headless
    widget harness worth 1–2 weeks before any third-party widget exists?
22. If you had to cut v1.1 to half its size, what stays and what moves to v1.2?
23. What single prototype should I build first, and what result would make you cancel or redesign the
    platform?

**Open**

24. What does this brief get wrong that I did not ask about?

---

## 17. Fixed response format

Use exactly this structure. Keep the whole answer under ~2000 words. No code. Cite a URL or source
for factual claims; write `judgement` when it is your opinion.

```
VERDICT: GO | GO WITH CHANGES | RECONSIDER | STOP

ONE LINE: <the single most important thing about this platform>

## A. Timing and premise
T1: <answer to Q1>
T2: <answer to Q2>

## B. Tier split
B1: <Q3>
B2: <Q4>
B3: <Q5>

## C. Trust, privilege, isolation
C1: <Q6>
C2: <Q7>
C3: <Q8>
C4: <Q9>
C5: <Q10>
C6: <Q11>

## D. API, manifest, lifecycle
D1: <Q12>
D2: <Q13>
D3: <Q14>
D4: <Q15>
D5: <Q16>

## E. Persistence and distribution
E1: <Q17>
E2: <Q18>
E3: <Q19>

## F. Milestones and testing
F1: <Q20>
F2: <Q21>
F3: <Q22>
F4: <Q23>

## G. Top three changes
1. <change> — because <reason>
2. ...
3. ...

## H. Stop doing / do not build
- ...

## I. New risks the brief missed
- <risk> — <why it matters> — <cheapest mitigation>

## J. What I would do in the first two weeks
1. ...
2. ...
3. ...

## K. Confidence and gaps
- Overall confidence: HIGH | MEDIUM | LOW
- I could not judge: ...
- I assumed: ...
- Q24: <what the brief gets wrong>
```

Rules:

- If you think the platform should not be built, fill §A first and let it change the rest.
- Do not soften a disagreement to be polite. Label it.
- Do not propose features outside the stated scope without marking them `[out of scope]`.
- If something cannot be judged without a measurement or a fact not in the brief, say what is
  missing instead of guessing.

---

## 18. How I will use the answer

- A `STOP` or `RECONSIDER` verdict pauses implementation and reopens §2 with the owner; it does not
  silently cancel the requirement.
- Agreements and disagreements are recorded in `08-decisions.md` as a proposed ADR-013, with the
  reviewer's reason attached. Nothing is adopted silently.
- The answer to Q20 decides the next M2 commit. The answers to Q3, Q8, Q10 and Q14 decide whether
  the platform design is written down as ADR-014 or revised first.
- Estimates in §14 are replaced by the reviewers' corrected range if they disagree with evidence.

---

## Appendix A — Repository map (optional)

| Path | Contents |
| --- | --- |
| `docs/06-architecture.md` §7 | Current widget contract and command-widget rules |
| `docs/08-decisions.md` | ADR-001..012; ADR-005 is the built-ins-only decision being reversed |
| `docs/09-expert-review-brief.md` | Previous review brief and format |
| `docs/11-m2-notes.md` | What M2 built, what is open, live walkthrough results |
| `src/board/BoardModel.{h,cpp}` | Layout model, per-breakpoint layouts, settings preservation |
| `src/widgets/WidgetCatalog.{h,cpp}` | Static built-in descriptors |
| `qml/Board.qml` | Grid, edit mode, hardcoded widget switch, picker |
| `qml/widgets/*.qml` | The three built-ins that would migrate to packages |
| `src/core/Config.{h,cpp}` | Config v2, atomic save, v1 migration |
| `src/services/*` | Clock, shortcuts, todo, icons, usage log |
| `tests/tst_board.cpp`, `tests/tst_config.cpp` | Model and migration tests |

## Appendix B — Glossary

- **Tier 1:** declarative data widget, manifest only, rendered by built-in primitives.
- **Tier 2:** QML package, loaded in-process through `WidgetHost`.
- **WidgetHost:** the single object a widget uses to reach Meez services.
- **Consent-only:** no review, signature or allowlist gate; the user decides at install.
- **Security level:** proposed aggregate label (`data`, `standard`, `trusted`) for a widget.
- **Instance id:** stable identity of one card, distinct from its widget type.
- **Breakpoint:** 12×8 wide layout vs 6×8 narrow layout.
