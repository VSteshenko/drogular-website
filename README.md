# Drogular Website

Official website for [Drogular](https://github.com/VSteshenko/drogular).
This is an **independent application** built entirely on Drogular's public API.

## Status

Website **0.1 — Stage C (Website Pages & Localization)**.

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

The searchable Documentation Portal, live demos and Playground are **not available yet**.
Navigation points to real pages, homepage preview sections, or existing GitHub resources.
The framework releases page contains editorial summaries and links to authoritative
release notes; it is not a replacement for GitHub changelogs.

## Requirements

- CMake 3.24+ and a C++20 compiler
- Drogon installed and findable by CMake (`find_package(Drogon REQUIRED)`)
- Git access on first configure to fetch Drogular `v0.26.1`
- GoogleTest 1.17.0 for tests (found locally or fetched automatically; disable with `-DDROGULAR_WEBSITE_BUILD_TESTS=OFF`)

The framework is pinned to **Drogular `v0.26.1`** in `CMakeLists.txt`.
Do not track the framework's development branch in production.
The 0.26 release is currently published under the `v0.26.1` Git tag.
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
| `/releases` | `/de/releases` |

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
templates/
  layouts/main.html
  partials/{header,footer}.html
  pages/{home,about,releases}.html
  components/home.html
resources/localization/{en,de}.json
public/
  site-0.1.css
  theme-0.1.js
  icon-64.png, icon-192.png, favicon.ico
  logo.png, logo.svg, other supplied icons
tests/
  application/                        GoogleTest: CLI, app setup, page metadata
  http/                               GoogleTest: executable + HTTP integration
  support/                            POSIX subprocess and HTTP helpers
.github/workflows/ci.yml             Linux x64/ARM64 build-and-test workflow
```

Next: **Stage D — Documentation Portal**, using versioned source docs from the
Drogular framework repository. Live demos and interactive Playground follow later.
