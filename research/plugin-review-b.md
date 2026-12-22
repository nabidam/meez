VERDICT: GO WITH CHANGES

  

ONE LINE: A consent-only, in-process QML widget platform is buildable for a solo developer only if you cut Tier 1, drop security-level theater, ditch the v1.1 index, and finish v1.0 first (judgement).

  

## A. Timing and premise

T1: DISAGREE with starting v1.1 immediately after v1.0; gate it on passing ADR-011 plus 30–60 days of post-v1.0 daily use (judgement). One short premise note: reversing ADR-005 before v1.0 has shipped or passed its 14-day dogfood gate risks building an ecosystem for a board nobody opens daily (judgement). Waiting is justified by zero external users, zero real third-party widget requests, and unfinished M3–M4 v1.0 scope (judgement). T2: Optimistic, bordering on fantasy for one part-time developer—budget 12–16 weeks as currently scoped (judgement). The items most likely to double are the Tier 1 renderer (auth, parser edge cases, timeouts, RTL templates) and `WidgetHost` + built-in migration (porting three live M2 widgets without regressions while solving per-package i18n) (judgement).

  

## B. Tier split

B1: DISAGREE with shipping both tiers in v1.1; build Tier 2 first and move Tier 1 to v1.2 (judgement). If Tier 1 must exist to honor §2, cap its minimum vocabulary to two sources (HTTP JSON GET, local file), two reducers (`count`, `list`), and two templates (`stat`, `list`), implemented as a built-in Tier 2 widget rather than a parallel engine (judgement). B2: It is a demo tier that will either be abandoned for QML or mutate into a bad scripting language under expressiveness creep (judgement). Real personal feeds almost immediately need auth headers, filtering, or conditional styling ("red when > 0"), which breaks a path-plus-reducer model (judgement). B3: AGREE that a separate Tier 1 runtime creates a second API, renderer, error UX, and documentation set that will drift (judgement). The cheaper way to serve non-programmers is one configurable built-in HTTP/JSON card alongside the existing command card, letting users share presets as plain JSON settings (judgement).

  

## C. Trust, privilege, isolation

