"""Wiring checks for retargeting and interrupts in player-led dungeons."""

from pathlib import Path
import re
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
STRATEGY = "ai/playerbot/strategy/"
LOST_TARGET = "!target || !target->IsAlive() || !bot->IsValidAttackTarget(target)"

COMBAT_FIXTURE = r'''
#include <cassert>
#include <initializer_list>
#include "ai/playerbot/policy/combat/ReachArrivalPolicy.h"

struct Player;
struct Unit
{
    bool alive = true;
    bool casting = false;
    Player* ToPlayer() { return nullptr; }
    Unit* GetVictim() { return nullptr; }
    bool IsAlive() const { return alive; }
};
struct Player : Unit
{
    Unit* victim = nullptr;
    Unit* GetVictim() { return victim; }
    void* GetGroup() { return nullptr; }
    bool IsValidAttackTarget(Unit* target) { return target->IsAlive(); }
    bool IsNonMeleeSpellCast(bool, bool, bool) { return false; }
};
struct { bool IsFriendlyTo(Player*, Unit*) { return false; } } sServerFacade;
struct Action { bool ready; bool isPossible() { return ready; } };
struct ShieldBash : Action { bool StopsCastOf(Unit* target) { return target->casting; } };
namespace TortoiseBots::aoe { bool PlayerLedDungeon(Player*) { return true; } }
enum { BOT_STATE_COMBAT };
int GetState() { return BOT_STATE_COMBAT; }
#define AI_VALUE(type, name) currentTarget

unsigned ApproachDelay(Player* bot, Unit* currentTarget, bool inCombat)
{
    unsigned aiInternalUpdateDelay = 3000;
    bool const retargetableCombatSleep_ = true, isWaiting = false;
    unsigned const arrivalSleepSerial_ = 1, sleepSerial = 1;
    TARGET_LOSS_GATE
    return aiInternalUpdateDelay;
}

bool AllowsOtherEnemy(Player* bot, Unit* opening, Unit* target, Action* action, ShieldBash* cast, bool taunt = false)
{
    OPENING_GATE
    return true;
}

int main()
{
    Player tank;
    Unit opener, add;
    assert(ApproachDelay(&tank, &opener, false) == 3000);
    opener.alive = false; // The leader killed it from range before the tank reached melee.
    assert(ApproachDelay(&tank, &opener, false) == 500);
    assert(ApproachDelay(&tank, &add, false) == 3000);

    opener.alive = true;
    ShieldBash bash{{true}};
    Action attack{true}, movement{true};
    add.casting = true;
    for (Unit* victim : {static_cast<Unit*>(nullptr), &opener, &add})
    {
        tank.victim = victim;
        assert(AllowsOtherEnemy(&tank, &opener, &add, &bash, &bash));
        assert(!AllowsOtherEnemy(&tank, &opener, &add, &attack, nullptr));
        assert(!AllowsOtherEnemy(&tank, &opener, &add, &movement, nullptr));
    }
    bash.ready = false;
    assert(!AllowsOtherEnemy(&tank, &opener, &add, &bash, &bash));
    bash.ready = true;
    add.casting = false;
    assert(!AllowsOtherEnemy(&tank, &opener, &add, &bash, &bash));
    add.alive = false;
    add.casting = true;
    assert(!AllowsOtherEnemy(&tank, &opener, &add, &bash, &bash));
}
'''


