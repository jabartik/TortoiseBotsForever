"""Order 4173 wiring checks for the cast action and the tactical rebuff reply."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_tactics_wiring import function_body


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


class BuffOrderWiring(unittest.TestCase):
    def test_only_untargeted_player_cast_fans_out(self):
        cast = function_body(read("ai/playerbot/strategy/actions/CastCustomSpellAction.cpp"),
                             "bool CastCustomSpellAction::Execute(")
        self.assertRegex(cast, r"ordered && owner && owner->GetTarget\(\).IsEmpty\(\)")
        self.assertLess(cast.index("PartyBuffOrder(spellId, owner)"), cast.index("ai->CastSpell(spellId, target)"))
        self.assertIn("!castreq::CastsOnSelf(event.getSource())", cast)

    def test_renew_keeps_the_single_cast_path(self):
        order = self.order_body()
        self.assertRegex(order, r"if \(spellId && \([^;]*info->CalcDuration\(bot\) < 300'000[^;]*return false;")

    def test_fear_ward_keeps_the_single_cast_path(self):
        self.assertRegex(self.order_body(), r"if \(spellId && \([^;]*spellId == 6346[^;]*return false;")

    def test_arcane_intellect_replies_when_no_member_needs_it(self):
        order = self.order_body()
        self.assertRegex(order, r"std::none_of\([^\n]+\n\s+\[&\]\(auto const& slot\) "
                         r"\{ return eligible\(GetUnit\(slot.guid\)\); \}\)\)\s*\{\s*"
                         r'bot->Whisper\("Nobody in range needs that buff\.", LANG_UNIVERSAL, requester\);\s*'
                         r"return true;")
        self.assertLess(order.index("std::none_of("), order.index("buffTargets.emplace_back"))

    def test_party_pass_is_bounded_and_runs_before_automatic_actions(self):
        update = read("ai/playerbot/PlayerbotAI.cpp")
        update = update[update.index("void PlayerbotAI::UpdateAIInternal("):]
        self.assertIn("PartyBuffOrder()", update[:update.index("DoNextAction(minimal)")])
        order = self.order_body()
        for gate in ("IsPositive()", "SPELL_EFFECT_APPLY_AURA", "GetExplicitTargetMask()",
                     "SameSubGroup(", "IsAlive()", "IsWithinDistInMap(", "HasAura(TbSpellHelpers::SpellName(info),",
                     "HasAura(variant,"):
            with self.subTest(gate=gate):
                self.assertIn(gate, order)
        self.assertLess(order.index("buffTargets.pop_front()"), order.index("CastSpell(info->Id, member)"))

    def test_a_sitting_bot_keeps_the_member_for_one_more_try(self):
        order = self.order_body()
        self.assertRegex(order, r"bot->GetStandState\(\) != UNIT_STAND_STATE_STAND")
        self.assertRegex(order, r"bool const keep = [^;]*buffRetryMember != \w+;")
        self.assertIn("buffRetryMember = keep ? ", order)
        self.assertRegex(order, r"if \(!keep\)\s+buffTargets\.pop_front\(\);")
        self.assertIn("ObjectGuid buffRetryMember;", read("ai/playerbot/PlayerbotAI.h"))
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        self.assertRegex(ai, r"deferredFollow\.reset\(\);\s+buffTargets\.clear\(\);\s+"
                             r"buffRetryMember = ObjectGuid::Empty\(\);")

    def test_second_cast_order_keeps_pending_members(self):
        order = self.order_body()
        self.assertNotIn("buffTargets.clear()", order)
        self.assertIn("std::find(buffTargets.begin(), buffTargets.end()", order)
        self.assertIn("buffTargets.emplace_back(spellId, slot.guid)", order)

    def test_combat_holds_the_queue_and_death_drops_it(self):
        update = read("ai/playerbot/PlayerbotAI.cpp")
        update = update[update.index("void PlayerbotAI::UpdateAIInternal("):]
        update = update[:update.index("DoNextAction(minimal)")]
        self.assertRegex(update, r"if \(!bot->IsAlive\(\)\)\s*\{\s*buffTargets\.clear\(\);\s*"
                                 r"buffRetryMember = ObjectGuid::Empty\(\);\s*\}")
        self.assertRegex(update, r"!buffTargets\.empty\(\)\s*&&\s*!sServerFacade\.IsInCombat\(bot\)\s*&&")
        self.assertIn("PartyBuffOrder()", update)

    def test_single_cast_order_in_combat_still_casts_directly(self):
        cast = function_body(read("ai/playerbot/strategy/actions/CastCustomSpellAction.cpp"),
                             "bool CastCustomSpellAction::Execute(")
        self.assertIn("ai->PartyBuffOrder(spellId, owner)", cast)
        self.assertIn("ai->CastSpell(spellId, target)", cast)

    def test_buff_target_fit_applies_at_selection_and_cast(self):
        order = self.order_body()
        self.assertIn("spellName = TortoiseBots::h3::Lower(TbSpellHelpers::SpellName(info))", order)
        eligible = function_body(order, "auto eligible =")
        self.assertIn("ai::BuffTargetFits(spellName, member->GetPowerType() == POWER_MANA,", eligible)
        self.assertIn("member->GetMaxPower(POWER_MANA)", eligible)
        self.assertIn("if (!eligible(GetUnit(slot.guid)))", order)
        self.assertIn("eligible(member) && CastSpell(info->Id, member)", order)

    def test_group_variant_requires_quorum_of_eligible_members(self):
        order = self.order_body()
        members = function_body(order, "for (Group::MemberSlot const& slot")
        self.assertRegex(members, r"if \(!eligible\(GetUnit\(slot.guid\)\)\)\s+continue;\s+\+\+missing;")
        self.assertRegex(order, r"if \(variant.empty\(\) \|\| !ai::ShouldUpgradeToGroupBuff\(true, true, missing\)\)"
                         r"\s+return true;")
        quorum = order.index("!ai::ShouldUpgradeToGroupBuff(")
        self.assertLess(order.index("buffTargets.emplace_back"), quorum)
        self.assertLess(quorum, order.index("DoSpecificAction("))

    def test_group_variant_uses_upkeep_rules(self):
        order = self.order_body()
        self.assertIn("GroupBuffVariantFor(", order)
        self.assertIn("row->IsActive() && eligible(row->GetTarget())", order)
        triggers = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        self.assertIn('"has reagents for"', function_body(triggers, "bool GreaterBuffOnPartyTrigger::IsActive()"))
        self.assertIn("DoSpecificAction(", order)

    def test_rebuff_refuses_before_ack_when_upkeep_is_off(self):
        tactics = read("forever/src/host/TbTactics.cpp")
        preflight = function_body(tactics, "bool Preflight(Player* bot")
        rebuff = function_body(preflight, 'if (verb == "rebuff")')
        self.assertRegex(rebuff, r'!ai->HasStrategy\("buff", BotState::BOT_STATE_NON_COMBAT\)')
        self.assertIn('code = "buff-off"', rebuff)
        self.assertIn('detail = "Automatic buffing is off."', rebuff)

    def order_body(self):
        host = read("forever/src/host/TbTactics.cpp")
        self.assertIn("bool PlayerbotAI::PartyBuffOrder(", host)
        return function_body(host, "bool PlayerbotAI::PartyBuffOrder(")


if __name__ == "__main__":
    unittest.main()
