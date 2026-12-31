"""Check the dungeon shore replay's movement and interruption wiring."""

from pathlib import Path
import os
import re
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BOT = ROOT / "ai/playerbot"
AI = (BOT / "PlayerbotAI.cpp").read_text()
FOLLOW = (BOT / "strategy/actions/FollowActions.cpp").read_text()
RANGE = (BOT / "strategy/triggers/RangeTriggers.h").read_text()
DOORS = (BOT / "strategy/actions/ReachTargetActions.cpp").read_text()
TRAVEL = (BOT / "TravelNode.cpp").read_text()
MOVEMENT = (BOT / "strategy/actions/MovementActions.cpp").read_text()


def body(source, signature):
    return source.split(signature, 1)[1].split("\n}", 1)[0]


UPDATE = "void PlayerbotAI::UpdateOwnerShoreTrail()"
INTERRUPTION_FIXTURE = r"""
#include "ai/playerbot/policy/move/OwnerShorePolicy.h"
#include <string_view>
#include <type_traits>

using uint32 = std::uint32_t;
struct ObjectGuid {
    int value = 0;
    bool IsEmpty() const { return value == 0; }
    bool operator!=(ObjectGuid rhs) const { return value != rhs.value; }
};
struct Map {
    bool IsDungeon() const { return true; }
    bool IsRaid() const { return false; }
};
struct Spline {
    bool stopped = false;
    uint32 GetId() const { return 12; }
    bool Finalized() const { return stopped; }
};
struct Unit {
    Map const* map;
    Spline* movespline;
    bool fighting = false, wet = true;
    Map const* FindMap() const { return map; }
    uint32 GetMapId() const { return 1; }
    Unit* ToPlayer() { return this; }
    int GetGroup() const { return 1; }
    ObjectGuid GetGUID() const { return {1}; }
    bool IsAlive() const { return true; }
    bool IsInWorld() const { return true; }
    bool IsBeingTeleported() const { return false; }
    bool GetTransport() const { return false; }
    bool GetVehicle() const { return false; }
    bool IsFlying() const { return false; }
    bool IsInFlight() const { return false; }
    bool IsInCombat() const { return fighting; }
    bool IsInWater() const { return wet; }
    bool IsUnderWater() const { return wet; }
    float GetPositionX() const { return 10; }
    float GetPositionY() const { return 0; }
    float GetPositionZ() const { return wet ? -4.0f : 0.0f; }
};
using Player = Unit;
struct LastMovement { uint32 directFollowerSplineId = 0; };
template<class T> struct Value {
    T value{};
    T& Get() { return value; }
};
struct Context {
    Value<Unit*> target;
    Value<ObjectGuid> order;
    Value<LastMovement> movement;
    template<class T> auto* GetValue(const char*) {
        if constexpr (std::is_same_v<T, Unit*>) return &target;
        else if constexpr (std::is_same_v<T, ObjectGuid>) return &order;
        else return &movement;
    }
};
struct PlayerbotAI {
    Unit* bot;
    Context* aiObjectContext;
    Map const* ownerShoreMap;
    ObjectGuid ownerShorePlayer{1};
    ai::OwnerShoreTrail ownerShore;
    std::optional<uint32> liquidEscapeSpline;
    bool stay = false, stunned = false;
    bool IsRealPlayer(Unit* unit = nullptr) const { return unit != nullptr; }
    bool CanMove() const { return !stunned; }
    bool HasStrategy(std::string_view strategy, int) const { return strategy != "stay" || stay; }
    bool PartyHoldFollow(Unit*) const { return false; }
    void StopMoving() { bot->movespline->stopped = true; }
    void UpdateOwnerShoreTrail();
    bool LiquidEscapeRunning();
    void NoteLiquidEscape();
};
constexpr int BOT_STATE_NON_COMBAT = 0;
struct WorldTimer { static uint32 getMSTime() { return 2000; } };
struct Config { bool followPlayerWaterTrack = true; } sPlayerbotAIConfig;
namespace TortoiseBots::run { int RunRoleOf(Unit*) { return 0; } }
namespace ai {
    bool DungeonRunSwimOn(uint32) { return true; }
    bool OwnerFollowRoleAllowed(int) { return true; }
    bool InWaterForApproach(Unit* unit) { return unit->wet; }
    bool InSwimmableWater(Unit*, bool) { return false; }
    bool StandLeashHoldsMember(PlayerbotAI*, Unit*) { return false; }
    bool SurfacingForBreath(PlayerbotAI*) { return false; }
    bool ExitLatchBlocks(PlayerbotAI*, Unit*) { return false; }
}
"""

