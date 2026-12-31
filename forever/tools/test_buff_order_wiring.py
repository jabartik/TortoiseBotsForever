"""Order 4173 wiring checks for the cast action and the tactical rebuff reply."""

from pathlib import Path
import unittest

from test_tactics_wiring import function_body


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text()


class BuffOrderWiring(unittest.TestCase):
    def test_only_untargeted_player_cast_fans_out(self):
        cast = function_body(read("ai/playerbot/strategy/actions/CastCustomSpellAction.cpp"),
                             "bool CastCustomSpellAction::Execute(")
        self.assertRegex(cast, r"ordered && owner && owner->GetTarget\(\).IsEmpty\(\)")
        self.assertLess(cast.index("PartyBuffOrder(spellId)"), cast.index("ai->CastSpell(spellId, target)"))
        self.assertIn("!castreq::CastsOnSelf(event.getSource())", cast)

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

    def test_second_cast_order_keeps_pending_members(self):
        order = self.order_body()
        self.assertNotIn("buffTargets.clear()", order)
        self.assertIn("std::find(buffTargets.begin(), buffTargets.end()", order)
        self.assertIn("buffTargets.emplace_back(spellId, slot.guid)", order)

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
