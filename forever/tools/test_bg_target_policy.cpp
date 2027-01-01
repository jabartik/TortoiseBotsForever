// Standalone test of BG2's target order (ai/playerbot/policy/bg/BgTargetPolicy.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_bg_target_policy.cpp -o /tmp/test_bg_target_policy && /tmp/test_bg_target_policy
//
// The spec's cases (BATTLEGROUNDS-SPEC.md section 4, test_bg_target_policy): the enemy flag carrier at 35 yd beats a 10 % HP enemy at
// 10 yd; the leash drops a non-carrier chase at 41 yd; a bound bot assists its human's target.
#include "ai/playerbot/policy/bg/BgTargetPolicy.h"
#include "ai/playerbot/policy/bg/BgHumanLikePolicy.h"

#include "ai/playerbot/policy/bg/WsgObjectivePolicy.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace bg = TortoiseBots::bg;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bg::BgTargetCandidate Enemy(std::uint32_t handle, float distance, float health = 100.0f)
{
    bg::BgTargetCandidate c;
    c.handle = handle;
    c.distanceYd = distance;
    c.healthPct = health;
    return c;
}

static bg::BgTargetPick Pick(std::vector<bg::BgTargetCandidate> const& list, bool bound = false, bool hasObjective = false)
{
    bg::BgTargetContext context;
    context.bound = bound;
    context.hasObjective = hasObjective;
    return bg::BgPickTarget(list, context);
}

