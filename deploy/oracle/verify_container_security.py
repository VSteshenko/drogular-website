#!/usr/bin/env python3
"""Verify E.2C container permissions and logs against production Compose.

Call AFTER the HTTP smoke checks, from a host with Docker Compose installed.
Uses docker inspect/docker logs on the two running services. No Docker SDK
or third-party Python packages are needed.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class ServicePolicy:
    port: int
    memory_mib: int
    pids: int
    tmpfs_mib: int
    network: str


POLICIES = {
    "website": ServicePolicy(8080, 768, 96, 32, "website_net"),
    "mini-store": ServicePolicy(8083, 512, 64, 16, "mini_store_net"),
}

# Scan after HTTP requests: HTTP 200 / healthy does not imply a clean startup.
# The first expression deliberately catches the Drogon regression reported
# when it tried to create ./uploads/tmp/00 on the read-only app directory.
LOG_FAILURES = re.compile(
    r"permission denied|read-only file system|error\s+13\s+creating path|"
    r"\bEACCES\b|\bEROFS\b|error while loading shared libraries|"
    r"cannot open shared object file|template file not found",
    re.IGNORECASE,
)


def inspect_errors(
    inspection: dict, service: str, project_name: str = "dg-e2c-ci"
) -> list[str]:
    """Return differences from the deployed Compose security/resource policy."""
    policy = POLICIES[service]
    errors: list[str] = []
    host = inspection.get("HostConfig") or {}
    config = inspection.get("Config") or {}
    state = inspection.get("State") or {}

    if not state.get("Running"):
        errors.append("container is not running")
    if (state.get("Health") or {}).get("Status") != "healthy":
        errors.append("container is not healthy")
    if inspection.get("RestartCount", 0) != 0:
        errors.append("container restarted unexpectedly")
    if config.get("User") != "10001:10001":
        errors.append("container user must be 10001:10001")
    if host.get("ReadonlyRootfs") is not True:
        errors.append("root filesystem must be read-only")
    if host.get("Privileged") is not False:
        errors.append("privileged mode must be disabled")
    if host.get("Init") is not True:
        errors.append("container must use Docker init")
    if (host.get("RestartPolicy") or {}).get("Name") != "unless-stopped":
        errors.append("restart policy must be unless-stopped")
    dropped = {str(cap).upper() for cap in host.get("CapDrop") or []}
    if "ALL" not in dropped:
        errors.append("all Linux capabilities must be dropped")
    security = [str(option).lower() for option in host.get("SecurityOpt") or []]
    if not any(option.split(":", 1)[0] == "no-new-privileges" for option in security):
        errors.append("no-new-privileges must be enabled")
    if host.get("PidsLimit") != policy.pids:
        errors.append(f"pids_limit must be {policy.pids}")
    if host.get("Memory") != policy.memory_mib * 1024 * 1024:
        errors.append(f"memory limit must be {policy.memory_mib} MiB")

    nano_cpus = host.get("NanoCpus") or 0
    quota, period = host.get("CpuQuota") or 0, host.get("CpuPeriod") or 0
    if nano_cpus != 500_000_000 and not (quota > 0 and period > 0 and quota * 2 == period):
        errors.append("CPU quota must be 0.5 CPU")

    # Docker Compose may use either HostConfig.Tmpfs (short syntax) or
    # HostConfig.Mounts + TmpfsOptions (newer Compose implementations).
    tmpfs_spec = (host.get("Tmpfs") or {}).get("/tmp")
    if tmpfs_spec:
        options = {part.strip().lower() for part in str(tmpfs_spec).split(",")}
        required = {"rw", "noexec", "nosuid", "mode=1777"}
        missing = sorted(required - options)
        size_options = {f"size={policy.tmpfs_mib}m", f"size={policy.tmpfs_mib * 1024 * 1024}"}
        if not (size_options & options):
            missing.append(f"size={policy.tmpfs_mib}m")
        if missing:
            errors.append("/tmp tmpfs missing options: " + ", ".join(missing))
    else:
        mounts = (host.get("Mounts") or []) + (inspection.get("Mounts") or [])
        tmpfs_mount = next(
            (mount for mount in mounts if mount.get("Type") == "tmpfs" and
             (mount.get("Target") or mount.get("Destination")) == "/tmp"), None
        )
        if tmpfs_mount is None:
            errors.append("/tmp must be a writable tmpfs")
        else:
            opts = tmpfs_mount.get("TmpfsOptions") or {}
            # Docker Inspect's HostConfig.Mounts stores permission bits as
            # an integer. A decimal 1023 is octal 01777 (sticky rwx).
            size = opts.get("SizeBytes")
            mode = opts.get("Mode")
            if size is not None and size != policy.tmpfs_mib * 1024 * 1024:
                errors.append(f"/tmp tmpfs size must be {policy.tmpfs_mib} MiB")
            if mode is not None and mode != 0o1777:
                errors.append("/tmp tmpfs mode must be 1777")
            # Actual flags/mode are checked inside the container below,
            # including when Docker omits these optional inspect fields.

    port = f"{policy.port}/tcp"
    bindings = (host.get("PortBindings") or {}).get(port) or []
    if len(bindings) != 1 or bindings[0].get("HostIp") != "127.0.0.1" or str(bindings[0].get("HostPort")) != str(policy.port):
        errors.append(f"{port} must bind only to 127.0.0.1:{policy.port}")

    networks = set((inspection.get("NetworkSettings") or {}).get("Networks") or {})
    if networks != {f"{project_name}_{policy.network}"}:
        errors.append(f"unexpected Docker network(s): {sorted(networks)}")
    return errors


def log_errors(logs: str) -> list[str]:
    """Capture potentially fatal errors, even if HTTP health checks pass."""
    return [line for line in logs.splitlines() if LOG_FAILURES.search(line)]


def command(*args: str) -> str:
    result = subprocess.run(args, text=True, capture_output=True, check=False)
    if result.returncode:
        raise RuntimeError(f"{' '.join(args)} failed: {result.stderr.strip()}")
    return result.stdout + result.stderr if args[:2] == ("docker", "logs") else result.stdout


def verify_service(compose: list[str], service: str, project_name: str) -> list[str]:
    errors: list[str] = []
    container_id = command(*compose, "ps", "--all", "-q", service).strip()
    if not container_id or "\n" in container_id:
        return [f"expected exactly one {service} container, found {container_id!r}"]
    inspections = json.loads(command("docker", "inspect", container_id))
    if len(inspections) != 1:
        return [f"expected one inspection for {service}"]
    errors.extend(inspect_errors(inspections[0], service, project_name))

    # Prove the actual /tmp mount is writable, noexec, nosuid and mode 1777.
    # This catches Compose implementations whose inspect output records
    # tmpfs options differently (short-syntax vs structured mounts).
    try:
        mounts = command("docker", "exec", container_id, "cat", "/proc/mounts")
        tmp = next((line.split() for line in mounts.splitlines()
                    if len(line.split()) >= 4 and line.split()[1] == "/tmp"), None)
        if not tmp or tmp[2] != "tmpfs":
            errors.append("/tmp is not a mounted tmpfs inside the container")
        else:
            options = set(tmp[3].split(","))
            for option in ("rw", "noexec", "nosuid"):
                if option not in options:
                    errors.append(f"/tmp mount is missing {option}")
        mode = command("docker", "exec", container_id, "stat", "-c", "%a", "/tmp").strip()
        if mode != "1777":
            errors.append(f"/tmp permissions are {mode}, expected 1777")
        command(
            "docker", "exec", container_id, "sh", "-ec",
            'f=$(mktemp /tmp/dg-e2c-permissions.XXXXXX); rm "$f"',
        )
    except RuntimeError as error:
        errors.append(f"cannot verify or write /tmp: {error}")

    try:
        bad_logs = log_errors(command("docker", "logs", "--timestamps", container_id))
        if bad_logs:
            errors.append("filesystem/runtime errors found in logs:\n  " + "\n  ".join(bad_logs[:20]))
    except RuntimeError as error:
        errors.append(f"unable to check container logs: {error}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-name", default="dg-e2c-ci")
    args = parser.parse_args()
    compose_file = str(Path(__file__).with_name("compose.yaml"))
    compose = ["docker", "compose", "--project-name", args.project_name, "-f", compose_file]
    failures: list[str] = []
    for service in POLICIES:
        try:
            issues = verify_service(compose, service, args.project_name)
        except (RuntimeError, ValueError, KeyError) as error:
            issues = [str(error)]
        if issues:
            failures.extend(f"{service}: {issue}" for issue in issues)
        else:
            print(f"PASS: {service} is healthy, write-isolated, resource-limited and log-clean")
    if failures:
        for issue in failures:
            print(f"FAIL: {issue}", file=sys.stderr)
        return 1
    print("Stage E.2C.1 production-parity checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
