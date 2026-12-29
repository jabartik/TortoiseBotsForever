"""Check that the three rotations aim, probe and cast the ground spells through the tank-pack plan."""

import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"


class AreaPackWiringTest(unittest.TestCase):
    def test_ground_rows_use_the_tank_pack(self):
        triggers = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
        actions = (AI / "strategy/actions/GenericSpellActions.cpp").read_text()
        self.assertIn("TankAreaPack(ai, countSpell)", triggers)
        self.assertIn("TankAreaPack(ai,", actions)
        self.assertIn("ai->CanCastSpell(spellId, point.x, point.y, point.z", actions)
        self.assertIn("ai->CastSpell(spellId, point.x, point.y, point.z", actions)

    def test_run_trace_emits_the_refusal(self):
        trace = (ROOT / "runtime/RunTrace.cpp").read_text()
        self.assertIn('e.ev = "area_refused"', trace)
        self.assertIn("elapsedMs_ - track.lastAreaRefusalMs < 2000", trace)

    def test_frost_flamestrike_checks_the_opener_before_the_pack(self):
        triggers = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
        start = triggers.index("bool AoeTrigger::IsActive()")
        body = triggers[start:triggers.index("\n}\n", start)]
        self.assertLess(body.index("if (!AreaOpenerReady())"), body.index("TankAreaPack(ai, countSpell)"))

    def test_tankless_fights_use_the_existing_area_rules(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        start = values.index("AreaPackPlan TankAreaPackValue::Calculate()")
        body = values[start:values.index("\n}\n", start)]
        self.assertIn("for (Player* member : LiveGroupMembers(group))", body)
        self.assertIn("member->IsAlive() && ai->IsSafe(member) && ai->IsTank(member)", body)
        self.assertIn("UsesTankAreaPack(true, false, hasLivingTank, enemies.size())", body)

    def test_area_paths_share_linked_death_hold(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        start = values.index("AreaPackPlan TankAreaPackValue::Calculate()")
        pack = values[start:values.index("\n}\n", start)]
        start = values.index("std::list<ObjectGuid> AoeCountValue::FindMaxDensity(")
        density = values[start:values.index("\n}\n", start)]
        for body in (pack, density):
            self.assertIn("ScanBossLinkedDeath(", body)
            self.assertIn("AreaLinkedDeathHeld(", body)
        self.assertIn("control.push_back", pack[pack.index("AreaLinkedDeathHeld("):])
        slice_values = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        start = slice_values.index("BossLinkedDeathScan ScanBossLinkedDeath(")
        scan = slice_values[start:slice_values.index("\n}\n", start)]
        self.assertLess(scan.index("!sPlayerbotAIConfig.dungeonRunLinkedDeath"), scan.index("scan.active=true"))

    def test_pack_hold_uses_the_victim_and_respects_bot_led_runs(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        start = values.index("AreaPackPlan TankAreaPackValue::Calculate()")
        body = values[start:values.index("\n}\n", start)]
        self.assertIn("BotLedRunLeadOfParty(bot)", body)
        self.assertIn("victim->IsPet()", body)
        self.assertIn("group->IsMember(victim->GetOwnerGUID())", body)
        self.assertIn("ai->IsRealPlayer(holder) && !ai->IsHeal(holder)", body)
        self.assertIn("AreaPackHeld(hold, botLedRun) ? hold : AreaPackHolder::Loose", body)
        self.assertIn("AreaPackHeld(AreaPackHolder::Player, botLedRun,", body)

    def test_loose_trash_in_the_pack_reads_the_run_key_alone(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        start = values.index("AreaPackPlan TankAreaPackValue::Calculate()")
        body = values[start:values.index("\n}\n", start)]
        # The key's own function, asked without the older AoeIgnoresLooseTrash key.
        self.assertIn("ThreatIgnoresLooseTrash(bot, unit, true, false)", body)
        self.assertIn("packHolder = AreaPackHolder::LooseTrash;", body)
        self.assertIn("AreaPackReadsThreat(enemy.holder)", body)
        threat = (AI / "strategy/values/ThreatValues.cpp").read_text()
        self.assertIn("olderKey && area && sPlayerbotAIConfig.aoeIgnoresLooseTrash", threat)
        self.assertNotIn("dungeonRunLooseTrash", body)
        self.assertNotIn("aoeIgnoresLooseTrash", body)

    def test_pack_threat_uses_the_pet_or_player_holding_each_enemy(self):
        values = (AI / "strategy/values/AoeValues.cpp").read_text()
        threat = (AI / "strategy/values/ThreatValues.cpp").read_text()
        strategy = (AI / "strategy/generic/ThreatStrategy.cpp").read_text()
        self.assertIn("AreaPackUsesHolderThreat(enemy.holder) ? target->GetVictim() : nullptr", values)
        self.assertIn("ThreatValue::AreaThreatFor(ai, target, holder)", values)
        self.assertIn("GetThreat(holder) : GetTankThreat(ai, target)", threat)
        self.assertIn("cast->TankAreaThreat() >= 50", strategy)


if __name__ == "__main__":
    unittest.main()