def body(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class PlayerPartyCombatWiring(unittest.TestCase):
    def test_target_loss_shortens_the_pending_delay(self):
        path = "ai/playerbot/PlayerbotAI.cpp"
        update = body(path, "void PlayerbotAI::UpdateAI(")
        self.assertIn("aiInternalUpdateDelay = ai::DelayAfterTargetLoss(aiInternalUpdateDelay,", update)
        for check in ("TortoiseBots::aoe::PlayerLedDungeon(bot)", LOST_TARGET,
                      "retargetableCombatSleep_ && arrivalSleepSerial_ == sleepSerial", "isWaiting",
                      "bot->IsNonMeleeSpellCast(false, false, true)"):
            self.assertIn(check, update[update.index("if (aiInternalUpdateDelay > ai::kRetargetDelayMs"):])
        duration = body(path, "void PlayerbotAI::SetActionDuration(")
        self.assertIn("arrivalSleepSerial_ = sleepSerial;", duration)
        engine = body(STRATEGY + "Engine.cpp", "bool Engine::ListenAndExecute(")
        self.assertIn("ai->SetActionDuration(action, event.IsPlayerOrder());", engine)

    def test_ranged_opening_kill_caps_approach_before_core_combat(self):
        update = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateAI(")
        gate = re.search(r"if \(aiInternalUpdateDelay > ai::kRetargetDelayMs[^\n]+", update)
        self.assertIsNotNone(gate)
        self.assertIn("GetState() == BOT_STATE_COMBAT", gate[0])
        self.assertNotIn("inCombat", gate[0])

    def test_only_own_hostile_approaches_allow_retargeting(self):
        duration = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::SetActionDuration(")
        self.assertIn("dynamic_cast<ReachTargetAction*>(action)", duration)
        own_combat = duration.index("if (!playerOrdered && GetState() == BOT_STATE_COMBAT)")
        self.assertIn("retargetableCombatSleep_ = false;", duration[:own_combat])
        self.assertRegex(duration[own_combat:], r"dynamic_cast<ReachTargetAction\*>\(action\) &&\s+"
                         r"TortoiseBots::aoe::PlayerLedDungeon\(bot\) \? action->GetTarget\(\) : nullptr;")
        self.assertIn("|| (reachTarget && bot->IsHostileTo(reachTarget));", duration[own_combat:])

    def test_target_loss_runs_the_existing_invalid_target_trigger(self):
        trigger = body(STRATEGY + "triggers/GenericTriggers.cpp", "bool InvalidTargetTrigger::IsActive()")
        self.assertIn("bot->IsInCombat() && TortoiseBots::aoe::PlayerLedDungeon(bot)", trigger)
        self.assertRegex(trigger, re.escape(f"if ({LOST_TARGET})") + r"\s+return true;")
        self.assertIn('AI_VALUE2(bool, "invalid target", "current target")', trigger)

    def test_failed_normal_assist_is_traced(self):
        select = body(STRATEGY + "actions/ChooseTargetActions.cpp", "bool SelectNewTargetAction::Execute")
        self.assertIn('mayAssist(AI_VALUE(Unit*, "dps target"))', select)
        self.assertIn('mayAssist(AI_VALUE(Unit*, "tank target"))', select)
        self.assertIn("trace.Active()", select)
        self.assertIn('trace.NoteBotEvent(ai, "target_reselect_failed",', select)
        self.assertNotIn("PickEngagedTarget", select)
        trace = body("runtime/RunTrace.cpp", "void RunTraceSession::NoteBotEvent")
        self.assertIn('eventName == "target_reselect_failed"', trace)
        self.assertIn("e.ev = eventName;", trace)

    def test_active_interrupt_exemption_precedes_high_threat(self):
        threat = body(STRATEGY + "generic/ThreatStrategy.cpp", "float ThreatMultiplier::GetValue")
        self.assertIn("spellAction = dynamic_cast<CastSpellAction const*>(action)", threat)
        exempt = re.search(r"if \(spellAction && PlayerDungeonInterruptExempt\(spellAction->GetSpellName\(\),"
                           r".*?return 1\.0f;", threat, re.S)
        self.assertIsNotNone(exempt)
        self.assertIn("TortoiseBots::aoe::PlayerLedDungeon(bot) ? action->GetTarget() : nullptr", exempt[0])
        self.assertIn("target && target->IsAlive() && bot->IsValidAttackTarget(target) && spellAction->StopsCastOf(target)",
                      exempt[0])
        high_threat = threat.rindex('if (AI_VALUE2(bool, "trigger active", "high threat"))')
        self.assertLess(exempt.end(), high_threat)
        self.assertIn("return 0.0f;", threat[high_threat:])
        self.assertIn("ThreatCapInterruptExempt(interrupt, sPlayerbotAIConfig.interruptIgnoresThreat,", threat)

    def test_opening_allows_a_ready_shield_bash_on_another_enemy(self):
        opening = body(STRATEGY + "Engine.cpp", "bool PlayerOpeningAllowsAction(")
        other_enemy = opening.split("if (target && target != opening", 1)[1]
        interrupt = re.search(r"if \(cast && (?P<checks>.*?)\)\s+return true;", other_enemy, re.S)
        self.assertIsNotNone(interrupt)
        for check in ("target->IsAlive()", "bot->IsValidAttackTarget(target)",
                      "cast->StopsCastOf(target)", "action->isPossible()"):
            self.assertIn(check, interrupt["checks"])
        self.assertNotIn("GetVictim()", interrupt["checks"])
        self.assertIn("return taunt && bot->GetVictim() == opening", other_enemy[interrupt.end():])

    def test_enemy_healer_interrupts_expose_their_spell_and_cast_target(self):
        actions = (ROOT / (STRATEGY + "actions/GenericSpellActions.h")).read_text(encoding="utf-8")
        healer_action = actions.split("class CastSpellOnEnemyHealerAction : public CastSpellAction", 1)[1]
        healer_action = healer_action.split("};", 1)[0]
        self.assertIn('return "enemy healer target";', healer_action)
        self.assertIn("ai->IsInterruptableSpellCasting(target, GetSpellName(), true)", healer_action)
        cases = (("rogue", "Rogue", "kick", "Kick"), ("warrior", "Warrior", "pummel", "Pummel"),
                 ("warrior", "Warrior", "shield bash", "ShieldBash"),
                 ("mage", "Mage", "counterspell", "Counterspell"))
        for folder, name, spell, class_spell in cases:
            with self.subTest(spell=spell):
                action = f"Cast{class_spell}OnEnemyHealerAction"
                prefix = STRATEGY + f"{folder}/{name}"
                context = (ROOT / (prefix + "AiObjectContext.cpp")).read_text(encoding="utf-8")
                self.assertRegex(context, rf'creators\["{spell} on enemy healer"\].*return new {action}\(ai\);')
                definition = (ROOT / (prefix + "Actions.h")).read_text(encoding="utf-8")
                if folder == "warrior":
                    self.assertIn(f'ENEMY_HEALER_ACTION({action}, "{spell}")', definition)
                else:
                    self.assertRegex(definition, rf'(?s)class {action} : public CastSpellOnEnemyHealerAction\b.*?'
                                     rf'CastSpellOnEnemyHealerAction\(ai, "{spell}"\)')

    def test_party_scope_excludes_raids_and_bot_leaders(self):
        scope = body("forever/src/slice/SliceAiFactory.cpp", "bool PlayerLedDungeon(Player* bot)")
        for check in ("group->isRaidGroup()", "group->GetMembersCount() > 5", "BotLedRunLeadOfParty(bot)",
                      "IsRealPlayer_Helper(leader)"):
            self.assertIn(check, scope)


class PlayerPartyCombatReplay(unittest.TestCase):
    def test_opening_kill_and_shield_bash(self):
        update = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateAI(")
        target_loss = update[update.index("if (aiInternalUpdateDelay > ai::kRetargetDelayMs"):
                             update.index("bool doMinimalReaction")]
        opening = body(STRATEGY + "Engine.cpp", "bool PlayerOpeningAllowsAction(")
        other_enemy = opening[opening.index("if (target && target != opening"):
                              opening.index("if (!taunt || target != opening)")]
        program = COMBAT_FIXTURE.replace("TARGET_LOSS_GATE", target_loss).replace("OPENING_GATE", other_enemy)
        with tempfile.TemporaryDirectory() as tmp:
            source, executable = Path(tmp) / "combat.cpp", Path(tmp) / "combat"
            source.write_text(program)
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(source), "-o", str(executable)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(executable)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
