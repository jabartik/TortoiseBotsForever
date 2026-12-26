"""Build a standalone C++ test with an optional shared GCC precompiled header.

Entries expire after one day without use, and the cache keeps less than 1 GB.
Each build can still compile its own source if the cache is unavailable.
"""

from contextlib import ExitStack
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import time

try:
    import fcntl
except ImportError:
    fcntl = None


CACHE_LIMIT = 1_000_000_000
CACHE_AGE = 24 * 60 * 60
ENTRY_NAME = re.compile(r"[0-9a-f]{64}")
ENTRY_FILES = ("prefix.h", "prefix.h.gch", "checksum")


def _digest(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _key(command, compiler_version, header, cwd, timeout):
    # GCC's dependency output includes system headers and follows the actual include search order.
    output = subprocess.check_output(
        [*command, "-x", "c++", "-M", "-MT", "pch", header], cwd=cwd, timeout=timeout, text=True,
        stderr=subprocess.DEVNULL,
    )
    target, colon, dependencies = output.partition(":")
    if not colon or target != "pch":
        raise ValueError("unexpected dependency output")
    words = re.findall(r"(?:\\.|[^\s\\])+", dependencies.replace("\\\n", ""))
    paths = {header}
    paths.update(cwd / re.sub(r"\\([ #\t])", r"\1", word).replace("$$", "$") for word in words)
    files = [(str(path), _digest(path)) for path in sorted(paths)]
    inputs = [str(cwd), str(header), list(map(str, command)), compiler_version, files]
    return hashlib.sha256(json.dumps(inputs).encode()).hexdigest()


def _trim(cache, additional=0):
    entries = []
    oldest = time.time() - CACHE_AGE
    for entry in cache.iterdir():
        if not ENTRY_NAME.fullmatch(entry.name) or not stat.S_ISDIR(entry.lstat().st_mode):
            continue
        modified = entry.stat().st_mtime
        if modified < oldest:
            shutil.rmtree(entry)
        else:
            size = sum(file.stat().st_size for file in entry.iterdir())
            entries.append((modified, size, entry))
    total = sum(size for _, size, _ in entries)
    for _, size, entry in sorted(entries):
        if total + additional < CACHE_LIMIT:
            break
        shutil.rmtree(entry)
        total -= size


def _valid(entry, wrapper):
    try:
        return ((entry / "prefix.h").read_text() == wrapper
                and (entry / "checksum").read_text() == _digest(entry / "prefix.h.gch"))
    except (OSError, UnicodeError):
        return False


def _prepare(command, header, cwd, work, timeout):
    compiler_version = subprocess.run(
        [command[0], "-v"], cwd=cwd, check=True, capture_output=True, text=True, timeout=timeout,
    )
    version = compiler_version.stdout + compiler_version.stderr
    wrapper = f'#include "{header}"\n'
    cache = work.parent / f"tbf-cxx-test-pch-v1-{os.getuid()}"
    cache.mkdir(mode=0o700, exist_ok=True)
    info = cache.lstat()
    if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700 or not stat.S_ISDIR(info.st_mode):
        return None

    with (cache / "cache.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        _trim(cache)
        key = _key(command, version, header, cwd, timeout)
        entry = cache / key
        if not _valid(entry, wrapper):
            if entry.is_dir():
                shutil.rmtree(entry)
            stage = work / "stage"
            stage.mkdir()
            prefix, pch, checksum = (stage / name for name in ENTRY_FILES)
            prefix.write_text(wrapper)
            built = subprocess.run([*command, "-x", "c++-header", prefix, "-o", pch],
                                   cwd=cwd, check=True, capture_output=True, timeout=timeout)
            # Replay any header diagnostics through the ordinary build with the caller's output settings.
            if built.stderr or built.stdout or not pch.stat().st_size or pch.stat().st_size >= CACHE_LIMIT:
                return None
            if _key(command, version, header, cwd, timeout) != key:
                return None
            checksum.write_text(_digest(pch))
            size = sum(file.stat().st_size for file in stage.iterdir())
            if size >= CACHE_LIMIT:
                return None
            _trim(cache, size)
            stage.rename(entry)
        os.utime(entry, None)
        # Keep both files available to this compiler even if another process evicts the entry.
        for name in ENTRY_FILES[:2]:
            os.link(entry / name, work / name)
    return work / "prefix.h"


def build_cpp(compiler, flags, source, output, *, cwd, header=None, **run_options):
    """Compile one source and optionally precompile a header safe to include first."""
    command = [compiler, *flags]
    cwd = Path(cwd).resolve()
    source_args = ["-x", "c++", source] if source == "-" else [source]
    ordinary = [*command, *source_args, "-o", output]
    if fcntl is None or header is None:
        return subprocess.run(ordinary, cwd=cwd, **run_options)
    if found := shutil.which(compiler):
        if os.path.isabs(found):
            command[0] = found
    with ExitStack() as stack:
        try:
            temp = stack.enter_context(tempfile.TemporaryDirectory(prefix="tbf-cxx-test-"))
            prefix = _prepare(command, cwd / header, cwd, Path(temp), run_options.get("timeout", 180))
        except (OSError, subprocess.SubprocessError, ValueError):
            prefix = None
        if prefix is None:
            return subprocess.run(ordinary, cwd=cwd, **run_options)
        return subprocess.run([*command, "-include", prefix, *source_args, "-o", output], cwd=cwd, **run_options)
