#!/usr/bin/env python3
"""Wiring pins for TortoiseBots.Run.CastPushbackBound: the key is read on load and on `.reload config`,
and a bounded cast pushback cancels the cast instead of waiting through the whole pushback.

Run:
  python3 -m unittest forever/tools/test_pushback_bound_wiring.py
  python3 forever/tools/test_pushback_bound_wiring.py --mutate
"""
import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
BRAIN_CPP = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
BRAIN_H = (ROOT / "forever/src/host/TbEngineBrain.h").read_text()
PURE_H = (ROOT / "forever/src/host/TbSpellDelayPure.h").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
CONF = (ROOT / "forever/conf/tortoisebots.conf.dist").read_text()
DOCS = (ROOT / "docs/server/configuration.md").read_text()
KEY = "TortoiseBots.Run.CastPushbackBound"


def deliver_cast_result(brain_cpp):
    start = brain_cpp.index("DeliverCastResult(Brain* brain")
    return brain_cpp[start:brain_cpp.index("// World thread, before UpdateAI", start)]


def deliver_cast_results(brain_cpp):
    start = brain_cpp.index("void DeliverCastResults(")
    return brain_cpp[start:brain_cpp.index("void Dispose(", start)]


def check_wiring(brain_cpp, brain_h, pure_h, scripts, conf, docs):
    if 'GetStringDefault("' + KEY + '", "0", true)' not in brain_cpp:
        raise AssertionError("TbEngineBrain.cpp must read %s with default 0" % KEY)
    if "ParsePushbackBound(" not in brain_cpp:
        raise AssertionError("TbEngineBrain.cpp must parse the key through sd::ParsePushbackBound")
    if "void LoadConfig();" not in brain_h:
        raise AssertionError("TbEngineBrain.h must declare LoadConfig")
    if "ParsePushbackBound(" not in pure_h or "PushbackBoundReached(" not in pure_h:
        raise AssertionError("TbSpellDelayPure.h must hold the pure bound parser and decision")
    delivered = deliver_cast_result(brain_cpp)
    if "GetCurrentSpell(CURRENT_GENERIC_SPELL)" not in brain_cpp or "LivePreparingGenericCast(" not in delivered or "m_castId" not in delivered:
        raise AssertionError("DeliverCastResult must resolve the live preparing generic cast and its cast id")
    delayed_start = delivered.index("if (result.kind == CastResult::Kind::SpellDelayed)")
    delayed = delivered[delayed_start:delivered.index("if (result.kind == CastResult::Kind::SpellFailure)", delayed_start)]
    if "Tracks(" not in delayed or delayed.index("Tracks(") > delayed.index("PushbackBoundReached("):
        raise AssertionError("DeliverCastResult must count a delay only while the tracker matches the live cast")
    if "SyncCast(" in delayed:
        raise AssertionError("a delay must not adopt a cast the last step did not see")
    if "NoteDelay(" not in delayed or delayed.index("NoteDelay(") > delayed.index("g_pushbackBound.on"):
        raise AssertionError("pushbacks must be counted even while the bound is off")
    if "IsCancelledCastFailure(" not in delivered or "result.castId" not in delivered:
        raise AssertionError("a cancelled cast's own failure must be suppressed by its cast id")
    if "suppressedFailureCastId.Clear()" not in delivered:
        raise AssertionError("a consumed cancelled-cast failure must drop its suppression")
    no_live = delivered[delivered.index("if (!live)"):delivered.index("uint32 const liveSpellId")]
    if "NoteSpellDelayed(" not in no_live:
        raise AssertionError("a delay with no live generic cast must still lengthen the engine wait")
    batch = deliver_cast_results(brain_cpp)
    if "cancelledPushback" not in batch or "continue;" not in batch:
        raise AssertionError("DeliverCastResults must discard remaining delays after a cancelled bar")
    if "suppressedFailureCastId.Clear()" not in batch:
        raise AssertionError("a stale cancelled-cast suppression must expire after the next drain")
    if "InterruptNonMeleeSpells(" not in delivered and "InterruptNonMeleeSpells(" not in brain_cpp:
        raise AssertionError("the bounded cast must be cancelled with InterruptNonMeleeSpells")
    if not re.search(r"Cancel\w*Pushback\w*Cast|CancelStuckCast", brain_cpp):
        raise AssertionError("TbEngineBrain.cpp must cancel the stuck cast through one path")
    cancel_src = brain_cpp[brain_cpp.index("void CancelPushbackCast("):][:800]
    if "RearmAfterCastFailure(" not in cancel_src:
        raise AssertionError("cancelling the cast must re-arm the engine (RearmAfterCastFailure)")
    if "suppressedFailureCastId = castId" not in brain_cpp:
        raise AssertionError("cancelling the cast must remember the cancelled cast id")
    if "LogCastCancel(" not in brain_cpp or "pushback_bound" not in brain_cpp:
        raise AssertionError("cancelling the cast must record the CastCancel diagnostic row")
    if scripts.count("TortoiseBots::engine::LoadConfig();") < 2:
        raise AssertionError("TbScripts.cpp must load the key at startup and on config reload")
    if not re.search(r"^" + re.escape(KEY) + r"\s*=\s*0\s*$", conf, re.M):
        raise AssertionError("tortoisebots.conf.dist must ship %s = 0" % KEY)
    if "| `" + KEY + "` | `0` |" not in docs:
        raise AssertionError("docs/server/configuration.md must document %s with default 0" % KEY)


class PushbackBoundWiring(unittest.TestCase):
    def test_wiring_intact(self):
        check_wiring(BRAIN_CPP, BRAIN_H, PURE_H, SCRIPTS, CONF, DOCS)

    def test_key_read_is_pinned(self):
        with self.assertRaises(AssertionError):
            check_wiring(BRAIN_CPP.replace(KEY, "TortoiseBots.Run.Other", 1), BRAIN_H, PURE_H, SCRIPTS, CONF, DOCS)


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        check_wiring(BRAIN_CPP.replace(KEY, "TortoiseBots.Run.Other", 1), BRAIN_H, PURE_H, SCRIPTS, CONF, DOCS)
        sys.exit(0)
    unittest.main()