INTERRUPTION_CASES = r"""
int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    std::string_view const reason = argv[1];
    Map map;
    Spline spline;
    Unit bot{&map, &spline}, guide{&map, nullptr};
    Context context;
    context.target.value = &guide;
    PlayerbotAI ai{&bot, &context, &map};
    ai.ownerShore.Record({0, 0, -4}, true, 0);
    ai.ownerShore.ready = true;
    ai.ownerShore.swimming = reason != "escape";
    ai.ownerShore.spline = spline.GetId();
    bot.fighting = reason == "combat";
    guide.fighting = reason == "guide combat";
    if (reason == "attack order")
        context.order.value = {1};
    ai.stunned = reason == "stun";
    ai.stay = reason == "stay";
    if (reason == "escape")
    {
        ai.NoteLiquidEscape();
        ai.UpdateOwnerShoreTrail();
        if (spline.Finalized() || ai.ownerShore.ready || ai.ownerShore.spline)
            return 1;
        spline.stopped = true;
        ai.UpdateOwnerShoreTrail();
        return ai.ownerShore.ready ? 0 : 1;
    }
    ai.UpdateOwnerShoreTrail();
    return spline.Finalized() && !ai.ownerShore.ready && !ai.ownerShore.spline ? 0 : 1;
}
"""


