# Plugin platform (v1.1 and v1.2)

**Status:** design settled 2026-12-23 by [ADR-013](08-decisions.md#adr-013-third-party-widgets-tier-2-first-no-sandbox-claim).
**Not implemented.** v1.0 has no third-party widget loading; this document is the contract to build
after v1.0 ships and the ADR-011 gate passes.
**Inputs:** [plugin platform review brief](12-plugin-platform-brief.md), [review A](../research/plugin-review-a.md),
[review B](../research/plugin-review-b.md). Both returned **GO WITH CHANGES**; their shared cuts are
adopted here. Where they disagreed, the decision and the dissent are recorded.

---

## 1. Release split

| Release | Widget platform contents |
| --- | --- |
| **v1.0** (M1–M4) | Built-ins only. Static catalogue, command card as the escape hatch. No loading of third-party QML. Settings forms use the schema in §7. |
| **v1.1** | **Tier 2 only.** QML packages, `apiVersion: 0`, one shared `QQmlEngine`, concrete permissions, local directory/tarball install with consent, built-in migration, missing-widget placeholders, safe mode. No index, no Tier 1, no custom settings QML, no per-package translations, no secrets, no clipboard, no arbitrary file writes (host-managed storage only), no command execution. |
| **v1.2** | **Tier 1** declarative data widgets, static index with optional signatures, custom settings UI, per-package translations, authenticated HTTP and keyring-backed secrets, opt-in `runCommand`, standalone contract harness. |

The owner's requirement is both tiers with Tier 2 primary. v1.2 is **sequencing, not cancellation**:
Tier 1 reuses the v1.1 host services instead of inventing a parallel runtime, and Tier 2 proves the
contract first.

**Start condition for v1.1:** v1.0 has shipped, ADR-011's 14-day gate has passed, and the app has had
30 days of post-v1.0 daily use without a fundamental interaction change. Reviewer A asked for gate
pass plus settings stability; Reviewer B asked for 30–60 days. Thirty days is the compromise. If the
gate fails, v1.1 does not start; plugin work is not a rescue for an unused board.

---

## 2. Public trust statement

This wording is normative. It appears in the consent screen, the README, the widget docs and the
index pages, and it is not softened anywhere:

> Third-party QML widgets are trusted code. They run inside Meez with the permissions of your user
> account. Meez does not sandbox third-party widgets. Only install widgets from authors you trust or
> code you have reviewed.

Consequences, stated once:

- There is no containment claim, no "safe widget" claim, and no aggregate security-level label.
- A widget can hang the board's event loop, exhaust memory, and use any Qt facility reachable from
  QML. The host cannot prevent that in-process.
- The controls are informed consent, provenance, explicit updates, easy removal, and recovery. They
  are not a sandbox.

Reviewers agreed this is the only honest position for a solo in-process platform. Reviewer B's
precedent: KDE Plasma gives the same warning for third-party Plasmoids and Global Themes.

---

## 3. Tiers

### 3.1 Tier 2 — QML packages (v1.1)

A package is a directory:

```
~/.local/share/meez/widgets/com.example.weather/
  manifest.json
  Weather.qml
  icon.svg
```

A built-in package uses the same contract from `qrc:/widgets/<id>/`. Built-ins migrate during v1.1,
one representative widget first (`TodoCard`, which has settings and a model), then the other two.
Until a built-in is migrated, it keeps its private C++ plumbing; there is never a third, permanent
native path.

### 3.2 Tier 1 — declarative data widgets (v1.2)

Deferred in full. The v1.2 design will be a constrained consumer of the same host data service:

- sources: HTTP GET returning JSON, and a local read-only file;
- extraction: a JSON path plus fixed reducers (`count`, `first`, `sum`, `last`);
- templates: `stat`, `list`, `text`, `progress`;
- no expressions, no conditions, no pagination, no auth in the first version;
- feeds and iCalendar only after a real package needs them.

If non-programmers need a widget before v1.2, ship **one configurable built-in HTTP/JSON card** whose
settings can be shared as plain JSON. Do not build a parallel package runtime to satisfy that need.
This is the reviewers' cheaper answer and it does not add a second contract.

---

## 4. Manifest (v0)

```json
{
  "manifestVersion": 1,
  "id": "com.example.weather",
  "tier": 2,
  "name": "Weather",
  "version": "1.0.0",
  "apiVersion": 0,
  "minMeezVersion": "1.1.0",
  "entry": "Weather.qml",
  "icon": "icon.svg",
  "author": "Example",
  "description": "Current conditions.",
  "homepage": "https://example.com/weather",
  "license": "MIT",
  "minSpan": [3, 2],
  "defaultSpan": [4, 3],
  "permissions": ["network:api.example.com", "urls", "notify"],
  "settingsSchema": {
    "location": {
      "type": "string", "title": "Location", "default": "Tehran", "required": true
    },
    "units": {
      "type": "enum", "title": "Units", "values": ["metric", "imperial"], "default": "metric"
    }
  }
}
```

| Field | Required | Rule |
| --- | --- | --- |
| `manifestVersion` | yes | `1` for this shape |
| `id` | yes | reverse-DNS, `[a-z0-9]+(\.[a-z0-9-]+)+`; `org.meez.*` reserved for built-ins |
| `tier` | yes | `2` in v1.1; `1` is reserved and refused |
| `name` | yes | display name, plain text |
| `version` | yes | semver of the widget |
| `apiVersion` | yes | integer; v1.1 supports exactly `0` |
| `minMeezVersion` | yes | refuse on an older host |
| `entry` | yes | relative path, must resolve inside the package, no `..`, no symlink |
| `icon` | no | relative SVG or PNG |
| `author`, `description`, `homepage`, `license` | no | shown in consent and picker |
| `minSpan`, `defaultSpan` | yes | integers, must fit both 6×8 and 12×8 |
| `permissions` | no | concrete strings, §5 |
| `settingsSchema` | no | §7 |
| `securityLevel` | — | **removed**, §5 |
| `settingsUi`, `translations` | — | deferred to v1.2 |

Unknown fields are rejected with a diagnostic, not ignored, so a package written for a newer host
fails loudly. `contentHash` is computed at install and stored host-side; it is not a manifest field.

---

## 5. Permissions

No aggregate levels (`data`/`standard`/`trusted`). Both reviewers rejected them: in-process QML can
do things the label cannot constrain, and a label invites over-trust. The v1.1 vocabulary is flat and
concrete:

| Permission | Grants | Notes |
| --- | --- | --- |
| *(none)* | Settings, theme, locale, `now`, `active`, `editing` | Implicit, always available |
| `urls` | `openUrl` for `http`/`https` | Can carry data in the URL; treat as disclosure |
| `apps` | `openApp` for validated `.desktop` ids | No arguments, no shell |
| `notify` | Desktop notification | Text only, no actions |
| `network:<host>` | `host.http` GET to that host | Exact host match; every redirect revalidated; response capped; no auth headers |
| `files:read:<path>` | Read-only reads under one declared path | Canonicalised; no home-wide wildcard |

Deferred from v1.1 and refused if requested: `exec`, `files:write`, `clipboard`, `secret`,
undeclared network. A manifest requesting them fails validation as requiring a newer host.

**Direct QML network is denied.** The shared engine's network access manager rejects every request
from QML; `XMLHttpRequest` and remote images fail. Network is only through `host.http`, where the
per-widget host allowlist is enforceable. This makes the disclosure real for the host path and blocks
the obvious bypass. Residual channels remain and are documented: `openUrl` can exfiltrate through the
browser, notifications can carry text out, and a widget can still read its own granted files. Consent
covers this; containment does not.

**Grants storage:** `~/.config/meez/widget-grants.json`, keyed by package id, containing granted
permissions, the consented version and the install source. Grants are **never** stored in a layout
entry and **never** transferred by layout import. An update that adds a permission forces consent
again; a version change without new permissions still shows the new version and hash.

**Revocation** disables host-mediated access immediately and cancels in-flight host requests. It does
not unload the QML component until the card is removed or the app restarts; the UI must say so.

The command card remains the only arbitrary-execution path in v1.0 and v1.1, and it is written by the
user, not by a package.

---

## 6. `WidgetHost` v0

| Surface | Meaning |
| --- | --- |
| `settings` | read-only settings object with schema defaults applied |
| `set(key, value)` | validate, persist, emit change |
| `editing`, `active` | board lifecycle; `active=false` means stop timers and host calls |
| `palette`, `locale`, `isRtl` | theme and locale, read-only |
| `now()` | host clock |
| `openUrl(url)` | requires `urls`; `http`/`https` only |
| `openApp(desktopId)` | requires `apps` |
| `notify(text)` | requires `notify` |
| `http.get(url, callback)` | requires `network:<host>`; host-mediated; capped; cancellable |
| `readFile(path, callback)` | requires `files:read:<path>`; capped; cancellable |
| `storage` | per-instance state under `~/.local/state/meez/widgets/<instanceId>/`, 1 MiB cap |
| `apiVersion`, `capabilities` | `0`, and the list of host APIs this build provides |

Not in v0: `runCommand`, `writeFile`, `clipboard`, `secrets`, notifications with actions, custom
window/popup APIs, direct D-Bus, direct Hyprland access, dependency loading.

`apiVersion: 0` is experimental. The host supports exactly the version it ships; there is no
compatibility range until `1`. A published migration note is required before `apiVersion: 1`, which
waits for at least two independently authored widgets.

---

## 7. Settings schema-lite

A strict subset of JSON Schema Draft 2020-12, validated in-house (no external validator dependency):

- `type`: `string`, `number`, `integer`, `boolean`, `enum`, `color`;
- `title`, `description`, `default`, `required`;
- `enum` uses `values`; numbers use `minimum`/`maximum`; strings may use `maxLength`, or `maxBytes`
  for a consumer whose cap is UTF-8 bytes (the command card);
- `color` is a string rendered with a colour picker, validated as `#rrggbb`;
- `app` is a built-in-only field rendered as a picker over installed `.desktop` ids, validated as
  `<id>.desktop`; it is not part of the v1.1 package subset;
- no `secret` type in v1.1; authenticated widgets wait for keyring support in v1.2.

Defaults are resolved non-mutatingly: missing keys are filled on read and written only when the user
saves the form or the widget calls `set`. Unknown keys in an instance's settings are preserved.
Generated forms are the only settings UI in v1.1; `settingsUi` is deferred.

**No credential fields in v1.1.** A manifest can still declare a string field labelled "token", and
there is no review that would catch it. The install screen and the settings form therefore state that
settings are stored in plain text in `config.json`, and v1.1 widgets must not be given credentials.
Authenticated requests, keyring-backed secret fields and any encryption at rest are v1.2. This is a
documented limitation, not a guarantee.

M2 implements this schema and its renderer for the three built-ins, with no registry or loading
code: the schema lives on `WidgetDescriptor`, `WidgetCatalog::schemaFor()` parses it once, and one
generated form renders clock, todo and shortcuts ([M2 notes](11-m2-notes.md#settings-forms-2026-12-23)).
v1.1 reuses the same subset in package manifests.

---

## 8. Loading, lifecycle, recovery

- **Search order:** built-in `qrc` → `/usr/share/meez/widgets` → `~/.local/share/meez/widgets`.
- **Built-in ids** (`org.meez.*` and the current unprefixed ids after migration) cannot be shadowed.
- **Duplicate id from a different source:** refuse the new package at install; keep the existing one;
  show both paths in `meez doctor`. Never last-installed-wins.
- **Scan:** every `manifest.json` is parsed and validated. Invalid packages are skipped with a reason,
  listed by `meez widget list --invalid`, never partially loaded.
- **Engine:** one shared `QQmlEngine`, one `QQmlContext` per widget. Reviewer A preferred one engine
  per widget for the first prototype; Reviewer B preferred shared. Shared is adopted for v1.1 because
  per-engine `QQuickItem` ownership, memory and startup are unproven and the isolation gain is not a
  security boundary. The prototype must measure both before the choice is final.
- **Imports:** static scan rejects `QtQuick.Window`, `Qt.labs.platform`, `QtQuick.Dialogs` and native
  plugin imports at install. This is best-effort, not a boundary; `Qt.createQmlObject` can introduce
  imports at runtime and the trust statement covers that.
- **QML disk cache** is version-keyed by Meez and Qt and never shared between widget ids.
- **Load error:** in-card error state, first line visible, full error to the log, Reload/Remove
  actions. The card keeps its rect and settings; the board keeps working.
- **Missing package:** placeholder card with the id, install/reload action, rect and settings intact.
  Never delete an entry silently.
- **Lifecycle:** `active=false` when the window is hidden or minimized; `editing=true` in edit mode;
  host calls are refused while inactive and while the widget is not granted.
- **Safe mode:** a dirty-start sentinel is written before third-party widgets load and cleared after
  the first frame plus five seconds. If the sentinel is present at startup, Meez starts with
  third-party widgets skipped, shows a banner, and offers "try again". `meez --safe-mode` does the
  same explicitly. A hung widget must never lock the user out of the board.
- **Hot reload:** none in v1.1. Developer reload is deferred.

---

## 9. Persistence

Config becomes version 4 in the plugin cycle. Version 3 is M3's locale, notes and calendar shape,
built on 2026-12-23: `locale`, `notes.directory` and `calendar.paths` beside the layouts (see
`specs/001-m3/PLAN.md`). A v3 file is the input to this migration; the plugin keys arrive in v4 and
must not reuse the v3 number:

```json
{
  "version": 4,
  "layouts": {
    "12x8": [
      { "id": "w_7f3a", "type": "com.example.weather", "col": 0, "row": 0,
        "colSpan": 4, "rowSpan": 3, "settings": { "location": "Tehran" } }
    ]
  },
  "widgetGrants": {
    "com.example.weather": {
      "version": "1.0.0",
      "source": "/home/user/.local/share/meez/widgets/com.example.weather",
      "contentHash": "sha256:…",
      "grants": ["network:api.example.com", "urls"]
    }
  }
}
```

- `id` is a stable instance id, generated at add/duplicate and at migration. Legacy entries that reuse
  `type` as `id` get deterministic unique ids so no card loses its settings.
- Settings stay with the instance in the layout file. Private caches stay in state storage and are
  never exported.
- Layout import/export strips instance ids, grants, secrets and package paths; imports cannot install
  a package or grant a permission. Command cards require confirmation (existing rule).
- Unreferenced state directories are pruned at startup.
- A plugin `minSpan` wider than 6 columns is refused at install; the narrow board never hides a card
  silently.
- Unknown config keys are preserved on load/save.

---

## 10. Install, consent, removal

`meez widget install <dir|tarball>`, plus a picker entry that accepts a folder.

1. Extract to a temporary directory under the widgets root; reject absolute paths, `..`, symlinks,
   hardlinks and oversized archives; canonicalise every path and prove it stays inside the package.
2. Parse the manifest; check id syntax, `apiVersion == 0`, `minMeezVersion`, spans, entry existence,
   permissions vocabulary, settings schema.
3. Refuse if the id is already installed from a different source.
4. Show the consent screen: id, name, author, version, source path/URL, install path, every declared
   permission with a plain-language line, whether code is signed (optional, v1.2), whether this is an
   update and what changed, the trust statement from §2, and an explicit **Install and enable** action.
5. Copy atomically into `~/.local/share/meez/widgets/<id>/`; never leave a half-installed package.
   A package is replaced only as a whole directory.
6. Enable and record the grant. A restricted widget that the user later widens goes through consent
   again.

Uninstall is one action from the widget's menu or `meez widget remove <id>`. It removes the package
and grants, leaves the card as a placeholder, and keeps settings so reinstall restores the card.

No auto-update. `meez widget update <id>` is explicit and re-consents on new permissions.

---

## 11. Distribution

**v1.1: local only.** A directory or `.tar.zst`, installed by path. No index, no hosted registry, no
signature requirement. Documentation may list example packages as plain links; that page is not a
review and must say so.

**v1.2: static index.** One JSON file in a git repository, one record per package with id, name,
version, apiVersion, download URL, sha256, author, homepage, permissions, `minMeezVersion`. Checksums
detect transfer corruption, not authenticity: the index is the trust root. Optional minisign
signatures are displayed as continuity, never as vetting. Listing is a PR, not a review. The page
carries an unmoderated-directory warning.

Reviewer B's dissent is recorded: they would keep even the v1.2 index out until multiple real widgets
exist, and prefer a documentation links page indefinitely. The index is deferred, not cancelled; it
is not required for v1.1 and not promised for a date.

---

## 12. Testing

v1.1 minimum (about 2–3 days, per Reviewer B; A's larger harness is deferred):

- QtTest: manifest parsing/validation, path traversal, symlink rejection, duplicate-id refusal,
  permission checks and revocation, settings defaults/validation, config v3→v4 migration, missing
  widget round trip, unknown-field preservation.
- Four hostile QML fixtures loaded in an offscreen engine **in a disposable subprocess**: syntax
  error, throw in `onCompleted`, undeclared host call, unsupported `apiVersion`. Assert the board
  process survives or restarts into safe mode.
- One realistic package: settings, declared network host, `openUrl`, and an attempted undeclared
  request. Pass only if the undeclared request fails through the host path and the board stays usable.
- Performance: in the prototype harness, 8 dynamically loaded cards reach a usable frame in under
  500 ms; in the app, cold start stays within the existing 800 ms budget and drag at 60 fps. RSS is
  recorded against the v1.0 baseline with a ceiling fixed before the test. If RSS doubles or startup
  fails, revisit the engine choice.

The standalone `meez-widget-test` harness, per-package tests and an author CI template move to v1.2.

---

## 13. Estimates and open items

| Work (v1.1) | Estimate |
| --- | --- |
| Registry, manifest, loader, errors, safe mode | 1–1.5 weeks |
| `WidgetHost` v0, permissions, grants, network denial, storage | 1.5–2 weeks |
| Consent/install/update/remove CLI + UI | 1 week |
| Built-in migration (one first, then two) | 1 week |
| Settings schema + generated forms (M2, before v1.1) | 3–5 days |
| Tests and docs | 3–5 days |
| **v1.1 total** | **5–8 weeks part-time** |

Reviewer A said 7–10 weeks for the full brief and that the host/API line is most likely to double.
Reviewer B said 12–16 for the full brief and about 4 for this trimmed scope. Five to eight weeks is
the working range; it is a planning number, not a promise.

Open items, all to be resolved by the prototype, not by argument:

1. Shared engine vs one engine per widget: 8-card cold start, RSS, drag frame time, cross-engine
   `QQuickItem` stability on Qt 6.8.
2. Whether denying all QML direct network breaks image loading or other QtQuick internals; if it does,
   find the narrowest exception that still blocks widget `XMLHttpRequest`.
3. Whether a static import scan reliably rejects the reserved modules, and what to do about runtime
   `Qt.createQmlObject` (document as trusted-code behaviour, not a boundary).
4. Per-package translations: `QTranslator` is process-global and two packages can collide. v1.2 uses
   manifest-scoped string maps or a per-engine approach, not global `.qm` installs.
5. Keyring-backed secrets and authenticated HTTP: v1.2.
6. Tier 1 vocabulary and whether it ships at all if no non-programmer asks for it.
7. Whether the 30-day post-v1.0 wait is long enough; revisit with the gate's usage data.
