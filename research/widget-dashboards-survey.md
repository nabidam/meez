# Widget-dashboard landscape survey

**Scope:** customizable widget-grid dashboards — self-hosted web dashboards, browser new-tab extensions, kiosk/e-ink wall displays.
**Reference:** browser new-tab extension with search bar, shortcuts, todo, calendar, notes, weather, clock.
**Snapshot date:** 2026-12-22. Star counts, licenses and `pushed_at` pulled that day.

Legend for confidence: `[V]` verified this pass (API/file/registry read), `[K]` known/common knowledge, not re-verified this pass, `[?]` unknown or unverified.

---

## 0. Method + fetch failures (read this before trusting numbers)

Sources actually used:
- GitHub REST `/repos/{o}/{r}` — 17 repos got exact `stargazers_count`, `license.spdx_id`, `pushed_at`, `topics`. `[V]`
- GitHub search API — used for name-resolution (`search/repositories`). `[V]`
- `shields.io/github/*` JSON — stars/license/last-commit for repos hit by rate limits. `[V]` (rounded star strings)
- `data.jsdelivr.com/v1/packages/gh/{o}/{r}@HEAD?structure=flat` — **full file trees**, no auth, no limit. Used to count widgets/plugins/locales. `[V]`
- `raw.githubusercontent.com` — READMEs, `docs/*.md`, `types.ts`, `plugin-info.json`, `crowdin.yml`. `[V]`
- AMO (addons.mozilla.org) API v5 — Firefox store status: users, rating, `last_updated`, license, homepage. `[V]`
- `img.shields.io/chrome-web-store/v|rating/{id}.json` — Chrome store version + rating. `[V]`

Failures, recorded honestly:
| Attempt | Result |
|---|---|
| `websearch` tool (all queries) | **HTTP 403** every call. Zero web search available; all discovery via GitHub API/raw + known URLs. |
| GitHub REST core | 60 req/h limit hit mid-survey (`remaining: 0`). Filled gaps with shields.io + jsDelivr. |
| `gitlab.com` (Renewed Tab repo, API + `/-/raw/`) | **403** — Renewed Tab source not inspected. |
| `renewedtab.com` / `/en/help/` | timeout |
| `data.jsdelivr.com` for `homarr`, `lissy93/dashy`, `BookCatKid/TablissNG` | **403** (large repos) — used raw README/docs + GitHub HTML instead. |
| `raw.../homarr-labs/homarr/README.md` on any branch | **404** (file exists in web UI; raw path mismatch). Facts taken from rendered GitHub page. |
| `dakboard.com/site/pricing` | 404. Used homepage. |
| Chrome Web Store user counts (shields `users`) | `"not found"` for all ids → version/rating only. |
| AMO search: "tilde", "lonely tab", "infinity new tab", "every new tab" | no matching add-on. |
| GitHub search: "cosmic dashboard", "webportal", "bento home", `user:rmnhg` | no plausible match (details in §2.9). |

---

## 1. Self-hosted dashboards — master table

