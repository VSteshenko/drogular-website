# Drogular Website

Official website for [Drogular](https://github.com/VSteshenko/drogular).
This is an **independent application** built entirely on Drogular's public API.

## Status

Website **0.1 — Stage E.2B (Mini Store Demo Runtime)**.

Implemented:

- Shared SSR layout (`layoutPath()`, `@content`, header/footer `@include`s).
- A responsive, accessible landing page, including reusable `Home` component.
- Design tokens, buttons, cards, responsive desktop/mobile navigation, a skip link,
  semantic landmarks and reduced-motion support.
- Light/dark theme (OS preference by default; optional persistent manual override).
- Shared metadata and language-aware per-page SSR with explicit EN/DE routes.
- Home, About and Releases pages, all with English and German translations.
- `FileTranslationProvider` with flat JSON catalogs (`resources/localization/`).
- Language switch and alternate-language links without cookies or JavaScript.
- Branded navigation icon, favicon and touch icon served from `public/`.
- GoogleTest coverage for SSR layout, assets, application configuration and CLI.
- Versioned Documentation Portal built from the pinned Drogular `docs/` tree.
- Native CommonMark/GFM rendering (MD4C), breadcrumb and grouped navigation.
- Server-side full-text search with no JavaScript requirement, Markdown links rewritten
  to canonical website URLs, separate English/German site navigation and metadata.
- Syntax highlighting and code-copy progressive enhancement, without an external CDN.
- Documentation requests return HTTP 404 for missing pages and unsupported versions.

Stage E.1 provides a bilingual **Demo Gallery** at `/examples` and `/de/examples`.
It lists source links for Mini Store, PortalDemo, JobsDemo, TodoPWA, System
Monitor and AuthSample. **This stage does not deploy or expose live demos.**
Mini Store launch is intentionally disabled until a separate isolated runtime
is deployed and the operator opts in. Playground is not available yet.
Navigation points to real pages, homepage preview sections, or existing GitHub resources.
The framework releases page contains editorial summaries and links to authoritative
release notes; it is not a replacement for GitHub changelogs.

## Stage E.2A — Mini Store demo-session foundation

A bounded, thread-safe and ephemeral `DemoSessionRegistry<MiniStoreStore>` is
now tested against the real Mini Store data model from the pinned framework
checkout. Each session has its **own mutable catalog and orders**, a secure
256-bit random token, fixed TTL, independent Reset Demo state and a hard
capacity limit. The common Website process is deliberately unaffected.

Stage E.2B now includes a separate opt-in Mini Store executable, protecting
all original pages, fragments and write actions with per-visitor state. It has
**not been deployed publicly**; the Website launch link remains disabled until
staging checks and deployment verification are complete. See
[`deploy/mini_store/README.md`](deploy/mini_store/README.md) for the runtime,
build commands, controls and security checklist.

## Requirements

- CMake 3.24+ and a C++20 compiler
- Drogon installed and findable by CMake (`find_package(Drogon REQUIRED)`)
- Git access on first configure to fetch Drogular `v0.27.1`
- MD4C 0.5.2 (fetched during CMake configure for Markdown conversion)
- GoogleTest 1.17.0 for tests (found locally or fetched automatically; disable with `-DDROGULAR_WEBSITE_BUILD_TESTS=OFF`)

The framework is pinned to **Drogular `v0.27.1`** in `CMakeLists.txt`.
Do not track the framework's development branch in production.
Drogular 0.27.1 was released on 29 November 2026. Features such as health/readiness,
recursive static files and authentication/authorization policies are opt-in;
changing this tag does not enable them or secure existing routes.
For a clean dependency upgrade if an old CMake FetchContent checkout is stale,
configure in a new build directory.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

If Drogon was installed into a custom prefix, add
`-DCMAKE_PREFIX_PATH=/path/to/drogon-install` at configuration time.

## Run

Run **from the repository root**: `templates/` and `public/` are relative
to the process's working directory.

```bash
./build/drogular_website --help
./build/drogular_website --version
./build/drogular_website --port 8080 --env development
```

Open <http://localhost:8080/>. Public assets are served under `/assets`.

| English | German |
| --- | --- |
| `/` | `/de` |
| `/about` | `/de/about` |
| `/examples` | `/de/examples` |
| `/releases` | `/de/releases` |
| `/docs` (redirect) | `/de/docs` (redirect) |
| `/docs/v0.27.1` | `/de/docs/v0.27.1` |
| `/docs/v0.27.1/getting-started/installation` | `/de/docs/v0.27.1/getting-started/installation` |
| `/docs/v0.27.1/search?q=router` | `/de/docs/v0.27.1/search?q=router` |

The language selector uses explicit localized URLs, so it works without JS,
cookies or server-side language negotiation. HTML `lang`, SEO alternate links,
all navigation destinations and metadata follow the selected URL locale.

### Development and production profiles

| Setting | `development` (default) | `production` |
| --- | --- | --- |
| Template cache | Disabled | Enabled |
| Static cache | Development profile (no Cache-Control) | Production profile (24h max-age, ETag, Last-Modified) |
| Developer Tools | Disabled | Disabled |

Developer Tools remain **explicitly disabled** in both modes because
`App::run()` binds all interfaces (`0.0.0.0`). Never expose a development
instance directly to the internet. For public deployments use `--env production`
behind Nginx and restrict the app port in the host firewall/security group.

Environment variables are useful for future systemd/Docker deployments:

```bash
DROGULAR_WEBSITE_PORT=8088 DROGULAR_WEBSITE_ENV=production ./build/drogular_website
```

CLI arguments override environment variables. Invalid values cause a nonzero
exit; port 0 is intentionally prohibited.

## Stage E.1 — Demo Gallery and launch controls

The gallery is real SSR content in the Website process; examples remain in the
**Drogular framework repository**, pinned at `v0.27.1`. It does not build or
modify Mini Store and does not run a mini-store server inside the Website.

A Mini Store **Launch demo** button is rendered only when BOTH variables are
configured at Website startup:

```bash
DROGULAR_WEBSITE_MINI_STORE_READY=1 \
DROGULAR_WEBSITE_MINI_STORE_URL=https://store.example.org \
./build/drogular_website --env production
```

`store.example.org` is only an example: the operator must substitute an
existing, securely deployed host. In production only an `https://` origin is
accepted (no path, credentials, query or fragment). For local development,
`http://localhost:8083` or `http://127.0.0.1:8083` are allowed. Setting a link
does **not** start a process, prove isolation, or secure the target; the two
variables form an explicit publication gate, not an automated security check.

**Before enabling:** provide a separate runtime/container or VM with restricted
network access and resource limits; disable Developer Tools and diagnostics;
implement per-visitor data isolation and reset/TTL cleanup; guard staff and
write actions; verify HTTPS, session boundaries, safe errors and rate limits.
The original Mini Store uses a shared `MiniStoreStore` singleton, so do **not**
expose that unmodified upstream example on the public internet. Stage E.2 uses
a separately built, adapted Demo Runtime with isolated visitor state.
After a framework upgrade, verify the adapter's fail-closed checks and all
Mini Store HTTP isolation tests before enabling the public launch link.

## Documentation source and deployment

The Website does **not** copy or edit framework Markdown inside its own source
repository. CMake copies `docs/` from the pinned `v0.27.1` Drogular checkout
into `build/website-docs/v0.27.1/` during configuration. The application reads
and indexes this snapshot once, on the first docs request, using the Website's
singleton `DocumentationRepository`. No external database or search service.
Search is deliberately simple case-insensitive ranking over the pinned
Markdown corpus (title, path, body) and returns up to 30 matches.

**Production:** deploy the complete `build/website-docs/` folder beside the
website's templates, translation catalogs, assets and executable, and set:

```bash
DROGULAR_WEBSITE_DOCS_ROOT=/srv/drogular-website/website-docs \
  ./drogular_website --env production --port 8080
```

Avoid relying on the build directory's absolute path after deployment. For a
future release, place older pinned snapshots into the same root under their
version name (e.g. `v0.25.0`); the Portal automatically discovers them and
exposes a version selector. This deployment packages only `v0.27.1` documentation, so it does not
falsely advertise missing historical documentation. Page metadata/navigation are
translated into EN/DE; technical Markdown stays in its original English until
translations are available. The URL locale is preserved for internal links.

The renderer disables embedded raw HTML. Documentation source is reviewed
framework Markdown from a fixed Git tag, not arbitrary user uploads. The
server uses a read-only index; no public Markdown-editing API is exposed.

## Design system and layouts

- `templates/layouts/main.html`: common HTML `<head>`, asset links, and page slot.
- `templates/partials/header.html` and `footer.html`: shared navigation/branding.
- `templates/pages/home.html`: homepage content rendered into `@content`.
- `templates/components/home.html`: reusable `Home` component, expanded by Drogular.
- `src/ui/website_page_support.*`: shared localized metadata, navigation URLs,
  and escaped translation variables through `RenderContext` and `TranslationSupport`.
- `src/features/{about,releases}/`: dedicated bilingual `TemplatePage` routes.
- `resources/localization/{en,de}.json`: flat `FileTranslationProvider` catalogs;
  always add matching keys in both languages. After changing files restart the
  process, since catalogs load once when the service is created.
- `public/docs-0.1.css` and `public/docs-0.1.js`: documentation layout,
  native code highlighting and accessible copy buttons (progressive enhancement).
- `src/features/documentation/`: document indexing, Markdown rendering, safe
  slug lookups, SSR routes and server-side search.
- `public/site-0.1.css`: colors, spacing, typography, button/card styles,
  light/dark tokens, and mobile layout.
- `public/theme-0.1.js`: dependency-free theme switch and `localStorage` persistence.
- `public/icon-64.png`: lightweight logo mark for Header and Footer.
- `public/favicon.ico` and `public/icon-192.png`: browser and mobile icons.
- Original high-resolution branding files remain in `public/` for future pages.

With JavaScript disabled, the site remains navigable and automatically follows
`prefers-color-scheme` via CSS. With JavaScript enabled, the toggle persists
an explicit `light`/`dark` choice locally. Assets have a versioned basename to
avoid stale browser caches when these styles change. No font CDN or
third-party frontend framework is required.

**Adding a new page:** define an EN/DE `TemplatePage` variant with a shared
`templatePath()`/`layoutPath()`, call `WebsitePageSupport::applyLocalized()` in
`onInit()`, and register `/slug` plus `/de/slug` in a feature routes module.
Add translated content to both JSON catalogs and list the keys in
`website_page_support.cpp`. The `tr_` binding replaces each dot with `_`.
Keep the shared layout and components single-source; do not duplicate pages.

## Tests

The website uses **GoogleTest 1.17.0** like Drogular, registering cases through
`gtest_discover_tests()`; no Python, curl or external HTTP client is required.

```bash
cmake -S . -B build -DDROGULAR_WEBSITE_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
ctest --test-dir build -R WebsiteHttpTests --output-on-failure
./build/website_tests --gtest_list_tests
```

Test coverage:

- `WebsiteOptionsTests`: CLI, environment variables and validation.
- `WebsiteApplicationTests`: app profiles, caching, routes and disabled developer tools.
- `WebsitePageTests`: shared layout, localized page metadata, catalog parity,
  and German URL mapping.
- `WebsiteCliTests`: executable help/version/errors.
- `WebsiteHttpTests`: starts the actual website in development and production,
  checks rendered layout, nested component, page landmarks, static CSS/JS,
  HTTP 200/404, EN/DE pages, navigation and assets; cleans up the child process.

HTTP integration tests currently use POSIX processes/sockets (Linux/macOS).
They launch from the repository root to resolve relative paths and enforce a
bounded startup wait. The existing GitHub Actions workflow builds and tests
on Ubuntu x64 and ARM64. It builds Drogon v1.9.13 from source with ORM,
examples, drogon_ctl, Brotli and YAML configuration disabled. CI does not deploy.

## Source layout

```text
src/
  main.cpp
  application/website_options.*
  application/website_application.*
  ui/website_page_support.*
  features/home/{home_page.hpp,home_component.hpp,home_routes.*}
  features/about/{about_page.hpp,about_routes.*}
  features/releases/{releases_page.hpp,releases_routes.*}
  features/examples/{demo_catalog_config.*,examples_page.hpp,examples_routes.*}
templates/
  layouts/main.html
  partials/{header,footer}.html
  pages/{home,about,releases,examples}.html
  components/home.html
resources/localization/{en,de}.json
public/
  site-0.1.css
  theme-0.1.js
  icon-64.png, icon-192.png, favicon.ico
  logo.png, logo.svg, other supplied icons
tests/
  application/                        GoogleTest: CLI, app setup, page metadata
  examples/                           GoogleTest: safe launch URL configuration
  http/                               GoogleTest: executable + HTTP integration
  support/                            POSIX subprocess and HTTP helpers
.github/workflows/ci.yml             Linux x64/ARM64 build-and-test workflow
```

## Stage E.2B — Mini Store demo service (opt-in)

An isolated `drogular_mini_store_demo` executable is now implemented in
`src/demo_runtime/`, separately from the Website server. Set
`-DDROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO=ON` to build the runtime and enable
real HTTP integration tests. The default remains **OFF** so the website can be
built without starting or deploying the public demo.

CMake adapts the pinned framework example into `build/generated/mini_store_demo_overlay`
using `tools/prepare_mini_store_demo.py`. All original pages, actions and
fragments resolve their `MiniStoreStore` and cart through the current visitor's
bounded demo session instead of shared singleton services. The adapter rejects
unknown upstream source changes during CMake configuration.

Refer to `deploy/mini_store/README.md` for local launch, POST-only session start,
Reset/End, cookie/Origin security controls, deployment warnings and tests.
**No public deployment is performed and the Gallery launch link remains OFF**
until the production deployment passes full integration and security review.

Next: Stage E.2C container packaging and deployment verification, then Stage F interactive examples.

## Drogular 0.27 migration and feature adoption

- Framework source: exactly `v0.27.1`, set in the single
  `WEBSITE_FRAMEWORK_VERSION` CMake variable and used by `FetchContent`.
- Docs: the CMake snapshot, links, search, localized navigation and tests
  all target `/docs/v0.27.1` (or `/de/docs/v0.27.1`). The previous 0.26 release
  still appears in the *historical* Releases page, but older docs are not
  published until an explicit snapshot is added.
- Mini Store: the adapter's audited call-site and route checks remain strict;
  the 0.27 upstream input is **not assumed compatible** merely because CMake
  configures the core website. Configure with
  `-DDROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO=ON` and rerun its HTTP tests.
- Health/Readiness: Drogular 0.27 offers opt-in `/health/live` and
  `/health/ready`. Enable and restrict them as part of Stage E.2C (reverse
  proxy, access policy and deployment checks); they are not made publicly
  accessible merely by this dependency upgrade.
- Principal, authentication adapters and route policies are likewise opt-in.
  The Website and Mini Store remain on their explicitly reviewed application
  security paths until we add and test those features in a separate step.

### Recommended verification after upgrading

```bash
cmake -S . -B cmake-build-027 -DCMAKE_BUILD_TYPE=Debug \
  -DDROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO=ON
cmake --build cmake-build-027 --parallel 8
ctest --test-dir cmake-build-027 --output-on-failure
```

Using a new CMake build directory avoids accidentally keeping the old
`v0.26.1` FetchContent checkout. Keep the public Mini Store launch gated
until the 0.27 adapter and its integration tests pass.

## Stage E.2C — Production packaging & verification

A Docker multi-stage build and an Oracle deployment guide are provided in
`deploy/oracle/`. Drogular Website and the isolated Mini Store use **separate
images and processes**. This stage prepares a reproducible Linux ARM64 release;
it does **not** publish the demo or enable the Gallery's launch button.

- `deploy/Dockerfile`: two production image targets, `website` and `mini-store`.
- `deploy/oracle/compose.yaml`: loopback-bound services with health checks,
  unprivileged users and resource limits.
- `deploy/oracle/nginx.example.conf`: HTTPS proxy for both hosts; all
  `/health/` and internal Drogular diagnostics routes are blocked publicly.
- `deploy/oracle/verify.sh`: local readiness and content checks.
- `deploy/oracle/deploy.sh`: candidate deployment with automatic rollback to
  prior image pins if probes fail (same-host restart, not zero-downtime).

Read `deploy/oracle/README.md` for image builds, smoke verification, rollback,
public endpoint checks, and safety requirements. `MINISTORE_DEMO_CONTENT_ROOT`
is required in production and points to the generated Mini Store overlay (with
`templates/`, `public/`, and `resources/localization/`). The official Website
uses `DROGULAR_WEBSITE_DOCS_ROOT` for the deployed versioned snapshot.

## Stage E.2C.1 — Production-parity container tests

The ARM64 GitHub Actions container workflow now launches **the exact same**
`deploy/oracle/compose.yaml` used on Oracle, rather than a relaxed `docker run`.
It waits for both services' health checks, probes the Website and Mini Store
HTTP routes, and verifies read-only filesystems, unprivileged UID, writable
`/tmp` tmpfs mounts, resource limits, separate networks, and loopback-only
ports using `deploy/oracle/verify_container_security.py`. Finally it scans
both containers' logs (including stderr) for filesystem errors such as
`Permission denied` and `Read-only file system`, even if HTTP probes pass.

The verification script has standalone Python unit tests:

```bash
python3 -m unittest discover -s tests/deployment -p 'test_*.py' -v
```

On workflow failure, container status and the final 250 log lines are printed
**before** the containers are removed. See `deploy/oracle/README.md` for the
same manual staging procedure; GitHub Actions does not deploy to Oracle or
make the Mini Store public.
