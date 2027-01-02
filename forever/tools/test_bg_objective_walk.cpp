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
#include "TbBotMgr.h"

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
    bot.inBattleground = true;
    bot.mapId = 489;
    bot.aura = 23333;
    bot.x = 0.0f;
    bot.y = 0.0f;
    bot.z = 0.0f;
    bot.inCombat = true;
    bot.onTransport = false;
    bot.hasLineOfSight = true;
    bot.map.groundHeight = 0.0f;
    bot.map.inWater = false;
    bot.map.heightLookups = 0;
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
    bgtest::pathCalls = 0;
    bgtest::script = {};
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

void CheckLocalFightFlags()
{
    Player bot;
    bot.guidLow = 95;
    bot.mapId = bg::kWsgMapId;
    bot.inBattleground = true;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step;
    step.result = &result;
    step.point = {100, 0, 0};
    bgtest::path = {G3D::Vector3(0, 0, 0), G3D::Vector3(100, 0, 0)};
    CHECK(bg::ApplyBgObjective(&bot, step));
    bg::PauseBgObjectiveWalk(&bot);
    CHECK(bot.movespline->Finalized());
    step.deferWalk = true;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->Finalized());
    bot.inCombat = true;
    step.deferWalk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step)); // the engine owns movement in combat
    for (auto entry : {bg::kWsgSilverwingFlagDropped, bg::kWsgWarsongFlagDropped})
    {
        GameObject flag;
        flag.entry = entry;
        bot.nearbyGameObjects = {&flag};
        step.point = {};
        step.click = {bg::BgClickKind::Entry, -1, entry, 10.0f};
        CHECK(bg::ApplyBgObjective(&bot, step));
        CHECK(result.clickSent && result.acted);
    }
    CHECK(bot.useCalls == 2);
    bg::ClearBgObjective(&bot);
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
    bot.mapId = bg::kAbMapId;
    bot.inBattleground = true;
    bot.map.groundHeight = 0.0f;
    bg::BgObjectiveStep step;
    step.point = { 32.0f, 0.0f, 0.0f };
    bgtest::path = { { 0.0f, 0.0f, 0.0f }, { 12.0f, 0.0f, 0.0f }, { 32.0f, 0.0f, 0.0f } };
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.lastLaunchedPath.size() == 3 && bot.lastLaunchedPath[1].y == 0.0f);
    CHECK(bot.map.heightLookups == 0);
    bg::ClearBgObjective(&bot);

    step.humanLike = true;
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

    bot.mapId = bg::kWsgMapId;
    bot.map.height = nullptr;
    bot.map.heightLookups = 0;
    step.idle = true;
    step.midfield = true;
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.lastLaunchedPath.size() == 3 && bot.lastLaunchedPath[1].y == 0.0f);
    CHECK(bot.map.heightLookups == 0);
    bg::ClearBgObjective(&bot);
}

void CheckIdleRoute()
{
    Player bot;
    bot.guidLow = 11;
    bot.mapId = bg::kAvMapId;
    bot.inBattleground = true;
    bot.map.groundHeight = 0.0f;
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
    bot.movespline->finalized = false;
    bg::PauseBgObjectiveWalk(&bot);
    CHECK(!bot.movespline->Finalized());
    bg::ClearBgObjective(&bot);
}

} // namespace

static void CheckCarrierOwnership()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 91;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bg::BgCarrierWalkActive(&bot));
    bot.x = step.point.x;
    bot.movespline->finalized = true;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    CHECK(!bg::BgCarrierWalkActive(&bot));   // free to turn while waiting

    // A point already queued before arrival must not take him off the stand.
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    bot.movespline->finalized = false;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.motionMaster.currentType == IDLE_MOTION_TYPE);
    CHECK(bot.movespline->Finalized());

    bot.x -= 25;
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    bot.movespline->finalized = false;
    CHECK(!bg::BgCarrierWalkActive(&bot));
    auto foreignId = bot.movespline->id;
    CHECK(bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->GetId() != foreignId);
    CHECK(bg::BgCarrierWalkActive(&bot));
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    // Failed paths still own the wait. The retry launches only after backoff.
    bot.movespline->finalized = true;
    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    bgtest::pathOk = true;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    bgtest::nowMs += bg::kAvObjectiveRouteRetryMs;
    CHECK(bg::ApplyBgObjective(&bot, step));
    bot.aura = 0;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bot.aura = 23335;
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    bot.alive = false;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bot.alive = true;
    bot.inBattleground = false;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bot.inBattleground = true;
    TortoiseBots::BotMgr::Instance().free = false;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    TortoiseBots::BotMgr::Instance().free = true;
    bot.aura = 0;
    bot.inCombat = true;
    step.movesInCombat = false;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->Finalized());
    bot.aura = 23335;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bg::ClearBgObjective(&bot);
}

