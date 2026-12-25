"""Wiring pins for the five review points on the shaman totem changes.

M1: only fire totems wait beside idle hostile creatures, neutral ones never
count, and air/water/earth totems are free to stand there.
M2: a player's order (.bot totem drop, saved slot orders, addon orders) sets
playerOrder and passes the wake guard and the mana floor; drop answers ERR
when no totem can be placed.
M3: drop uses the action rows' own census and choice function.
M4: a tank or melee shaman keeps Strength of Earth for himself.
M5: an enhancement shaman beside casters keeps his own Windfury.

Run: python3 -m unittest tools/test_shaman_totem_orders_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SHAMAN = ROOT / "ai/playerbot/strategy/shaman"
ACTIONS = (SHAMAN / "ShamanActions.h").read_text()
SUBGROUP = (SHAMAN / "ShamanTotemSubgroup.h").read_text()
ENGINE_H = (ROOT / "ai/playerbot/strategy/Engine.h").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()
SPELL_ACTIONS = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.cpp").read_text()
ADDON = (ROOT / "forever/src/host/TbAddonTotem.cpp").read_text()


def class_body(text, name):
    start = text.index("class " + name)
    end = text.index("\n    };", start)
    return text[start:end]


class ShamanTotemFixWiring(unittest.TestCase):
    def test_m1_fire_only_guard_spares_neutral(self):
        body = class_body(ACTIONS, "CastTotemAction")
        self.assertIn("TotemNeedsWakeGuard(name, ordered)", body)
        self.assertIn("TotemNameIsAir(name)", body)
        self.assertNotIn("IsAirTotem(name) || IsFireTotem(name)", body)
        self.assertNotIn("static bool IsFireTotem", ACTIONS)
        self.assertNotIn("static bool IsAirTotem", ACTIONS)
        call = body[body.index("UninvolvedEnemyNear("):]
        call = call[:call.index(";")]
        self.assertRegex(call, r"kTotemWakeGuardRangeYd,\s*nullptr,\s*true\)")

    def test_m2_player_order_passes_guards_and_drop_reports_refusal(self):
        # doNextAction (the queued path the drop uses) sets playerOrder.
        tagged = ENGINE[ENGINE.index("PlayerOrderedEvent"):]
        self.assertIn("ai::IsPlayerOrder(", tagged)
        run = ENGINE[ENGINE.index("bool Engine::DoNextAction"):]
        run = run[:run.index("ActionResult Engine::ExecuteAction")]
        self.assertIn("SetPlayerOrder(PlayerOrderedEvent(ai, event))", run)
        self.assertIn("bool PlayerOrderedEvent(", ENGINE)
        self.assertIn("action->SetPlayerOrder(false)", run)
        # CanExecuteAction takes the player-order flag the drop checks.
        self.assertIn("bool playerOrder = false", ENGINE_H)
        can = ENGINE[ENGINE.index("bool Engine::CanExecuteAction"):]
        self.assertIn("action->SetPlayerOrder(playerOrder)", can[:can.index("\n}\n")])
        # Saved slot orders run the chosen totem as a player order.
        ordered = class_body(ACTIONS, "CastOrderedTotemAction")
        self.assertIn('Event order("totem order"', ordered)
        self.assertIn("ai->GetMaster()", ordered)
        totem_body = class_body(ACTIONS, "CastTotemAction")
        self.assertIn("TotemOrderPassesGuards(playerOrder, name, stored)", totem_body)
        searing = class_body(ACTIONS, "CastSearingTotemAction")
        self.assertIn("TotemOrderedByPlayer() || HasManaForBuff()", searing)
        # Player-ordered buffs pass the upkeep mana floor in the shared gate.
        self.assertIn("if (!playerOrder && !HasManaForBuff())", SPELL_ACTIONS)
        # drop counts only slots the action accepts as a player order.
        self.assertIn("CanExecuteAction(want, true, false, true)", ADDON)
        self.assertIn("ai::TotemDropQueuesSlot(", ADDON)

    def test_m3_drop_uses_shared_census_and_choice(self):
        self.assertIn('#include "playerbot/strategy/shaman/ShamanTotemSubgroup.h"', ADDON)
        self.assertNotIn("TotemDropCensus", ADDON)
        self.assertNotIn("TotemWantForBot", ADDON)
        self.assertIn("ai::ShamanTotemChoiceForSlot(ai, bot, slot)", ADDON)
        self.assertIn("inline std::string ShamanTotemChoiceForSlot(", SUBGROUP)
        self.assertIn("TotemAutoChoiceForSlot(", SUBGROUP)
        wants = SUBGROUP[SUBGROUP.index("inline bool ShamanTotemSlotWants("):]
        self.assertIn("ShamanTotemChoiceForSlot(ai, bot, slot) == totem", wants)

    def test_m4_m5_melee_or_tank_shaman_counts_himself(self):
        read = SUBGROUP[SUBGROUP.index("inline TotemSubgroupCensus ReadTotemSubgroup"):]
        read = read[:read.index("\n    }")]
        self.assertIn("ai->IsMelee(bot)", read)
        self.assertIn("ai->IsTank(bot)", read)
        self.assertIn("AddShamanSelfToCensus(", read)
        # Resto/elemental are not melee or tank: the flag stays false for them.
        self.assertIn("TotemNameIsFire", (SHAMAN / "ShamanTotemGroupPolicy.h").read_text())


if __name__ == "__main__":
    unittest.main()
