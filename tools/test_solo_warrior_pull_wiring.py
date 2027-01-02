"""A tank's weapon pull starts before melee and has no automatic solo return.

Run: python3 -m unittest tools/test_solo_warrior_pull_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CHOOSE = ROOT / "ai/playerbot/strategy/actions/ChooseTargetActions.cpp"
TRIGGERS = ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp"
STRATEGY = ROOT / "ai/playerbot/strategy/generic/PullStrategy.cpp"
PULL = ROOT / "ai/playerbot/strategy/actions/PullActions.cpp"
SPELLS = ROOT / "ai/playerbot/PlayerbotAISpells.cpp"
FACTORY = ROOT / "forever/src/slice/SliceAiFactory.cpp"


def body(text, signature):
    start = text.index(signature)
    opening = text.index("{", start)
    depth = 1
    index = opening + 1
    while depth:
        depth += (text[index] == "{") - (text[index] == "}")
        index += 1
    return text[start:index]


def flat(text):
    return re.sub(r"\s+", " ", text)


class SoloWarriorPullWiringTest(unittest.TestCase):
    def setUp(self):
        self.choose = CHOOSE.read_text()
        self.triggers = TRIGGERS.read_text()
        self.execute = body(self.choose, "bool ai::AttackAnythingAction::Execute(")
        self.strategy = STRATEGY.read_text()

    def test_solo_weapon_pull_is_requested_before_arming_melee(self):
        before_melee = self.execute.split("AttackAction::Execute(event)")[0]
        self.assertIn("PlayerbotAI::IsTank(bot", before_melee)
        self.assertIn("GetRangedOpeningRange()", before_melee)
        self.assertIn("GetRangedOpeningMinRange()", before_melee)
        self.assertIn('DoSpecificAction("pull my target"', before_melee)

    def test_solo_hands_off_after_the_shot_and_stand_keeps_its_return(self):
        request = flat(body(self.strategy, "void PullStrategy::RequestPull("))
        self.assertRegex(request, r"returnFacts\.hasPullBack = [^;]*!NoGroupMemberNear\(")
        self.assertIn("returnFacts.commandPullback = commandPullback;", request)
        self.assertIn("pullBackIntent = PullReturnsToParty(returnFacts);", request)
        shot = body(PULL.read_text(), "bool PullAction::Execute(")
        self.assertLess(shot.index("PullTargetEngaged(target, bot)"), shot.rindex("OnPullActionCompleted()"))
        handoff = body(PULL.read_text(), "bool PullEndAction::Execute(")
        self.assertIn('SET_AI_VALUE(Unit*, "current target", pullTarget)', handoff)
        returns = body(self.triggers, "bool ReturnToPullPositionTrigger::IsActive(")
        self.assertIn("HasPullActionCompleted()", returns)
        self.assertIn("IsPullBackIntent()", returns)
        orders = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
        stand = body(orders, 'if (o.verb == "pullback")')
        self.assertLess(stand.index("BeginCommand(true,"), stand.index("SetCommandStationary(option.stationary)"))

    def test_body_order_wins_and_tanks_can_shoot_on_a_plain_pull(self):
        opening = body(self.strategy, "void PullStrategy::DecideOpening(")
        self.assertLess(opening.index("if (commandBodyOrder)"), opening.index('pullActionName == "shoot"'))
        self.assertRegex(flat(opening), r'commandWantsRanged = [^;]*pullActionName == "shoot"')

    def test_stale_or_wrong_ammo_does_not_enable_a_shot(self):
        ranged = body(self.strategy, "PullRangedBlocker PullStrategy::GetRangedBlocker(")
        self.assertIn('"inventory items", "ammo"', ranged)
        self.assertIn("if (!HasPullActionCast())", ranged)
        self.assertIn("AmmoItemIdCompat(ai->GetBot()) != ammo.front()->GetEntry()", ranged)
        self.assertIn("return PullRangedBlocker::NoAmmo;", ranged)
        visitors = (ROOT / "ai/playerbot/strategy/ItemVisitors.h").read_text()
        self.assertIn("ITEM_SUBCLASS_BULLET", body(visitors, "class FindAmmoVisitor"))
        self.assertIn("ITEM_SUBCLASS_ARROW", body(visitors, "class FindAmmoVisitor"))

    def test_weapon_repeat_can_start_and_must_be_queued(self):
        spells = SPELLS.read_text()
        probe = body(spells, "bool PlayerbotAI::CheckCanCastSpell(")
        cast = spells[spells.index("SpellCastResult spellSuccess = spell->prepare(targets);"):]
        self.assertIn("WeaponShootStartAccepted(spellid,", probe)
        self.assertIn("WeaponShootStartAccepted(spellId,", cast)
        self.assertIn("bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL)", cast)

    def test_rogue_tank_has_the_pull_strategy(self):
        factory = body(FACTORY.read_text(), "void AiFactory::AddDefaultCombatStrategies(")
        rogue = factory.split("case CLASS_ROGUE:")[1].split("case CLASS_HUNTER:")[0]
        self.assertIn("BOT_ROLE_TANK", rogue)
        self.assertIn('addStrategy("pull")', rogue)

    def test_skipping_pull_falls_through_to_normal_attack(self):
        pull = self.execute.rindex('ai->DoSpecificAction("pull my target"')
        fallback = self.execute[pull:]
        normal_order = fallback.index('context->GetValue<ObjectGuid>("attack target")->Set(grindTarget->GetGUID())')
        reach = fallback.index('ai->DoSpecificAction(rangedKit ? "reach spell" : "reach melee"')
        self.assertLess(normal_order, reach)

    def test_near_helper_means_another_living_member_on_the_same_map(self):
        helper = flat(body(self.triggers, "bool ai::NoGroupMemberNear(Player* bot)"))
        self.assertIn("Group* const group = bot ? bot->GetGroup() : nullptr;", helper)
        self.assertIn("if (!group) return true;", helper)
        self.assertIn("member != bot", helper)
        self.assertIn("member->IsInWorld()", helper)
        self.assertIn("member->IsAlive()", helper)
        self.assertIn("member->GetMapId() == bot->GetMapId()", helper)
        self.assertIn("sServerFacade.GetDistance2d(bot, member) <= sPlayerbotAIConfig.sightDistance", helper)
        self.assertIn("return false;", helper)
        self.assertIn("return true;", helper)

    def test_attack_source_includes_the_near_helper_declaration(self):
        self.assertIn('#include "playerbot/strategy/triggers/GenericTriggers.h"', self.choose)


if __name__ == "__main__":
    unittest.main()