static void CheckCarrierRouteRelease()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 92;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);

    // 1. Route refused for 9 s: carrier is still held.
    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    bgtest::nowMs += 5000;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    bgtest::nowMs += 4000; // 9 s stationary with routeFailed
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    // 2. At 10 s stationary with routeFailed: hold is released and a foreign point walk survives a tick.
    bgtest::nowMs += bg::kWsgCarrierRouteReleaseMs - 9000; // 10 s total
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    auto const foreignId = bot.movespline->id;
    bot.movespline->finalized = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == foreignId && !bot.movespline->Finalized());

    // Moving while the foreign point walk escapes does not snap-clear it before a route home succeeds.
    bot.x += 3.0f;
    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == foreignId && !bot.movespline->Finalized());

    // 3. Route works again after backoff: home walk starts and hold is back.
    bgtest::pathOk = true;
    bgtest::nowMs += bg::kAvObjectiveRouteRetryMs;
    CHECK(bg::ApplyBgObjective(&bot, step) && result.acted && !result.routeRefused);
    CHECK(bot.movespline->GetId() != foreignId && !bot.movespline->Finalized());
    CHECK(bot.motionMaster.currentType == IDLE_MOTION_TYPE);
    CHECK(bg::BgCarrierWalkActive(&bot));
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    // 4. Waiting on the stand for 60 s is NOT a failed route: hold never ends.
    bot.x = step.point.x;
    bot.y = step.point.y;
    bot.z = step.point.z;
    bot.movespline->finalized = true;
    CHECK(!bg::ApplyBgObjective(&bot, step) && !result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    bgtest::nowMs += 60000;
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    bot.movespline->finalized = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && !result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    CHECK(bot.motionMaster.currentType == IDLE_MOTION_TYPE);
    CHECK(bot.movespline->Finalized());

    // 5. Reaching the stand while released also restores the hold immediately.
    bot.x = 0.0f;
    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    bgtest::nowMs += bg::kWsgCarrierRouteReleaseMs;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    bot.x = step.point.x;
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    bot.movespline->finalized = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && !result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));
    CHECK(bot.motionMaster.currentType == IDLE_MOTION_TYPE);
    CHECK(bot.movespline->Finalized());

    bg::ClearBgObjective(&bot);
}

static void CheckCarrierRouteReleaseIgnoresControlAndPreRefusalWait()
{
    // 1. 12 s root without a failed route, then refusal: still held at 9 s after refusal, released at 10 s.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 93;
        bot.inCombat = false;
        bot.state = UNIT_STATE_ROOT;
        bg::BgObjectiveResult result;
        auto step = CarryHomeStep(result);

        CHECK(!bg::ApplyBgObjective(&bot, step) && !result.routeRefused);
        bgtest::nowMs += 12000;
        CHECK(!bg::ApplyBgObjective(&bot, step) && !result.routeRefused);

        bot.state = 0;
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
        CHECK(bg::BgObjectiveWalkHolds(&bot));

        bgtest::nowMs += 5000;
        CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
        CHECK(bg::BgObjectiveWalkHolds(&bot));

        bgtest::nowMs += 4000; // 9 s after refusal
        CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
        CHECK(bg::BgObjectiveWalkHolds(&bot));

        bgtest::nowMs += bg::kWsgCarrierRouteReleaseMs - 9000; // 10 s after refusal
        CHECK(!bg::BgObjectiveWalkHolds(&bot));

        bg::ClearBgObjective(&bot);
    }

    // 2. Refusal, then 12 s stun: held directly after the stun.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 94;
        bot.inCombat = false;
        bg::BgObjectiveResult result;
        auto step = CarryHomeStep(result);

        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
        CHECK(bg::BgObjectiveWalkHolds(&bot));

        bot.state = UNIT_STATE_STUNNED;
        for (int s = 0; s < 12; ++s)
        {
            bgtest::nowMs += 1000;
            CHECK(!bg::ApplyBgObjective(&bot, step));
            CHECK(!bg::BgObjectiveWalkHolds(&bot));
        }

        bot.state = 0;
        CHECK(bg::BgObjectiveWalkHolds(&bot));
        CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
        CHECK(bg::BgObjectiveWalkHolds(&bot));

        bg::ClearBgObjective(&bot);
    }
}

