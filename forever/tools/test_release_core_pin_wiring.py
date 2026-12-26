#!/usr/bin/env python3
"""Check the core pin used by release jobs and the dashboard downloads they produce.

Runs the real CI job lines with a fake `curl`/`apk` and a throwaway local repository as the core: no network.
"""
import hashlib
import json
import os
import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
CI = ROOT / ".gitlab-ci.yml"
SCRIPT = ROOT / "tools" / "ci" / "core_ref.sh"


def block(text, head, indent):
    """The lines under `head:` at column `indent`, up to the next line at that column or left of it."""
    lines = text.splitlines()
    start = next((i for i, l in enumerate(lines) if re.match(" " * indent + re.escape(head) + r":", l)), None)
    if start is None:
        return []
    out = []
    for line in lines[start + 1:]:
        if line.strip() and len(line) - len(line.lstrip()) <= indent:
            break
        out.append(line)
    return out


def job_script(job):
    """The job's own `script:` entries as one shell program ('' when it only inherits the shared one)."""
    body = "\n".join(block(CI.read_text(), job, 0))
    parts = []
    for line in block(body, "script", 2):
        if line.startswith("    - "):
            if line[6:].strip() != "|":
                parts.append(line[6:])
        else:
            parts.append(line[6:])
    return "\n".join(parts)


def variable(name):
    """A variable of .gitlab-ci.yml as the shell gets it: block scalars unwrapped, $$ turned into $."""
    text = CI.read_text()
    start = next(i for i, l in enumerate(text.splitlines()) if re.match(r"  " + name + r":", l))
    value = text.splitlines()[start].split(":", 1)[1].strip()
    if value in ("|", "|-", ">", ">-"):
        body = [l[4:] for l in block(text, name, 2)]
        value = (" " if value.startswith(">") else "\n").join(body)
    return value.replace("$$", "$")


