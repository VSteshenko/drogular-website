# Stage E.2C — Oracle Cloud ARM64 staging and release verification

**Status: packaging and verification only.** No server, domain, account,
Docker registry or GitHub secret is changed by applying this patch. The public
Gallery launch link is still OFF by default.

## Architecture

- One Oracle Linux ARM64 VM running Ubuntu 24.04, Docker Engine + Compose.
- Two independent, **single-replica** applications: `drogular_website` on
  container port 8080, `drogular_mini_store_demo` on 8083.
- Distinct Docker bridges with host ports **bound to 127.0.0.1**, not publicly
  accessible. The host Nginx terminates HTTPS and forwards to these ports.
- Mini Store's framework UI scripts (`/__drogular/assets/*`) remain publicly
  accessible so the original JavaScript interactions continue to work;
  diagnostic routes under `/__drogular/` stay blocked by Nginx.
- The built-in Drogular v0.27.1 `/health/live` and `/health/ready` are enabled
  in both executables. Readiness checks required templates/translation/assets
  (and Website docs). Health URLs are **blocked in public Nginx** because
  the built-in routes do not implement authentication.
- The Website uses `/opt/drogular/website` as working directory and
  `DROGULAR_WEBSITE_DOCS_ROOT=/opt/drogular/website/website-docs` to find
  pinned docs. Mini Store uses `MINISTORE_DEMO_CONTENT_ROOT` to load the
  adapted demo overlay instead of a build-machine path.

## Writable runtime storage

Drogon prepares `uploads/tmp/00` through `uploads/tmp/FF` at startup even
when the application has no file-upload pages. Both production executables
explicitly configure separate upload roots under `/tmp` so they can run as UID
`10001` with a read-only application root. The Compose file already mounts
`/tmp` as an ephemeral writable tmpfs (`mode=1777`); keep this mount in place.
The paths are **not persistent storage**. Do not mount the source tree or
run containers as root to suppress these permission errors.

**Use the production Compose configuration for all staging and CI tests**, not
a plain `docker run`: it guarantees the same read-only root filesystem, UID,
`tmpfs`, capabilities, CPU/memory/PID limits and loopback port bindings as
Oracle. The CI verifier scans the logs *after* HTTP checks for
`Permission denied`, `Read-only file system`, Drogon's upload-directory
regression, and missing runtime libraries. The application must also write
successfully to `/tmp` as its non-root runtime user.

## 1. Build on a Linux ARM64 runner

From the Website repository root:

```bash
docker build --platform linux/arm64 --target website \
  -f deploy/Dockerfile -t drogular-website:e2c .
docker build --platform linux/arm64 --target mini-store \
  -f deploy/Dockerfile -t drogular-mini-store:e2c .
```

The builder uses Ubuntu 24.04, Drogon v1.9.13 (from source), the pinned
Drogular v0.27.1 CMake dependency, and a generated Mini Store overlay.
The runtime images do not contain the compiler or source tree. No cross-
architecture emulation is needed on GitHub's ARM64 runner.

The Website links MD4C 0.5.2 **statically**. The Website Docker target
checks `ldd` during the image build and fails if `libmd4c` or any `not found`
library is present. If an earlier `dg-website-test` container failed to load
`libmd4c-html.so.0`, rebuild the image after applying the CMake fix; restarting
the old container or rebuilding without the updated Dockerfile is insufficient.

You can run the exact same **Compose-based production-parity test** on
Linux ARM64 before publishing images (from the repository root):

```bash
export COMPOSE_PROJECT_NAME=dg-e2c-ci
export WEBSITE_IMAGE=drogular-website:e2c
export MINISTORE_DEMO_IMAGE=drogular-mini-store:e2c
export MINISTORE_DEMO_PUBLIC_ORIGIN=https://store.demo.example.org
python3 -m unittest discover -s tests/deployment -p 'test_*.py' -v
docker compose -f deploy/oracle/compose.yaml config --quiet
docker compose -f deploy/oracle/compose.yaml up -d --wait --wait-timeout 180
./deploy/oracle/verify.sh
python3 deploy/oracle/verify_container_security.py --project-name "$COMPOSE_PROJECT_NAME"
docker compose -f deploy/oracle/compose.yaml down --remove-orphans
```

If a step fails, **before cleaning up**, inspect the containers:

```bash
docker compose -f deploy/oracle/compose.yaml ps --all
docker compose -f deploy/oracle/compose.yaml logs --timestamps --no-color --tail=250
```

The example origin is intentionally **not a real site**. Production must use
its actual HTTPS origin. GitHub Actions uses `compose.yaml` directly, not a
less-restricted `docker run`. `verify_container_security.py` additionally
checks the active Docker settings, the writable `/tmp` and both services'
logs after HTTP smoke tests. It fails CI even when both health endpoints
return 200 but Drogon logs a filesystem error. The extra Python unit tests
validate these checks without Docker. The full C++ GoogleTest suite remains
a separate requirement before public deployment.

## 2. First Oracle staging deployment

1. Prepare Ubuntu 24.04 ARM64, apply OS security updates, and install trusted
   Docker Engine, Compose plugin, Nginx and Certbot packages. Do not expose
   Docker's remote API. Choose an Oracle region with ARM resources available.
2. Restrict Oracle VCN/security-list ingress and the VM firewall to the minimum
   public ports (80/443 and tightly restricted SSH). **Never open 8080/8083**.
