"""No-Docker regression tests for Stage E.2C.1 production-parity checks."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "deploy" / "oracle"))
from verify_container_security import inspect_errors, log_errors  # noqa: E402


def example_inspect(service="website"):
    if service == "website":
        port, memory, pids, tmpfs, network = 8080, 768, 96, 32, "website_net"
    else:
        port, memory, pids, tmpfs, network = 8083, 512, 64, 16, "mini_store_net"
    return {
        "Config": {"User": "10001:10001"},
        "HostConfig": {
            "ReadonlyRootfs": True,
            "Privileged": False,
            "Init": True,
            "RestartPolicy": {"Name": "unless-stopped"},
            "CapDrop": ["ALL"],
            "SecurityOpt": ["no-new-privileges:true"],
            "PidsLimit": pids,
            "Memory": memory * 1024 * 1024,
            "NanoCpus": 500_000_000,
            "Tmpfs": {"/tmp": f"rw,noexec,nosuid,size={tmpfs}m,mode=1777"},
            "PortBindings": {f"{port}/tcp": [{"HostIp": "127.0.0.1", "HostPort": str(port)}]},
        },
        "State": {"Running": True, "Health": {"Status": "healthy"}},
        "RestartCount": 0,
        "NetworkSettings": {"Networks": {"dg-e2c-ci_" + network: {}}},
    }


class ProductionParityTests(unittest.TestCase):
    def test_website_matches_production_policy(self):
        self.assertEqual(inspect_errors(example_inspect(), "website"), [])

    def test_ministore_matches_production_policy(self):
        self.assertEqual(inspect_errors(example_inspect("mini-store"), "mini-store"), [])

    def test_new_compose_tmpfs_mount_format(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Tmpfs"] = None
        inspection["HostConfig"]["Mounts"] = [{
            "Type": "tmpfs", "Target": "/tmp",
            "TmpfsOptions": {"SizeBytes": 32 * 1024 * 1024, "Mode": 0o1777},
        }]
        self.assertEqual(inspect_errors(inspection, "website"), [])

    def test_catches_wrong_mount_size(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Tmpfs"] = None
        inspection["HostConfig"]["Mounts"] = [{
            "Type": "tmpfs", "Target": "/tmp",
            "TmpfsOptions": {"SizeBytes": 1024, "Mode": 0o1777},
        }]
        self.assertTrue(any("size" in msg for msg in inspect_errors(inspection, "website")))

    def test_catches_writable_root(self):
        inspection = example_inspect()
        inspection["HostConfig"]["ReadonlyRootfs"] = False
        self.assertIn("root filesystem must be read-only", inspect_errors(inspection, "website"))

    def test_catches_missing_tmpfs(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Tmpfs"] = {}
        self.assertIn("/tmp must be a writable tmpfs", inspect_errors(inspection, "website"))

    def test_catches_tmpfs_without_noexec(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Tmpfs"]["/tmp"] = "rw,nosuid,size=32m,mode=1777"
        self.assertTrue(any("noexec" in msg for msg in inspect_errors(inspection, "website")))

    def test_catches_root_or_privileged_user(self):
        inspection = example_inspect()
        inspection["Config"]["User"] = "root"
        inspection["HostConfig"]["CapDrop"] = []
        errors = inspect_errors(inspection, "website")
        self.assertTrue(any("10001:10001" in msg for msg in errors))
        self.assertTrue(any("capabilities" in msg for msg in errors))

    def test_catches_exposed_ports(self):
        inspection = example_inspect()
        inspection["HostConfig"]["PortBindings"]["8080/tcp"][0]["HostIp"] = "0.0.0.0"
        self.assertTrue(any("127.0.0.1" in msg for msg in inspect_errors(inspection, "website")))

    def test_catches_resource_limits_removed(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Memory"] = 0
        inspection["HostConfig"]["PidsLimit"] = 0
        inspection["HostConfig"]["NanoCpus"] = 0
        errors = inspect_errors(inspection, "website")
        self.assertTrue(any("memory limit" in msg for msg in errors))
        self.assertTrue(any("pids_limit" in msg for msg in errors))
        self.assertTrue(any("CPU quota" in msg for msg in errors))

    def test_catches_unexpected_shared_network(self):
        inspection = example_inspect()
        inspection["NetworkSettings"]["Networks"]["dg-e2c-ci_mini_store_net"] = {}
        self.assertTrue(any("network" in msg for msg in inspect_errors(inspection, "website")))

    def test_catches_missing_init_or_restart(self):
        inspection = example_inspect()
        inspection["HostConfig"]["Init"] = False
        inspection["RestartCount"] = 1
        errors = inspect_errors(inspection, "website")
        self.assertTrue(any("Docker init" in msg for msg in errors))
        self.assertTrue(any("restarted" in msg for msg in errors))

    def test_catches_missing_health(self):
        inspection = example_inspect()
        inspection["State"]["Health"]["Status"] = "unhealthy"
        self.assertIn("container is not healthy", inspect_errors(inspection, "website"))

    def test_detects_actual_drogon_permission_regression(self):
        logs = "20261201 22:00:38 UTC ERROR Error 13 creating path ./uploads/tmp/00/: Permission denied"
        self.assertEqual(len(log_errors(logs)), 1)

    def test_detects_readonly_and_missing_dynamic_library(self):
        logs = "Failed: Read-only file system\nerror while loading shared libraries: libmd4c-html.so.0"
        self.assertEqual(len(log_errors(logs)), 2)

    def test_clean_logs_pass(self):
        self.assertEqual(log_errors("Website listening on 0.0.0.0:8080\nGET /health/ready 200"), [])


if __name__ == "__main__":
    unittest.main()