static void CheckCarrierReleaseLatchesBeforeNextTick()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 95;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);

    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    // At 10 s stationary, AI queries BgObjectiveWalkHolds, launches an escape walk and moves > 0.5 yd
    // BEFORE the next ApplyBgObjective tick. The next tick must keep the release and not cancel the escape.
    bgtest::nowMs += bg::kWsgCarrierRouteReleaseMs;
    CHECK(!bg::BgObjectiveWalkHolds(&bot));

    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    auto const escapeId = bot.movespline->id;
    bot.movespline->finalized = false;
    bot.x += 2.0f;

    bgtest::nowMs += 500;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == escapeId && !bot.movespline->Finalized());
    CHECK(bot.stopCalls == 0);

    bg::ClearBgObjective(&bot);
}

static void CheckCarrierDoesNotReplaceActiveCharge()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 96;
    bot.inCombat = true;
    bot.state = UNIT_STATE_CHARGING;
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    bot.motionMaster.controlledActive = true;
    ++bot.movespline->id;
    auto const chargeId = bot.movespline->id;
    bot.movespline->finalized = false;

    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(!result.acted);
    CHECK(bot.lastLaunchedPath.empty());
    CHECK(bot.motionMaster.fullClears == 0);
    CHECK(bot.motionMaster.priorityClears == 0);
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == chargeId && !bot.movespline->Finalized());
    CHECK(!bg::BgObjectiveWalkHolds(&bot));

    // Once the charge finishes and clears UNIT_STATE_CHARGING, the home walk launches cleanly.
    bot.state = 0;
    bot.motionMaster.currentType = IDLE_MOTION_TYPE;
    bot.movespline->finalized = true;
    bgtest::nowMs += 1000;
    CHECK(bg::ApplyBgObjective(&bot, step) && result.acted);
    CHECK(bg::BgCarrierWalkActive(&bot));

    bg::ClearBgObjective(&bot);
}

static void CheckCollapsedRouteFarFromStandRefusesAndReleases()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 97;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);

    // PathGenerator returns PATHFIND_NORMAL but with a collapsed zero-length path 500 yd from the stand.
    bgtest::pathOk = true;
    bgtest::path = { G3D::Vector3(0.0f, 0.0f, 0.0f) };

    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    bgtest::nowMs += 5000;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    bgtest::nowMs += 5000; // 10 s stationary on collapsed route -> released
    CHECK(!bg::BgObjectiveWalkHolds(&bot));
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(!bg::BgObjectiveWalkHolds(&bot));

    bg::ClearBgObjective(&bot);
}

static void CheckCarrierKeepsPlayerPointOrder()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 98;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);

    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    CHECK(bg::BgObjectiveWalkHolds(&bot));

    // `.tb go` launches a direct point generator and marks it as a player/console order.
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    auto const orderId = bot.movespline->id;
    bot.movespline->finalized = false;
    bg::NoteBgObjectivePlayerOrder(&bot);

    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));    // .tb go is kept; CarryHome does not start over it
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == orderId && !bot.movespline->Finalized());
    CHECK(bot.motionMaster.priorityClears == 0);

    // Once the order's point generator ends, CarryHome resumes.
    bot.motionMaster.currentType = IDLE_MOTION_TYPE;
    bot.movespline->finalized = true;
    bgtest::pathOk = true;
    bgtest::path = { G3D::Vector3(0.0f, 0.0f, 0.0f), G3D::Vector3(10.0f, 0.0f, 0.0f), G3D::Vector3(500.0f, 0.0f, 0.0f) };
    bgtest::nowMs += bg::kAvObjectiveRouteRetryMs;
    CHECK(bg::ApplyBgObjective(&bot, step) && result.acted);
    CHECK(bot.motionMaster.currentType == IDLE_MOTION_TYPE);
    CHECK(bg::BgCarrierWalkActive(&bot));

    bg::ClearBgObjective(&bot);
}