class ReleaseCorePin(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        tmp = pathlib.Path(self.tmp.name)
        self.core = tmp / "core"
        self.core.mkdir()
        self.git("init", "-q", "-b", "forever")
        self.git("config", "uploadpack.allowReachableSHA1InWant", "true")
        self.pinned = self.commit("pinned")
        self.head = self.commit("newer head of the branch")
        self.work = tmp / "module"
        (self.work / "forever").mkdir(parents=True)
        (self.work / "tools" / "ci").mkdir(parents=True)
        if SCRIPT.exists():
            (self.work / "tools" / "ci" / "core_ref.sh").write_text(SCRIPT.read_text())
        self.pin(self.pinned)
        self.bin = tmp / "bin"
        self.bin.mkdir()
        self.payload = tmp / "payload"
        for name, body in (("apk", "exit 0"),
                           ("curl", 'while [ $# -gt 0 ]; do [ "$1" = -d ] && printf %s "$2" > "$PAYLOAD"; shift; done')):
            (self.bin / name).write_text("#!/bin/sh\n" + body + "\n")
            (self.bin / name).chmod(0o755)

    def git(self, *args):
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@invalid", GIT_COMMITTER_NAME="t",
                   GIT_COMMITTER_EMAIL="t@invalid")
        return subprocess.run(["git", "-C", str(self.core), *args], check=True, capture_output=True, text=True,
                              env=env).stdout.strip()

    def commit(self, message):
        self.git("commit", "-q", "--allow-empty", "-m", message)
        return self.git("rev-parse", "HEAD")

    def pin(self, text):
        (self.work / "forever" / "PINNED_CORE").write_text(text + "\n")

    def run_shell(self, program, **extra):
        env = dict(os.environ, PATH=f"{self.bin}:{os.environ['PATH']}", PAYLOAD=str(self.payload),
                   CORE_REPO_URL=str(self.core), CI_COMMIT_SHA="a" * 40,
                   CI_MERGE_REQUEST_SOURCE_BRANCH_NAME="dev", GITHUB_BUILD_TOKEN="x", BUILD_WORKFLOW="tbf.yml")
        env.pop("BUILD_CORE_REF", None)
        env.update(extra)
        return subprocess.run(["sh", "-c", program], cwd=self.work, env=env, capture_output=True, text=True)

    def dispatch(self, **extra):
        script = job_script("build-on-github")
        self.assertIn("core_ref", script, "build-on-github sends no core_ref: the release build takes its default, "
                      "the head of core branch 'forever', not forever/PINNED_CORE")
        self.payload.unlink(missing_ok=True)
        result = self.run_shell("set -e\n" + script, **extra)
        sent = json.loads(self.payload.read_text()) if self.payload.exists() else None
        return result, sent

    def test_build_gets_the_pinned_commit_and_logs_it(self):
        result, sent = self.dispatch()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(sent["inputs"]["core_ref"], self.pinned)
        self.assertEqual(sent["inputs"]["sha"], "a" * 40)
        self.assertEqual(sent["inputs"]["ref"], "dev")
        self.assertIn(self.pinned, result.stdout)

    def test_explicit_full_commit_overrides_the_pin(self):
        result, sent = self.dispatch(BUILD_CORE_REF=self.head)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(sent["inputs"]["core_ref"], self.head)

    def test_override_by_name_or_short_id_is_refused(self):
        # a branch can move between the build job and the release job, and the release would name an untested core
        self.git("tag", "v1", self.head)
        for ref in ("forever", "v1", self.head[:10]):
            result, sent = self.dispatch(BUILD_CORE_REF=ref)
            self.assertNotEqual(result.returncode, 0, ref)
            self.assertIsNone(sent)
            self.assertIn("BUILD_CORE_REF", result.stderr)
            self.assertIn("full 40-character commit id", result.stderr)

    def test_release_marks_an_override(self):
        assets = pathlib.Path(self.tmp.name) / "assets"
        assets.mkdir()
        notes = pathlib.Path(self.tmp.name) / "notes.md"
        command = variable("NOTES_COMMAND")
        asset_line = next(l for l in variable("ASSETS_COMMAND").splitlines() if "core_ref.sh" in l)
        for extra, commit, marked in (({"BUILD_CORE_REF": self.head}, self.head, True), ({}, self.pinned, False)):
            notes.write_text("notes\n")
            for program in (command[command.index("core="):], asset_line):
                result = self.run_shell(program, NOTES_FILE=str(notes), ASSETS_DIR=str(assets), **extra)
                self.assertEqual(result.returncode, 0, result.stderr)
            for text in (notes.read_text(), (assets / "core-commit.txt").read_text()):
                self.assertIn(commit, text)
                self.assertEqual("(override)" in text, marked, text)

    def test_unfetchable_pin_stops_the_build_with_a_clear_line(self):
        self.pin("0" * 40)
        result, sent = self.dispatch()
        self.assertNotEqual(result.returncode, 0)
        self.assertIsNone(sent)
        self.assertIn("cannot fetch ForeverCore commit " + "0" * 40, result.stderr)
        self.assertIn("forever/PINNED_CORE", result.stderr)

    def test_bad_or_missing_pin_stops_the_build(self):
        for text in ("forever", "", None):
            if text is None:
                (self.work / "forever" / "PINNED_CORE").unlink()
            else:
                self.pin(text)
            result, sent = self.dispatch()
            self.assertNotEqual(result.returncode, 0, text)
            self.assertIsNone(sent)
            self.assertIn("forever/PINNED_CORE", result.stderr)

    def test_release_asset_names_the_commit(self):
        assets = pathlib.Path(self.tmp.name) / "assets"
        assets.mkdir()
        line = next((l for l in variable("ASSETS_COMMAND").splitlines() if "core_ref.sh" in l), None)
        self.assertIsNotNone(line, "no release asset names the ForeverCore commit")
        result = self.run_shell(line, ASSETS_DIR=str(assets))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(self.pinned, (assets / "core-commit.txt").read_text())

    def test_release_notes_name_the_commit(self):
        notes = pathlib.Path(self.tmp.name) / "notes.md"
        notes.write_text("notes\n")
        command = variable("NOTES_COMMAND")
        self.assertIn("core_ref.sh", command, "the release notes do not name the ForeverCore commit")
        result = self.run_shell(command[command.index("core="):], NOTES_FILE=str(notes))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(self.pinned, notes.read_text())

    def test_no_workflow_or_script_defaults_the_core_to_a_branch(self):
        files = subprocess.run(["git", "ls-files", "*.yml", "*.yaml", "*.sh", "*.ps1", "*Dockerfile"], cwd=ROOT,
                               capture_output=True, text=True).stdout.split()
        if not files:   # a copy without .git
            files = [str(p.relative_to(ROOT)) for pattern in ("*.yml", "*.yaml", "*.sh", "*.ps1", "*Dockerfile")
                     for p in ROOT.rglob(pattern)] + [".gitlab-ci.yml"]
        self.assertIn(".gitlab-ci.yml", files)
        branch = r"(forever|forever-bots|main|master)"
        bad = re.compile(r"(?i)(core_ref\b[^\n]*[:=|-]\s*['\"]?" + branch + r"\b(?![/_.])"
                         r"|(ForeverCore|TrinityCore)[^\n]*(\s-b|--branch)[ =]+" + branch + r"\b"
                         r"|(\s-b|--branch)[ =]+" + branch + r"\b[^\n]*(ForeverCore|TrinityCore))")
        for sample in ("CORE_REF: ${{ inputs.core_ref || 'forever' }}", "CI_CORE_REF='x' core_ref=forever",
                       "git clone -b forever https://github.com/Karrz1/ForeverCore.git"):
            self.assertRegex(sample, bad)
        found = [f"{f}: {m.group(0)}" for f in files for m in bad.finditer((ROOT / f).read_text(errors="replace"))]
        self.assertEqual(found, [])


