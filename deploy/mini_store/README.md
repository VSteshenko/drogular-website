# Mini Store Demo Runtime — Stage E.2

## Current implementation status

**E.2A (in this patch): session isolation foundation and deployment contract.**
The production Mini Store executable has **not** been integrated. Neither the
Website nor the supplied deployment templates start a public demo yet.
Do **not** set `DROGULAR_WEBSITE_MINI_STORE_READY=1` at this stage.

The source of truth for Mini Store remains the pinned **Drogular `v0.26.1`**
`examples/mini_store/` directory. This repository deliberately does not contain
another copy of that example. We verified the access pattern against an older
Drogular source archive, but the actual `v0.26.1` integration still requires
compilation and tests against the pinned checkout.

## E.2A — implemented components

- `src/demo_runtime/demo_session_registry.hpp`: generic bounded in-memory
  registry, one independent state instance per cryptographically random token.
- `src/demo_runtime/secure_token.cpp`: OpenSSL `RAND_bytes` generates a new
  256-bit bearer token. No insecure fallback.
- Fixed 30-minute session TTL, default capacity 32; when capacity is exhausted,
  new sessions must be refused rather than evicting active visitors.
- Session `reset()` replaces only one visitor's state, does not extend the TTL.
- Expired sessions are reclaimed on access/start/cleanup. Closing a session
  removes its state; server restart discards all demo sessions.
- Tests instantiate the **real pinned `MiniStoreStore`** from the Drogular
  source checkout and verify stock, orders, reset, capacity and concurrency.
- `compose.example.yaml` and `nginx.example.conf` document resource limits,
  a loopback-only upstream, HTTPS, proxy rate limits, and reduced privileges.
  These are **deployment examples, not a pre-approved deployable runtime**.

The registry is intentionally a standalone static library. The Website process
must not hold customer data, demo stores, or session cookies. The separate
Demo Runtime executable should own its own registry.

## E.2B — required before production exposure

1. Verify the pinned Mini Store `v0.26.1` example sources and implement the
   separate Demo Runtime executable using Drogular's public API. Remove
   `MiniStoreStore` singleton registration in that runtime.
2. Resolve `MiniStoreStore` from the registry **for every request**, including
   storefront pages, staff pages, fragments, and every modifying action.
   Never fall back to a shared mutable singleton or silently create a new
   store when a visitor presents an unknown token.
3. Provide `POST /demo/start` and `POST /demo/reset` (and optional close).
   Implement Origin/Host and CSRF checks on all mutations. Reserve a session
   slot only after rate-limit/CSRF checks; require a valid token for writes.
   If full, respond with 503/429; do not evict active visitors.
4. Set a host-only cookie such as `__Host-dg_demo` using Drogular's
   `CookieOptions`: `Secure`, `HttpOnly`, `SameSite=Lax`, `Path=/`, no Domain;
   reset must also clear the independent cart/session state. `SessionStore`
   `session_id` is **not** the demo isolation token.
5. Ensure order confirmation and Staff pages never read another visitor's
   orders/customer data, including when an attacker guesses a different order
   ID. Reject invalid/expired tokens and prevent URL traversal/open redirects.
6. Cap mutable data per session too (orders, catalog items, cart quantities,
   form-field lengths); max session count alone does not bound total memory.
   Avoid persisting customer-submitted names and emails beyond their TTL.
7. Run the Demo Runtime in Production with Developer Tools and runtime
   diagnostics disabled. Limit body size, request rate, process memory, pids,
   concurrency and connection timeouts; block internal egress at host/network
   level. For a public demo, avoid persisting real customer information;
   make it clear the checkout is simulated.
8. Add real HTTP integration tests (two cookie jars, simultaneous checkouts,
   modified Staff catalog, Reset, expired/missing token, invalid CSRF,
   sessions cap, restart), then exercise the Nginx proxy under load.
9. Only after publishing the audited runtime, set the Website deployment
   variables `DROGULAR_WEBSITE_MINI_STORE_READY=1` and
   `DROGULAR_WEBSITE_MINI_STORE_URL=https://<actual-host>`.

## Deployment examples

`compose.example.yaml` assumes a verified Docker image that listens on port
8083 and has writable state only in memory. It never exposes port 8083 to the
public interface. `nginx.example.conf` is a starting point for HTTPS and basic
edge limits; a network firewall and container isolation remain necessary.
Check file paths and `nginx -t` before enabling. Do not combine Mini Store
with the Website in one process or share its cookies/secrets.
