#!/usr/bin/env python3
"""Wiring pins for #975: a deep unit is let go only while it cannot reach the party (UnitFact::reachesTarget).

The rules are pure (runtime/DungeonRunPolicy.h UnitDeepUnderWater, forever/src/host/run/TbRunFactsPure.h HurtLog / UnitReachesTarget,
tools/test_dungeon_run_policy.cpp). These checks pin that the damage hooks feed the hurt log, that the engaged read asks it, and that the
log is behind one lock (the hooks run on map threads).

Run: python3 -m unittest forever/tools/test_975_deep_unit_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"


def read(rel):
    return (SRC / rel).read_text(encoding="utf-8")


class DeepUnitWiring(unittest.TestCase):
    def test_the_damage_hook_notes_the_hurt_log_and_the_spell_hook_does_not(self):
        feed = read("host/TbHostBehaviourFeed.cpp")
        body = feed[feed.index("void NoteDamager(Unit* victim, Unit* attacker"):feed.index("void NoteKiller")]
        # The core fires OnDamageSpell and then OnDamage in the same call: only OnDamage (NoteDamager) notes.
        self.assertEqual(body.count("hurtlog::Note("), 1)
        self.assertIn("std::min<std::uint64_t>(damage, health)", body)
        # No run armed: the hook returns before the pure rule, the log and its lock.
        self.assertLess(body.index("hurtlog::Active(nowMs)"), body.index("HurtNoteWanted("))
        self.assertLess(body.index("HurtNoteWanted("), body.index("hurtlog::Note("))
        self.assertNotIn("NoteHurtParty", feed)
        # An open-world hit stays off the lock: the victim's map must be a dungeon or a raid.
        self.assertIn("victim->GetMap()->IsDungeon() || victim->GetMap()->IsRaid()", body)
        scripts = read("TbScripts.cpp")
        spell_hook = scripts[scripts.index("void OnDamageSpell("):scripts.index("void OnHealOutcome")]
        self.assertNotIn("hurtlog", spell_hook)
        self.assertNotIn("NoteHurtParty", scripts)
        self.assertNotIn("NoteDamager", spell_hook)
        self.assertEqual(scripts.count("tbhost::botai::NoteDamager(victim, attacker, damage);"), 1)

    def test_the_run_arms_the_instance_and_the_read_is_keyed_on_it(self):
        facts = read("host/run/TbRunFacts.cpp")
        self.assertEqual(facts.count("run::hurtlog::Watch(c.lead->GetInstanceId(), nowMs);"), 1)
        self.assertIn("run::hurtlog::Within(c.lead->GetInstanceId(), GuidKeyCompat(other->GetGUID()), GameTime::GetGameTimeMS())", facts)

    def test_engaged_read_asks_the_log_and_reads_every_current_spell(self):
        facts = read("host/run/TbRunFacts.cpp")
        self.assertIn("{CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL}", facts)
        self.assertIn("e.reachesTarget = fx::UnitReachesTarget(inMeleeReach, castsAtParty,", facts)

    def test_water_harm_is_read_for_tracked_enemies_and_reaches_the_policy(self):
        facts = read("host/run/TbRunFacts.cpp")
        self.assertRegex(facts, r"if \(water != policy.calmWater.end\(\) && !water->second.hurt\)\s*\{")
        self.assertIn("e.seriousWaterHarm = run::hurtlog::SeriousHarm(", facts)
        pure = read("host/run/TbRunFactsPure.h")
        self.assertIn("u.seriousWaterHarm = e.seriousWaterHarm;", pure)
        policy = (ROOT / "runtime/DungeonRunPolicy.h").read_text(encoding="utf-8")
        tick = policy.split("inline void CalmWaterTick(", 1)[1].split("inline bool StepFightRecordHolds(", 1)[0]
        self.assertEqual(tick.count("u.seriousWaterHarm"), 2)
        self.assertNotIn("u.hurtPartyRecently", tick)

    def test_resetting_water_enemy_does_not_need_the_calm_depth_or_reach_gate(self):
        policy = (ROOT / "runtime/DungeonRunPolicy.h").read_text(encoding="utf-8")
        tick = policy.split("inline void CalmWaterTick(", 1)[1].split("inline bool StepFightRecordHolds(", 1)[0]
        self.assertIn("ResetWaterPlace(f, u)", tick)
        self.assertNotIn("canReset = place", tick)
        self.assertIn("HealthReset(st.low, u.health, u.maxHealth)", tick)
        self.assertIn("DungeonRun::HealthReset(water->second.low, e.health, e.maxHealth)", read("host/run/TbRunFacts.cpp"))

    def test_the_log_is_guarded_for_map_threads(self):
        wrapper = read("host/run/TbRunHurtLog.cpp")
        lock = "std::lock_guard<std::mutex> lock(LogMutex());"
        self.assertEqual(wrapper.count(lock), 10)
        prune = wrapper[wrapper.index("void PrunePlayerWatches("):wrapper.index("bool PlayersWatched(")]
        self.assertIn(f"{lock}\n    std::erase_if(Players(),", prune)
        self.assertIn("PlayerHits().ForgetAll(entry.first);", prune)
        # Active is the lock-free gate: an atomic load, no lock.
        active = wrapper[wrapper.index("bool Active("):wrapper.index("void Note(")]
        self.assertNotIn("lock_guard", active)
        # No production file reaches the unlocked log around the wrapper.
        for path in sorted(SRC.rglob("*")):
            if path.suffix not in (".cpp", ".h") or path.name in ("TbRunFactsPure.h", "TbRunHurtLog.cpp"):
                continue
            self.assertNotIn("facts::HurtLog", path.read_text(encoding="utf-8"), f"{path} reaches the unlocked log")


if __name__ == "__main__":
    unittest.main()