static bg::BgObjectiveStep MoveStep(bg::BgObjectiveResult& result, bg::BgPoint point, bool clickOrder = false)
{
    bg::BgObjectiveStep step;
    step.point = point;
    step.result = &result;
    if (clickOrder)
        step.click = { bg::BgClickKind::Entry, -1, bg::kWsgWarsongFlag, 10.0f };
    return step;
}

static void CheckRefusedChangedObjectiveStopsOldWalk()
{
    // Entering the WSG midfield order stops the walk launched for another plan, even when the new route is refused.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 220;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bgtest::nowMs += 2000;
        bgtest::pathOk = true;
        bgtest::path = { G3D::Vector3(bot.x, bot.y, bot.z), G3D::Vector3(100.0f, 0.0f, 0.0f) };
        bg::BgObjectiveResult oldResult;
        bg::BgObjectiveStep oldStep = MoveStep(oldResult, { 100.0f, 0.0f, 0.0f });
        CHECK(bg::ApplyBgObjective(&bot, oldStep) && !bot.movespline->Finalized());
        std::uint32_t const oldId = bot.movespline->id;

        bg::BgObjectiveResult refusedResult;
        bg::BgObjectiveStep refusedStep = MoveStep(refusedResult, { 0.0f, 100.0f, 0.0f });
        refusedStep.midfield = true;
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, refusedStep) && refusedResult.routeRefused);
        CHECK(bot.movespline->Finalized());
        CHECK(bot.movespline->id == oldId);
        bg::ClearBgObjective(&bot);
    }
    // A same-plan chase retarget keeps the walk it already has when the new point has no route yet.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 221;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bgtest::nowMs += 2000;
        bgtest::pathOk = true;
        bgtest::path = { G3D::Vector3(bot.x, bot.y, bot.z), G3D::Vector3(100.0f, 0.0f, 0.0f) };
        bg::BgObjectiveResult oldResult;
        bg::BgObjectiveStep oldStep = MoveStep(oldResult, { 100.0f, 0.0f, 0.0f });
        CHECK(bg::ApplyBgObjective(&bot, oldStep) && !bot.movespline->Finalized());
        std::uint32_t const oldId = bot.movespline->id;

        bg::BgObjectiveResult refusedResult;
        bg::BgObjectiveStep refusedStep = MoveStep(refusedResult, { 0.0f, 100.0f, 0.0f });
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, refusedStep) && refusedResult.routeRefused);
        CHECK(!bot.movespline->Finalized());
        CHECK(bot.movespline->id == oldId);
        bg::ClearBgObjective(&bot);
    }
    // A midfield retarget is the same plan too: its old walk stays when the new point has no route yet.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 222;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bgtest::nowMs += 2000;
        bgtest::pathOk = true;
        bgtest::path = { G3D::Vector3(bot.x, bot.y, bot.z), G3D::Vector3(100.0f, 0.0f, 0.0f) };
        bg::BgObjectiveResult oldResult;
        bg::BgObjectiveStep oldStep = MoveStep(oldResult, { 100.0f, 0.0f, 0.0f });
        oldStep.midfield = true;
        CHECK(bg::ApplyBgObjective(&bot, oldStep) && !bot.movespline->Finalized());
        std::uint32_t const oldId = bot.movespline->id;

        bg::BgObjectiveResult refusedResult;
        bg::BgObjectiveStep refusedStep = MoveStep(refusedResult, { 0.0f, 100.0f, 0.0f });
        refusedStep.midfield = true;
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, refusedStep) && refusedResult.routeRefused);
        CHECK(!bot.movespline->Finalized());
        CHECK(bot.movespline->id == oldId);
        bg::ClearBgObjective(&bot);
    }
    // A carrier keeps the walk it started when its next home target has no route yet, while the carrier hold stays on.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 223;
        bot.inCombat = false;
        TortoiseBots::BotMgr::Instance().free = true;
        bgtest::nowMs += 2000;
        bgtest::pathOk = true;
        bgtest::path = { G3D::Vector3(bot.x, bot.y, bot.z), G3D::Vector3(100.0f, 0.0f, 0.0f) };
        bg::BgObjectiveResult oldResult;
        bg::BgObjectiveStep oldStep = CarryHomeStep(oldResult);
        oldStep.point = { 100.0f, 0.0f, 0.0f };
        CHECK(bg::ApplyBgObjective(&bot, oldStep) && bg::BgCarrierWalkActive(&bot));
        std::uint32_t const oldId = bot.movespline->id;

        bg::BgObjectiveResult refusedResult;
        bg::BgObjectiveStep refusedStep = CarryHomeStep(refusedResult);
        refusedStep.point = { 0.0f, 100.0f, 0.0f };
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, refusedStep) && refusedResult.routeRefused);
        CHECK(!bot.movespline->Finalized());
        CHECK(bot.movespline->id == oldId);
        CHECK(bg::BgObjectiveWalkHolds(&bot));
        bg::ClearBgObjective(&bot);
    }
}

