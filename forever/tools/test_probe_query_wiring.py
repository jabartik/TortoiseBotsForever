#!/usr/bin/env python3
"""Wiring pins for `.tb probe` and its core-free test (forever/tools/test_probe_query.cpp).

Runs under `tools/run_wiring_tests.sh` on the build VM: compiles and runs the pure test, and pins the handler to the
same character rule, core calls and one-line answer the plan scout reads.
"""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
HOST = ROOT / "forever" / "src" / "host"
PURE = HOST / "TbProbeQueryPure.h"
HDR = HOST / "TbProbeQuery.h"
CPP = HOST / "TbProbeQuery.cpp"
SCRIPTS = ROOT / "forever" / "src" / "TbScripts.cpp"
UNIT = ROOT / "forever" / "tools" / "test_probe_query.cpp"
DOC = ROOT / "forever" / "docs" / "TB-COMMANDS.md"


def read(path):
    return pathlib.Path(path).read_text(encoding="utf-8")


def check_wiring():
    scripts = read(SCRIPTS)
    assert '#include "host/TbProbeQuery.h"' in scripts, "TbScripts.cpp does not include the probe handler"
    assert '{ "probe",  TortoiseBots::probeq::HandleProbe, rbac::RBAC_PERM_COMMAND_GM, Console::Yes }' in scripts, \
        "the `.tb probe` row is missing from the command table"
    hdr = read(HDR)
    assert "bool HandleProbe(ChatHandler* handler, Trinity::ChatCommands::Tail args);" in hdr
    cpp = read(CPP)
    assert "FindOnline(query.character)" in cpp, "the character must resolve through FindOnline, as .tb plan check does"
    assert "MayLeadBots(handler, player->GetGUID())" in cpp, "the character rule must be .tb plan check's MayLeadBots"
    assert "GetHeightCompat(map, query.a.x, query.a.y, query.a.z, true, 4.0f)" in cpp, \
        "the floor must use GetHeightCompat's 4 yd search"
    assert "map->GetLiquidStatus(player->GetPhaseShift(), query.a.x, query.a.y, query.a.z, {}, &liquid)" in cpp, \
        "the liquid must be the map's own GetLiquidStatus"
    assert "PathGenerator path(player);" in cpp, "the path must be generated on the character"
    assert "PathCalculateCompat(path, G3D::Vector3(query.a.x, query.a.y, query.a.z)," in cpp, \
        "the path must use the start/dest PathCalculateCompat overload"
    assert "PathLengthCompat(path)" in cpp and "PathActualEndCompat(path)" in cpp and "PathPointsCompat(path)" in cpp
    assert "FormatAnswerLine(answer)" in cpp, "the answer line must come from the pure header"
    assert "RequireBuilt(handler, args, \"probe\")" in cpp
    assert 'bool HandleProbe(ChatHandler* handler, Trinity::ChatCommands::Tail args) { return h3::NotBuilt(handler, args, "probe"); }' in cpp, \
        "the option-OFF build must answer engine-not-built"
    pure = read(PURE)
    for token in ("probe map=", "floor_z=", "liquid=", "path_len=", "end_gap=", "points=", "reason=",
                  "bad-argument", "unknown-unit", "not-in-world", "no-access", "rate"):
        assert token in pure or token in cpp, f"the probe line/refusal token is missing: {token}"
    doc = read(DOC)
    for token in (".tb probe", "probe map=", "floor_z=", "liquid=", "path_len=", "end_gap=", "reason=",
                  "bad-argument", "unknown-unit", "not-in-world", "no-access", "rate"):
        assert token in doc, f"TB-COMMANDS.md is missing {token}"


def run_unit():
    with tempfile.TemporaryDirectory() as tmp:
        exe = pathlib.Path(tmp) / "test_probe_query"
        built = subprocess.run(["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT / "forever" / "src"),
                                "-I", str(ROOT), str(UNIT), "-o", str(exe)],
                               capture_output=True, text=True)
        if built.returncode != 0:
            raise AssertionError("test_probe_query did not compile:\n" + built.stderr)
        ran = subprocess.run([str(exe)], capture_output=True, text=True)
        if ran.returncode != 0 or "test_probe_query: OK" not in ran.stdout:
            raise AssertionError("test_probe_query failed:\n" + ran.stdout + ran.stderr)


def main():
    check_wiring()
    run_unit()
    print("test_probe_query_wiring: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
