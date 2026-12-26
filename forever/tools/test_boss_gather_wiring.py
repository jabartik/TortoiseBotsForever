import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class BossGatherWiring(unittest.TestCase):
    def test_the_gather_reads_combat_for_the_whole_party(self):
        run = read("forever/src/host/run/TbRun.cpp")
        _, match, gather = run.partition("bool BossGatherAuraOnly(")
        self.assertTrue(match, "The live gather combat read is missing")
        gather = gather.split("\n}\n", 1)[0]
        self.assertIn("LiveGroupMembers(member->GetGroup())", gather)
        self.assertIn("for (Player* player : party)", gather)
        self.assertIn("PlayerbotAIStorage::Instance().GetAI(player)", gather)
        self.assertIn("botAI->ReadBossGatherDamage(boss->entry, auraBoss)", gather)
        self.assertIn("ForEachControlledUnit", gather)
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        self.assertIn("f.bossGatherAuraOnly = BossGatherAuraOnly(c.lead);", facts)

    def test_move_rows_read_the_next_boss_record_and_each_members_door_side(self):
        facts = read("forever/src/host/run/TbRunFacts.cpp")
        self.assertTrue("BossRecordOf(c.map, bossDoor->entry)" in facts, "The approach has no encounter read")
        self.assertIn("for (auto& member : f.members)", facts)
        self.assertIn("member.insideBossDoor = inside(member.x, member.y, member.z);", facts)
        self.assertIn("player.insideBossDoor = inside(player.x, player.y, player.z);", facts)

    def test_the_periodic_tick_supplies_the_damage_type(self):
        script = read("forever/src/TbScripts.cpp")
        self.assertIn("tbhost::botai::NotePeriodicDamage(victim, attacker, damage);", script)
        self.assertIn("tbhost::botai::NoteDamager(victim, attacker);", script)
        feed = read("forever/src/host/TbHostBehaviourFeed.cpp")
        self.assertIn("periodicHit.victim == victim && periodicHit.attacker == attacker", feed)
        self.assertIn("ai->MarkRecentDamagePeriodic();", feed)

    def test_live_attack_paths_ask_the_gather_before_acting(self):
        self.assertIn("BossGatherAuraOnly(bot, unit)", read("ai/playerbot/PlayerbotAI.cpp"))
        attackers = read("ai/playerbot/strategy/values/AttackersValue.cpp")
        self.assertIn("BossGatherAuraOnly(bot)", attackers)
        self.assertIn("BossGatherAuraOnly(playerToCheckAgainst, target)", attackers)
        current = read("ai/playerbot/strategy/values/CurrentTargetValue.cpp")
        self.assertIn("BossGatherAuraOnly(bot, unit)", current)
        attack = read("ai/playerbot/strategy/actions/AttackAction.cpp")
        self.assertIn("BossGatherAuraOnly(bot, target)", attack)
        pet = attack.split("bool AttackAction::CanPetAttack(", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("AttackersValue::IsValid(target, bot, nullptr, false, false)", pet)
        self.assertIn("BossGatherAuraOnly(bot, orderedUnit)", read("ai/playerbot/strategy/actions/MovementActions.cpp"))
        area = read("ai/playerbot/BotAreaTriggers.cpp")
        self.assertLess(area.index("BossGatherAuraOnly(bot)"), area.index("state.Step("))


if __name__ == "__main__":
    unittest.main()