3. Set up DNS records and obtain real TLS certificates before placing the
   Mini Store behind its final public hostname.
4. Copy `compose.yaml`, `verify.sh`, `deploy.sh` and `nginx.example.conf` onto
   the VM. Replace hostnames and certificate paths in Nginx's example, install
   it in an `http {}` context, run `sudo nginx -t`, then reload Nginx.
5. Publish **tested, pinned images** to a private/public container registry.
   Prefer references by immutable `@sha256:` digest, not a mutable `latest`
   tag. Keep the prior image digests on the VM for rollback.
6. Copy `candidate.env.example` to `candidate.env` and set exact image digests
   and the real Mini Store HTTPS origin. Keep a separate `previous.env` file
   with the *last verified* image references (for first deployment, follow
   the initial rollout procedure below).
7. On the first deployment, validate and start the services explicitly:

   ```bash
   cd deploy/oracle
   docker compose --env-file candidate.env -f compose.yaml config --quiet
   docker compose --env-file candidate.env -f compose.yaml pull
   docker compose --env-file candidate.env -f compose.yaml up -d --wait --wait-timeout 120
   ./verify.sh
   ```

8. Configure public Nginx and run negative checks (examples below). Until all
   security checks pass, keep public DNS restricted or use a staging-only
   hostname protected at the proxy.

**Important:** Do not publish production credentials, OCI account data or
SSH keys in `.env`, Git or GitHub Actions logs. The candidate file contains
public origin and image references only, not application secrets.

## 3. Subsequent deployments with rollback

Create a *new* immutable candidate file alongside the previous known-good
file. Run as the deployment operator:

```bash
./deploy.sh /absolute/path/previous.env /absolute/path/candidate.env
```

The script validates and pulls candidate images, then uses Compose's health
checks and `verify.sh`. If either step fails it recreates the previous image
versions. It uses `flock` to reject concurrent deployments. **Rollback is not
zero-downtime** and all in-memory Mini Store sessions are lost on service
restart. It does not roll back external data or reverse proxy changes.

Do **not** overwrite the prior image tags with new content. If deploying the
same mutable tag, rollback may be ineffective; pin digests instead. After a
successful rollout, archive `previous.env` and promote the candidate as the
next previous version.

## 4. Verification matrix

| Check | Expected result |
| --- | --- |
| `./verify.sh` | HTTP 200: live, ready, homepage, docs, demo welcome, CSS |
| `docker compose ps` | Both services healthy, one replica each |
| `verify_container_security.py` | Read-only, UID 10001, tmpfs, limits, isolated networks, loopback-only ports; clean logs |
| `curl -i https://website.example.org/health/ready` | HTTP 404 from Nginx |
| `curl -i https://store.demo.example.org/health/ready` | HTTP 404 from Nginx |
| `curl -i https://store.demo.example.org/__drogular/` | HTTP 404 |
| `curl -i https://store.demo.example.org/__drogular/assets/interactions.js` | HTTP 200 |
| `curl -I https://store.demo.example.org/demo` | No shared caching |
| `curl -i https://store.demo.example.org/demo` | Public welcome, no session created |
| POST `/demo/start` from an allowed Origin | A unique session cookie with HttpOnly, SameSite=Strict, Secure |
| Bad/missing Origin on POST | 403, no state change |
| Separate browser sessions A and B | Independent catalog/cart/orders; Reset A does not change B |
| Expired session and capacity limit | Rejected, no cross-session data exposure |
| Restart the demo container | Sessions lost and application ready again |
| Rollback to previous digest | Website and demo return correct pages |

Use two browser profiles or the Stage E.2B GoogleTest suite to verify
Start/Reset/End, staff mutations, cookies and isolation. The site Gallery
must remain disabled until these tests and the public TLS/caching/access
checks pass. **Only after operator approval**, set Website environment:

```text
DROGULAR_WEBSITE_MINI_STORE_READY=1
DROGULAR_WEBSITE_MINI_STORE_URL=https://store.demo.example.org
```

The `compose.yaml` supplied in this patch does **not** enable these two
variables by default; enabling is a deliberate follow-up release decision.

## 5. Security and operational limitations

- The demo is public and contains editable customer fields. Never ask for
  real customer information; periodically review content and abuse.
- Docker isolation is **not** a hardened untrusted-code sandbox; Stage E.2C
  does not support arbitrary C++ execution or compilation for Playground.
- Separate Docker bridges prevent routine cross-container communication;
  they do **not** block container egress. Specifically restrict access to
  Oracle metadata (169.254.169.254), private networks and other sensitive
  endpoints with reviewed host-level `DOCKER-USER` firewall rules or a
  dedicated egress-control mechanism before public exposure.
- The single VM remains a single point of failure; Oracle may reclaim
  underutilized Always Free instances. Test re-provisioning and keep external
  backups of Nginx, image digests and deployment configuration.
- Memory limits are **budgets**, not measured usage. Run ARM64 load tests on
  both services, confirm CPU/RAM, and tune Compose limits before production.
- Built-in health endpoints check reachability and required resources; they
  do not prove that the full checkout or isolation workflow is secure.
- TLS certificates, DNS, registry authentication, package updates, alarms,
  host firewall and external monitoring remain operator responsibilities.
- Do not use `docker compose down -v` casually. This version has no external
  persistent DB, but future services may.