class OwnerShoreWiring(unittest.TestCase):
    def test_water_track_has_its_own_disabled_switch(self):
        key = "AiPlayerbot.FollowPlayerWaterTrack"
        config = (BOT / "PlayerbotAIConfig.cpp").read_text()
        self.assertIn(f'followPlayerWaterTrack = config.GetBoolDefault("{key}", false);', config)
        self.assertIn(f"\n{key} = 0\n", (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text())
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        self.assertIn("if (!sPlayerbotAIConfig.followPlayerWaterTrack && !ownerShoreMap)", update)
        self.assertNotIn("followOwnerSteps", update)

    def test_scoped_sampling_and_interruption(self):
        self.assertIn("UpdateOwnerShoreTrail();", body(AI, "void PlayerbotAI::UpdateAI("))
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        for guard in ("followPlayerWaterTrack", "DungeonRunSwimOn", "IsRealPlayer", "GetGroup()", "FindMap()",
                      "IsBeingTeleported()", "IsAlive()"):
            self.assertIn(guard, update)
        self.assertIn("ownerShore = {};", body(AI, "void PlayerbotAI::NoteTeleportAcked("))

    def test_guide_combat_interrupts_replay(self):
        update = body(AI, UPDATE)
        self.assertIn("bool const fighting = bot->IsInCombat() || guide->IsInCombat();", update)

    def test_attack_order_interrupts_replay(self):
        update = body(AI, UPDATE)
        self.assertRegex(update, r'\|\|\s*!aiObjectContext->GetValue<ObjectGuid>\("explicit attack target"\)'
                                 r'->Get\(\)\.IsEmpty\(\);')

    def test_interruptions_stop_the_actual_replay_spline(self):
        compiler = shutil.which(os.environ.get("CXX", "c++"))
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        update = body(AI, UPDATE)
        escape_methods = "".join(signature + body(AI, signature) + "\n}\n" for signature in (
            "void PlayerbotAI::NoteLiquidEscape()", "bool PlayerbotAI::LiquidEscapeRunning()"
        ))
        reasons = ("combat", "guide combat", "attack order", "stun", "stay", "escape")
        variants = [("original", update, ())]
        for name, pattern, replacement, fails in (
            ("live spline missed", r"bool const live = [^;]+;", "bool const live = false;", reasons[:-1]),
            ("guide combat ignored", r" \|\| guide->IsInCombat\(\)", "", ("guide combat",)),
            ("attack order ignored", r' \|\|\s*!aiObjectContext->GetValue<ObjectGuid>\("explicit attack target"\)'
                                     r'->Get\(\)\.IsEmpty\(\)', "", ("attack order",)),
        ):
            broken, edits = re.subn(pattern, replacement, update)
            self.assertEqual(edits, 1)
            variants.append((name, broken, fails))
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "update.cpp"
            executable = Path(folder) / "update.exe"
            for variant, implementation, fails in variants:
                source.write_text(INTERRUPTION_FIXTURE + escape_methods + UPDATE + implementation +
                                  "\n}\n" + INTERRUPTION_CASES)
                subprocess.run([compiler, "-std=c++17", "-I", str(ROOT), str(source), "-o", str(executable)],
                               check=True)
                for reason in reasons:
                    with self.subTest(reason=reason, variant=variant):
                        result = subprocess.run([str(executable), reason])
                        self.assertEqual(result.returncode, int(reason in fails))

    def test_replay_owns_follow_and_formation(self):
        update = body(AI, "void PlayerbotAI::UpdateAI(")
        self.assertRegex(update, r"if \(trackedShoreWalking \|\| OwnerShoreReady\(\)\)\s+ownerSteps.ResetWalk\(\);"
                                 r"\s+else\s+UpdateOwnerSteps\(\);")
        follow = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(follow.index("FollowOwnerShore("), follow.index("FollowOwnerSteps("))
        for method in ("Execute", "isUseful"):
            self.assertIn("OwnerShoreReady()", body(FOLLOW, f"bool FormationStationAction::{method}("))
        self.assertIn("OwnerShoreReady()", RANGE.split("class UpdateFollowTrigger", 1)[1].split("\n    };", 1)[0])

    def test_wet_track_takes_over_running_follow_once_it_has_a_route(self):
        execute = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        usual = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        # A wet bot keeps the walk ashore that already runs, and only then swims behind the player.
        self.assertRegex(usual, r"if \(ai->KeepTrackedShore\(\)\)\s*return true;\s*if \(playerLedDungeon\)\s*UseHoldBeforePacks\(followTarget\);\s*"
            r"return FollowPlayerSwim\(followTarget, \*wetTrail, liveSwim, playerLedDungeon\);")
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertLess(execute.index("SurfacingForBreath("), execute.index("ExecuteFollow("))
        self.assertLess(replay.index("if (live)"), replay.index("OwnerShoreWetGoal("))
        self.assertLess(replay.index("if (points.size() < 2)"), replay.rindex("ai->StopMoving();"))
        urgent = RANGE.split("class OutOfFreeMoveRangeTrigger", 1)[1]
        self.assertIn("shore.ProbeDue(WorldTimer::getMSTime()) || !shore.spline", urgent)

    def test_idle_track_releases_follow_for_wet_and_dry_guides(self):
        update = body(AI, UPDATE)
        self.assertRegex(update, r"ownerShore.ready = ownerShore.Ready\([^;]+;\s*if \(wet && breath\)\s*"
                                 r"ownerShore.ResetStall\(\);\s*else\s*ownerShore.UpdateStall\(now, position\);")
        policy = (BOT / "policy/move/OwnerShorePolicy.h").read_text()
        self.assertIn("ready && !spline && AlongGap(bot) > 8.0f", policy)
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertIn("if (wet || !shore.TrySurface())", replay)
        self.assertNotIn("return wet || shore.resume || shore.stallTick;", replay)
        self.assertRegex(replay, r"if \(init.Launch\(\) <= 0\)\s*return inRange\(\);\s*shore.ResetStall\(\);")
        self.assertEqual(replay.count("shore.ResetStall();"), 1)

    def test_a_short_wet_track_yields_to_ordinary_follow_when_the_depth_move_fails(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        ordinary = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertRegex(replay, r"if \(!endPoint\)\s*return false;")
        self.assertLess(replay.index("FollowWaterDepth("), replay.index("if (!endPoint)"))
        self.assertRegex(ordinary, r"if \(ai->OwnerShoreReady\(\) && FollowOwnerShore\(followTarget\)\)\s*return true;")
        self.assertLess(ordinary.index("FollowOwnerShore("), ordinary.index("moved = Follow("))

    def test_first_stand_does_not_claim_follow_after_the_spline_stops(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertRegex(replay, r"if \(!shore.ProbeDue\(now\)\)\s*return live \|\| inRange\(\);")
        self.assertRegex(replay, r"if \(points.size\(\) < 2\)\s*\{[^}]+return inRange\(\);")

    def test_second_stand_resumes_swimming_after_a_breath(self):
        update = body(AI, UPDATE)
        self.assertRegex(update, r"if \(wet && breath\)\s*\{[^}]+ownerShore.lastProbe.reset\(\);")
        self.assertNotIn("WaitingForSwimmer", FOLLOW + RANGE)
        execute = body(FOLLOW, "bool FollowAction::Execute(Event&)")
        self.assertIn("if (moved && ai->OwnerShoreReady())", execute)

    def test_wet_follow_uses_the_swim_trail_before_shore_replay(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertRegex(replay, r"if \(surface\)\s*\{\s*if \(wet \|\| !shore.TrySurface\(\)\)\s*return false;")
        execute = body(FOLLOW, "bool FollowAction::ExecuteFollow(")
        self.assertLess(execute.index("return FollowPlayerSwim("), execute.index("FollowOwnerShore("))

    def test_liquid_escape_owns_its_spline_until_it_finishes(self):
        update = body(AI, "void PlayerbotAI::UpdateOwnerShoreTrail(")
        self.assertIn("bool const escaping = LiquidEscapeRunning();", update)
        self.assertRegex(update, r"if \(escaping\)\s*\{[^}]*ownerShore.spline.reset\(\);\s*"
                                 r"ownerShore.ready = false;\s*ownerShore.UpdateStall\(now, position\);\s*return;")
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertIn("if (ai->LiquidEscapeRunning())", replay)
        for action in ("StepTowardsParty", "BookWalk", "Execute"):
            self.assertIn("ai->NoteLiquidEscape();", body(MOVEMENT, f"LeaveMagmaAction::{action}("))

    def test_door_checks_follow_the_replay_guide_and_exits_release_follow(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertRegex(replay, r"PathCrossesExit\(bot, points\)\)\s*\{\s*shore.Exhaust\(\);\s*return false;")
        self.assertIn("PlayerDungeonShutDoorOnWay(ai, bot, prefix, followTarget)", replay)
        way = body(DOORS, "bool ai::PlayerDungeonShutDoorOnWay(")
        self.assertIn("PlayerDungeonHasShutDoor(ai, bot, nullptr, followed)", way)
        door_net = body(DOORS, "void PlayerDungeonFollowDoorNet(")
        self.assertIn("GetOwnerShoreTrail().spline", door_net)
        self.assertIn("PlayerDungeonFollowLeader(ai, bot, followed)", door_net)

    def test_replay_pack_check_looks_ahead_from_underwater(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        self.assertIn("ClipBeforePack(ai, bot, false, pack, true)", replay)
        pack = body(TRAVEL, "void TravelPath::ClipBeforePack(")
        self.assertIn('"possible targets no los"', pack)
        self.assertRegex(pack, r"alongRoute \?[^;]*:\s*creature->CanStartAttack\(mover, false\)")
        self.assertIn("creature->IsWithinLOS(point.x, point.y, point.z, LINEOFSIGHT_ALL_CHECKS)", pack)

    def test_launch_uses_recorded_vertices_and_safety_checks(self):
        replay = body(FOLLOW, "bool FollowAction::FollowOwnerShore(")
        for call in ("OwnerShoreJoin", "ReplayPoints", "OwnerShoreOpenPrefix", "PlayerDungeonShutDoorOnWay",
                     "ClipBeforePack", "MovebyPath", "Launch", "playerDungeonDoors.splineId"):
            self.assertIn(call, replay)
        self.assertNotIn("getPathStepFrom", replay)
        self.assertNotIn("TrySwimLeg", replay)


if __name__ == "__main__":
    unittest.main()