static void CheckWayOutOrder(bool clickOrder)
{
    Player bot;
    Reset(bot);
    bot.guidLow = clickOrder ? 201 : 200;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = MoveStep(result, { 100.0f, 0.0f, 0.0f }, clickOrder);

    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const before = bot.movespline->id;
    bgtest::nowMs += bg::kBgWayOutAfterMs - 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == before);
    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id != before);
    CHECK(bot.lastLaunchedPath.size() == 2);
    CHECK(bot.lastLaunchedPath.back().x > bot.lastLaunchedPath.front().x); // first ring point is toward the order
    float const dx = bot.lastLaunchedPath.back().x - bot.lastLaunchedPath.front().x;
    float const dy = bot.lastLaunchedPath.back().y - bot.lastLaunchedPath.front().y;
    float const ring = std::sqrt(dx * dx + dy * dy);
    CHECK(ring >= bg::kBgWayOutMinYd && ring <= bg::kBgWayOutMaxYd);
    bg::ClearBgObjective(&bot);
}

static void CheckWayOutSkipsPlayerPointOrder()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 206;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = MoveStep(result, { 100.0f, 0.0f, 0.0f });

    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const before = bot.movespline->id;
    // A direct player .tb go point order owns the bot (generator added, spline not launched yet): no way-out step starts.
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    bg::NoteBgObjectivePlayerOrder(&bot);
    bgtest::nowMs += bg::kBgWayOutAfterMs - 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    bgtest::nowMs += 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == before);
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    bg::ClearBgObjective(&bot);
}

static void CheckWayOutThreeTriesThenStop()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 202;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = MoveStep(result, { 100.0f, 0.0f, 0.0f });

    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const baseId = bot.movespline->id;
    for (int tryIndex = 1; tryIndex <= bg::kBgWayOutMaxTries; ++tryIndex)
    {
        bgtest::nowMs += tryIndex == 1 ? bg::kBgWayOutAfterMs : bg::kBgWayOutPauseMs;
        CHECK(!bg::ApplyBgObjective(&bot, step));
        CHECK(bot.movespline->id == baseId + tryIndex);
        bot.movespline->finalized = true;             // the short step ended at the new spot
    }
    bgtest::nowMs += bg::kBgWayOutPauseMs;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == baseId + bg::kBgWayOutMaxTries);
    bgtest::nowMs += bg::kBgWayOutAfterMs;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == baseId + bg::kBgWayOutMaxTries);
    bg::ClearBgObjective(&bot);
}

static void CheckWayOutCrowdControlDoesNotCount()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 203;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = MoveStep(result, { 100.0f, 0.0f, 0.0f });

    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const baseId = bot.movespline->id;
    bgtest::nowMs += bg::kBgWayOutAfterMs - 1000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    bot.state = UNIT_STATE_STUNNED;
    bgtest::nowMs += 5000;
    CHECK(!bg::ApplyBgObjective(&bot, step));        // stun paused the clock
    bot.state = 0;
    CHECK(!bg::ApplyBgObjective(&bot, step));        // same time control ends: not due
    bgtest::nowMs += bg::kBgWayOutAfterMs - 1;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == baseId);
    bgtest::nowMs += 1;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id != baseId);
    bg::ClearBgObjective(&bot);
}

