// Behaviour test of the shared objective layer (forever/src/host/bg/TbBgObjective.cpp), compiled against
// forever/tools/bg_objective_fakes. Build (one line):
//   g++ -std=c++17 -O1 -Wall -Wextra -Iforever/tools/bg_objective_fakes -I. -Iforever/src test_bg_objective_walk.cpp
//       forever/src/host/bg/TbBgObjective.cpp forever/tools/bg_objective_fakes/bg_objective_fakes.cpp -o /tmp/test_bg_objective_walk
//
// Cases: a stunned, rooted, feared, confused, charmed or possessed flag carrier starts no walk home and keeps the engine's chase
// off its body; a feared carrier's own movement is left alone; a stun mid-walk stops the walk instead of letting it slide on;
// and a free carrier in combat still walks home (the round-1 rule), clearing only the engine's normal-priority movement.
#include "host/bg/TbBgObjective.h"

#include "ai/playerbot/policy/bg/BgHumanLikePolicy.h"

#include "GameObject.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Player.h"
#include "Timer.h"

#include <cmath>
#include <cstdio>

namespace bg = TortoiseBots::bg;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{

// The carrier's step: run the flag home to a stand far from the bot, through the fight.
bg::BgObjectiveStep CarryHomeStep(bg::BgObjectiveResult& result)
{
    bg::BgObjectiveStep step;
    step.point = { 500.0f, 0.0f, 0.0f };
    step.movesInCombat = true;
    step.result = &result;
    return step;
}

void Reset(Player& bot)
{
    bot.x = 0.0f;
    bot.y = 0.0f;
    bot.z = 0.0f;
    bot.inCombat = true;
    bot.state = 0;
    bot.charmed = false;
    bot.possessed = false;
    bot.stopCalls = 0;
    bot.movespline->finalized = true;
    bot.movespline->started = false;
    bot.lastLaunchedPath.clear();
    bot.motionMaster = MotionMaster{};
    bgtest::pathOk = true;
    bgtest::path = { G3D::Vector3(10.0f, 0.0f, 0.0f), G3D::Vector3(500.0f, 0.0f, 0.0f) };
}

void CheckNoWalkUnderControl(uint32_t state)
{
    Player bot;
    Reset(bot);
    bot.state = state;

    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step = CarryHomeStep(result);
    bool const acted = bg::ApplyBgObjective(&bot, step);

    CHECK(!acted);
    CHECK(!result.acted);
    CHECK(bot.lastLaunchedPath.empty());
    CHECK(bot.motionMaster.fullClears == 0);
    CHECK(bot.motionMaster.priorityClears == 0);
    CHECK(!bg::BgObjectiveWalkHolds(&bot));   // the fight in place is the engine's, not held off
}

void AddBanner(Player& bot, GameObject& banner)
{
    bot.mapId = bg::kAbMapId;
    bot.inBattleground = true;
    bot.nearbyGameObjects.push_back(&banner);
    bot.map.objects.emplace(banner.guidLow, &banner);
}

bg::BgObjectiveStep BannerStep(bg::BgObjectiveResult& result)
{
    bg::BgObjectiveStep step;
    step.click = { bg::BgClickKind::AbNode, 0 };
    step.result = &result;
    return step;
}

GameObject LockedBanner()
{
    GameObject banner;
    banner.guidLow = 1;
    banner.entry = bg::kAbNodeBanners[0];
    banner.info.lockId = 1479;
    return banner;
}

void CheckLockedBanner()
{
    Player bot;
    Reset(bot);
    bot.movespline->finalized = false;
    bot.motionMaster.chaseActive = true;
    bot.attacking = bot.autoRepeating = bot.mounted = true;
    GameObject banner = LockedBanner();
    AddBanner(bot, banner);
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = BannerStep(result);

    bot.spell.info.Id = 1;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && !result.clickSent && bot.castCalls == 0);
    bot.spell.info.Id = 0;

