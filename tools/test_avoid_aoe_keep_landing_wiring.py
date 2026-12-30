#!/usr/bin/env python3
"""Wiring pins for AiPlayerbot.AvoidAoeKeepLanding (#1265): the reaction engine lets a step-out walk finish.

The rule is tools/test_avoid_aoe_policy.cpp's (AoeKeptJudge); these pin the glue no policy test compiles.

Run: python3 -m unittest tools/test_avoid_aoe_keep_landing_wiring.py
"""
import os
from pathlib import Path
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
#include "ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h"
#include <cassert>
#include <functional>
#include <list>

using namespace ai;
using uint32 = std::uint32_t;
struct Event {};
struct ObjectGuid { int id = 0; bool IsEmpty() const { return id == 0; } };
struct WorldPosition
{
    float x = 0, y = 0, z = 0;
    WorldPosition(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z) {}
    WorldPosition(unsigned, float x, float y, float z) : WorldPosition(x, y, z) {}
    float getX() const { return x; }
    float getY() const { return y; }
    float getZ() const { return z; }
    float sqDistance(WorldPosition other) const
    {
        float const dx = x - other.x, dy = y - other.y, dz = z - other.z;
        return dx * dx + dy * dy + dz * dz;
    }
};
namespace G3D { using Vector3 = AoePoint; }
namespace Movement { using PointsArray = std::vector<G3D::Vector3>; }
struct HazardPosition { WorldPosition first; float second; bool creatureAura; };
#define AI_VALUE(type, name) this->hazards
struct Waypoint { WorldPosition point; };
namespace ai { enum class StandLeashSource { Hazard }; }
struct LeashSourceScope { LeashSourceScope(class AvoidAoeAction&, StandLeashSource) {} };
struct Spline
{
    uint32 id = 1;
    G3D::Vector3 destination{4, 0, 0};
    uint32 GetId() const { return id; }
    bool Initialized() const { return true; }
    bool finalized = false;
    uint32 duration = 300;
    bool Finalized() const { return finalized; }
    G3D::Vector3 FinalDestination() const { return destination; }
    uint32 Duration() const { return duration; }
};
struct Bot
{
    Spline* movespline;
    float x = 0;
    bool playerLedDungeon = false;
    bool botLedRun = false;
    float y = 0, z = 0;
    float GetPositionX() const { return x; }
    float GetPositionY() const { return y; }
    float GetPositionZ() const { return z; }
    unsigned GetMapId() const { return 349; }
};
namespace TortoiseBots::aoe
{
    bool PlayerLedDungeon(Bot* bot) { return bot->playerLedDungeon && !bot->botLedRun; }
    bool KeepLandingOn(Bot* bot, bool playerLedDungeon = false)
    {
        return AoeKeepLandingOn(false, false, bot->botLedRun, false, playerLedDungeon);
    }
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
    bool creatureEscape = false;
    int* keepoutRow = nullptr;
    uint32 keepoutNoLandingUntilMs = 0;
    bool hazardIsMine = false, ledgeStepExempt = false, stepFromCloud = true, corpseCloud = false;
    struct { char const* kind = nullptr; } traceHazard;
    AoeStayClock ledgeStay;
    uint32 launchId = 0;
    uint32 duration = 0;
    uint32 reachDuration = 300;
    bool cloud = true, mine = false, spin = false, creature = false;
    std::vector<AoeHazardCircle> damagingHazards, creaturePulses;
    std::list<HazardPosition> hazards;
    std::vector<Waypoint> route;
    WorldPosition chosen{10};
    std::function<bool(Movement::PointsArray const&)> launchGuard;
    bool straightPath = false;
    std::vector<WorldPosition> attempts;
    bool dispatchLaunched = true;
    int launches = 0;
    bool OwnsHazardWalk() const;
    bool Execute(Event&);
    bool AvoidAuraWithDynamicObj(float&, WorldPosition&) { return cloud; }
    bool AvoidDamagingTrap(float&, WorldPosition&) { return false; }
    bool AvoidTriggerNpc(float&, WorldPosition&)
    {
        keepoutSource = {creature ? 1 : 0};
        hazardIsMine = mine;
        return mine || spin || creature;
    }
    void RecallPetFromHazard(float, WorldPosition const&) {}
    void SetDuration(uint32 value) { duration = value; }
    void LogMineStep(AoeStepOutcome, bool) {}
    void LogLedgeStay() {}
    uint32 CreatureAuraNoLandingUntilMs(int, uint32) { return 0; }
    bool IsReaction() const { return true; }
    bool MoveTo(WorldPosition const& out, bool, bool, bool, bool)
    {
        if (launchId)
        {
            if (straightPath)
            {
                attempts.push_back(out);
                route = {{out}};
            }
            if (!route.empty())
            {
                auto fullPath = route;
                auto endP = fullPath.end();
                for (auto p = fullPath.begin(); p != fullPath.end(); ++p)
                {
                    // Hazard clip from TravelPath::ClipPath
                }
                if (endP != fullPath.end())
                    fullPath.erase(std::next(endP), fullPath.end());
                auto const end = fullPath.back().point;
                keptStep.way = {{bot->x, bot->y, bot->z}};
                for (auto const& waypoint : fullPath)
                    keptStep.way.push_back({waypoint.point.x, waypoint.point.y, waypoint.point.z});
                if (launchGuard && !launchGuard(keptStep.way))
                    return false;
                bot->movespline->destination = {end.x, end.y, end.z};
            }
            else
                keptStep.way = {{0, 0, 0}, bot->movespline->destination};
            bot->movespline->id = launchId;
            ++launches;
            SetDuration(reachDuration);
        }
        return true;
    }
    bool StrafeToSafety(WorldPosition const&, float, bool, bool, AoeStepOutcome*)
    {
        AoeHazardCircle const hazardCircle = hazards.empty() ? AoeHazardCircle{0, 0, 0, 8} :
            AoeHazardCircle{hazards.front().first.x, hazards.front().first.y, hazards.front().first.z, 8};
        // Dispatch helper from StrafeToSafety
        return creature ? moveToLanding(chosen) : MoveTo({}, false, IsReaction(), false, true);
    }
    void SetSludges(std::list<HazardPosition> const& sludges)
    {
        hazards = sludges;
        auto const* row = FindCreatureAuraKeepout(349, 12222);
        creaturePulses.clear();
        for (auto const& hazard : hazards)
            creaturePulses.push_back(CreaturePulseCircle(hazard.first.x, hazard.first.y, hazard.first.z,
                row->pulseRadius, 1.5f));
        damagingHazards = creaturePulses;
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
    for (bool playerLed : {false, true})
    {
        Spline spline;
        Bot bot{&spline, 0, playerLed, !playerLed};
        Brain brain{false};
        Event event;
        AvoidAoeAction action{&brain, &bot};

        action.launchId = 2;
        assert(action.Execute(event) && action.OwnsHazardWalk());
        assert(action.duration == spline.Duration() + sPlayerbotAIConfig.reactDelay);

        action.cloud = false;
        spline.destination = {20, 0, 0};
        action.reachDuration = 1460; // WaitForReach for the long mine escape
        for (bool mine : {true, false})
        {
            action.mine = mine;
            action.spin = !mine;
            action.launchId = spline.id + 1;
            assert(action.Execute(event) && !action.OwnsHazardWalk());
            assert(action.duration == (playerLed ? action.reachDuration : sPlayerbotAIConfig.reactDelay));
            if (playerLed && mine)
            {
                constexpr float speed = 7.0f;
                float const ring = ProximityMineRingYd(kProximityMines[0], 1.5f, 1.5f);
                unsigned const armingMs = ProximityMineLeadTimeMs(ring, speed);
                float distance = ring - 9.0f;
                for (unsigned elapsed = 100; elapsed <= armingMs && distance < ring; elapsed += 100)
                {
                    distance += speed * 0.1f;
                    if (distance < ring)
                        assert(action.duration > elapsed + 100); // the movement cannot be stopped by a new pick
                }
                assert(distance >= ring);
            }
        }
    }
}
"""

CREATURE_REPLAY = r"""
int main()
{
    for (bool playerLed : {false, true})
    {
        Spline spline;
        Bot bot{&spline, 2, playerLed, !playerLed};
        Brain brain{false};
        Event event;
        AvoidAoeAction action{&brain, &bot};
        action.cloud = false;
        action.creature = true;
        action.launchId = 2;
        spline.destination = {6, 0, 0};
        assert(action.Execute(event) && !action.OwnsHazardWalk());

        action.launchId = 3;
        spline.destination = {8.9f, 0, 0};
        assert(action.Execute(event) && !action.OwnsHazardWalk());

        action.launchId = 4;
        spline.destination = {9, 0, 0};
        action.damagingHazards = {{8, 0, 0, 1.1f}};
        assert(action.Execute(event) && !action.OwnsHazardWalk());

        action.launchId = 5;
        spline.destination = {10, 0, 0};
        assert(action.Execute(event) && action.OwnsHazardWalk() == playerLed);
        if (!playerLed)
            continue;
        auto noPack = [](std::vector<AoePoint> const&, float) { return false; };
        auto pulse = CreaturePulseCircle(0, 0, 0, 5, 1.5f);
        assert(AoeKeptJudge(action.keptStep, true, {6, 0, 0}, 200, {}, noPack, false, {pulse}) == AoeKeptVerdict::Keep);
        assert(AoeKeptJudge(action.keptStep, false, {10, 0, 0}, 300, {}, noPack, false, {pulse}) == AoeKeptVerdict::Over);
    }
}
"""

OVERLAP_REPLAY = r"""
int main()
{
    WorldPosition const start{774.4f, -173.0f, -56.3f}, end{766.1f, -177.0f, -57.8f};
    float const t = 4.0f / std::sqrt(start.sqDistance(end));
    WorldPosition const middle{start.x + (end.x - start.x) * t, start.y + (end.y - start.y) * t,
        start.z + (end.z - start.z) * t};
    auto const* row = FindCreatureAuraKeepout(349, 12222);
    float const radius = CreatureAuraHazardRadius(*row);
    std::list<HazardPosition> const sludges{
        {{773.1f, -168.4f, -55.8f}, radius, true}, {{777.1f, -167.0f, -55.5f}, radius, true},
        {{777.0f, -167.0f, -55.5f}, radius, true}, {{775.6f, -167.4f, -55.6f}, radius, true}};
    assert(std::count_if(sludges.begin(), sludges.end(), [&](auto const& hazard) {
        return middle.sqDistance(hazard.first) < radius * radius;
    }) == 2);

    auto noPack = [](std::vector<AoePoint> const&, float) { return false; };
    for (bool playerLed : {false, true})
    {
        WorldTimer::now = 47474;
        Spline spline;
        spline.duration = 48783 - WorldTimer::now;
        Bot bot{&spline, start.x, playerLed, !playerLed, start.y, start.z};
        Brain brain{false};
        Event event;
        AvoidAoeAction action{&brain, &bot};
        action.cloud = false;
        action.creature = true;
        action.launchId = 2;
        action.chosen = end;
        action.SetSludges(sludges);
        action.route = {{middle}, {end}};
        assert(action.Execute(event) && action.OwnsHazardWalk() == playerLed);
        if (!playerLed)
        {
            assert(action.duration == sPlayerbotAIConfig.reactDelay && spline.destination.x == middle.x);
            continue;
        }
        assert(action.duration == spline.Duration() + sPlayerbotAIConfig.reactDelay);
        assert(action.keptStep.way.size() == 3 && action.keptStep.way[1].x == middle.x);
        for (unsigned now : {47573, 47674, 47774, 47873, 47974, 48071, 48172, 48274, 48375, 48478, 48577, 48677})
        {
            float const walked = float(now - 47474) / float(48783 - 47474);
            AoePoint const at{start.x + (end.x - start.x) * walked, start.y + (end.y - start.y) * walked,
                start.z + (end.z - start.z) * walked};
            assert(AoeKeptJudge(action.keptStep, action.OwnsHazardWalk(), at, now, {}, noPack, false,
                action.damagingHazards) == AoeKeptVerdict::Keep);
        }
        bot.x = end.x;
        bot.y = end.y;
        bot.z = end.z;
        spline.finalized = true;
        assert(AoeKeptJudge(action.keptStep, action.OwnsHazardWalk(), {bot.x, bot.y, bot.z}, 48783,
            {}, noPack, false, action.damagingHazards) == AoeKeptVerdict::Over);
        assert(action.launches == 1 && action.keptStep.landing.x == end.x);

        bot.x = start.x;
        bot.y = start.y;
        bot.z = start.z;
        spline.finalized = false;
        action.launchId = 3;
        action.route = {{middle}, {end}, {middle}, {end}};
        assert(!action.Execute(event)); // re-entry after leaving the overlap
        action.route = {{middle}, {end}};
        WorldPosition const between{(middle.x + end.x) * 0.5f, (middle.y + end.y) * 0.5f, (middle.z + end.z) * 0.5f};
        action.hazards.push_back({between, 1, true});
        assert(!action.Execute(event)); // a new ring crossed between two waypoints
        action.hazards.pop_back();
        action.hazards.push_back({start, 4.5f, false});
        assert(!action.Execute(event)); // a waypoint inside a non-aura hazard is blocked
        assert(action.launches == 1);

        bot.x = bot.y = bot.z = 0;
        action.SetSludges({{{-3, 0, 0}, 9, true}});
        action.chosen = {12, 0, 0};
        action.route = {{{4, 0, 0}}, {{0, 0, 0}}, {{12, 0, 0}}};
        assert(!action.Execute(event)); // re-enters the pulse while still inside the movement ring
        assert(action.launches == 1);
    }
}
"""

RING_FIXTURE = r"""
        if (chosen.sqDistance({}) == 0 || !moveToLanding(chosen))
        {
            bool const hazardIsMine = false, packGuard = false;
            bool ledgeStepRefused = false, ledgeLeftOut = false;
            auto doorVetoed = [](float, float, float) { return false; };
            auto refusedOverLedge = [&](float, float, float) { return ledgeStepRefused; };
            std::vector<std::vector<WorldPosition>> const landingRoutes;
            auto MoveTo2 = [](auto const&...) { return false; };
            auto guardedMove = [](auto const&...) { return false; };
            // Fallback dispatch from StrafeToSafety
            auto collect = [](float step, std::vector<AoeLanding>& landings)
            {
                float headings[kAoeFallbackHeadings];
                AoeFallbackHeadings(headings);
                for (float heading : headings)
                    landings.push_back({step * std::cos(heading), step * std::sin(heading), 0});
            };
            float const steps[3] = {AoeEscapeStep(8, 8), kAoeFallbackStepYd, kAoeFallbackWideStepYd};
            return AoeRingSearch(damagingHazards, hazardCircle, steps, ledgeLeftOut, collect, dispatch);
        }
        return true;
"""

PULSE_ROUTE_REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline, 0, true, false};
    Brain brain{false};
    Event event;
    AvoidAoeAction action{&brain, &bot};
    action.cloud = false;
    action.creature = action.straightPath = true;
    action.launchId = 2;
    action.chosen = {12, 0, 0};
    action.SetSludges({{{-3, 0, 0}, 9, true}, {{5, 5, 0}, 9, true}});
    assert(action.creaturePulses.back().radius == 6.5f);
    assert(action.Execute(event) && action.OwnsHazardWalk());
    assert(action.attempts.size() == 2 && action.attempts.front().x == 12);
    assert(action.launches == 1 && spline.destination.y < -7.9f);
}
"""

RING_RETRY_REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline, 0, true, false};
    Brain brain{false};
    Event event;
    AvoidAoeAction action{&brain, &bot};
    action.cloud = false;
    action.creature = action.straightPath = true;
    action.launchId = 2;
    action.chosen = {};
    action.SetSludges({{{-3, 0, 0}, 9, true}, {{-2, 0, 0}, 9, true}, {{10, 0, 0}, 9, true}});
    assert(action.Execute(event) && action.OwnsHazardWalk());
    assert(action.attempts.size() == 2 && std::abs(action.attempts.front().x - std::sqrt(32.0f)) < 0.01f);
    float headings[kAoeFallbackHeadings];
    AoeFallbackHeadings(headings);
    assert(action.launches == 1 && std::abs(std::atan2(spline.destination.y, spline.destination.x) - headings[3]) < 0.001f);
}
"""

FOUR_SLUDGE_RING_REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline, 0, true, false};
    Brain brain{false};
    Event event;
    AvoidAoeAction action{&brain, &bot};
    action.cloud = false;
    action.creature = action.straightPath = true;
    action.launchId = 2;
    action.chosen = {};
    action.SetSludges({{{-3, 0, 0}, 9, true}, {{-1, -5, 0}, 9, true}, {{0, 8, 0}, 9, true}, {{7, -2, 0}, 9, true}});
    assert(action.Execute(event) && action.OwnsHazardWalk());
    assert(action.attempts.size() == 4 && action.launches == 1);
    float headings[kAoeFallbackHeadings];
    AoeFallbackHeadings(headings);
    assert(std::abs(std::hypot(spline.destination.x, spline.destination.y) - 12.0f) < 0.01f);
    assert(std::abs(std::atan2(spline.destination.y, spline.destination.x) - headings[7]) < 0.001f);
}
"""

