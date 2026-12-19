> Stage E.2C: for actual container packaging and Oracle deployment, see
> `deploy/oracle/README.md`. This document describes the Mini Store runtime
> and remains useful for local debugging.

# Mini Store Demo Runtime — Stage E.2B

This version adds a **separate** `drogular_mini_store_demo` executable. It is not
part of the website process, and the website's launch button stays disabled
until an operator has verified staging and explicitly configured its HTTPS URL.

## Build and run locally

The CMake build fetches pinned Drogular `v0.27.1`, and the audited
`tools/prepare_mini_store_demo.py` script copies its **existing** Mini Store to a
build-only overlay. The script rewrites every store lookup to a per-visitor
registry and replaces Drogular's shared cart session with visitor-owned cart
state. It aborts configuration if the upstream call sites change, rather than
silently reverting to shared data. No copy of Mini Store is checked into this
repository; no changes to the Drogular framework are required.

```bash
cmake -S . -B build -DDROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
MINISTORE_DEMO_ENV=development \
MINISTORE_DEMO_PUBLIC_ORIGIN=http://localhost:8083 \
./build/drogular_mini_store_demo
```

Open `http://localhost:8083/demo`, select **Start my demo** (POST), then use
all original storefront and staff routes. Both full-page layouts have a
**Demo Controls** bar at the **top** with **Reset Demo** and **End Session**.
Select **Reset Demo**, then **Confirm reset** to clear this visitor's products,
orders and cart. Closing the disclosure cancels without sending a request.
**End Session** deletes the visitor's state immediately. Controls are
localized in EN/DE and work without JavaScript. An unrecognised/expired token
cannot access the storefront or mutations.

The controls are maintained once in `src/demo_runtime/overlay/` and inserted
into both upstream layouts by `tools/prepare_mini_store_demo.py` at CMake
configuration time. The same overlay copies the upstream static assets and
translation catalogs before adding `demo-controls.css` and EN/DE messages.
**Re-run CMake configuration** after updating these sources to regenerate the
Mini Store overlay. No files under `_deps/drogular-src` need to be edited.

## Security boundaries

- 256-bit random host-only bearer cookie `dg_demo_sid` (`HttpOnly`,
  `SameSite=Strict`, `Secure` under HTTPS). Session is issued **only by POST**.
- Every original Mini Store mutation and fragment route is guarded by a
  session check. Every POST additionally requires an `Origin` header exactly
  matching `MINISTORE_DEMO_PUBLIC_ORIGIN` (HTTPS in production).
- A bounded, single-process in-memory registry manages one independent
  `MiniStoreStore` and cart per visitor, with a default 30-minute fixed TTL,
  maximum 32 concurrent visitors, and explicit Reset/End actions.
- In-memory state disappears when the runtime restarts. Multiple replicas
  require sticky routing or a later shared session backend; do not enable
  active/active scaling with this version.
- No Developer Tools and **no service worker** (to prevent visitor-specific
  pages surviving via a prior browser cache). Do not share the demo hostname
  with the official website or a previously deployed PWA.
- The original example accepts editable customer fields; the welcome page
  warns visitors not to enter personal data. Do not treat demo data as private
  records or a real order processing system.
- Only deploy behind HTTPS Nginx with rate limiting, `Cache-Control: no-store`
  for dynamic pages, and a loopback-only host port. Drogular's `App::run()`
  listens on `0.0.0.0` *inside* the container, so block direct external access.

Environment variables:

| Variable | Default | Required |
| --- | --- | --- |
| `MINISTORE_DEMO_ENV` | development | Set production on Oracle |
| `MINISTORE_DEMO_PUBLIC_ORIGIN` | none | **Yes**; exact origin, HTTPS in production |
| `MINISTORE_DEMO_PORT` | 8083 | Optional, 1–65535 |
| `MINISTORE_DEMO_MAX_SESSIONS` | 32 | Optional, 1–32 |
| `MINISTORE_DEMO_SESSION_TTL_SECONDS` | 1800 | Optional, 60–1800 |

## Publishing

The `compose.example.yaml` and `nginx.example.conf` are **templates**, not
validated production deployments. Before publishing, verify test cases under
Linux ARM64 with the exact deployed binary, test cookie flags through HTTPS,
check upload/rate limits, and check that all controls operate with production
`Origin` enforcement. Then set the Website's
`DROGULAR_WEBSITE_MINI_STORE_READY=1` and
`DROGULAR_WEBSITE_MINI_STORE_URL=https://...` to reveal its launch link.

Security limitation: `Origin` + strict cookie mitigates common CSRF patterns,
but the demo accepts user-generated text and is intended only for temporary
synthetic data. Use a distinct origin, restrict access to external infrastructure
and continue a security audit before treating it as production-safe.
