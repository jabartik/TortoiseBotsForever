"""Exercise the Go step in isolation without running the other repository checks."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(os.name == "posix" and shutil.which("bash"), "requires Bash on POSIX")
class VerifyAllGoTest(unittest.TestCase):
    def run_go_step(self, version=None, fail="", required="1.22"):
        script = (ROOT / "tools/verify_all.sh").read_text(encoding="utf-8")
        _, heading, rest = script.partition('echo "=== 4. Running Observability Go Checks ==="')
        self.assertTrue(heading, "verify_all.sh has no observability Go step")
        step, separator, _ = rest.partition('echo "=== 4b.')
        self.assertTrue(separator)
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            module = root / "tools/observability"
            module.mkdir(parents=True)
            (module / "go.mod").write_text(f"module test\ngo {required}\n", encoding="utf-8")
            bin_dir = root / "bin"
            bin_dir.mkdir()
            for command in ("awk", "sort"):
                (bin_dir / command).symlink_to(shutil.which(command))
            if version:
                go = bin_dir / "go"
                go.write_text(
                    '#!/bin/sh\n'
                    '[ "$GOTOOLCHAIN" = local ] && [ "$PWD" = "$EXPECTED_MODULE" ] || exit 99\n'
                    'if [ "$1" = version ]; then\n'
                    '    echo "go version go$FAKE_GO_VERSION linux/amd64"\n'
                    '    exit 0\n'
                    'fi\n'
                    'echo "fake go $*"\n'
                    '[ "$1" != "$FAKE_GO_FAIL" ] || exit 17\n',
                    encoding="utf-8",
                )
                go.chmod(0o755)
            env = {
                **os.environ, "PATH": str(bin_dir), "JOBS": "2", "GOTOOLCHAIN": "auto",
                "EXPECTED_MODULE": str(module.resolve()), "FAKE_GO_VERSION": version or "", "FAKE_GO_FAIL": fail,
            }
            return subprocess.run(
                [shutil.which("bash"), "-euo", "pipefail", "-c", heading + step],
                cwd=root, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
            )

    def test_missing_go_names_the_skipped_check(self):
        result = self.run_go_step()
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("Skipping observability Go checks (no go on PATH)", result.stdout)

    def test_old_go_names_the_required_version_and_skips(self):
        result = self.run_go_step(version="1.22.1", required="1.22.2")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("Skipping observability Go checks (Go 1.22.1 is older than required Go 1.22.2)", result.stdout)
        self.assertNotIn("fake go", result.stdout)
        self.assertNotIn("verified", result.stdout)

    def test_vet_or_test_failure_fails_the_gate(self):
        for command in ("vet", "test"):
            with self.subTest(command=command):
                result = self.run_go_step(version="1.22.0", fail=command)
                self.assertEqual(result.returncode, 17, result.stdout)
                expected = ["fake go vet -p 2 ./..."]
                if command == "test":
                    expected.append("fake go test -p 2 ./...")
                self.assertEqual([line for line in result.stdout.splitlines() if line.startswith("fake go")], expected)
                self.assertNotIn("Skipping", result.stdout)

    def test_go_at_the_required_version_runs_both_checks(self):
        result = self.run_go_step(version="1.22.2", required="1.22.2")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("fake go vet -p 2 ./...\nfake go test -p 2 ./...", result.stdout)
        self.assertIn("Observability Go checks verified", result.stdout)
