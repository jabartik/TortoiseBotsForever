#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.AvoidAoeKeepLanding (#1265): the reaction engine lets a step-out walk finish.

The rule is tools/test_avoid_aoe_policy.cpp's (AoeKeptJudge); these pin the glue no policy test compiles.

Run: python3 -m unittest tools/test_avoid_aoe_keep_landing_wiring.py
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
MOVE = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()


def body(signature):
    start = MOVE.index(signature)
    return MOVE[start:MOVE.index("\n}\n", start)]


FIXTURE = r"""
#include "ai/playerbot/AvoidAoePolicy.h"
#include <cassert>

using namespace ai;
using uint32 = std::uint32_t;
struct Event {};
struct ObjectGuid { bool IsEmpty() const { return true; } };
struct WorldPosition { float getX() const { return 0; } float getY() const { return 0; } };
namespace G3D { using Vector3 = AoePoint; }
namespace ai { enum class StandLeashSource { Hazard }; }
struct LeashSourceScope { LeashSourceScope(class AvoidAoeAction&, StandLeashSource) {} };
struct Spline
{
    uint32 id = 1;
    G3D::Vector3 destination{4, 0, 0};
    uint32 GetId() const { return id; }
    bool Initialized() const { return true; }
    bool Finalized() const { return false; }
    G3D::Vector3 FinalDestination() const { return destination; }
    uint32 Duration() const { return 300; }
};
struct Bot
{
    Spline* movespline;
    float x = 0;
    bool playerLedDungeon = false;
    float GetPositionX() const { return x; }
    float GetPositionY() const { return 0; }
    float GetPositionZ() const { return 0; }
};
namespace TortoiseBots::aoe
{
    bool KeepLandingOn(Bot* bot, bool holdWalk) { return holdWalk && bot->playerLedDungeon; }
}
struct Brain
{
    bool reclaimHeld = true;
    bool PartyReclaimHeld() const { return reclaimHeld; }
    void NoteReactionHazardOrder(float, float) {}
};
namespace ai { bool LedgeHoldStepOutArmed(Brain*, Bot*) { return false; } }
struct WorldTimer { static inline uint32 now = 100; static uint32 getMSTime() { return now; } };
struct Config { bool reactionMetrics = false; uint32 reactDelay = 100; } sPlayerbotAIConfig;
enum class AoeStepOutcome { None, LedgeHeld };
struct AvoidAoeAction
{
    Brain* ai;
    Bot* bot;
    AoeKeptStep keptStep;
    ObjectGuid keepoutSource;
    int* keepoutRow = nullptr;
    uint32 keepoutNoLandingUntilMs = 0;
    bool hazardIsMine = false, ledgeStepExempt = false, stepFromCloud = true, corpseCloud = false;
    AoeStayClock ledgeStay;
    uint32 launchId = 0;
    uint32 duration = 0;
    bool cloud = true, mine = false;
    bool OwnsHazardWalk() const;
    bool Execute(Event&);
    bool AvoidAuraWithDynamicObj(float&, WorldPosition&) { return cloud; }
    bool AvoidDamagingTrap(float&, WorldPosition&) { return false; }
    bool AvoidTriggerNpc(float&, WorldPosition&) { return hazardIsMine = mine; }
    void RecallPetFromHazard(float, WorldPosition const&) {}
    void SetDuration(uint32 value) { duration = value; }
    void LogMineStep(AoeStepOutcome, bool) {}
    void LogLedgeStay() {}
    uint32 CreatureAuraNoLandingUntilMs(int, uint32) { return 0; }
    bool StrafeToSafety(WorldPosition const&, float, AoeStepOutcome*)
    {
        if (launchId)
        {
            bot->movespline->id = launchId;
            keptStep.way = {{0, 0, 0}, {4, 0, 0}};
        }
        return true;
    }
};
"""

REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline};
    Brain brain;
    Event event;
    AvoidAoeAction action{&brain, &bot};

    action.launchId = 2;
    assert(action.Execute(event) && action.OwnsHazardWalk());

    action.launchId = 0;
    bot.x = 1;
    WorldTimer::now += 100;
    assert(action.Execute(event) && action.OwnsHazardWalk());
    assert(action.keptStep.landing.x == spline.destination.x && action.keptStep.last.x == bot.x);
    assert(action.keptStep.movedMs == WorldTimer::now && action.keptStep.way.size() == 2);

    spline.id = 3;
    assert(action.Execute(event) && !action.OwnsHazardWalk());
}
"""

DURATION_REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline};
    bot.playerLedDungeon = true;
    Brain brain{false};
    Event event;
    AvoidAoeAction action{&brain, &bot};

    action.launchId = 2;
    assert(action.Execute(event) && action.OwnsHazardWalk());
    assert(action.duration == spline.Duration() + sPlayerbotAIConfig.reactDelay);

    action.cloud = false;
    action.mine = true;
    action.launchId = 3;
    assert(action.Execute(event) && !action.OwnsHazardWalk());
    assert(action.duration == sPlayerbotAIConfig.reactDelay);
}
"""

PULSE_REPLAY = r"""
#include "ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h"
#include <cassert>

using namespace ai;
struct Unit
{
    float GetPositionX() const { return 5.8f; }
    float GetPositionY() const { return 0.0f; }
    float GetPositionZ() const { return 0.0f; }
};
struct Bot { float GetCombatReach() const { return 1.5f; } };

int main()
{
    CreatureAuraKeepout const* row = FindCreatureAuraKeepout(349, 12222);
    Unit sludge;
    Unit* unit = &sludge;
    Bot player;
    Bot* bot = &player;
    std::vector<AoeHazardCircle> creaturePulses, hazards;
    CHECKS
    assert(LandingInsideHazard(creaturePulses, 0, 0, 0));

    AoeKeptStep step;
    step.keepout = true;
    step.landing = {0, 0, 0};
    assert(AoeKeptJudge(step, true, {8, 0, 0}, 100, hazards, [](auto const&, float) { return false; }) ==
        AoeKeptVerdict::Stop);
}
"""


def run_replay(source):
    with tempfile.TemporaryDirectory() as folder:
        fixture = Path(folder) / "replay.cpp"
        executable = fixture.with_suffix("")
        fixture.write_text(source)
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-I", str(ROOT), str(fixture), "-o", str(executable)],
            check=True,
        )
        subprocess.run([str(executable)], check=True)


def replay_execute(replay):
    owns = body("bool AvoidAoeAction::OwnsHazardWalk() const") + "\n}\n"
    execute = body("bool AvoidAoeAction::Execute(Event& event)") + "\n}\n"
    run_replay(FIXTURE + owns + execute + replay)