int main()
{
    CHECK(bg::BgHumanLikeMap(bg::kAbMapId) && bg::BgHumanLikeMap(bg::kAvMapId));
    CHECK(!bg::BgHumanLikeMap(bg::kWsgMapId) && !bg::BgHumanLikeMap(0));
    CHECK(bg::BgHumanDelayMs(13, 499) - bg::BgHumanDelayMs(13, 0) == 499);
    CHECK(bg::BgHumanDelayMs(1, 0) > bg::BgHumanDelayMs(13, 499));
    CHECK(bg::BgHumanDelayMs(1, 499) < 4600);
    bg::BgHumanPause const pause{ 0xffffff00u, 512u };
    CHECK(pause.Pending(255) && !pause.Pending(256));
    CHECK(!bg::BgHumanPause{}.Pending(0));

    {
        bg::BgTargetCandidate const nearby = Enemy(1, 5.0f, 75.0f);
        bg::BgTargetCandidate farther = Enemy(2, 28.0f, 35.0f);
        bg::BgTargetContext context;
        CHECK(bg::BgPickTarget({ nearby, farther }, context).handle == 2);
        context.distanceWeight = bg::BgHumanDistanceWeight(13);
        CHECK(bg::BgPickTarget({ nearby, farther }, context).handle == 2);
        context.distanceWeight = bg::BgHumanDistanceWeight(1);
        CHECK(bg::BgPickTarget({ nearby, farther }, context).handle == 1);
        context.bound = true;
        CHECK(bg::BgPickTarget({ nearby, farther }, context).handle == 2);
        context.bound = false;
        farther.isHealer = true;
        CHECK(bg::BgPickTarget({ nearby, farther }, context).rule == bg::BgTargetRule::Healer);
        farther.isHealer = false;
        farther.hitsOurHealer = true;
        CHECK(bg::BgPickTarget({ nearby, farther }, context).rule == bg::BgTargetRule::Defend);
        farther.objectiveDistanceYd = bg::kBgLeashYd + 1;
        context.hasObjective = true;
        CHECK(bg::BgPickTarget({ nearby, farther }, context).handle == 1);
    }

    // A free midfielder should intercept here, even on the way to a distant objective.
    {
        auto enemy = Enemy(1, 25);
        enemy.objectiveDistanceYd = 100;
        auto intercept = [&](bg::WsgRole role, float distance, bool los, bool bound = false, bool carrying = false)
        {
            enemy.distanceYd = distance;
            enemy.localFight = bg::WsgMayIntercept(role, bound, carrying) && bg::WsgInFightRange(distance, 0, los);
            return Pick({enemy}, false, true).found;
        };
        CHECK(intercept(bg::WsgRole::Midfielder, 25, true));
        CHECK(intercept(bg::WsgRole::Defender, 30, true));
        CHECK(!intercept(bg::WsgRole::Midfielder, 31, true));
        CHECK(!intercept(bg::WsgRole::Carrier, 25, true));
        CHECK(!intercept(bg::WsgRole::Defender, 25, false));
        CHECK(!intercept(bg::WsgRole::Defender, 25, true, false, true));
        CHECK(!bg::WsgMayIntercept(bg::WsgRole::Midfielder, true, false));
        bg::WsgFight fight;
        fight.Start(1, {100, 200, 0});
        fight.Start(1, {120, 200, 0});
        CHECK(!fight.Outside({130, 200, 0}));
        CHECK(fight.Outside({131, 200, 0}));
        CHECK(fight.Outside({100, 225, 20}));
        CHECK(fight.Blocks(1, {120, 200, 0}, {131, 200, 0}));
        CHECK(fight.Blocks(1, {131, 200, 0}, {120, 200, 0}));
        fight.stopped = true;
        CHECK(fight.Blocks(1, {125, 200, 0}, {131, 200, 0}));
        CHECK(!fight.Blocks(2, {125, 200, 0}, {135, 200, 0}));
        CHECK(fight.Engagement(1, {125, 200, 0}, {131, 200, 0}, false, true) == bg::WsgEngage::Refuse);
        CHECK(fight.Engagement(1, {125, 200, 0}, {131, 200, 0}, true, true) == bg::WsgEngage::Standard);
        enemy.isMyAttacker = true;
        CHECK(Pick({enemy}, false, true).found);
        fight.Start(2, {125, 200, 0});
        CHECK(!fight.Blocks(2, {125, 200, 0}, {135, 200, 0}));
    }

    {
        bg::WsgFight fight;
        CHECK(fight.Engagement(1, {}, {25, 0, 0}, false, false) == bg::WsgEngage::Standard);
        CHECK(fight.Engagement(1, {}, {25, 0, 30}, false, true) == bg::WsgEngage::Standard);
        CHECK(fight.Engagement(1, {}, {30, 0, 0}, false, true) == bg::WsgEngage::Local);
        CHECK(fight.Engagement(1, {}, {32, 0, 0}, false, true) == bg::WsgEngage::Standard);
    }

    // The local rule adds opportunities. The usual defence rule can still pick a
    // player attacking our carrier 35 yd away, provided the objective leash allows it.
    {
        bg::WsgFight fight;
        auto enemy = Enemy(3, 35);
        enemy.hitsOurCarrier = true;
        CHECK(fight.Engagement(3, {}, {35, 0, 0}, false, false) == bg::WsgEngage::Standard);
        enemy.objectiveDistanceYd = 40;
        CHECK(Pick({enemy}, false, true).rule == bg::BgTargetRule::Defend);
        enemy.objectiveDistanceYd = 41;
        CHECK(!Pick({enemy}, false, true).found);
        fight.Start(1, {});
        CHECK(fight.Engagement(3, {}, {35, 0, 0}, false, false) == bg::WsgEngage::Standard);
        CHECK(fight.Engagement(1, {}, {35, 0, 0}, false, true) == bg::WsgEngage::Refuse);
        CHECK(fight.Engagement(1, {}, {35, 0, 0}, true, true) == bg::WsgEngage::Standard);
        auto local = Enemy(1, 5, 1);
        local.localFight = true;
        local.objectiveDistanceYd = 100;
        enemy.isFlagCarrier = true;
        CHECK(Pick({local, enemy}, false, true).rule == bg::BgTargetRule::FlagCarrier);
    }

    // An active fight's origin circle applies to another opponent too: outside it is
    // Standard, inside it is Local. A stopped fight blocks only its own opponent.
    {
        bg::WsgFight fight;
        fight.Start(1, {0, 0, 0});
        CHECK(fight.Engagement(2, {29, 0, 0}, {58, 0, 0}, false, true) == bg::WsgEngage::Standard);
        CHECK(fight.Engagement(2, {10, 0, 0}, {20, 0, 0}, false, true) == bg::WsgEngage::Local);
        CHECK(fight.Engagement(1, {25, 0, 0}, {50, 0, 0}, false, true) == bg::WsgEngage::Refuse);
        fight.Stop(100);
        CHECK(fight.Engagement(1, {25, 0, 0}, {50, 0, 0}, false, true) == bg::WsgEngage::Refuse);
        CHECK(fight.Engagement(2, {25, 0, 0}, {50, 0, 0}, false, true) == bg::WsgEngage::Local);
    }

    // The stopped-opponent block expires after ten seconds, including across tick wrap.
    {
        bg::WsgFight fight;
        fight.Start(7, {});
        fight.Stop(0xfffffff0u);
        CHECK(fight.Blocks(7, {}, {1, 0, 0}));
        CHECK(!fight.StoppedExpired(0x0000000fu));
        CHECK(fight.StoppedExpired(0x00002700u));
        CHECK(fight.Blocks(7, {}, {1, 0, 0})); // host clears the expired record
    }

    // Nothing to pick.
    CHECK(!Pick({}).found);

    // The spec's case: the carrier at 35 yd beats a 10 % HP enemy at 10 yd.
    {
        bg::BgTargetCandidate carrier = Enemy(1, 35.0f);
        carrier.isFlagCarrier = true;
        bg::BgTargetPick const pick = Pick({ Enemy(2, 10.0f, 10.0f), carrier });
        CHECK(pick.found && pick.handle == 1 && pick.rule == bg::BgTargetRule::FlagCarrier);
    }
    // 40 yd is the edge of the carrier rule, 41 yd is outside it (the weakest enemy in 30 yd then wins).
    {
        bg::BgTargetCandidate carrier = Enemy(1, 40.0f);
        carrier.isFlagCarrier = true;
        CHECK(Pick({ Enemy(2, 10.0f, 10.0f), carrier }).handle == 1);
        carrier.distanceYd = 41.0f;
        bg::BgTargetPick const pick = Pick({ Enemy(2, 10.0f, 10.0f), carrier });
        CHECK(pick.found && pick.handle == 2 && pick.rule == bg::BgTargetRule::Weakest);
    }

    // An enemy hitting our carrier or one of our healers is taken before an enemy healer and the weakest enemy.
    {
        bg::BgTargetCandidate hitter = Enemy(1, 25.0f);
        hitter.hitsOurCarrier = true;
        bg::BgTargetCandidate healer = Enemy(2, 5.0f);
        healer.isHealer = true;
        bg::BgTargetPick pick = Pick({ Enemy(3, 4.0f, 5.0f), healer, hitter });
        CHECK(pick.found && pick.handle == 1 && pick.rule == bg::BgTargetRule::Defend);
        hitter.hitsOurCarrier = false;
        hitter.hitsOurHealer = true;
        pick = Pick({ Enemy(3, 4.0f, 5.0f), healer, hitter });
        CHECK(pick.handle == 1 && pick.rule == bg::BgTargetRule::Defend);
        hitter.distanceYd = 41.0f;
        CHECK(Pick({ hitter }).found == false);
    }

    // An enemy healer inside 30 yd beats the weakest enemy; at 31 yd it is not taken by that rule.
    {
        bg::BgTargetCandidate healer = Enemy(2, 30.0f);
        healer.isHealer = true;
        bg::BgTargetPick pick = Pick({ Enemy(3, 4.0f, 5.0f), healer });
        CHECK(pick.found && pick.handle == 2 && pick.rule == bg::BgTargetRule::Healer);
        healer.distanceYd = 31.0f;
        CHECK(!Pick({ healer }).found);
        pick = Pick({ Enemy(3, 4.0f, 5.0f), healer });
        CHECK(pick.handle == 3 && pick.rule == bg::BgTargetRule::Weakest);
    }

    // The weakest enemy in 30 yd; a tie in health goes to the nearer one.
    {
        bg::BgTargetPick pick = Pick({ Enemy(1, 20.0f, 80.0f), Enemy(2, 25.0f, 30.0f), Enemy(3, 10.0f, 60.0f) });
        CHECK(pick.found && pick.handle == 2 && pick.rule == bg::BgTargetRule::Weakest);
        pick = Pick({ Enemy(1, 20.0f, 50.0f), Enemy(2, 10.0f, 50.0f) });
        CHECK(pick.handle == 2);
        CHECK(!Pick({ Enemy(1, 31.0f, 1.0f) }).found);
    }

    // My own attacker is the last resort, at any range.
    {
        bg::BgTargetCandidate attacker = Enemy(1, 45.0f);
        attacker.isMyAttacker = true;
        bg::BgTargetPick pick = Pick({ attacker });
        CHECK(pick.found && pick.handle == 1 && pick.rule == bg::BgTargetRule::MyAttacker);
        pick = Pick({ attacker, Enemy(2, 29.0f, 90.0f) });
        CHECK(pick.handle == 2 && pick.rule == bg::BgTargetRule::Weakest);
    }

    // The leash: a chase more than 40 yd from the objective is dropped, the carrier excepted, and someone hitting me is no chase.
    {
        bg::BgTargetCandidate far = Enemy(1, 10.0f, 10.0f);
        far.objectiveDistanceYd = 41.0f;
        CHECK(!Pick({ far }, false, true).found);
        CHECK(Pick({ far }, false, false).found);              // no objective, no leash
        far.objectiveDistanceYd = 40.0f;
        CHECK(Pick({ far }, false, true).found);
        far.objectiveDistanceYd = 200.0f;
        far.isMyAttacker = true;
        CHECK(Pick({ far }, false, true).found);
        far.isMyAttacker = false;
        far.isFlagCarrier = true;
        far.distanceYd = 38.0f;
        CHECK(Pick({ far }, false, true).found);
        // a dropped chase leaves the others
        bg::BgTargetCandidate chase = Enemy(2, 5.0f, 1.0f);
        chase.objectiveDistanceYd = 90.0f;
        bg::BgTargetCandidate near = Enemy(3, 20.0f, 90.0f);
        near.objectiveDistanceYd = 10.0f;
        CHECK(Pick({ chase, near }, false, true).handle == 3);
    }

    // A bound bot assists its human's target first, even before the carrier; a free bot has no human and ignores the mark.
    {
        bg::BgTargetCandidate carrier = Enemy(1, 10.0f);
        carrier.isFlagCarrier = true;
        bg::BgTargetCandidate mark = Enemy(2, 38.0f, 95.0f);
        mark.isMasterTarget = true;
        bg::BgTargetPick pick = Pick({ carrier, mark }, true);
        CHECK(pick.found && pick.handle == 2 && pick.rule == bg::BgTargetRule::MasterTarget);
        pick = Pick({ carrier, mark }, false);
        CHECK(pick.handle == 1 && pick.rule == bg::BgTargetRule::FlagCarrier);
        mark.distanceYd = 41.0f;
        CHECK(Pick({ carrier, mark }, true).handle == 1);
        // a bound bot has no objective leash on its human's target
        mark.distanceYd = 20.0f;
        mark.objectiveDistanceYd = 500.0f;
        CHECK(Pick({ mark }, true, true).found);
    }

    // The carrier rule picks the nearest carrier when two are listed (two flags are never carried by one side, but a stale list may hold both).
    {
        bg::BgTargetCandidate a = Enemy(1, 30.0f);
        a.isFlagCarrier = true;
        bg::BgTargetCandidate b = Enemy(2, 12.0f);
        b.isFlagCarrier = true;
        CHECK(Pick({ a, b }).handle == 2);
    }

    // Trip offsets are stable and idle steps leave room for coordinate rounding.
    for (std::uint32_t guid = 1; guid < 20; ++guid)
    {
        for (std::uint32_t trip = 0; trip < 4; ++trip)
        {
            float const offset = bg::BgHumanOwnLineYd(guid, trip);
            CHECK(std::fabs(offset) >= 3.0f && std::fabs(offset) <= 12.0f);
            CHECK(offset == bg::BgHumanOwnLineYd(guid, trip));
            std::uint32_t const delay = bg::BgHumanIdleWait(guid, trip);
            CHECK(delay >= 8000 && delay <= 25000);
            float x = 0;
            float y = 0;
            float z = 0;
            bg::BgHumanStep(10.0f, 20.0f, 30.0f, guid, trip, x, y, z);
            CHECK(z == 30.0f);
            CHECK(std::hypot(x - 10.0f, y - 20.0f) <= 8.0f);
            CHECK(std::hypot(x - 10.0f, y - 20.0f) >= 2.0f);
            bg::BgHumanStep(-1200.0f, 1500.0f, 42.0f, guid, trip, x, y, z);
            CHECK(z == 42.0f);
            CHECK(std::hypot(x + 1200.0f, y - 1500.0f) <= 8.0f);
        }
    }
    CHECK(bg::BgHumanOwnLineYd(1, 0) != bg::BgHumanOwnLineYd(1, 1));
    {
        float x = 0;
        float y = 0;
        float z = 0;
        bg::BgHumanStep(0.0f, 0.0f, 0.0f, 7, 0, x, y, z);
        float const firstX = x;
        float const firstY = y;
        bg::BgHumanStep(0.0f, 0.0f, 0.0f, 7, 1, x, y, z);
        CHECK(x != firstX || y != firstY);
    }
    {
        bg::BgHumanCall call;
        CHECK(bg::BgHumanCallDue(1, call, 0));
        CHECK(bg::BgHumanCallDue(2, call, 0));
        CHECK(!bg::BgHumanCallDue(3, call, 0));
        CHECK(!bg::BgHumanCallDue(0, call, 0));
        call.lastMs = 0;
        CHECK(!bg::BgHumanCallDue(1, call, 0));
        CHECK(!bg::BgHumanCallDue(1, call, bg::kBgHumanCallCooldownMs - 1));
        CHECK(bg::BgHumanCallDue(1, call, bg::kBgHumanCallCooldownMs));
        call.lastMs = 0xffffff00u;
        CHECK(!bg::BgHumanCallDue(1, call, 0));
        CHECK(bg::BgHumanCallDue(1, call, 0xffffff00u + bg::kBgHumanCallCooldownMs));
    }
    CHECK(bg::kBgHumanCallLine[0] != '\0');

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