    CHECK(!bg::ApplyBgObjective(&bot, step));            // in a fight: the fight goes on, no cast
    CHECK(!result.clickSent && bot.castCalls == 0 && bot.stopCalls == 0 && bot.attacking && bot.mounted);
    bot.inCombat = false;

    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && result.clickSent && result.acted);
    CHECK(bot.castCalls == 1 && bot.useCalls == 0);
    CHECK(bot.castObject == &banner && bot.spell.info.Id == 21651);
    CHECK(bot.movespline->Finalized() && !bot.motionMaster.chaseActive);
    CHECK(!bot.attacking && !bot.autoRepeating && !bot.mounted);
    CHECK(bg::BgObjectiveCastHolds(&bot));

    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.clickSent && bot.castCalls == 1);
    CHECK(!bg::ApplyBgObjective(&bot, CarryHomeStep(result)));
    CHECK(bot.lastLaunchedPath.empty());

    bot.spell.info.Id = 0;
    bot.state = UNIT_STATE_STUNNED;
    bgtest::nowMs += 1000;
    CHECK(!bg::BgObjectiveCastHolds(&bot));
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && !result.clickSent && bot.castCalls == 1);
    bot.state = 0;
    bot.inCombat = true;                                 // hit during the cast: no new try before the fight is over
    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.clickSent && bot.castCalls == 1);
    bot.inCombat = false;
    bgtest::nowMs += 1000;
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(result.clickSent && bot.castCalls == 2);
}

void CheckStaggeredBannerCasts()
{
    Player first, second;
    Reset(first);
    Reset(second);
    first.inCombat = second.inCombat = false;
    second.guidLow = 2;
    GameObject banner = LockedBanner();
    AddBanner(first, banner);
    AddBanner(second, banner);
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = BannerStep(result);

    CHECK(bg::ApplyBgObjective(&first, step));
    bgtest::nowMs += 4000;
    CHECK(bg::ApplyBgObjective(&second, step));
    CHECK(bg::BgObjectiveCastHolds(&second));

    bgtest::nowMs += 6000;
    first.spell = Spell{};
    second.map.objects.erase(banner.guidLow);
    second.nearbyGameObjects.clear();
    CHECK(bg::ApplyBgObjective(&second, CarryHomeStep(result)));
    CHECK(!bg::BgObjectiveCastHolds(&second) && second.spell.info.Id == 0);
    CHECK(second.castCalls == 1 && !second.movespline->Finalized());
    bg::ClearBgObjective(&second);
}

void CheckBannerBecomesUnavailable()
{
    Player bot;
    GameObject banner = LockedBanner();
    AddBanner(bot, banner);
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = BannerStep(result);
    CHECK(bg::ApplyBgObjective(&bot, step));
    Spell const opening = bot.spell;

    banner.inWorld = false;
    CHECK(!bg::BgObjectiveCastHolds(&bot) && bot.spell.info.Id == 0);
    banner.inWorld = true;
    banner.spawned = false;
    bot.spell = opening;
    CHECK(!bg::BgObjectiveCastHolds(&bot) && bot.spell.info.Id == 0);
    banner.spawned = true;
    banner.flags = GO_FLAG_NOT_SELECTABLE;
    bot.spell = opening;
    CHECK(!bg::BgObjectiveCastHolds(&bot) && bot.spell.info.Id == 0);
}