C1: AGREE—that plain statement is both honest and publishable, whereas implying containment is irresponsible (judgement). KDE Plasma publicly issues the same arbitrary-code warning for third-party Plasmoids and Global Themes after a faulty theme caused data loss ([https://www.gamingonlinux.com/2024/03/3rd-party-kde-plasma-global-themes-and-widgets-can-lead-to-data-loss/](https://www.gamingonlinux.com/2024/03/3rd-party-kde-plasma-global-themes-and-widgets-can-lead-to-data-loss/)). Write bluntly: _"Third-party QML widgets run arbitrary code with your full user account privileges. Only install widgets from authors you trust or code you have reviewed."_ (judgement). C2: An honest consent sheet must show package ID, version, author, exact install source, declared host APIs, an "Open source folder" inspection button, and the full-privilege warning behind an explicit confirmation action (judgement). Acceptable residual risk: social engineering and compromised upstream releases (judgement). Add only verifiable, non-blocking provenance signals (source URL, checksum, optional minisign key continuity across updates), never trust scores or author-history badges that imply vetting (judgement). C3: DISAGREE with three aggregate security levels; drop them entirely (option c) (judgement). Labeling an in-process QML widget `data` invites users to over-trust a label the runtime cannot enforce (judgement). Replace levels with a flat list of concrete declared host capabilities (`apps`, `urls`, `notify`, `files`, `exec`), stored per widget ID in local config, ignored on layout import, and re-consented whenever an update adds a capability (judgement). C4: Cut `clipboard`, arbitrary `writeFile`, and plaintext `secrets.json` in v1.1 (judgement). Clipboard reads leak passwords and 2FA codes, and a `0600` JSON file provides no isolation when every installed QML widget runs as the same user; defer secrets to OS keyring integration (`libsecret`/Secret Service) `[out of scope]` (judgement). Keep `openUrl`, `openApp`, `notify`, `http`, read-only `readFile`, and opt-in `runCommand` (judgement). C5: Use one shared `QQmlEngine` with per-widget `QQmlContext` (Option A) (judgement). Fact check: `XMLHttpRequest` uses the engine's `QNetworkAccessManager` (`QQmlEngine::setNetworkAccessManagerFactory`, [https://doc.qt.io/qt-6/qqmlengine.html](https://doc.qt.io/qt-6/qqmlengine.html); [https://doc.qt.io/qt-6/qml-qtqml-xmlhttprequest.html](https://doc.qt.io/qt-6/qml-qtqml-xmlhttprequest.html)), so overriding `QNetworkAccessManager::createRequest` ([https://doc.qt.io/qt-6/qnetworkaccessmanager.html](https://doc.qt.io/qt-6/qnetworkaccessmanager.html)) on a per-engine manager _can_ enforce a host allowlist for QML network calls, and local XHR file reads are disabled by default unless `QML_XHR_ALLOW_FILE_READ` is set ([https://doc.qt.io/qt-6/qml-qtqml-xmlhttprequest.html](https://doc.qt.io/qt-6/qml-qtqml-xmlhttprequest.html)). Even so, Option B cannot stop GUI-thread hangs, OOMs, `Qt.createQmlObject`, or arbitrary installed QML imports while multiplying JS heaps and complicating single-`QQuickWindow` item ownership (judgement). Measure before reconsidering: 8-widget cold start, RSS delta, and cross-engine `QQuickItem` stability on Qt 6.8; fail Option B if cold start exceeds 500 ms or RSS doubles (judgement). C6: In-process QML is acceptable for a consent-only platform that makes zero sandbox claims—the same pragmatic boundary KDE Plasma accepts for QML widgets ([https://pointieststick.com/2025/05/01/notes-from-the-graz-plasma-sprint/](https://pointieststick.com/2025/05/01/notes-from-the-graz-plasma-sprint/)) (judgement). Out-of-process hosting (embedding Wayland subsurfaces or offscreen textures plus IPC, paired with bubblewrap/seccomp to actually isolate) contradicts ADR-009 and is unsustainable for a solo developer (judgement).

  

## D. API, manifest, lifecycle

D1: Drop `securityLevel` and defer `translations` (unsolved per-package isolation) from v1.1; add `manifestVersion` and `minMeezVersion` (missing in §8.1 despite appearing in §12) (judgement). Reverse-DNS IDs are worth enforcing syntactically even without a registry: they prevent casual name collisions and cleanly reserve `org.meez.*` for built-ins (judgement). D2: Ship `apiVersion: 0` (experimental) in v1.1 (judgement). Freezing `apiVersion: 1` before two real external widgets exist guarantees locking in first-draft design mistakes; explicit `0` sets honest breakage expectations (judgement). D3: Pick **JSON-Schema-lite** (Option B: a strict subset of JSON Schema Draft 2020-12 covering `type`, `default`, `enum`, `minimum`/`maximum`, `title`, `description`, `format: "color"`, validated in-house without an external validator library) (judgement). Cut `settingsUi` custom QML panels from v1.1: generated forms cover nearly all dashboard widget needs, and custom settings QML doubles the UI and RTL contract (judgement). D4: AGREE—migrate built-ins onto `WidgetHost` during v1.1, not M3 (judgement). Leaving built-ins on private C++ plumbing guarantees the public API lacks primitives real widgets need and makes third-party cards second-class citizens (judgement). D5: AGREE with placeholder cards that preserve rect and settings on missing or broken widgets (judgement). Auto-deleting with one-click undo destroys user configuration after a transient upgrade failure once the undo window passes (judgement). Add a startup safe-mode recovery flag (`meez --safe-mode`) so a crashing or hanging widget never locks the user out of the board (judgement).

  

## E. Persistence and distribution

E1: AGREE with stable instance IDs + settings in the layout file and ephemeral cache in `~/.local/state/meez/widgets/<instanceId>/` (judgement). Two things break unless handled explicitly: orphaned state directories leaking forever after card deletion (prune unreferenced instance folders on startup), and v2→v3 config migration where legacy entries reuse `type` as `id` (generate unique instance IDs deterministically during migration) (judgement). E2: DISAGREE with shipping a static git index in v1.1; launch v1.1 with **local-install only** (directory or `.tar.zst`) (judgement). Checksums inside the same unmoderated index only verify transport integrity, not trustworthiness, and hosting an unmoderated central index turns a solo maintainer into a moderation bottleneck and reputational target (judgement). Minimum viable discovery: a plain links page in documentation until multiple real widgets exist (judgement). E3: Refuse to install a package whose ID collides with an already-installed package from a different source; within scan tiers, built-in `org.meez.*` always wins and user `~/.local/share` shadowing `/usr/share` logs a warning and surfaces in `doctor` (judgement). A layout referencing a rejected duplicate keeps its entry and renders a placeholder card pointing to `meez doctor` (judgement).

  

## F. Milestones and testing

F1: The M2 stop was justified only to settle the schema format; unblock M2 immediately (judgement). Build only the JSON-Schema-lite parser, non-mutating default resolution, and the generated settings form for the three built-in widgets—defer all registry and plugin-loading code to v1.1 (judgement). F2: DISAGREE with spending 1–2 weeks on a standalone `meez-widget-test` CLI before third-party authors exist (judgement). Smallest sufficient suite (2–3 days): QtTest unit tests for manifest/path-traversal validation, config v2→v3 migration, missing-widget round-trips, and four hostile QML fixtures (syntax error, `onCompleted` throw, undeclared host call, unsupported `apiVersion`) loaded in an offscreen `QQmlEngine` (judgement). F3: Keep in v1.1 (~4 weeks): `WidgetHost` with `apiVersion: 0`, manifest/registry/loader on one shared `QQmlEngine`, built-in migration, local directory/tarball install with blunt consent UI, placeholder error cards, and `--safe-mode` (judgement). Move to v1.2: Tier 1 declarative engine, static index, `settingsUi` custom QML panels, minisign verification, per-package `.qm` translations, and the standalone contract harness (judgement). F4: First prototype: load one migrated built-in (`TodoCard`) and one external QML card from `~/.local/share/meez/widgets/` into live `Board.qml` via a shared `QQmlEngine`, per-card `QQmlContext`, and `WidgetHost`, plus verify `--safe-mode` recovery after an intentional JS hang (judgement). Redesign or cancel if 8 loaded cards exceed 500 ms cold start, drop drag below 60 fps, or break M2's live-verified RTL and focus behavior (judgement).

## G. Top three changes

1. Move Tier 1, the static git index, and `settingsUi` to v1.2 — because shipping two widget frameworks, custom settings QML, and an unmoderated package directory doubles solo scope and supply-chain liability before a single external widget exists (judgement).
    
2. Delete aggregate `securityLevel` tiers and cut `clipboard`/`writeFile`/`secrets.json` from v1.1 — because in-process QML cannot enforce aggregate security labels, and plaintext secrets plus clipboard access add real blast radius without OS keyring backing (judgement).
    
3. Commit to one shared `QQmlEngine` plus a `--safe-mode` startup recovery mechanism — because per-widget engines add memory and `QQuickWindow` friction without real isolation, whereas crash-loop recovery directly protects users (judgement).
    

## H. Stop doing / do not build

- Do not build a parallel Tier 1 declarative renderer in v1.1; ship a configurable built-in HTTP/JSON card later if non-programmers ask for it (judgement).
    
- Do not host an unmoderated static package index in v1.1 (judgement).
    
- Do not implement plaintext `secrets.json` storage or a `clipboard` API in v1.1 (judgement).
    
- Do not build a 1–2 week standalone `meez-widget-test` CLI before external authors exist (judgement).
    
- Do not keep M2 settings blocked on v1.1 platform design (judgement).
    

## I. New risks the brief missed

- Startup crash or hang loop from a placed Tier 2 widget — an infinite JS loop or crash in a loaded card executes immediately on launch, locking the user out of the board — write a dirty-start sentinel cleared after first frame and auto-enter `--safe-mode` skipping third-party widgets on repeat crash (judgement).
    
- Global `QTranslator` collisions across third-party `.qm` packages — `QCoreApplication::installTranslator` is process-global ([https://doc.qt.io/qt-6/qtranslator.html](https://doc.qt.io/qt-6/qtranslator.html)), so two widgets shipping `Main.qml` contexts silently overwrite each other's translations — defer `.qm` support to v1.2 or use manifest-scoped JSON string maps instead (judgement).
    
- Symlink traversal in `.tar.zst` archives — rejecting `..` in `manifest.json` does not stop a symlink inside an extracted tarball from pointing outside the package directory — reject all symlinks during extraction and verify canonical realpaths stay inside the package root at load time (judgement).
    
- Arch/distro Qt upgrades breaking frozen third-party QML and stale QML disk caches — rolling Qt updates outpace unmaintained widgets, and cached bytecode can hide local edits — disable or version-key the QML disk cache for user widgets and document a strict Qt 6.8 QML module subset (judgement).
    

## J. What I would do in the first two weeks

1. Days 1–4: Unblock and finish M2 by implementing JSON-Schema-lite defaults, validation, and generated settings forms for the three built-in widgets, then resume v1.0 (M3–M4) and complete the 14-day ADR-011 dogfood gate (judgement).
    
2. Days 5–8 (only after v1.0 dogfood passes): Build the prototype loading one migrated built-in and one external QML card via a shared `QQmlEngine` and `WidgetHost`; measure 8-card cold start, RSS, drag frame time, and `--safe-mode` hang recovery (judgement).
    
3. Days 9–10: Freeze ADR-014 around the trimmed v1.1 scope (Tier 2 only, `apiVersion: 0`, flat capabilities, local install only) and park Tier 1 and the index in v1.2 (judgement).
    

## K. Confidence and gaps

- Overall confidence: HIGH on scope cuts, Qt/QML isolation limits, and distribution trade-offs; MEDIUM on exact startup/memory figures for 8+ dynamic QML cards (judgement).
    
- I could not judge: actual cold-start latency and RSS difference between shared vs per-widget `QQmlEngine` on the author's hardware (unmeasured in the brief); whether the ongoing ADR-011 dogfood gate will pass; and real external demand for third-party widgets (zero external users today).
    
- I assumed: shipping a reliable, daily-used v1.0 outranks launching a full plugin ecosystem immediately; solo part-time bandwidth is roughly 5–10 hours/week; and early Hyprland users tolerate manual local installs.
    
- Q24: The brief frames plugins as a contained v1.1 subsystem while halting v1.0's final M2 unit to architect an entire ecosystem—two tiers, a package index, custom settings QML, plaintext secrets, signatures, and a test harness—before the app has passed its own 14-day daily-use gate. Technically, it also misses process-global `QTranslator` collisions across third-party `.qm` files ([https://doc.qt.io/qt-6/qtranslator.html](https://doc.qt.io/qt-6/qtranslator.html)), symlink escapes in tarball installs, and the lack of a `--safe-mode` recovery path for startup hangs (judgement).