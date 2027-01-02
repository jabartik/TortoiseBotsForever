#!/usr/bin/env python3
"""Single-target Warlock rotation wiring, without a running core."""

from pathlib import Path
import unittest

WARLOCK = Path(__file__).resolve().parents[2] / "ai/playerbot/strategy/warlock"
ROOT = WARLOCK.parents[3]


def body(file, signature):
    source = (WARLOCK / file).read_text(encoding="utf-8")
    start = source.index(signature)
    end = "\n    };" if signature.startswith("class ") else "\n}\n"
    return source[start:source.index(end, start)]


class WarlockSingleTarget(unittest.TestCase):
    def test_endgame_tap_uses_the_early_band_and_checks_health_after_cost(self):
        trigger = body("WarlockTriggers.cpp", "bool LifeTapTrigger::IsActive()")
        self.assertIn("WarlockEndgameDps(ai,", trigger)
        self.assertIn("return urgentBand || (inputs.knowsLifeTap && inputs.healthPct > inputs.lowHealth && inputs.manaPct <= 55)",
                      trigger)
        action = body("WarlockActions.h", "class CastLifeTapAction")
        self.assertIn("playerOrder ||", action)
        self.assertIn("WarlockTapKeepsHealthFloor", action)
        rule = (ROOT / "forever/src/host/TbWarlockRaid.h").read_text()
        self.assertIn("TbSpellHelpers::PowerCost", rule)
        self.assertIn("bot->GetHealth() >= cost + (bot->GetMaxHealth() + 1) / 2", rule)
        recovery = body("WarlockTriggers.cpp", "bool DrainLifeForTapTrigger::IsActive()")
        self.assertIn('!WarlockEndgameDps(ai, AI_VALUE(Unit*, "current target")) || WarlockTapKeepsHealthFloor(ai)',
                      recovery)

    def test_raid_recklessness_preserves_bane_and_waits_for_elements(self):
        trigger = body("WarlockTriggers.cpp", "bool CurseOfRecklessnessRaidTrigger::IsActive()")
        self.assertIn('ai->HasAura("curse of the elements", target)', trigger)
        self.assertIn('!HasMyCurseInSlot(ai, target, "curse of recklessness")', trigger)
        rows = body("DemonologyWarlockStrategy.cpp", "void DemonologyWarlockCursesRaidStrategy::InitCombatTriggers(")
        self.assertIn('"curse of the elements for casters"', rows)
        self.assertIn('"curse of recklessness raid"', rows)

    def test_endgame_conflagrate_waits_until_the_last_immolate_tick_window(self):
        trigger = body("WarlockTriggers.cpp", "bool ConflagrateTrigger::IsActive()")
        self.assertIn('ai->GetAura("immolate", target, true)', trigger)
        self.assertIn("WarlockEndgameDps(ai, target) ? 3000 : 7000", trigger)

    def test_soul_fire_is_a_proc_filler(self):
        rotation = body("DemonologyWarlockStrategy.cpp", "ai::NextAction** DemonologyWarlockStrategy::GetDefaultCombatActions()")
        self.assertIn('new NextAction("soul fire", ACTION_IDLE + 1)', rotation)
        action = body("WarlockActions.h", "class CastSoulFireAction")
        self.assertIn('ai->GetAura("decimation", bot)', action)
        self.assertIn("proc->GetDuration() > 0", action)

    def test_demonology_restores_raid_pet_upkeep_and_pet_entry_respects_orders(self):
        rows = body("DemonologyWarlockStrategy.cpp", "void DemonologyWarlockPetRaidStrategy::InitNonCombatTriggers(")
        self.assertIn("WarlockPetPveStrategy::InitSummonTriggers(triggers)", rows)
        attack = (WARLOCK.parent / "actions/AttackAction.cpp").read_text()
        self.assertIn("!raidDemonReady && TortoiseBots::ShouldHoldPetForTankLead(engage)", attack)
        self.assertIn("ai->HasPullWindow()", attack)

    def test_demonic_knowledge_also_keeps_the_raid_demon(self):
        sacrifice = body("WarlockTriggers.cpp", "bool DemonicSacrificeTrigger::IsActive()")
        self.assertIn("!(WarlockEndgameDps(ai, nullptr, true) && ai->HasSpell(412732))", sacrifice)

    def test_raid_damage_trinkets_use_the_shared_burst_gate(self):
        action = (WARLOCK.parent / "actions/UseTrinketAction.cpp").read_text()
        self.assertIn("!playerOrder && effect == TrinketEffectClass::Aura", action)
        self.assertIn("BoostSituationReady(", action)
        self.assertIn("OffensiveBoostHeld(ai, bot, target)", action)

    def test_raid_tap_recovers_from_the_wand_reserve(self):
        trigger = body("WarlockTriggers.cpp", "bool LifeTapTrigger::IsActive()")
        self.assertRegex(trigger, r'if \(!inCombat \|\| !sPlayerbotAIConfig\.warlockRaidRotation\)\s+return urgentBand;')
        self.assertRegex(trigger, r'if \(!inputs\.knowsLifeTap \|\| inputs\.healthPct <= inputs\.lowHealth\)\s+'
                                  r'return false;\s+(?://[^\n]*\n\s*)?'
                                  r'if \(inputs\.manaPct < sPlayerbotAIConfig\.lowMana && HasWandEquipped\(bot\)\)\s+'
                                  r'return true;\s+uint32 const cost = WarlockShadowBoltCost\(ai\);')
        strategy = body("WarlockStrategy.cpp", "void WarlockStrategy::InitCombatTriggers(")
        self.assertRegex(strategy, r'"life tap",\s+NextAction::array\(0, new NextAction\("life tap", ACTION_NORMAL \+ 2\)')
        self.assertRegex(strategy, r'"wand low mana",\s+NextAction::array\(0, new NextAction\("shoot", ACTION_NORMAL\)')

    def test_affliction_keeps_the_medium_health_row_for_tanks_and_pvp(self):
        rotation = body("AfflictionWarlockStrategy.cpp", "void AfflictionWarlockStrategy::InitCombatTriggers(")
        self.assertRegex(rotation, r'"affliction medium health",\s+'
                                   r'NextAction::array\(0, new NextAction\("drain life", ACTION_NORMAL \+ 2\)')
        gate = body("WarlockTriggers.cpp", "bool AfflictionMediumHealthTrigger::IsActive()")
        self.assertIn('MediumHealthTrigger::IsActive() && (PlayerbotAI::IsTank(bot) ||', gate)
        self.assertIn('WarlockPvpCombat(ai, AI_VALUE(Unit*, "current target"))', gate)
        self.assertRegex(rotation, r'"low health",\s+NextAction::array\(0, new NextAction\("drain life", ACTION_HIGH\)')

    def test_destruction_keeps_agony_when_elements_is_known(self):
        curses = body("DestructionWarlockStrategy.cpp", "void DestructionWarlockCursesStrategy::InitCombatTriggers(")
        after_fallback = curses[curses.index("return;"):]
        self.assertRegex(after_fallback, r'if \(!PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                         r'triggers.push_back\(new TriggerNode\(\s*"destruction agony",\s+'
                                         r'NextAction::array\(0, new NextAction\("curse of agony",')
        extra_gate = body("WarlockTriggers.cpp", "bool DestructionAgonyTrigger::IsActive()")
        self.assertIn('target->GetHealthPct() > 20 && !WarlockPvpCombat(ai, target) && NoCurseTrigger::IsActive()',
                      extra_gate)
        gate = body("WarlockTriggers.cpp", "bool NoCurseTrigger::IsActive()")
        self.assertIn("ShouldNoCurseTriggerFire(OrderedCurseFor(ai))", gate)
        self.assertIn('!HasMyCurseInSlot(ai, target, "curse of agony")', gate)

    def test_demonology_drains_for_life_tap_after_dot_upkeep(self):
        rotation = body("DemonologyWarlockStrategy.cpp", "void DemonologyWarlockStrategy::InitCombatTriggers(")
        self.assertRegex(rotation, r'if \(!PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                   r'triggers.push_back\(new TriggerNode\(\s*"drain life for tap",\s+NextAction::array\(0, '
                                   r'new NextAction\("drain life", ACTION_NORMAL - 1\)')
        context = (WARLOCK / "WarlockAiObjectContext.cpp").read_text(encoding="utf-8")
        self.assertIn('creators["drain life for tap"] = [](PlayerbotAI* ai) { return new DrainLifeForTapTrigger(ai); }',
                      context)
        trigger = body("WarlockTriggers.cpp", "bool DrainLifeForTapTrigger::IsActive()")
        self.assertIn('AI_VALUE2(uint8, "mana", "self target") >= 25', trigger)
        self.assertIn('AI_VALUE2(uint8, "health", "self target") > sPlayerbotAIConfig.lowHealth', trigger)
        self.assertIn('ai->HasSpell("life tap")', trigger)
        self.assertIn('target->GetHealthPct() > 15 && !WarlockPvpCombat(ai, target)', trigger)
        self.assertIn('ai->CanCastSpell("drain life", target, 0, nullptr, true)', trigger)

    def test_destruction_drains_for_life_tap_after_dot_upkeep(self):
        rotation = body("DestructionWarlockStrategy.cpp", "void DestructionWarlockStrategy::InitCombatTriggers(")
        self.assertRegex(rotation, r'if \(!PlayerbotAI::IsTank\(ai->GetBot\(\)\)\)\s+'
                                   r'triggers.push_back\(new TriggerNode\(\s*"drain life for tap",\s+'
                                   r'NextAction::array\(0, new NextAction\("drain life", ACTION_NORMAL - 1\)')

    def test_pvp_gate_checks_player_control_and_pvp_context(self):
        gate = body("WarlockTriggers.cpp", "bool WarlockPvpCombat(")
        self.assertIn('target->GetCharmerOrOwnerPlayerOrPlayerItself()', gate)
        self.assertIn('|| ai->IsInPvp()', gate)

    def test_enemy_mana_does_not_affect_demonology_pet_choice(self):
        gate = body("WarlockTriggers.cpp", "bool PreferDemonologyDamagePet(")
        self.assertIn('!WarlockPvpCombat(ai, target)', gate)
        self.assertNotRegex(gate, r'Get(?:Max)?Power|POWER_MANA|attackers|knowsFelhunter')


if __name__ == "__main__":
    unittest.main()