class AvoidAoeKeepLandingWiringTest(unittest.TestCase):
    def test_reclaim_hold_keeps_only_the_hazard_walk(self):
        replay_execute(REPLAY)

    def test_a_mine_reaction_does_not_inherit_the_cloud_walk_duration(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertLess(execute.index("SetDuration(sPlayerbotAIConfig.reactDelay);"),
                        execute.index("AvoidAuraWithDynamicObj("))
        replay_execute(DURATION_REPLAY)

    def test_landing_inside_a_sludges_spell_reach_is_unsafe(self):
        choose = body("bool AvoidAoeAction::StrafeToSafety(")
        walking = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        checks = []
        for source, circles in ((choose, "creaturePulses"), (walking, "hazards")):
            pulse = re.search(rf"{circles}\.push_back\(\{{[^;]+row->pulseRadius[^;]*\);", source)
            self.assertIsNotNone(pulse, f"Missing creature pulse check in {circles}")
            self.assertIn("AoeCircleRadius(row->pulseRadius, bot->GetCombatReach(), true)", pulse[0])
            checks.append(pulse[0])
        self.assertIn("damagingHazards.end(), creaturePulses.begin(), creaturePulses.end()", choose)
        self.assertIn("AoeRingSearch(damagingHazards, current,", choose)
        self.assertIn("LandingInsideHazard(creaturePulses, away.getX(), away.getY(), awayZ)", choose)
        run_replay(PULSE_REPLAY.replace("CHECKS", "\n    ".join(checks)))

    def test_no_config_line_keeps_escape_walks_in_player_led_dungeons_too(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
        self.assertIn('avoidAoeKeepLanding = config.GetBoolDefault("AiPlayerbot.AvoidAoeKeepLanding", false);', config)
        self.assertIn('avoidAoeKeepLandingSet = !config.GetStringDefault("AiPlayerbot.AvoidAoeKeepLanding", "").empty();', config)
        conf = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
        # No line in the template: a copied one must not switch raids and parties.
        self.assertNotRegex(conf, r"(?m)^AiPlayerbot\.AvoidAoeKeepLanding =")
        self.assertIn("# AiPlayerbot.AvoidAoeKeepLanding =", conf)
        factory = (ROOT / "forever/src/slice/SliceAiFactory.cpp").read_text()
        start = factory.index("bool KeepLandingOn(Player* bot,")
        gate = factory[start:factory.index("namespace autocc", start)]
        self.assertIn("ai::AoeKeepLandingOn(sPlayerbotAIConfig.avoidAoeKeepLanding, sPlayerbotAIConfig.avoidAoeKeepLandingSet,", gate)
        self.assertIn("group && group->isRaidGroup()", gate)
        self.assertIn("run::BotInLiveRun(bot)", gate)  # a paused run keeps the rule
        self.assertIn("holdWalk && !inRun && !raid && group && map && map->IsNonRaidDungeon()", gate)
        self.assertIn("ObjectAccessor::FindPlayer(group->GetLeaderGUID())", gate)
        self.assertIn("inRun, raid, IsRealPlayer_Helper(leader)", gate)
        # Every bot-side read goes through it.
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        for source in (MOVE, near):
            self.assertNotIn("sPlayerbotAIConfig.avoidAoeKeepLanding", source)

    def test_off_keeps_corpse_cloud_exits_and_walks_during_the_reclaim_hold(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("if (!keptStep.splineId)\n        return false;", ends)
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("KeepLandingOn(bot, fromEffect || fromKeepout)", execute)
        self.assertIn("(keepLanding || corpseCloud) && fromEffect", execute)
        self.assertIn("|| ai->PartyReclaimHeld()", execute)
        self.assertEqual(MOVE.count("keptStep.splineId = "), 1)

    def test_the_reaction_lasts_the_walk_and_ends_with_it(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("SetDuration(bot->movespline->Duration() + sPlayerbotAIConfig.reactDelay);", execute)
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        for needle in ("bot->movespline->GetId() == keptStep.splineId", "!bot->movespline->Finalized()",
                       "!bot->IsBeingTeleported()", "}, ai->QueuedChatCommandCount() > 0);", "AoeKeptJudge(keptStep, walking,",
                       "CollectDamagingTrapHazards(ai, bot,", "CollectDamagingDynObjHazards(ai, bot,"):
            self.assertIn(needle, ends)

    def test_a_keepout_step_uses_the_same_hold_as_clouds_and_traps(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        effect = "bool const fromEffect = AvoidAuraWithDynamicObj(radius, center) || AvoidDamagingTrap(radius, center);"
        self.assertLess(execute.index(effect), execute.index("if (!fromEffect && !AvoidTriggerNpc(radius, center))"))
        self.assertIn("bool const fromKeepout = !keepoutSource.IsEmpty();", execute)
        self.assertIn("bool const keepCreatureWalk = keepLanding && fromKeepout;", execute)
        self.assertIn("splineId != splineBefore && (keepEffectWalk || keepCreatureWalk || ai->PartyReclaimHeld())", execute)
        self.assertIn("keptStep.keepout = keepCreatureWalk;", execute)
        duration = "if (keepEffectWalk || keepCreatureWalk)\n                SetDuration(bot->movespline->Duration()"
        self.assertIn(duration, execute)
        self.assertLess(execute.index("keptStep = AoeKeptStep{};"), execute.index("StrafeToSafety("))
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        start = ends.index("if (keptStep.keepout)")
        for needle in ('"possible triggers"', "PossibleTriggersValue::KeepoutFor(unit)", "CreatureAuraCombatExempt(",
                       "row->pulseRadius"):
            self.assertIn(needle, ends[start:ends.index("AoeKeptJudge(")])

    def test_an_unsafe_walk_of_ours_is_stopped_and_no_other(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("bot->movespline->GetId() == keptStep.splineId", ends)
        self.assertEqual(ends.count("ai::StopPlayerGroundWalk(ai)"), 1)
        self.assertIn("if (verdict == AoeKeptVerdict::Stop)\n        ai::StopPlayerGroundWalk(ai);", ends)
        self.assertNotIn("bot->StopMoving()", ends)
        self.assertNotIn("ai->StopMoving()", ends)
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("keptStep.way = way;", step)
        self.assertIn("keptStep.marginYd = packMarginYd;", step)

    def test_the_guard_is_asked_again_with_its_cached_enemies(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("PackSleepers(sleepers, units);", ends)
        self.assertIn("AoeWalkWakes(", ends)
        self.assertNotIn("GetCreatureListWithEntryInGrid", ends)

    def test_every_ground_effect_circle_carries_the_bots_reach_under_the_key(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        key = "AoeCircleRadius(radius, bot->GetCombatReach(), TortoiseBots::aoe::KeepLandingOn(bot))"
        cloud = near[near.index("void PushDynObjHazard("):near.index("void PushAreaTriggerHazard(")]
        self.assertIn("hazard.radius = " + key + ";", cloud)
        self.assertLess(cloud.index("DynObjIsHostileHazard("), cloud.index(key))  # the dodge cap reads the effect's own
        ring = near[near.index("void PushAreaTriggerHazard("):]
        self.assertIn("AoeCircleRadius(info.radius, bot->GetCombatReach(), TortoiseBots::aoe::KeepLandingOn(bot))", ring)
        spin = body("bool AvoidAoeAction::AvoidTriggerNpc(")
        self.assertIn(key + "};", spin)
        self.assertIn("outRadius = circle.radius;", spin)

    def test_a_targets_place_is_read_without_the_bots_reach(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        self.assertIn("hazard.effectRadius = radius;", near)
        self.assertIn("hazard.effectRadius = hazardRadius;", near)
        reach = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h").read_text()
        start = reach.index("virtual bool isUseful() override", reach.index("class ReachTargetAction :"))
        reach = reach[start:reach.index("\n    };", start)]
        self.assertIn("if (InsideAoeHazard(ring, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))", reach)
        self.assertLess(reach.index("Unit* const target = GetTarget();"), reach.index("if (target && InsideAoeEffect("))
        self.assertRegex(reach, r"if \(target && InsideAoeEffect\(ring, target->GetPositionX\(\), target->GetPositionY\(\),"
                                r"\s*target->GetPositionZ\(\)\)\)\s*return false;")
        tactics = (ROOT / "forever/src/slice/SliceBossTactics.cpp").read_text()
        self.assertIn("InsideAoeEffect(ring,unit->GetPositionX(),unit->GetPositionY(),unit->GetPositionZ()))", tactics)

    def test_without_a_target_every_direction_is_tried(self):
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("if (TortoiseBots::aoe::KeepLandingOn(bot))", step)
        self.assertIn("AoeFallbackHeadings(offsets);", step)


if __name__ == "__main__":
    unittest.main()