BLOCKED_RING_REPLAY = r"""
int main()
{
    Spline spline;
    Bot bot{&spline, 0, true, false};
    Brain brain{false};
    Event event;
    AvoidAoeAction action{&brain, &bot};
    action.cloud = false;
    action.creature = action.straightPath = true;
    action.launchId = 2;
    action.chosen = {};
    action.SetSludges({{{-3, 0, 0}, 9, true}, {{10, 0, 0}, 9, true}, {{0, 10, 0}, 9, true},
        {{-10, 0, 0}, 9, true}, {{0, -10, 0}, 9, true}});
    assert(action.Execute(event) && action.OwnsHazardWalk());
    constexpr int vetoes = 2 + 4 + kAoeFallbackHeadings; // Eligible at 8, 12 and 20 yards.
    assert(action.attempts.size() == vetoes + 1 && action.launches == 1);
    assert(std::abs(spline.destination.x - std::sqrt(32.0f)) < 0.01f);
    assert(std::abs(spline.destination.y - std::sqrt(32.0f)) < 0.01f);
    assert(action.attempts.front().sqDistance(action.attempts.back()) < 0.01f);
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


def replay_execute(replay, ring=False):
    owns = body("bool AvoidAoeAction::OwnsHazardWalk() const") + "\n}\n"
    execute = body("bool AvoidAoeAction::Execute(Event& event)") + "\n}\n"
    strafe = body("bool AvoidAoeAction::StrafeToSafety(")
    start = strafe.index("\n", strafe.index("damagingHazards.insert(damagingHazards.end(), creaturePulses.begin()"))
    dispatch = strafe[start:strafe.index("\n    };", start) + len("\n    };")]
    travel = (ROOT / "ai/playerbot/TravelNode.cpp").read_text()
    clip = travel[travel.index("void TravelPath::ClipPath("):]
    clip_start = clip.index("        if (endP != fullPath.end() || (!creatureEscape")
    clip = clip[clip_start:clip.index("        if (p->type == PathNodeType::NODE_TRANSPORT)", clip_start)]
    fixture = FIXTURE.replace("// Dispatch helper from StrafeToSafety", dispatch)
    fixture = fixture.replace("// Hazard clip from TravelPath::ClipPath", clip)
    if ring:
        start = strafe.index("auto dispatch = ", strafe.index('char const* ringBranch = "ring";'))
        end = strafe.index("lastMove.fleeFailures.BeginAttempt(", start)
        dispatch = strafe[start:end] + "return ai::AoeDispatch::Moved;\n        };"
        ring_fixture = RING_FIXTURE.replace("// Fallback dispatch from StrafeToSafety", dispatch)
        fixture = fixture.replace("return creature ? moveToLanding(chosen) : MoveTo({}, false, IsReaction(), false, true);",
                                  ring_fixture)
    run_replay(fixture + owns + execute + replay)


class AvoidAoeKeepLandingWiringTest(unittest.TestCase):
    def test_player_dungeon_extensions_share_the_party_gate(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("bool const playerLedDungeon = TortoiseBots::aoe::PlayerLedDungeon(bot);", execute)
        self.assertIn("keepCreatureWalk = playerLedDungeon && keepLanding && fromKeepout", execute)
        strafe = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("playerLedDungeon && (keepoutRow || heldWalk)", strafe)
        self.assertIn("if (creatureEscape && creatureLaunchVetoed)", strafe)
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("playerLedDungeon && sPlayerbotAIConfig.avoidCreatureAuras", ends)
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        self.assertIn("if (playerLedDungeon)\n        hazard.flatDzYd = radius;", near)

    def test_reclaim_hold_keeps_only_the_hazard_walk(self):
        replay_execute(REPLAY)

    def test_mine_and_spin_reactions_keep_the_base_duration_for_each_party(self):
        replay_execute(DURATION_REPLAY)

    def test_successful_steps_reset_the_duration_under_the_base_gate_after_dispatch(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        reset = execute.index("SetDuration(sPlayerbotAIConfig.reactDelay);")
        self.assertLess(execute.index("bool const moved = StrafeToSafety("), reset)
        self.assertRegex(execute, r"if \(moved\)\s*\{\s*if \(TortoiseBots::aoe::KeepLandingOn\(bot\)\)\s*"
                         r"SetDuration\(sPlayerbotAIConfig.reactDelay\);")
        self.assertLess(reset, execute.index("SetDuration(bot->movespline->Duration()"))

    def test_only_the_chosen_creature_landing_is_held(self):
        replay_execute(CREATURE_REPLAY)

    def test_overlapping_sludge_escape_is_one_walk_for_each_party(self):
        replay_execute(OVERLAP_REPLAY)

    def test_creature_escape_tries_another_route_when_the_first_crosses_a_pulse(self):
        replay_execute(PULSE_ROUTE_REPLAY, ring=True)

    def test_creature_ring_veto_tries_the_next_fallback_heading(self):
        replay_execute(RING_RETRY_REPLAY, ring=True)

    def test_three_creature_vetoes_leave_room_for_the_fourth_heading(self):
        replay_execute(FOUR_SLUDGE_RING_REPLAY, ring=True)

    def test_a_fully_vetoed_ring_uses_the_first_heading_the_base_picked(self):
        replay_execute(BLOCKED_RING_REPLAY, ring=True)

    def test_creature_launch_checks_pulses_and_retries_a_veto(self):
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        launch = step[step.index("auto moveToLanding = "):step.index("bool const moved = MoveTo(out,")]
        retry = step[step.index('char const* ringBranch = "ring";'):step.index("auto searchRing =")]
        with self.subTest("pulse crossing"):
            self.assertIn("std::any_of(creaturePulses.begin(), creaturePulses.end(),", launch)
        with self.subTest("veto retry"):
            self.assertIn("if (creatureEscape && creatureLaunchVetoed)\n"
                          "                    return ai::AoeDispatch::Postponed;", retry)

    def test_creature_escape_checks_the_route_after_waypoint_processing(self):
        step = body("bool AvoidAoeAction::StrafeToSafety(")
        dispatch = step[step.index("auto moveToLanding = "):step.index("std::vector<AoeSleeper> sleepers;")]
        self.assertIn("launchGuard =", dispatch)
        self.assertLess(dispatch.index("launchGuard ="), dispatch.index("bool const moved = MoveTo("))
        self.assertIn("WalkEntersAoeHazard(", dispatch)
        self.assertIn("launchGuard = nullptr;", dispatch)
        move_dispatch = body("bool MovementAction::DispatchMovement(")
        self.assertLess(move_dispatch.index("GeneratePathAvoidingHazards(path)"),
                        move_dispatch.index("if (launchGuard && !launchGuard(pointPath))"))
        self.assertIn("if (launchGuard && !(*launchGuard)(points))", body("bool MovementAction::LaunchLandWalk("))
        rewrite = body("bool MovementAction::GeneratePathAvoidingHazards(")
        self.assertIn("if (creatureEscape || hazards.empty())\n        return false;", rewrite)
        trigger = (ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp").read_text()
        self.assertIn("CreatureAuraHazardRadius(*row), true);", trigger)

    def test_cloud_height_uses_the_effect_radius_for_contact_and_landings(self):
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        setup = near[near.index("void PushDynObjHazard("):near.index("void PushAreaTriggerHazard(")]
        self.assertIn("hazard.flatDzYd = radius;", setup)
        self.assertLess(setup.index("hazard.flatDzYd = radius;"), setup.index("hazard.radius = AoeCircleRadius("))
        cloud = body("bool AvoidAoeAction::AvoidAuraWithDynamicObj(")
        choose = body("bool AvoidAoeAction::StrafeToSafety(")
        self.assertIn("hazardFlatDzYd = circle.flatDzYd;", cloud)
        self.assertIn("hazardCircle.flatDzYd = hazardFlatDzYd;", choose)

    def test_creature_pulse_rejects_sloped_landings(self):
        choose = body("bool AvoidAoeAction::StrafeToSafety(")
        walking = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        for source in (choose, walking):
            self.assertIn("creaturePulses.push_back(CreaturePulseCircle(", source)
            self.assertIn("row->pulseRadius, bot->GetCombatReach()));", source)
        self.assertIn("damagingHazards.end(), creaturePulses.begin(), creaturePulses.end()", choose)
        self.assertIn("AoeRingSearch(damagingHazards, hazardCircle,", choose)
        self.assertIn("LandingInsideHazard(creaturePulses, away.getX(), away.getY(), awayZ)", choose)

    def test_sludge_exception_uses_the_ground_and_applied_cloud_checks(self):
        values = ROOT / "ai/playerbot/strategy/values"
        near = (values / "NearestGameObjects.cpp").read_text()
        applied = (values / "AoeValues.cpp").read_text().split("bool HasAreaDebuffValue::Calculate()", 1)[1]
        gate = (ROOT / "forever/src/host/TbHostAoeKeepLanding.cpp").read_text()
        for condition in ("PlayerLedDungeon(bot)", "PlayerbotAI::IsTank(bot)", "bot->IsInCombat()"):
            self.assertIn(condition, gate)
        self.assertIn("bot->getAttackers()", gate)
        self.assertRegex(gate, r"enemy->IsAlive\(\) && enemy->GetVictim\(\) == bot")
        cloud = near[near.index("void PushDynObjHazard("):near.index("void PushAreaTriggerHazard(")]
        self.assertIn("MaraudonTankPoisonExempt(bot, dyn->GetSpellId())", cloud)
        self.assertIn('bool const forDodge = qualifier == "self target for area dodge";', applied)
        self.assertIn("forDodge && TortoiseBots::aoe::MaraudonTankPoisonExempt(bot, go->GetSpellId())", applied)
        self.assertIn("if (checkTarget->HasAura(go->GetSpellId(), go->GetCasterGUID()))", applied)
        self.assertIn("CreatureAuraCombatExempt(*row, PlayerbotAI::IsTank(bot), bot->IsInCombat())",
                      body("bool AvoidAoeAction::AvoidTriggerNpc("))
        self.assertIn("MaraudonTankPoisonExempt(bot, row->auraSpellId,",
                      body("bool AvoidAoeAction::AvoidTriggerNpc("))
        hazards = (values / "HazardsValue.cpp").read_text()
        kept = hazards.split("bool Hazard::GetPosition(", 1)[1].split("bool Hazard::IsExpired(", 1)[0]
        self.assertIn("guid.GetEntry() == 12222 && TortoiseBots::aoe::MaraudonTankPoisonExempt(ai->GetBot(), 22638)", kept)

    def test_sludge_tank_is_skipped_as_a_flee_destination(self):
        triggers = (ROOT / "ai/playerbot/strategy/triggers/GenericTriggers.cpp").read_text()
        for signature in ("HasAreaDebuffTrigger::IsActive()", "AoeThreatNearbyTrigger::IsActive()"):
            start = triggers.index(signature)
            own_dodge = triggers[start:triggers.index("\n}\n", start)]
            self.assertIn('AI_VALUE2(bool, "has area debuff", "self target for area dodge")', own_dodge)
        flee = body("bool MovementAction::Flee(Unit *target, bool ordered)")
        self.assertRegex(flee, r'GetValue<bool>\("has area debuff", "self target"\)->Get\(\)\)\s+continue;')

    def test_sludge_pack_geometry_uses_the_tanks_current_attackers(self):
        source = (ROOT / "forever/src/host/TbHostAoeKeepLanding.cpp").read_text()
        start = source.index("bool TortoiseBots::aoe::MaraudonTankPoisonExempt(")
        gate = source[start:source.index("\n}\n", start) + 3]
        values = (ROOT / "ai/playerbot/strategy/values/AoeValues.cpp").read_text()
        applied = values.split("bool HasAreaDebuffValue::Calculate()", 1)[1]
        qualifier = next(line for line in applied.splitlines() if "bool const forDodge" in line)
        guard = applied[applied.index("            if (!go"):applied.index("\n\n            // A seek_aura")]
        replay = r"""