class ReleaseDashboardAssets(unittest.TestCase):
    def test_release_checks_then_builds_both_programs_and_their_checksums(self):
        command = variable("ASSETS_COMMAND")
        with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
            work = pathlib.Path(tmp).resolve()
            (work / "tools/ci").mkdir(parents=True)
            (work / "tools/ci/core_ref.sh").write_text("echo " + "a" * 40 + "\n")
            (work / "tools/observability").mkdir()
            bin_dir = work / "bin"
            bin_dir.mkdir()
            for name, body in (
                ("apk", "exit 0"),
                ("go", """case "$1" in
test) exit "$GO_TEST_STATUS" ;;
build)
  while [ "$1" != -o ]; do shift; done
  printf '%s/%s' "$GOOS" "$GOARCH" > "$2" ;;
esac"""),
            ):
                script = bin_dir / name
                script.write_text("#!/bin/sh\n" + body + "\n")
                script.chmod(0o755)

            names = {
                "tortoise-observability-linux-amd64": b"linux/amd64",
                "tortoise-observability-windows-amd64.exe": b"windows/amd64",
            }
            for status in ("0", "7"):
                with self.subTest(go_test_status=status):
                    assets = work / f"assets-{status}"
                    assets.mkdir()
                    env = dict(os.environ, PATH=f"{bin_dir}{os.pathsep}{os.environ['PATH']}",
                               ASSETS_DIR=str(assets), GO_TEST_STATUS=status)
                    result = subprocess.run(["sh", "-c", command], cwd=work, env=env, capture_output=True, text=True)
                    checksums = assets / "tortoise-observability-sha256.txt"
                    if status == "0":
                        self.assertEqual(result.returncode, 0, result.stderr)
                        for name, content in names.items():
                            self.assertEqual((assets / name).read_bytes(), content)
                        expected = [f"{hashlib.sha256(content).hexdigest()}  {name}" for name, content in names.items()]
                        self.assertEqual(checksums.read_text().splitlines(), expected)
                    else:
                        self.assertNotEqual(result.returncode, 0, result.stdout)
                        self.assertFalse(checksums.exists())
                        self.assertFalse(any((assets / name).exists() for name in names))


if __name__ == "__main__":
    unittest.main()