static void CheckWayOutPrefersCompleteOrderRoute()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 205;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
    {
        // From the bot to the order fails; every ring point is reachable; only the (0, 12) point has a complete route onward.
        if (q.dx > 50.0f && std::fabs(q.sy - 12.0f) < 1.0f)
        {
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(q.dx, q.dy, q.dz) };
            return true;
        }
        if (q.dx > 50.0f)
            return false;
        type = PATHFIND_NORMAL;
        points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(q.dx, q.dy, q.dz) };
        return true;
    };
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep const step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const baseId = bot.movespline->id;
    bgtest::nowMs += bg::kBgWayOutAfterMs;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id != baseId);
    CHECK(bot.lastLaunchedPath.size() >= 2);
    CHECK(std::fabs(bot.lastLaunchedPath.back().x) < 1.0f);
    CHECK(std::fabs(bot.lastLaunchedPath.back().y - 12.0f) < 1.0f);
    bg::ClearBgObjective(&bot);
}

static void CheckWayOutHoldOrderNeverSteps()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 206;
    bot.inCombat = false;
    bot.aura = 0;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
    step.orderHolds = true;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    int const baseId = bot.movespline->id;
    bgtest::nowMs += bg::kBgWayOutAfterMs + 5000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == baseId);
    CHECK(bot.lastLaunchedPath.empty());
    bg::ClearBgObjective(&bot);
}

static void LaunchWayOutStep(Player& bot, bg::BgObjectiveStep const& step)
{
    bgtest::pathOk = false;
    bgtest::nowMs += 2000;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep first = step;
    first.result = &result;
    CHECK(!bg::ApplyBgObjective(&bot, first));
    CHECK(result.routeRefused);
    bgtest::nowMs += bg::kBgWayOutAfterMs;
    bg::BgObjectiveResult launched;
    bg::BgObjectiveStep copy = step;
    copy.result = &launched;
    CHECK(!bg::ApplyBgObjective(&bot, copy));
    CHECK(!bot.movespline->Finalized());
}

static void CheckWayOutStopsOnControlOrderClearAndDeath()
{
    // Stun/root stops the launched step.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 211;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
        LaunchWayOutStep(bot, step);
        std::uint32_t const wayOutId = bot.movespline->id;
        bot.state = UNIT_STATE_STUNNED;
        bg::BgObjectiveResult stunned;
        bg::BgObjectiveStep stunnedStep = step;
        stunnedStep.result = &stunned;
        CHECK(!bg::ApplyBgObjective(&bot, stunnedStep));
        CHECK(bot.movespline->Finalized());
        CHECK(bot.movespline->id == wayOutId);
        bg::ClearBgObjective(&bot);
    }

    // A new order stops the old step before the new route is refused.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 212;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
        LaunchWayOutStep(bot, step);
        std::uint32_t const wayOutId = bot.movespline->id;
        bg::BgObjectiveResult other;
        bg::BgObjectiveStep otherStep = MoveStep(other, { 0.0f, 100.0f, 0.0f });
        bgtest::pathOk = false;
        CHECK(!bg::ApplyBgObjective(&bot, otherStep));
        CHECK(bot.movespline->Finalized());
        CHECK(bot.movespline->id == wayOutId);
        bg::ClearBgObjective(&bot);
    }

    // ClearBgObjective stops the step, and death/leaving routes clear through it.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 213;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
        LaunchWayOutStep(bot, step);
        bg::ClearBgObjective(&bot);
        CHECK(bot.movespline->Finalized());

        Reset(bot);
        bot.guidLow = 214;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bg::BgObjectiveResult deadResult;
        bg::BgObjectiveStep deadStep = MoveStep(deadResult, { 100.0f, 0.0f, 0.0f });
        LaunchWayOutStep(bot, deadStep);
        bot.alive = false;
        bg::BgObjectiveResult deadWalk;
        bg::BgObjectiveStep deadWalkStep = deadStep;
        deadWalkStep.result = &deadWalk;
        CHECK(!bg::ApplyBgObjective(&bot, deadWalkStep));
        CHECK(bot.movespline->Finalized());
        bg::ClearBgObjective(&bot);
    }

    // Another layer's spline is left running when the recorded way-out id is stale.
    {
        Player bot;
        Reset(bot);
        bot.guidLow = 215;
        bot.inCombat = false;
        bot.aura = 0;
        TortoiseBots::BotMgr::Instance().free = true;
        bg::BgObjectiveResult result;
        bg::BgObjectiveStep step = MoveStep(result, { 100.0f, 0.0f, 0.0f });
        LaunchWayOutStep(bot, step);
        ++bot.movespline->id;
        std::uint32_t const foreignId = bot.movespline->id;
        int const stopsBefore = bot.stopCalls;
        bg::ClearBgObjective(&bot);
        CHECK(bot.movespline->id == foreignId);
        CHECK(!bot.movespline->Finalized());
        CHECK(bot.stopCalls == stopsBefore);
    }
}

