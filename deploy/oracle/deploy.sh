#!/usr/bin/env bash
# Explicit operator action. No automatic release on code push.
# Usage: deploy.sh /absolute/path/previous.env /absolute/path/candidate.env
# previous.env MUST point to immutable, already-deployed image digests.
set -euo pipefail
if [[ "$#" -ne 2 ]]; then
  echo "Usage: $0 previous.env candidate.env" >&2
  exit 2
fi
previous="$(realpath "$1")"
candidate="$(realpath "$2")"
if [[ ! -s "$previous" || ! -s "$candidate" || "$previous" == "$candidate" ]]; then
  echo 'Both distinct, nonempty env files are required' >&2
  exit 2
fi
cd "$(dirname "${BASH_SOURCE[0]}")"
exec 9>.deploy.lock
flock -n 9 || { echo 'Another deployment is in progress' >&2; exit 1; }

compose() {
  docker compose -f compose.yaml --env-file "$1" "${@:2}"
}
compose "$previous" config --quiet
compose "$candidate" config --quiet
compose "$candidate" pull

rollback() {
  echo 'Candidate verification failed; restoring previous image pins...' >&2
  if ! compose "$previous" up -d --wait --wait-timeout 120; then
    echo 'ROLLBACK FAILED — operator intervention required' >&2
    exit 2
  fi
  echo 'Previous deployment restored (verify public endpoints manually).' >&2
  exit 1
}

if ! compose "$candidate" up -d --wait --wait-timeout 120; then
  rollback
fi
if ! ./verify.sh; then
  rollback
fi
printf 'Candidate is healthy. Preserve previous.env for recovery.\n'