#include "forever/src/host/TbAoeKeepLanding.h"
#include "ai/playerbot/policy/loot/CreatureAuraKeepoutPolicy.h"
#include <cassert>
#include <string_view>

class Player;
struct Unit
{
    bool alive = true;
    Player* victim = nullptr;
    bool IsAlive() const { return alive; }
    Player* GetVictim() const { return victim; }
};

class Player
{
public:
    unsigned map = 349;
    bool combat = true;
    bool tank = true;
    bool playerLed = true;
    std::vector<Unit*> attackers;
    unsigned GetMapId() const { return map; }
    bool IsInCombat() const { return combat; }
    auto const& getAttackers() const { return attackers; }
};

struct PlayerbotAI
{
    static bool IsTank(Player* bot) { return bot->tank; }
};

bool TortoiseBots::aoe::PlayerLedDungeon(Player* bot) { return bot->playerLed; }
""" + gate + r"""
int main()
{
    using namespace ai;
    using TortoiseBots::aoe::MaraudonTankPoisonExempt;
    auto const* sludge = FindCreatureAuraKeepout(349, 12222);
    assert(sludge && sludge->auraSpellId == 22638);
    Player bot;
    Player healer;
    Unit sludgeAttacker;
    struct Attempt { float edgeYd, closeYd; AoeHazardCircle cloud; };
    // Each first dodge and first frame with an enemy attacking the tank, relative to the tank.
    for (auto const& [edgeYd, closeYd, cloud] : {Attempt{7.28f, 3.19f, {-4.6f, -4.9f, -0.1f, 7.0f, 21070}},
                                               Attempt{7.12f, 1.97f, {-1.7f, -4.9f, 0.0f, 7.0f, 21070}}})
    {
        auto dodgesPulse = [&](float distance)
        {
            bool const baseExempt = CreatureAuraCombatExempt(*sludge, bot.tank, bot.combat);
            return InsideCreatureAuraKeepout(*sludge, distance) &&
                !MaraudonTankPoisonExempt(&bot, sludge->auraSpellId, baseExempt);
        };
        auto dodgesCloud = [&]
        {
            return InsideAoeHazard(cloud, 0, 0, 0) && !MaraudonTankPoisonExempt(&bot, cloud.spellId);
        };
        bot.combat = false;
        assert(dodgesPulse(edgeYd));
        bot.combat = true;
        assert(!dodgesPulse(edgeYd) && !dodgesCloud());
        sludgeAttacker.victim = &bot;
        bot.attackers = {&sludgeAttacker};
        assert(dodgesPulse(closeYd) && dodgesCloud());
        sludgeAttacker.victim = &healer;
        assert(!dodgesPulse(closeYd) && !dodgesCloud());
        sludgeAttacker.victim = &bot;
        sludgeAttacker.alive = false;
        assert(!dodgesPulse(closeYd) && !dodgesCloud());
        sludgeAttacker.alive = true;
        bot.attackers.clear();
    }
    auto reportsCloud = [](Player* bot, std::string_view qualifier)
    {
        // Dodge qualifier
        struct { unsigned GetSpellId() const { return 21070; } } sludge;
        for (auto* go : {&sludge})
        {
            // Applied cloud guard
            return true;
        }
        return false;
    };
    assert(!reportsCloud(&bot, "self target for area dodge"));
    assert(reportsCloud(&bot, "self target"));
    sludgeAttacker.victim = &bot;
    bot.attackers = {&sludgeAttacker};
    assert(reportsCloud(&bot, "self target for area dodge"));
    assert(reportsCloud(&bot, "self target"));
    bot.attackers.clear();

    assert(MaraudonTankPoisonExempt(&bot, 22638));
    assert(!MaraudonTankPoisonExempt(&bot, 19628));
    for (unsigned spell : {22638u, 21070u})
    {
        bot.combat = false;
        assert(!MaraudonTankPoisonExempt(&bot, spell));
        bot.combat = true;
        bot.tank = false; // Melee damage or healer.
        assert(!MaraudonTankPoisonExempt(&bot, spell));
        bot.tank = true;
        bot.playerLed = false; // Bot-led group or raid group in this dungeon.
        assert(!MaraudonTankPoisonExempt(&bot, spell));
        assert(MaraudonTankPoisonExempt(&bot, spell, true));
        bot.map = 533;
        assert(!MaraudonTankPoisonExempt(&bot, spell));
        bot.playerLed = true;
        assert(!MaraudonTankPoisonExempt(&bot, spell));
        bot.map = 349;
    }
}
"""
        replay = replay.replace("        // Dodge qualifier", "    " + qualifier)
        run_replay(replay.replace("            // Applied cloud guard", guard))

    def test_cloud_and_trap_landings_are_checked_against_creature_pulses(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("StrafeToSafety(center, radius,\n"
                      "        keepEffectWalk || keepCreatureWalk || ai->PartyReclaimHeld(), playerLedDungeon,", execute)
        choose = body("bool AvoidAoeAction::StrafeToSafety(")
        walking = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("(keepoutRow || heldWalk)", choose)
        self.assertNotIn("if (keptStep.keepout)", walking)
        self.assertIn("}, ai->QueuedChatCommandCount() > 0, creaturePulses);", walking)
        self.assertIn("guid == explicitTarget", choose)
        self.assertIn("guid != explicitTarget", walking)
        for source in (choose, walking):
            self.assertIn("CreatureAuraCombatExempt(*row, tank, inCombat)", source)

    def test_no_config_line_keeps_escape_walks_in_player_led_dungeons_too(self):
        config = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
        self.assertIn('avoidAoeKeepLanding = config.GetBoolDefault("AiPlayerbot.AvoidAoeKeepLanding", false);', config)
        self.assertIn('avoidAoeKeepLandingSet = !config.GetStringDefault("AiPlayerbot.AvoidAoeKeepLanding", "").empty();', config)
        conf = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
        # No line in the template: a copied one must not switch raids and parties.
        self.assertNotRegex(conf, r"(?m)^AiPlayerbot\.AvoidAoeKeepLanding =")
        self.assertIn("# AiPlayerbot.AvoidAoeKeepLanding =", conf)
        factory = (ROOT / "forever/src/slice/SliceAiFactory.cpp").read_text()
        start = factory.index("bool PlayerLedDungeon(Player* bot)")
        gate = factory[start:factory.index("namespace autocc", start)]
        self.assertIn("ai::AoeKeepLandingOn(sPlayerbotAIConfig.avoidAoeKeepLanding, sPlayerbotAIConfig.avoidAoeKeepLandingSet,", gate)
        self.assertIn("group && group->isRaidGroup()", gate)
        self.assertIn("run::BotInLiveRun(bot)", gate)  # a paused run keeps the rule
        for scope in ("!map->IsNonRaidDungeon()", "group->isRaidGroup()", "group->GetMembersCount() > 5",
                      "BotLedRunLeadOfParty(bot).IsEmpty()"):
            self.assertIn(scope, gate)
        self.assertIn("ObjectAccessor::FindPlayer(group->GetLeaderGUID())", gate)
        self.assertIn("return IsRealPlayer_Helper(leader);", gate)
        self.assertIn("BotInLiveRun(bot), raid, playerLedDungeon", gate)
        # Every bot-side read goes through it.
        near = (ROOT / "ai/playerbot/strategy/values/NearestGameObjects.cpp").read_text()
        for source in (MOVE, near):
            self.assertNotIn("sPlayerbotAIConfig.avoidAoeKeepLanding", source)

    def test_off_keeps_corpse_cloud_exits_and_walks_during_the_reclaim_hold(self):
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        self.assertIn("if (!keptStep.splineId)\n        return false;", ends)
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("KeepLandingOn(bot, playerLedDungeon && (fromEffect || fromKeepout))", execute)
        self.assertIn("(keepLanding || corpseCloud) && fromEffect", execute)
        self.assertIn("|| ai->PartyReclaimHeld()", execute)
        self.assertEqual(MOVE.count("keptStep.splineId = "), 1)

    def test_the_reaction_lasts_the_walk_and_ends_with_it(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        self.assertIn("SetDuration(bot->movespline->Duration() + sPlayerbotAIConfig.reactDelay);", execute)
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        for needle in ("bot->movespline->GetId() == keptStep.splineId", "!bot->movespline->Finalized()",
                       "!bot->IsBeingTeleported()", "}, ai->QueuedChatCommandCount() > 0,",
                       "AoeKeptJudge(keptStep, walking,",
                       "CollectDamagingTrapHazards(ai, bot,", "CollectDamagingDynObjHazards(ai, bot,"):
            self.assertIn(needle, ends)

    def test_a_keepout_step_uses_the_same_hold_as_clouds_and_traps(self):
        execute = body("bool AvoidAoeAction::Execute(Event& event)")
        effect = "bool const fromEffect = AvoidAuraWithDynamicObj(radius, center) || AvoidDamagingTrap(radius, center);"
        self.assertLess(execute.index(effect), execute.index("if (!fromEffect && !AvoidTriggerNpc(radius, center))"))
        self.assertIn("bool const fromKeepout = !keepoutSource.IsEmpty();", execute)
        self.assertIn("bool const keepCreatureWalk = playerLedDungeon && keepLanding && fromKeepout;", execute)
        self.assertIn("splineId != splineBefore && (keepEffectWalk || keptStep.keepout || ai->PartyReclaimHeld())", execute)
        self.assertIn("creatureEscape = keepCreatureWalk;", execute)
        duration = ("if (keepEffectWalk || (keepCreatureWalk && keptStep.keepout))\n"
                    "                SetDuration(bot->movespline->Duration()")
        self.assertIn(duration, execute)
        self.assertLess(execute.index("keptStep = AoeKeptStep{};"), execute.index("StrafeToSafety("))
        ends = body("bool AvoidAoeAction::ReactionEndsEarly() const")
        start = ends.index("if (playerLedDungeon && sPlayerbotAIConfig.avoidCreatureAuras)")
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
        cloud_key = "AoeCircleRadius(radius, bot->GetCombatReach(), keepLanding)"
        self.assertIn("hazard.radius = " + cloud_key + ";", cloud)
        self.assertLess(cloud.index("DynObjIsHostileHazard("), cloud.index(cloud_key))
        self.assertIn("hazardWalkOutFirm && keepLanding", cloud)
        self.assertIn("AoeFloorCircle(hazard,", cloud)
        ring = near[near.index("void PushAreaTriggerHazard("):]
        self.assertIn(cloud_key.replace("(radius,", "(info.radius,"), ring)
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