static void CheckWayOutCarrierOnScoringSpotNeverSteps()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 204;
    bot.inCombat = false;
    TortoiseBots::BotMgr::Instance().free = true;
    bgtest::nowMs += 2000;
    bot.x = 5.5f;                                    // inside the core's 6 yd capture radius, beyond the 5 yd walk stop
    bot.y = 0.0f;
    bot.z = 0.0f;
    bgtest::pathOk = false;
    bg::BgObjectiveResult result;
    bg::BgObjectiveStep step = CarryHomeStep(result);
    step.point = { 0.0f, 0.0f, 0.0f };               // own flag stand / scoring spot
    CHECK(!bg::ApplyBgObjective(&bot, step));
    int const baseId = bot.movespline->id;
    bgtest::nowMs += bg::kBgWayOutAfterMs + 5000;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bot.movespline->id == baseId);
    CHECK(bot.lastLaunchedPath.empty());
    bg::ClearBgObjective(&bot);
}

static void CheckReleasedCarrierKeepsPlayerPointOrder()
{
    Player bot;
    Reset(bot);
    bot.guidLow = 99;
    bot.inCombat = false;
    bg::BgObjectiveResult result;
    auto step = CarryHomeStep(result);

    bgtest::pathOk = false;
    CHECK(!bg::ApplyBgObjective(&bot, step) && result.routeRefused);
    bot.motionMaster.currentType = POINT_MOTION_TYPE;
    ++bot.movespline->id;
    auto const orderId = bot.movespline->id;
    bot.movespline->finalized = false;
    bg::NoteBgObjectivePlayerOrder(&bot);

    CHECK(!bg::BgCarrierPlayerOrderActive(&bot));
    bgtest::nowMs += bg::kWsgCarrierRouteReleaseMs;
    CHECK(bg::BgCarrierPlayerOrderActive(&bot));

    bgtest::pathOk = true;
    CHECK(!bg::ApplyBgObjective(&bot, step));
    CHECK(bg::BgCarrierPlayerOrderActive(&bot));
    CHECK(bot.motionMaster.currentType == POINT_MOTION_TYPE);
    CHECK(bot.movespline->GetId() == orderId && !bot.movespline->Finalized());

    bg::ClearBgObjective(&bot);
}

int main()
{
    CheckCarrierOwnership();
    CheckCarrierRouteRelease();
    CheckCarrierRouteReleaseIgnoresControlAndPreRefusalWait();
    CheckCarrierKeepsPlayerPointOrder();
    CheckReleasedCarrierKeepsPlayerPointOrder();
    CheckCarrierReleaseLatchesBeforeNextTick();
    CheckCarrierDoesNotReplaceActiveCharge();
    CheckCollapsedRouteFarFromStandRefusesAndReleases();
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

    CheckWayOutOrder(false);                          // midfield order
    CheckWayOutOrder(true);                           // enemy-flag order (click order without a live flag near)
    CheckWayOutSkipsPlayerPointOrder();
    CheckWayOutThreeTriesThenStop();
    CheckWayOutCrowdControlDoesNotCount();
    CheckWayOutStopsOnControlOrderClearAndDeath();
    CheckWayOutCarrierOnScoringSpotNeverSteps();
    CheckWayOutPrefersCompleteOrderRoute();
    CheckWayOutHoldOrderNeverSteps();
    CheckRefusedChangedObjectiveStopsOldWalk();
    CheckLockedBanner();
    CheckStaggeredBannerCasts();
    CheckBannerBecomesUnavailable();
    CheckBannerCastRefusals();
    CheckUnlockedFlag();
    CheckOwnLine();
    CheckIdleRoute();
    CheckLocalFightFlags();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
