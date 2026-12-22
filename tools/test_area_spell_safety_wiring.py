"""Area-spell safety wiring (forever ticket: area spells, uninvolved enemies, the running channel). The pure rules are in
tools/test_area_spell_safety_policy.cpp; this checks that production reads them, and that the cast-start guards and the
running channel's stop read ONE area function (otherwise a mage starts and cancels Blizzard over and over)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
GENERIC = (AI / "strategy/actions/GenericSpellActions.cpp").read_text()
CUSTOM = (AI / "strategy/actions/CastCustomSpellAction.cpp").read_text()
ENEMY_AREA = (AI / "strategy/actions/EnemyAreaSpell.h").read_text()
TARGET = (AI / "strategy/values/TargetValue.cpp").read_text()
AOE = (AI / "strategy/values/AoeValues.cpp").read_text()
TRIGGERS = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
POLICY = (AI / "policy/combat/AreaSpellSafetyPolicy.h").read_text()
CHANNELS = {
    "mage": (AI / "strategy/mage/MageTriggers.cpp").read_text(),
    "hunter": (AI / "strategy/hunter/HunterTriggers.cpp").read_text(),
    "warlock": (AI / "strategy/warlock/WarlockTriggers.cpp").read_text(),
    "druid": (AI / "strategy/druid/DruidTriggers.cpp").read_text(),
}


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class AreaSpellSafetyWiringTest(unittest.TestCase):
    def test_start_guards_and_running_channel_read_one_area_function(self):
        self.assertIn("inline bool GuardedAreaOf(", ENEMY_AREA)
        self.assertIn("GuardedAreaOf(info, atTarget, radius, reach)", body(GENERIC, "bool BreaksCcInArea("))
        self.assertIn("GuardedAreaOf(info, atTarget, radius, reach)", body(GENERIC, "bool UninvolvedEnemyInArea("))
        running = body(TARGET, "bool RunningAreaOf(")
        self.assertIn("ai::GuardedAreaOf(spell->m_spellInfo, atTarget, radius, reach)", running)
        # the running channel's crowd-control scan uses the reach, never the raw data radius (30-35 yd cast range)
        self.assertIn("BreakableCcNear(x, y, z, mapId, reach)", body(TARGET, "bool CcGuard::CcInRunningArea("))
        self.assertIn("BreakableCcNear(x, y, z, mapId, reach)", body(TARGET, "bool CcGuard::AreaChannelStop("))
        self.assertNotIn("EnemyAreaOf(", body(TARGET, "bool CcGuard::CcInRunningArea("))

    def test_uninvolved_enemies_veto_only_the_strategy_cast(self):
        useful = body(GENERIC, "bool CastSpellAction::isUseful()")
        self.assertIn("UninvolvedEnemyInArea(ai, bot, sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE), spellTarget)", useful)
        # a player's chat order casts through CastCustomSpellAction and never reaches the veto
        self.assertNotIn("UninvolvedEnemyInArea", CUSTOM)
        self.assertNotIn("isUseful", CUSTOM)
        self.assertIn("inline bool AreaSafetyVetoes(bool playerOrder", POLICY)

    def test_the_uninvolved_scan_reads_the_sight_list_and_the_pure_rule(self):
        scan = body(TARGET, "bool CcGuard::UninvolvedEnemyNear(")
        self.assertIn('"possible targets no los"', scan)
        self.assertIn("ai::AnyUninvolvedEnemyInArea(possible", scan)
        for kind in ("critter", "totem", "trigger", "unselectable", "petOrGuardian", "fightsGroup"):
            self.assertIn("f." + kind, scan)
        self.assertIn("IsValidAttackTarget(unit, spell)", scan)

    def test_every_area_channel_check_calls_the_one_stop(self):
        for name, text in CHANNELS.items():
            self.assertIn("ccGuard.AreaChannelStop(spell)", text, name)
            self.assertNotIn("ccGuard.CcInRunningArea(spell)", text, name)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertIn("ai::AreaChannelShouldStop(watch, spell->m_spellInfo->Id, now,", stop)
        self.assertIn("look.fightingEnemyInside = true;", stop)

    def test_wander_margin_is_in_the_crowd_control_scan(self):
        scan = body(TARGET, "bool CcGuard::BreakableCcNear(float x")
        self.assertIn("ai::CcWanders(unit->IsPolymorphed(), unit->HasAuraType(SPELL_AURA_MOD_CONFUSE))", scan)
        self.assertIn("ai::CcUnitInAreaReach(", scan)

    def test_immune_units_do_not_count(self):
        self.assertIn("ai::CountsForAreaTargets(immuneToSpell, immuneToSchool)", body(AOE, "bool AoeCountValue::ImmuneToAreaSpell("))
        self.assertIn("ImmuneToAreaSpell(bot, unit, spell)", body(AOE, "std::list<ObjectGuid> AoeCountValue::FindMaxDensity("))
        self.assertIn("FindMaxDensity(bot, range, countSpell)", body(TRIGGERS, "bool AoeTrigger::IsActive()"))
        self.assertIn("AoeCountValue::CountFor(bot, spell->m_spellInfo)", CHANNELS["hunter"])
        self.assertIn("AoeCountValue::CountFor(bot, spell->m_spellInfo)", CHANNELS["warlock"])


if __name__ == "__main__":
    unittest.main()