void CheckBannerCastRefusals()
{
    Player bot;
    Reset(bot);
    bot.movespline->finalized = false;
    bot.motionMaster.chaseActive = true;
    bot.attacking = bot.autoRepeating = bot.mounted = true;
    bot.canUseBattlegroundObject = false;
    GameObject banner = LockedBanner();
    banner.x = 4.0f;
    AddBanner(bot, banner);
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step = BannerStep(result);
    step.movesInCombat = true;

    for (int tick = 0; tick < 2; ++tick)
    {
        CHECK(!bg::ApplyBgObjective(&bot, step));
        CHECK(result.atNode && !result.clickSent && bot.castCalls == 0 && bot.stopCalls == 0);
        CHECK(bot.attacking && bot.autoRepeating && bot.mounted && bot.motionMaster.chaseActive);
        CHECK(!bot.movespline->Finalized() && bot.lastLaunchedPath.empty());
        bgtest::nowMs += 1000;
    }
    bot.canUseBattlegroundObject = true;
    banner.flags = GO_FLAG_NOT_SELECTABLE;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && !result.clickSent && bot.castCalls == 0 && bot.stopCalls == 0);
    CHECK(bot.attacking && bot.autoRepeating && bot.mounted && bot.motionMaster.chaseActive);
    CHECK(!bot.movespline->Finalized() && bot.lastLaunchedPath.empty());

    banner.flags = 0;
    step.movesInCombat = false;
    bot.inCombat = false;
    banner.x = 0.0f;                                     // right at the banner: nothing to walk
    bot.hasLineOfSight = false;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && !result.clickSent && bot.castCalls == 1 && bot.stopCalls == 1);
    CHECK(bot.attacking && bot.autoRepeating && bot.motionMaster.chaseActive);
    bot.hasLineOfSight = true;
    bgtest::nowMs += 4000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.castCalls == 1 && bot.stopCalls == 1);
    bgtest::nowMs += 1000;
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(result.clickSent && bot.castCalls == 2);
}

void CheckUnlockedFlag()
{
    Player bot;
    bot.mapId = bg::kWsgMapId;
    bot.inBattleground = true;
    GameObject flag;
    flag.entry = bg::kWsgWarsongFlag;
    bot.nearbyGameObjects.push_back(&flag);
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step;
    step.click = { bg::BgClickKind::Entry, -1, flag.entry, 10.0f };
    step.result = &result;

    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(result.atNode && result.clickSent && result.acted);
    CHECK(bot.useCalls == 1 && bot.castCalls == 0);
    CHECK(!bg::BgObjectiveCastHolds(&bot));
}

void CheckOwnLine()
{
    Player bot;
    bot.guidLow = 10;
    bg::BgObjectiveStep step;
    step.humanLike = true;
    step.point = { 32.0f, 0.0f, 0.0f };
    bgtest::path = { { 0.0f, 0.0f, 0.0f }, { 12.0f, 0.0f, 0.0f }, { 32.0f, 0.0f, 0.0f } };
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.lastLaunchedPath.size() == 3 && bot.lastLaunchedPath[1].y != 0.0f);
    bg::ClearBgObjective(&bot);

    bot.map.lineOfSight = [](float fromX, float, float, float toY) { return fromX != 0.0f || toY == 0.0f; };
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.lastLaunchedPath.size() == 3 && bot.lastLaunchedPath[1].y == 0.0f);
    bg::ClearBgObjective(&bot);

    bot.map.lineOfSight = nullptr;
    bot.map.height = [](float, float, bool useVmaps) { return useVmaps ? 0.0f : -4.0f; };
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.lastLaunchedPath.size() == 3 && bot.lastLaunchedPath[1].y == 0.0f);
    bg::ClearBgObjective(&bot);
}

void CheckIdleRoute()
{
    Player bot;
    bot.guidLow = 11;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step;
    step.result = &result;
    step.humanLike = true;
    step.idle = true;
    G3D::Vector3 target;
    bg::BgHumanStep(0.0f, 0.0f, 0.0f, bot.guidLow, 0, target.x, target.y, target.z);

    bgtest::path = { {}, { 12.0f, 0.0f, 0.0f }, target };
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.routeRefused && bot.lastLaunchedPath.empty());
    bg::ClearBgObjective(&bot);

    bgtest::path = { {}, target };
    bot.map.lineOfSight = [](float fromX, float fromY, float toX, float toY)
    {
        return toX != 0.0f || toY != 0.0f || (fromX == 0.0f && fromY == 0.0f);
    };
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.routeRefused && bot.lastLaunchedPath.empty());
    bg::ClearBgObjective(&bot);

    // A wall at the edge of the standing spot blocks one of the four clearance checks.
    bot.map.lineOfSight = [](float fromX, float fromY, float toX, float toY)
    {
        return fromY != toY || std::fabs(fromX - toX) < 1.9f || std::fabs(fromX - toX) > 2.1f;
    };
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.routeRefused && bot.lastLaunchedPath.empty());
    bg::ClearBgObjective(&bot);

    bot.map.lineOfSight = nullptr;
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(result.acted && !bot.movespline->Finalized());
    step.idle = false;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->Finalized());
    bg::ClearBgObjective(&bot);
}

} // namespace