| Project | Repo | License | Stack | Stars | Last push | Widgets | Layout / DnD | Persistence | i18n | Theming |
|---|---|---|---|---|---|---|---|---|---|---|
| **Glance** | [glanceapp/glance](https://github.com/glanceapp/glance) | AGPL-3.0 | Go (single binary) + templ/HTML, no JS framework `[V]` | 38.7k | 2026-12-20 | 30 widget types as `widget-*.go` `[V]` | YAML pages → columns (`small`/`full`), **no DnD**, no drag-resize `[V]` | flat `glance.yml`, zero DB `[V]` | **none** — no locale dir in tree `[V]` | HSL theme keys (`background-color: 225 14 15`), 20+ presets in `docs/themes.md` `[V]` |
| **Homepage** | [gethomepage/homepage](https://github.com/gethomepage/homepage) | GPL-3.0 | Next.js + React, Node `[V]` | 34.2k | 2026-12-22 | ~160 service widgets (`src/widgets/*/component.jsx`) + info widgets `[V]` | YAML groups → cards; **no DnD** `[V]` | `services.yaml` / `bookmarks.yaml` / `widgets.yaml` / `settings.yaml`, no DB; Docker-label auto-discovery `[V]` | **45 locales**, RTL: ar, he `[V]` | CSS vars + `settings.yaml` themes, custom CSS |
| **Homarr** | [homarr-labs/homarr](https://github.com/homarr-labs/homarr) | Apache-2.0 | TypeScript, Bun/Turbo monorepo, Next.js + tRPC + Redis + WebSockets `[V]` | 5.6k | 2026-12-22 | 80+ integrations, "11K icons" in README (repo desc still says 20K) `[V]` | **explicit drag-and-drop grid system** `[V]` | database (SQLite/MySQL/Postgres) `[K]`, Drizzle `[?]` | translations via Crowdin → `packages/translation/src/lang/*.json`; count `[?]` | Mantine-based; per-board colours/backgrounds |
| **Dashy** | [lissy93/dashy](https://github.com/lissy93/dashy) | MIT | Vue 2/3 + Node, PWA `[V]` | 27.3k | 2026-12-20 | **~95+ documented widgets** (`docs/widgets.md`, 144 KB) `[V]` | sections → items; UI config editor, **no drag-resize** `[K]` | `conf.yml`, optional cloud backup/sync (gist etc.) `[V]` (README TOC) | language switcher `[V]`, count `[?]` | **40+ built-in themes** `[V]`, CSS vars, custom CSS |
| **Heimdall** | [linuxserver/Heimdall](https://github.com/linuxserver/Heimdall) | MIT | PHP / Laravel `[V]` | 9.45k | 2026-12-21 | app tiles only, no widget system `[K]` | tile grid, manual order `[K]` | SQLite (Laravel) `[K]` | partial `[?]` | per-app colour, light/dark |
| **Flame** | [pawelmalak/flame](https://github.com/pawelmalak/flame) | MIT | TypeScript, React + Node/Express `[V]` | 6.7k | 2026-06-25 | apps, bookmarks, weather, search, Docker labels `[V]` | GUI editors, pin-to-home, **no DnD** `[V]` | SQLite `[K]` | none `[?]` | **15 built-in themes + theme builder**, custom CSS `[V]` |
| **Organizr** | [causefx/Organizr](https://github.com/causefx/Organizr) | GPL-3.0 | PHP / Laravel `[V]` | 5.83k | 2026-05-19 | tabs + iframes, no widgets `[K]` | tabs, drag order `[K]` | SQLite/MySQL `[K]` | multi-lang `[?]` | themes per tab |
| **Dashdot** | [MauriceNino/dashdot](https://github.com/MauriceNino/dashdot) | MIT | TypeScript, React + Node `[V]` | 3.76k | 2026-12-22 | server stats only (CPU/RAM/net/storage) `[V]` | fixed cards, no DnD `[V]` | stateless, no config DB `[K]` | `[?]` | glassmorphism, accent colour |
| **Your Spotify** | [Yooooomi/your_spotify](https://github.com/Yooooomi/your_spotify) | GPL-3.0 | TypeScript, React + Mongo `[K]` | 4.66k | 2026-07-10 | listening stats dashboards `[V]` | fixed `[K]` | MongoDB `[K]` | `[?]` | light/dark |
| **Linkding** | [sissbruecker/linkding](https://github.com/sissbruecker/linkding) | MIT | Python/Django `[V]` | 11.6k | 2026-12-14 | bookmarks only `[V]` | list/grid toggle `[K]` | SQLite/Postgres `[K]` | yes, several `[?]` | light/dark/auto |
| **Home Assistant Lovelace** | [home-assistant/frontend](https://github.com/home-assistant/frontend) | Apache-2.0 | TypeScript, Lit web components `[V]` | 5.88k | 2026-12-22 | **cards** as widget unit; thousands via HACS `[K]` | **sections view: drag + resize per card** `[K]` | HA backend (SQLite/Postgres/MySQL), per-user dashboards `[K]` | ~80 locales, **RTL yes** `[K]` | full theme engine (`themes.yaml`), per-card CSS |

---

## 2. Self-hosted — per-project detail

### 2.1 Glance — closest to "opinionated widget feed", best single-binary story
`github.com/glanceapp/glance` · AGPL-3.0 · Go · 38.7k★ · pushed 2026-12-20 `[V]`

Widget inventory (one Go file each, `internal/glance/widget-*.go`) `[V]`:
`bookmarks, calendar (new + legacy), change-detection, clock, container (docker), custom-api, dns-stats, docker-containers, extension, group, hacker-news, html, iframe, lobsters, markets, monitor, reddit, releases, repository, rss, search, server-stats, split-column, todo, twitch-channels, twitch-top-games, videos, weather`

Structural facts that matter if you copy the model:
- Layout is **pages → columns(size) → widgets**, nested `group` and `split-column` widgets allow composition. Purely declarative YAML: `[V]` (`docs/glance.yml`).
- **Extensions = HTTP contract**, not a plugin API. Glance GETs a URL; the response's *headers* define the widget: `Widget-Title`, `Widget-Title-URL`, `Widget-Content-Type`, `Widget-Content-Frameless`; body currently `html` only; 30 min default cache (`cache: 1s` for dev). `[V]` — `docs/extensions.md`. This is the cheapest widget plugin spec of the whole survey and trivially reusable.
- `search` widget supports **bangs** (`docs/images/search-widget-bangs-preview.png`) `[V]`.
- No i18n at all (no locale directory in tree) `[V]`.
- Themes are raw CSS-ish HSL triplets in YAML, `contrast-multiplier` included `[V]`.

Reusable: the extensions header protocol; the `split-column`/`group` composition idea; weather/calendar/todo widget config shapes.

### 2.2 Homepage — biggest widget catalogue, YAML + Docker labels
`github.com/gethomepage/homepage` · GPL-3.0 · Next.js · 34.2k★ · pushed 2026-12-22 `[V]`
- **~160 service widgets** verified by counting `src/widgets/*/component.jsx` `[V]`; each widget = `component.jsx` + `widget.js` (server-side proxy) + sometimes `ping.js`. That pairing (server proxy for secrets/CORS + client component) is the cleanest architecture in this list for API-backed widgets.
- Widget authoring is documented in-repo: `docs/widgets/authoring/{api,component,getting-started,metadata,proxies,translations}.md` `[V]` — an actual **widget SDK spec with translations and metadata**, worth reading before designing your own.
- Config split: `services.yaml`, `bookmarks.yaml`, `widgets.yaml`, `settings.yaml` `[V]` (`docs/configs/services.md`).
- 45 locales incl. `ar`, `he` `[V]`.
- No drag/drop. Layout = groups → nested groups → cards, `columns:` hints.

### 2.3 Homarr — the DnD/no-YAML end of the spectrum
`github.com/homarr-labs/homarr` · Apache-2.0 · TS monorepo (Bun + Turbo, `apps/`, `packages/`) · 5.6k★ · pushed 2026-12-22 `[V]`
README claims `[V]`: "extensive drag and drop grid system", "no YAML", OIDC/LDAP SSO, "realtime widget updates using WebSockets, tRPC and Redis", "icon picker with over 11K icons", Kubernetes/Helm, BCrypt + AES-256-CBC for stored secrets, Crowdin translations.
Note the discrepancy: repo *description* says 20K icons, README body says 11K `[V]`. Treat icon counts as marketing.
Widget list is integration-per-service (~120 names rendered in README) `[V]`.
Architecture lesson: board/widget layout stored in DB with per-user permissions is what you need if you ever add multi-user; it costs you a DB and auth stack.

### 2.4 Dashy — widget breadth + theming, config-file centric
`github.com/lissy93/dashy` · MIT · Vue · 27.3k★ · pushed 2026-12-20 `[V]`
- `docs/widgets.md` is 144 KB and enumerates ~95 widgets in its TOC (clock, weather, weather forecast, RSS, calendar, image, public IP, domain monitor, crypto watchlist/wallet/history, code stats, mullvad, addy.io, vulnerability feed, exchange rates, sports, news, iframe, custom API/HTML, …) `[V]`.
- **40+ built-in themes** `[V]` (`docs/theming.md`), CSS variables, custom CSS via file/UI/config.
- Icon providers: auto favicon, Font Awesome, Simple Icons, generative, emoji, **selfh.st icons**, **home-lab icons**, Material, URL, local `[V]` (`docs/icons.md`).
- Features from README TOC `[V]`: multi-page, status indicators, auth, alternate views (workspace/minimal), opening methods, searching **and shortcuts**, config editor, cloud backup & sync, language switching.
- Kiosk friendliness: PWA + `/minimal` view is the usual wall-display combo `[K]`.

### 2.5 Heimdall / Organizr / Flame / Dashdot / Linkding — narrower, still useful references
- **Heimdall** (MIT, PHP, 9.45k★, active): pure launcher. Apps get "enhanced apps" (iframe-ish). No widget layer. Useful only for auth + tile UX.
- **Organizr** (GPL-3.0, PHP, 5.83k★, last push 2026-05-19 `[V]`): tabs of iframes, "homepage" tab, health checks. Essentially a reverse-proxy frontend, not a widget dashboard.
- **Flame** (MIT, TS/React, 6.7k★, pushed 2026-06-25 `[V]`): README-verified features `[V]`: GUI CRUD for apps/bookmarks, pinning, search with **local filtering + 11 web search providers + custom**, auth, custom CSS, **15 themes + theme builder**, weather widget with animated condition, **Docker label integration**. Design inspired by SUI. Good reference for "small self-hosted app that still feels designed".
- **Dashdot** (MIT, 3.76k★, very active): server metrics only. Reference for glassmorphism + gauge widgets, not for layout.
- **Linkding** (MIT, Django, 11.6k★): bookmarks only; included because people bolt it under dashboards. Has a REST API + browser extension — good example of "one job, API-first".

### 2.6 Home Assistant Lovelace — the mature customization model to copy
`home-assistant/frontend` · Apache-2.0 · Lit web components · 5.88k★ · pushed 2026-12-22 `[V]` (repo is only the frontend; the dashboard config lives in HA core). `[K]` for behaviour, not re-verified here:
- Unit of extension = a **card**; `custom:` prefix loads third-party cards; HACS is the distribution channel.
- Sections view: per-card drag, resize, column spans — the closest mainstream analogue to "widget grid with snap".
- Per-user, per-device dashboards; `kiosk_mode` community add-on strips the chrome for wall panels.
- Theming: `themes.yaml` variables consumed by every card → cards inherit themes for free. That is the single best idea to steal: **theme tokens as CSS vars, cards consume tokens only**.
- Card config is a JSON/YAML object per card, with `type`, `entity`, `layout_options` — a widget *instance* spec, separate from the widget *type*.

### 2.7 Your Spotify, and the "single-purpose dashboard" pattern
`Yooooomi/your_spotify` · GPL-3.0 · 4.66k★ · pushed 2026-07-10 `[V]`. Self-hosted Spotify listening stats; Mongo backend `[K]`. Pattern: one rich data view, no widget system. Only relevant as a widget *content* source (Homepage and Homarr both ship a `yourspotify` widget `[V]`).

### 2.8 "Desktop dashboard" wall/kiosk family → §5.

### 2.9 Items from the brief I could **not** identify (do not treat as existing)
| Claimed | What search actually returned |
|---|---|
| "Cosmic dashboard" | GitHub search `cosmic dashboard self-hosted` → 1 hit, an unrelated Raspberry Pi cosmic-ray project `[V]`. No dashboard by that name found. Possibly conflated with **Cosmos** (self-hosted cloud OS) `[?]`. |
| "Startpage by rmnhg" | `user:rmnhg` exists (52 repos) but **no startpage repo** — kernels/ROMs/calculator `[V]`. |
| "dashboard by ashwin" | no resolvable repo `[V]`. |
| "Webportal" | search `webportal dashboard homelab` → 0 results `[V]`. |
| "Bento" / "bento-home" | search → `BentoPi`, `KoalaStartpage`, `rzukic/bento` (data workspace, C#), none a widget dashboard `[V]`. `[?]` likely a proprietary/"bento grid" styling reference, not a product. |
| "Tilde", "Lonely Tab", "Kitty", "Every New Tab", "Infinity New Tab" | no AMO add-on and no GitHub repo matched `[V]`. Infinity New Tab is a known Chrome-only/closed-source extension `[K]`; the others likely Chrome-only or renamed. Unverifiable from here. |

---

## 3. Browser new-tab extensions — master table

Store columns: Firefox = AMO API (`users` = average daily users, `updated` = `last_updated`) `[V]`; Chrome = version + rating via shields (`users` unavailable) `[V]`.

| Extension | Repo | License | Stack | Stars | Last commit | FF users | FF updated | Chrome | Widgets | DnD / layout | Storage |
|---|---|---|---|---|---|---|---|---|---|---|---|
| **Tabliss** | [joelshepherd/tabliss](https://github.com/joelshepherd/tabliss) | GPL-3.0 | React 18 + TS + Sass + webpack, formatjs `[V]` | 2.81k | Jan 2024 `[V]` | 74,154 (4.63★, 2,451 ratings) | **2022-04-26** | yes `[K]` | **14** widget plugins `[V]` | fixed zones, no free drag in original `[K]` | `browser.storage.sync`, **100 KB total cap** `[V]` |
| **TablissNG** (active fork) | [BookCatKid/TablissNG](https://github.com/BookCatKid/TablissNG) | GPL-3.0 | same codebase, extended `[V]` | 489 | ~2026-12-18 `[V]` | 1,682 (4.71★) | 2026-09-21 | **v1.8.1, 4.8★** `[V]` | Tabliss 14 + Time Tracker, BTC Mempool, Top Sites, Binary Clock, Bookmarks, Custom HTML `[V]` | **"Free Move" drag mode** `[V]` | same sync storage `[K]` |
| **Bonjourr** | [victrme/Bonjourr](https://github.com/victrme/Bonjourr) | GPL-3.0 | TS, no framework, esbuild `[V]` | 2.22k | 2026-12-21 `[V]` | 13,497 (4.90★, 1,908) | 2026-07-15 (v22.3.0) | yes `[K]` | clock/date/world clock, greeting, weather, quick links+folders, search, notes, quotes?, background video `[V]` | **drag to move + resize widgets** (`features/move/widgets.ts`) `[V]` | localStorage + **browser sync + GitHub Gist sync + URL sync** `[V]` |
| **nightTab** | [zombieFox/nightTab](https://github.com/zombieFox/nightTab) | GPL-3.0 | vanilla JS ES modules, per-component folders `[V]` | 2.08k | 2024-10-19 `[V]` | 4,218 (4.83★) | **2021-10-02** | yes `[K]` | bookmark grid, clock, date, greeting, search (+engines), message, notes?, themes `[V]` | grid columns + bookmark drag; theme presets (30+) `[V]` | localStorage + **JSON export/import** `[K]` |
| **Renewed Tab** | GitLab: `gitlab.com/rubenwardy/renewedtab` `[V]` (AMO homepage) | GPL-3.0 `[V]` | Vue 3 + TS (plugin folder per widget) `[K]` | `[?]` (GitLab 403) | 2026-12-15 (AMO release) `[V]` | 1,838 (4.87★, 320) | **2026-12-15** (v1.27.2) | yes `[K]` | weather, news, RSS, **todo lists**, bookmarks, quotes, search, backgrounds `[V]` (AMO summary) | grid + move mode `[K]` | browser sync `[K]` |
| **Humble New Tab** | [ibillingsley/HumbleNewTabPage](https://github.com/ibillingsley/HumbleNewTabPage) | **MIT** `[V]` | vanilla JS, 43 files, no build step `[V]` | 784 | Apr 2025 `[V]` | 971 (4.77★) | 2025-06-12 (v1.26.2) | **v1.26.1, 4.9★** `[V]` | bookmarks, most visited, recently closed, weather (no todo/calendar) `[V]` | **drag-drop folders → columns, reorder** `[V]` | `chrome.storage.local` `[K]` |
| **MYNT (Material You New Tab)** | [prem-k-r/MaterialYouNewTab](https://github.com/prem-k-r/MaterialYouNewTab) | GPL-3.0 | vanilla JS, 100 files `[V]` | 799 | 2026-12 `[V]` | 1,564 (4.92★) | 2026-11-25 (v3.3.1125) | **v3.3.1125, 4.8★** `[V]` | clock, search, shortcuts, weather?, quotes, todo? `[K]` | fixed card layout `[K]` | localStorage `[K]` |
| **Mue** | [mue/mue](https://github.com/mue/mue) | **BSD-3-Clause** `[V]` | TS, bundled; 486 files; **24 manifest locales** `[V]` | 777 | Apr 2026 `[V]` | 198 (5.0★) | 2026-01-27 (v7.6.0) | **v7.6.0, 4.5★** `[V]` | weather, notes, bookmarks, "and more" + **Mue Marketplace (extensions/themes marketplace)** `[V]` | customisable layout `[V]`, drag `[?]` | `[?]` |
| **Momentum** | closed source | All Rights Reserved `[V]` | — | — | — | 31,585 (4.40★) | 2026-12-21 (v2.29.0) | yes | photo, focus, todo, weather, quotes, links (Plus paywall) `[K]` | fixed | cloud account |
| **start.me** | closed source | proprietary | — | — | — | 2,104 (Bookmarker ext) `[V]` | 2022-05-06 | yes | bookmarks, notes, widgets (paid tiers) `[K]` | drag grid | cloud account |

### 3.1 What the extension architectures actually teach

**Tabliss plugin contract** — the reference "widget instance" model, ~40 lines of types `[V]` (`src/plugins/types.ts`):
```ts
export type Config = {
  readonly key: string;                       // storage namespace + identity
  readonly name: string;                      // display name
  readonly description: string;
  readonly dashboardComponent: ComponentType<API<any, any>>;
  readonly settingsComponent?: ComponentType<API<any, any>>;
  readonly supportsBackdrop?: boolean;        // render behind content
};
// API gives each widget: data/setData (synced, 100KB budget), cache/setCache (local, big blobs), loader.push/pop
```
Directory shape per widget: `index.ts` (manifest+defaults), `Widget.tsx`, `WidgetSettings.tsx`, `types.ts`, optional `*.sass`. Update cost: add a folder + register in `src/plugins/widgets/index.ts`. Copy this shape.

**Bonjourr** — splits `scripts/features/{clock,weather,links,backgrounds,move,synchronization}` instead of "widgets", and has a genuine **sync layer with three backends** (`synchronization/{index,gist,url}.ts`) `[V]`. Its `features/move/` is a standalone drag/resize engine for widgets — reusable if you don't want a grid library.

**nightTab** — every UI atom is `src/component/<name>/{index.js,index.css}` `[V]`; theming is data (`themePreset/*/index.js`, 30+ presets) not CSS files `[V]`. Fully static: `index.html` + ES modules, no bundler visible in tree → **the easiest of all of these to serve from a local web server or kiosk webview** `[V]`.

**Renewed Tab** — the only one of the set with first-class todo + RSS + news + weather as *plugins* with per-plugin config schemas `[K]`; AMO summary confirms the widget set `[V]`. Source unreadable here (GitLab 403).

**Mue** — has an actual **marketplace** for widgets/themes `[V]` (README) — the only new-tab extension in this list with third-party distribution.

### 3.2 i18n / RTL, measured (locale directory counts) `[V]`
| Project | Locales | RTL locales present |
|---|---|---|
| Homepage | 45 | ar, he |
| Bonjourr | 42 (`_locales/*`) | ar, fa, he |
| MYNT | 33 (`locales/*.js`) | ar_SA, fa, ur |
| nightTab | 17 | **none** (no ar/fa/he) |
| mue | 24 (`manifest/_locales`) | `[?]` |
| Tabliss | formatjs pipeline (`src/locales/`, `IntlProvider.tsx`, `npm run translations`) `[V]` | `[?]` — locale list not enumerated |
| Glance | **0** | — |
| Flame | `[?]` | — |

Practical read: if RTL matters, **Bonjourr and MYNT ship it**; nightTab and Glance do not.

---

## 4. Cross-cutting comparison (the part worth designing against)

### 4.1 Widget extension contracts, ranked by reusability
1. **Glance extensions** — HTTP + 4 headers, any language, `[V]`. Cheapest possible: your widget server returns HTML + `Widget-Title`. Zero SDK.
2. **Homepage widget SDK** — `component.jsx` + `widget.js` proxy + metadata + translations, documented in `docs/widgets/authoring/` `[V]`. Best for API-key'd services (secrets stay server-side).
3. **Tabliss plugin type** — TS interface with `data`/`cache` split and settings component `[V]`. Best for client-only widgets.
4. **Renewed Tab plugin** — manifest + settings schema per plugin `[K]`.
5. **InkyPi plugin** — `plugin-info.json {display_name, id, class}` + Python class implementing `generate_image(settings, device_config) -> PIL.Image`, optional `settings.html` form, optional `render/*.html|css` `[V]`. Best for "render to a bitmap" targets.
6. **TRMNL recipe** — server-rendered Liquid template + fields, PNG out, shared recipe catalog `[V]`/`[K]`.
7. **Lovelace card** — `{type, ...config}` instance objects, `custom:` namespace, HACS distribution `[K]`.

### 4.2 Layout / customization depth ladder
`YAML columns (Glance, Homepage)` → `UI editor, fixed grid (Dashy, Flame)` → `drag grid (Homarr, Humble, TablissNG)` → `drag + resize + per-breakpoint (Bonjourr, Lovelace sections, DAKboard)`.
Nobody in the open-source new-tab space does snap-to-grid with resize *and* mobile breakpoints; that is the gap in the reference screenshot's category.

### 4.3 Persistence constraint that bites: `storage.sync` quota
Tabliss documents it in code: "the total Tabliss can store here is 100KB across all plugins" `[V]`. Chrome's `storage.sync` limits: ~100 KB total, 8 KB per item, 512 items `[K]`. Any widget holding a calendar cache or a background image **must** go to `storage.local`/IndexedDB. Bonjourr answers this with Gist sync + URL-encoded config `[V]`; a desktop overlay has no such limit, so porting an extension usually means *removing* the cache/data split, not adding one.

### 4.4 Search engine integration
- Glance: `search` widget with provider selection + **bangs** `[V]`.
- Flame: local filter + 11 providers + custom query URLs `[V]`.
- nightTab: search engine presets component + custom `[V]`; Bonjourr/Tabliss/MYNT: provider list + custom URL `[K]`.
- Dashy: `/` focus search + `!` shortcuts `[V]` (README TOC).
Standard shape to copy: `{id, name, urlTemplate, bang}` where `urlTemplate` contains `%s`.

### 4.5 Theming approaches
| Approach | Who | Trade-off |
|---|---|---|
| HSL triplets in YAML (`225 14 15`) | Glance `[V]` | tiny, easy to derive hover/borders with `lch`/`hsl` math; no per-widget overrides |
| CSS vars + preset list | Dashy (40+), Homepage, Lovelace `[V]`/`[K]` | best ecosystem fit; needs discipline |
| Theme objects in JS | nightTab (30+ presets as JS modules) `[V]` | exportable/shareable as JSON — good for a "theme gallery" feature |
| Theme builder UI | Flame `[V]` | users actually use it |

### 4.6 Icon packs (reusable as-is)
- **`homarr-labs/dashboard-icons`** — successor of `walkxcode/dashboard-icons`, served over jsDelivr, used across the ecosystem `[V]` (README badge references both paths).
- Dashy provider list: favicon auto-fetch, Font Awesome, Simple Icons, generative, emoji, **selfh.st icons**, home-lab icons, Material, URL, local `[V]`.
- Homarr: built-in picker, "11K icons" `[V]`.

---

## 5. Wall / kiosk / e-ink / Raspberry Pi family

| Project | Repo | License | Stack | Stars | Last push | Model |
|---|---|---|---|---|---|---|
| **MagicMirror²** | [MagicMirrorOrg/MagicMirror](https://github.com/MagicMirrorOrg/MagicMirror) | MIT | Node + Electron/browser, module system | 24.3k | 2026-12-21 | **module per widget** (`MMM-*`), `config.js`, DOM-based; the original "web dashboard on a display" |
| **InkyPi** | [fatihak/InkyPi](https://github.com/fatihak/InkyPi) | GPL-3.0 | Python/Flask + Pillow, Raspberry Pi e-ink | 4.32k | 2026-11-04 | plugin dirs, `plugin-info.json`, web UI to pick plugin + schedule |
| **TRMNL firmware** | [usetrmnl/trmnl-firmware](https://github.com/usetrmnl/trmnl-firmware) | GPL-3.0 | C (ESP32-C3) | 1.24k | 2026-12-22 | device polls server for a 1-bit PNG |
| **TRMNL BYOS servers** | [usetrmnl/terminus](https://github.com/usetrmnl/terminus) 819★ MIT · [usetrmnl/larapaper](https://github.com/usetrmnl/larapaper) 474★ MIT · [usetrmnl/inker](https://github.com/usetrmnl/inker) 153★ | MIT | Ruby/Rails, PHP/Laravel, TS/React/Prisma `[V]` | — | 2026-12 | "recipes" = Liquid templates + fields, community catalog `[V]` (larapaper README) |
| **Anthias** (ex-Screenly OSE) | [Screenly/Anthias](https://github.com/Screenly/Anthias) | `NOASSERTION` (non-OSI-ish) `[V]` | Python/Django + Docker, Pi digital signage | 3.79k | 2026-12-22 | asset playlists, web UI; kiosk browser rendering |
| **WallPanel** | [TheTimeWalker/wallpanel-android](https://github.com/TheTimeWalker/wallpanel-android) | Apache-2.0 | Kotlin/Android | 610 | 2025-05-05, **archived** `[V]` | Android WebView kiosk + MQTT + motion/sensors — the canonical "HA wall tablet" app |
| **DAKboard** | [dakboard.com](https://dakboard.com/) | proprietary SaaS | cloud | — | — | **drag, drop, resizable block framework**; any browser/RPi/TV; free tier + paid; embeds HA dashboards; API docs; free RPi OS image `[V]` |
| **Dashy kiosk** | — | — | — | — | — | Dashy `/minimal` view + PWA on a kiosk browser `[K]` |
| **eww** | [elkowar/eww](https://github.com/elkowar/eww) | MIT | Rust + GTK3, Yuck config (Lisp-like) | 13k `[V]` | Jul 2026 `[V]` | **layer-shell-capable** windows with `namespace`, `anchor`, `stacking`, `exclusive`, `focusable` `[V]` (`docs/src/configuration.md`); widgets: box, label, image, graph, circular-progress, systray, transform — **no webview widget** `[V]` (no `webkit*` file in tree) |
| **Quickshell** | [quickshell-mirror/quickshell](https://github.com/quickshell-mirror/quickshell) | LGPL-3.0 | C++/QtQuick (QML) | 3.31k | 2026-10-22 | Wayland/X11 shell toolkit, layer shell; QML widgets |

Notes:
- e-ink family (InkyPi, TRMNL) is architecturally the *opposite* of a widget grid: one full-frame render per refresh, no interaction, plugin returns a bitmap. Useful only for their plugin metadata + scheduling model.
- DAKboard is the closest commercial match to the reference screenshot's *layout editor*, and it is the only one here with "drag, drop and **resizable** blocks" as the headline feature `[V]`.
- MagicMirror is worth reading for `config.js` module declaration shape (`{module: "MMM-X", position: "top_left", config: {...}}`) — position-keyed widget placement, dead simple, no grid math.

---

## 6. Adapting any of this to a Wayland desktop overlay

Hard constraint: **`wlr-layer-shell` is a Wayland protocol that no mainstream browser implements.** Chromium and Firefox map to `xdg-toplevel` windows; `layer-shell` clients are things like bars, launchers, notification daemons. Nothing in the survey ships a layer-shell-hosted webview, and eww — the obvious host — has **no webview widget** `[V]`. So there is no "install X and it's an overlay" answer. Four real routes, cheapest first:

**A. Dedicated kiosk session / second output — works today, zero code**
`cage` ([cage-kiosk/cage](https://github.com/cage-kiosk/cage), MIT, 2.2k★, pushed 2026-11-26 `[V]`) is a single-app Wayland kiosk compositor:
```
cage -- chromium --kiosk --ozone-platform=wayland http://localhost:8080
```
Run on a second VT (`Ctrl+Alt+F2`) or a second output; a second `cage` instance per output is the standard wall-panel trick. Loses click-through and z-order, gains total reliability. This is what every homelab wall display actually does.

**B. GTK4 + WebKitGTK + `gtk4-layer-shell` — true background layer, needs ~150 lines of glue**
[wmww/gtk4-layer-shell](https://github.com/wmww/gtk4-layer-shell) (MIT, 355★, pushed 2026-11-29 `[V]`) exposes the protocol from GTK4. Shape of the host:
- `gtk_layer_init_for_window`, `gtk_layer_set_layer(w, GTK_LAYER_SHELL_LAYER_BACKGROUND)`, `set_anchors` all edges, `set_exclusive_zone(-1)` (no reserved space), `set_namespace("dashboard")`.
- `WebKitWebView` with `webkit_web_view_set_background_color(rgba(0,0,0,0))` for transparency.
- Input: empty input region → clicks pass through to the desktop, or non-empty on a "interactive mode" toggle (this is the pattern kiosk apps use for "hold to edit").
- Compositor support required: Hyprland, sway, river, niri, KDE — all implement layer-shell `[K]`.
This is the only route that gives you wallpaper-level placement *and* a real DOM/widget engine.

**C. Normal window + compositor rules — pragmatic middle ground**
Keep the dashboard as an ordinary browser window pinned to a workspace, unfocused, borderless:
- Hyprland: `windowrulev2 = float,class:^(dashboard)$`, `nofocus`, `noblur`, `bordersize 0`, `workspace special:dash silent` — note Hyprland's `layerrule` applies **only to layer-shell clients**, so a browser window cannot be pushed *behind* other windows without a plugin `[K]`; unverified plugin claims were excluded from this report.
- niri: `window-rule { open-on-workspace "dash"; }` + `default-column-width` — same caveat `[K]`.
- Ship a `--app=` Chromium window (`chromium --app=http://localhost:8080 --window-size=...`) so there's no browser chrome to hide.

**D. Render-to-image — for e-ink / wallpaper / zero-interaction**
Server renders PNG via headless Chromium (or InkyPi/TRMNL-style plugin) and `swaybg`/`hyprpaper` displays it. Stateless, coma-grade stable, no hover/click. Right choice if the widgets are read-only (clock, weather, calendar, todo read view).

Implications for widget code if you pick A/B/C: assume **no `chrome.*` APIs** (rules out Tabliss/Bonjourr as-is — they call `browser.storage.sync`), assume **localStorage or IndexedDB or a tiny backend**, assume **viewport = one output resolution** (so `@media` breakpoints misfire; use container queries or explicit per-column config), and assume **no browser UI** (no omnibox → your search widget must own `Enter`).

Best candidates for overlay reuse, ranked:
1. **nightTab** — static files, no build, vanilla JS, JSON import/export `[V]`. Strip the manifest and it runs from `python -m http.server`.
2. **Humble New Tab** — 43 files, vanilla, MIT `[V]`. Same trick, permissive license.
3. **MYNT** — static, 33 locales incl. RTL `[V]`.
4. **Glance** — Go binary, YAML config, HTTP-rendered; host it and point the overlay at it. Best data-widget coverage with least frontend work.
5. **Bonjourr** — most polished, but sync layer + build step make it the heaviest to de-extension-ify `[V]`.

---

## 7. What is directly reusable (concrete artifacts)

| Artifact | Where | Use |
|---|---|---|
| Widget instance type (`key/name/description/dashboardComponent/settingsComponent/data/cache`) | `tabliss/src/plugins/types.ts` `[V]` | your widget registry interface |
| Widget SDK doc set (component + server proxy + metadata + translations) | `homepage/docs/widgets/authoring/*` `[V]` | how to spec API-backed widgets |
| HTTP-header plugin protocol (`Widget-Title`, `Widget-Title-URL`, `Widget-Content-Type`, `Widget-Content-Frameless`) | `glance/docs/extensions.md` `[V]` | out-of-process widgets, any language |
| Plugin metadata file (`{display_name,id,class}`) + `generate_image(settings, device_config)` | `InkyPi/src/plugins/*/plugin-info.json`, `docs/building_plugins.md` `[V]` | bitmap/read-only widget targets |
| Drag+resize engine for widgets | `Bonjourr/src/scripts/features/move/` `[V]` | if avoiding a grid lib |
| Multi-backend config sync (local → gist → URL) | `Bonjourr/src/scripts/features/synchronization/` `[V]` | config portability/sharing |
| Theme presets as data modules (30+) | `nightTab/src/component/themePreset/*` `[V]` | theme gallery + share codes |
| Search provider record `{name, urlTemplate %s, bang}` | Glance `search` widget, Flame custom queries `[V]` | search bar |
| Icon set served by CDN | `homarr-labs/dashboard-icons` `[V]` | shortcuts/app icons with no bundling |
| YAML shapes for calendar/todo/weather/rss | `glance/docs/glance.yml`, `homepage/docs/widgets/*` `[V]` | config schema precedent |
| Position-keyed module config (`{module, position, config}`) | MagicMirror `[K]` | simplest possible layout model |

---

## 8. Honest gaps in this survey

- **Renewed Tab**: source never fetched (GitLab 403, site timeout). Stack inferred; only store metadata + widget list are verified.
- **Chrome Web Store** user counts unavailable; only version/rating for 4 extensions. CWS listing status for Tabliss/Bonjourr/nightTab/Renewed Tab is `[K]`, not `[V]`.
- **Homarr** database engines and i18n locale count: derived from docs/`crowdin.yml`, not from running it.
- **Tabliss** locale list not enumerated; `[?]` on RTL.
- **Dashy** language count, **Flame**/**Heimdall**/**Organizr**/**Dashdot** persistence specifics: `[K]`, not read from source.
- **Wayland plugin claims** (e.g. "pin a normal window as wallpaper") were deliberately not asserted; the only verified layer-shell facts are gtk4-layer-shell's existence, eww's layer window options, and eww's *lack* of a webview.
- Named-but-unfindable projects (§2.9) may exist under different names; absence here is not proof of non-existence, only that GitHub search + AMO search produced nothing.
