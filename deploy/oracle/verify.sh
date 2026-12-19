#!/usr/bin/env bash
# Use on the VM (or in GitHub CI) after both services report healthy.
set -euo pipefail

website="${WEBSITE_LOCAL_URL:-http://127.0.0.1:8080}"
mini="${MINISTORE_LOCAL_URL:-http://127.0.0.1:8083}"
website="${website%/}"
mini="${mini%/}"

probe() {
  local url="$1"
  if ! curl --fail --silent --show-error --max-time 8 --output /dev/null "$url"; then
    printf 'FAILED: %s\n' "$url" >&2
    return 1
  fi
  printf 'OK: %s\n' "$url"
}

for path in /health/live /health/ready / /assets/site-0.1.css /docs/v0.27.1; do
  probe "${website}${path}"
done
for path in /health/live /health/ready /demo /assets/demo-controls.css /__drogular/assets/interactions.js; do
  probe "${mini}${path}"
done

# Optionally check public Nginx behavior after TLS is configured.
# These health endpoints must not be externally accessible.
if [[ -n "${WEBSITE_PUBLIC_URL:-}" && -n "${MINISTORE_PUBLIC_URL:-}" ]]; then
  for url in "${WEBSITE_PUBLIC_URL%/}/health/ready" "${MINISTORE_PUBLIC_URL%/}/health/ready"; do
    code="$(curl --silent --show-error --max-time 8 --output /dev/null --write-out '%{http_code}' "$url")"
    if [[ "$code" != 404 ]]; then
      printf 'FAILED: public health route %s returned %s (wanted 404)\n' "$url" "$code" >&2
      exit 1
    fi
    printf 'BLOCKED: %s\n' "$url"
  done
fi
printf 'Stage E.2C smoke checks passed.\n'