int main()
{
    // ---- a stunned or rooted carrier cannot walk home and is free to fight where it stands ----
    CheckNoWalkUnderControl(UNIT_STATE_STUNNED);
    CheckNoWalkUnderControl(UNIT_STATE_ROOT);

    // ---- a feared carrier keeps its own fear movement: no walk is launched over it ----
    {
        Player bot;
        Reset(bot);
        bot.state = UNIT_STATE_FLEEING;
        bot.motionMaster.controlledActive = true;

        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = CarryHomeStep(result);
        CHECK(!bg::ApplyBgObjective(&bot, step));
        CHECK(bot.lastLaunchedPath.empty());
        CHECK(bot.motionMaster.fullClears == 0);
        CHECK(bot.motionMaster.priorityClears == 0);
        CHECK(bot.motionMaster.controlledActive);
        CHECK(!bg::BgObjectiveWalkHolds(&bot));
    }

    // ---- a confused, charmed or possessed carrier is not walked by this layer ----
    CheckNoWalkUnderControl(UNIT_STATE_CONFUSED);
    {
        Player bot;
        Reset(bot);
        bot.charmed = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = CarryHomeStep(result);
        CHECK(!bg::ApplyBgObjective(&bot, step));
        CHECK(bot.lastLaunchedPath.empty());
        CHECK(!bg::BgObjectiveWalkHolds(&bot));
    }
    {
        Player bot;
        Reset(bot);
        bot.possessed = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = CarryHomeStep(result);
        CHECK(!bg::ApplyBgObjective(&bot, step));
        CHECK(bot.lastLaunchedPath.empty());
        CHECK(!bg::BgObjectiveWalkHolds(&bot));
    }

    // ---- a stun mid-walk drops the walk: the body does not slide on to the stand ----
    {
        Player bot;
        Reset(bot);
        bg::BgObjectiveResult walked;
        bg::BgObjectiveStep walk = CarryHomeStep(walked);
        CHECK(bg::ApplyBgObjective(&bot, walk));
        CHECK(bg::BgObjectiveWalkHolds(&bot));
        CHECK(!bot.movespline->Finalized());

        bot.state = UNIT_STATE_STUNNED;
        bg::BgObjectiveResult stunned;
        bg::BgObjectiveStep again = CarryHomeStep(stunned);
        CHECK(!bg::ApplyBgObjective(&bot, again));
        CHECK(bot.movespline->Finalized());
        CHECK(!bg::BgObjectiveWalkHolds(&bot));
    }

    // ---- a free carrier in combat still walks home, over the chase only ----
    {
        Player bot;
        Reset(bot);
        bot.motionMaster.chaseActive = true;
        bot.motionMaster.controlledActive = true;   // a highest-priority generator in the body

        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = CarryHomeStep(result);
        bool const acted = bg::ApplyBgObjective(&bot, step);

        CHECK(acted);
        CHECK(result.acted);
        CHECK(!bot.lastLaunchedPath.empty());
        CHECK(bot.motionMaster.fullClears == 0);
        CHECK(bot.motionMaster.priorityClears == 1);
        CHECK(!bot.motionMaster.chaseActive);       // the engine's chase is replaced
        CHECK(bot.motionMaster.controlledActive);   // the controlled movement is not
        CHECK(bg::BgObjectiveWalkHolds(&bot));      // the carrier keeps its walk through the fight
    }

    CheckLockedBanner();
    CheckStaggeredBannerCasts();
    CheckBannerBecomesUnavailable();
    CheckBannerCastRefusals();
    CheckUnlockedFlag();
    CheckOwnLine();
    CheckIdleRoute();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
