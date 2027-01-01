// Behaviour test of the Warsong Gulch midfield point's ground height (forever/src/host/bg/TbBgWsgMidfield.h), compiled against
// forever/tools/bg_objective_fakes. Build (one line):
//   g++ -std=c++17 -O1 -Wall -Wextra -Iforever/tools/bg_objective_fakes -I. -Iforever/src test_bg_wsg_midfield.cpp -o /tmp/test_bg_wsg_midfield
//
// Cases: the policy's midfield point (the average of the two flag stands, high above the field) reaches the walk with the map's
// ground height; the lookup is cached for the match; a 14 yd incomplete end (inside the 15 yd snap) is accepted; a complete
// route must end near its point and takes its height from that end; a failed direct route searches a ring of ground-checked
// points level with the midpoint ground and takes the first complete route; a refused cached point reopens after the retry
// gate; an invalid or out-of-range ground height falls back to the bot's own position instead of the averaged air height or zero.
#include "host/bg/TbBgWsgMidfield.h"

#include "Map.h"
#include "PathGenerator.h"
#include "Player.h"
#include "Timer.h"

#include "ai/playerbot/policy/bg/WsgObjectivePolicy.h"

#include <cmath>
#include <cstdio>

namespace bg = TortoiseBots::bg;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b) do { ++g_checks; if (std::fabs((a) - (b)) > 0.01f) { ++g_fail; \
    std::printf("FAIL %s:%d: %.3f != %.3f\n", __FILE__, __LINE__, double(a), double(b)); } } while (0)

int main()
{
    // ---- the midfield point from the policy reaches the walk on the ground ----
    {
        bg::WsgObjectiveFacts facts;
        facts.inProgress = true;
        facts.role = bg::WsgRole::Midfielder;
        facts.position = { 510.0f, 0.0f, 310.0f };
        facts.ownFlagStand = { 0.0f, 0.0f, 355.0f };
        facts.enemyFlagStand = { 1000.0f, 0.0f, 342.2f };
        bg::WsgObjective const midpoint = bg::WsgChooseObjective(facts);
        CHECK(midpoint.why == bg::WsgWhy::Midfield);
        CHECK_NEAR(midpoint.point.z, 348.6f);          // the policy averages the tall flag stands

        Player bot;
        bot.x = facts.position.x;
        bot.y = facts.position.y;
        bot.z = facts.position.z;
        bot.map.groundHeight = 308.0f;
        bgtest::script = {};
        bgtest::path = { G3D::Vector3(bot.x, bot.y, bot.z),
            G3D::Vector3(midpoint.point.x, midpoint.point.y, 308.0f) };
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const point = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint.point, facts.position, cache);
        CHECK_NEAR(point.x, midpoint.point.x);
        CHECK_NEAR(point.y, midpoint.point.y);
        CHECK_NEAR(point.z, 308.0f);
        CHECK_NEAR(bot.map.lastHeightZ, midpoint.point.z);
        CHECK_NEAR(bot.map.lastSearchYd, bg::kWsgMidfieldGroundSearchYd);
        CHECK(bot.map.heightLookups == 1);

        // The match's ground lookup is kept: a second bot tick does not call the map again.
        bot.map.groundHeight = 305.0f;
        bg::WsgPoint const cached = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint.point, facts.position, cache);
        CHECK_NEAR(cached.z, 308.0f);
        CHECK(bot.map.heightLookups == 1);
        bgtest::path = {};
    }

    // ---- a complete route must end near its point and takes its height from that end ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bot.map.groundHeight = 308.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };
        bgtest::nowMs = 10000;

        // An end 4 yd away is not the midpoint, and the ring finds no other complete route.
        bgtest::pathCalls = 0;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            if (std::fabs(q.dx - 500.0f) < 0.01f && std::fabs(q.dy) < 0.01f)
            {
                type = PATHFIND_NORMAL;
                points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(504.0f, 0.0f, 308.0f) };
                return true;
            }
            type = PATHFIND_NOPATH;
            return true;
        };
        bg::WsgMidfieldCache farCache;
        bg::WsgPoint const missed = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, farCache);
        CHECK_NEAR(missed.x, midpoint.x);
        CHECK_NEAR(missed.z, 308.0f);
        CHECK(bgtest::pathCalls == 1 + 2 * bg::kWsgMidfieldRingPoints);

        // An end within 3 yd horizontally and 5 yd in height is the point, with the height from the path end.
        bgtest::nowMs += bg::kWsgMidfieldPathRetryMs;
        bgtest::pathCalls = 0;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(502.0f, 0.0f, 311.0f) };
            return true;
        };
        bg::WsgMidfieldCache nearCache;
        bg::WsgPoint const near = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, nearCache);
        CHECK_NEAR(near.x, midpoint.x);
        CHECK_NEAR(near.y, midpoint.y);
        CHECK_NEAR(near.z, 311.0f);
        CHECK(bgtest::pathCalls == 1);
        bgtest::script = {};
    }

    // ---- an incomplete path that stops near the point uses the reachable end on the mesh ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bot.map.groundHeight = 308.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };

        bgtest::pathCalls = 0;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_INCOMPLETE;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(503.0f, 0.0f, 308.0f) };
            return true;
        };
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const snapped = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(snapped.x, 503.0f);
        CHECK_NEAR(snapped.y, 0.0f);
        CHECK_NEAR(snapped.z, 308.0f);
        CHECK(bot.map.heightLookups == 1);
        CHECK(bgtest::pathCalls == 1);

        // The snapped point is cached: no second path or height lookup.
        bgtest::pathCalls = 0;
        bg::WsgPoint const cachedSnap = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(cachedSnap.x, 503.0f);
        CHECK_NEAR(cachedSnap.z, 308.0f);
        CHECK(bot.map.heightLookups == 1);
        CHECK(bgtest::pathCalls == 0);

        // A partial path that ends far from the point is not accepted as the goal.
        Player farBot;
        farBot.x = 510.0f;
        farBot.y = 0.0f;
        farBot.z = 310.0f;
        farBot.map.groundHeight = 308.0f;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_INCOMPLETE;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(520.0f, 0.0f, 308.0f) };
            return true;
        };
        bg::WsgMidfieldCache farCache;
        bg::WsgPoint const kept = bg::WsgMidfieldStepPoint(&farBot, &farBot.map, midpoint, botPosition, farCache);
        CHECK_NEAR(kept.x, 500.0f);
        CHECK_NEAR(kept.y, 0.0f);
        CHECK_NEAR(kept.z, 308.0f);

        // An incomplete end 14 yd from the midpoint is inside the 15 yd snap and is accepted without a ring search.
        bgtest::pathCalls = 0;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_INCOMPLETE;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(500.0f, 14.0f, 308.0f) };
            return true;
        };
        bg::WsgMidfieldCache fourteenCache;
        bg::WsgPoint const fourteen = bg::WsgMidfieldStepPoint(&farBot, &farBot.map, midpoint, botPosition, fourteenCache);
        CHECK_NEAR(fourteen.x, 500.0f);
        CHECK_NEAR(fourteen.y, 14.0f);
        CHECK_NEAR(fourteen.z, 308.0f);
        CHECK(bgtest::pathCalls == 1);
        bgtest::script = {};
    }

    // ---- a failed direct route tries the ground-checked ring and takes the first complete route ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };
        bgtest::nowMs = 10000;
        bgtest::pathCalls = 0;
        bot.map.heightAt = [](float x, float y, float)
        {
            if (x > 509.0f && std::fabs(y) < 0.01f)
                return 0.0f; // east ring points are air or zero and never used
            return 308.0f;
        };
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            if (std::fabs(q.dx - 500.0f) < 0.01f && std::fabs(q.dy) < 0.01f)
            {
                type = PATHFIND_NOPATH;
                return true;
            }
            if (q.dx > 500.0f && q.dy > 1.0f && q.dy < 9.0f)
            {
                type = PATHFIND_NORMAL;
                points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(q.dx, q.dy, q.dz) };
                return true;
            }
            type = PATHFIND_NOPATH;
            return true;
        };
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const ring = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(ring.x, 507.07f);
        CHECK_NEAR(ring.y, 7.07f);
        CHECK_NEAR(ring.z, 308.0f);
        CHECK(bot.map.heightLookups == 4); // midpoint, two rejected east points, then the 45 deg point
        CHECK(bgtest::pathCalls == 2);     // failed direct midpoint, then the complete 45 deg ring route

        // The ring point is cached for the match: no further height or path lookup.
        bgtest::pathCalls = 0;
        bg::WsgPoint const cachedRing = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(cachedRing.x, 507.07f);
        CHECK_NEAR(cachedRing.y, 7.07f);
        CHECK(bot.map.heightLookups == 4);
        CHECK(bgtest::pathCalls == 0);
        bot.map.heightAt = {};
        bgtest::script = {};
    }

    // ---- ring points must be level with the midpoint ground and end near the point they asked for ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };
        bgtest::nowMs = 10000;
        bgtest::pathCalls = 0;
        bot.map.groundHeight = 308.0f;
        bot.map.heightAt = [](float x, float y, float)
        {
            if (x > 509.0f && std::fabs(y) < 0.01f)
                return 325.0f; // 17 yd above the midpoint ground: refused before a path search
            return 308.0f;
        };
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            if (std::fabs(q.dx - 500.0f) < 0.01f && std::fabs(q.dy) < 0.01f)
            {
                type = PATHFIND_NOPATH;
                return true;
            }
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(q.dx, q.dy, q.dz) };
            return true;
        };
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const ring = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(ring.x, 507.07f);
        CHECK_NEAR(ring.y, 7.07f);
        CHECK_NEAR(ring.z, 308.0f);
        CHECK(bgtest::pathCalls == 2); // failed midpoint, then the 45 degree point; the high east point had no search

        // A complete ring route whose actual end is 6 yd above the point is not accepted.
        bgtest::pathCalls = 0;
        bot.map.heightAt = {};
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            if (std::fabs(q.dx - 500.0f) < 0.01f && std::fabs(q.dy) < 0.01f)
            {
                type = PATHFIND_NOPATH;
                return true;
            }
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(q.dx, q.dy, q.dz + 6.0f) };
            return true;
        };
        bg::WsgMidfieldCache highCache;
        bg::WsgPoint const high = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, highCache);
        CHECK_NEAR(high.x, midpoint.x);
        CHECK_NEAR(high.z, 308.0f);
        CHECK(bgtest::pathCalls == 1 + 2 * bg::kWsgMidfieldRingPoints);
        bgtest::script = {};
    }

    // ---- a later bot's refused walk reopens the point search after the retry gate ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };
        bot.map.groundHeight = 308.0f;
        bgtest::nowMs = 10000;
        bgtest::pathCalls = 0;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(500.0f, 0.0f, 308.0f) };
            return true;
        };
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const first = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(first.z, 308.0f);
        CHECK(bgtest::pathCalls == 1);

        // A refused walk clears the cached point and restores the midpoint ground; the retry gate still holds for 5 s.
        bg::WsgMidfieldPointRefused(cache);
        bgtest::nowMs = 12000;
        bgtest::pathCalls = 0;
        bg::WsgPoint const waiting = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(waiting.x, midpoint.x);
        CHECK_NEAR(waiting.y, midpoint.y);
        CHECK_NEAR(waiting.z, 308.0f);
        CHECK(bgtest::pathCalls == 0);

        // After the gate a new search runs and accepts the new endpoint height.
        bgtest::nowMs = 16000;
        bgtest::script = [](bgtest::PathQuery const& q, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(q.sx, q.sy, q.sz), G3D::Vector3(500.0f, 0.0f, 309.0f) };
            return true;
        };
        bg::WsgPoint const reopened = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(reopened.x, midpoint.x);
        CHECK_NEAR(reopened.z, 309.0f);
        CHECK(bgtest::pathCalls == 1);
        bgtest::script = {};
    }

    // ---- a failed route is not cached for the match: retry later, at most every 5 s ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bot.map.groundHeight = 308.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };

        bgtest::nowMs = 10000;
        bgtest::pathCalls = 0;
        bgtest::pathOk = false;
        bgtest::script = {};
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const first = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(first.x, midpoint.x);
        CHECK_NEAR(first.y, midpoint.y);
        CHECK_NEAR(first.z, 308.0f);
        CHECK(bot.map.heightLookups == 1 + 2 * bg::kWsgMidfieldRingPoints);
        CHECK(bgtest::pathCalls == 1 + 2 * bg::kWsgMidfieldRingPoints);

        // Inside the five-second window the ground midpoint is used without another path search.
        bgtest::nowMs = 12000;
        bg::WsgPoint const waiting = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(waiting.x, midpoint.x);
        CHECK_NEAR(waiting.z, 308.0f);
        CHECK(bot.map.heightLookups == 1 + 2 * bg::kWsgMidfieldRingPoints);
        CHECK(bgtest::pathCalls == 1 + 2 * bg::kWsgMidfieldRingPoints);

        // After five seconds another midfielder may ask; a normal route now locks the point for the match.
        bgtest::nowMs = 16000;
        bgtest::pathOk = true;
        bgtest::script = [](bgtest::PathQuery const&, PathType& type, Movement::PointsArray& points)
        {
            type = PATHFIND_NORMAL;
            points = { G3D::Vector3(510.0f, 0.0f, 310.0f), G3D::Vector3(500.0f, 0.0f, 308.0f) };
            return true;
        };
        Player otherBot;
        otherBot.x = 510.0f;
        otherBot.y = 0.0f;
        otherBot.z = 310.0f;
        otherBot.map.groundHeight = 308.0f;
        bg::WsgPoint const normal = bg::WsgMidfieldStepPoint(&otherBot, &otherBot.map, midpoint, botPosition, cache);
        CHECK_NEAR(normal.x, midpoint.x);
        CHECK_NEAR(normal.z, 308.0f);
        CHECK(otherBot.map.heightLookups == 0);
        CHECK(bgtest::pathCalls == 2 + 2 * bg::kWsgMidfieldRingPoints);

        // Once the normal route is known, no later tick runs the path search again.
        bgtest::nowMs = 30000;
        bgtest::pathCalls = 0;
        bgtest::script = {};
        bg::WsgPoint const locked = bg::WsgMidfieldStepPoint(&otherBot, &otherBot.map, midpoint, botPosition, cache);
        CHECK_NEAR(locked.x, midpoint.x);
        CHECK(bgtest::pathCalls == 0);
        bgtest::pathOk = true;
    }

    // ---- an invalid height never reaches the walk as the averaged height or zero ----
    {
        Player bot;
        bot.x = 510.0f;
        bot.y = 0.0f;
        bot.z = 310.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };

        bot.map.groundHeight = INVALID_HEIGHT;
        bg::WsgMidfieldCache cache;
        bg::WsgPoint const invalid = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(invalid.x, botPosition.x);
        CHECK_NEAR(invalid.y, botPosition.y);
        CHECK_NEAR(invalid.z, botPosition.z);
        CHECK(bot.map.heightLookups == 1);

        // The failed answer is cached as well: no map lookup every tick while the point has no floor.
        bot.map.groundHeight = 308.0f;
        bg::WsgPoint const stillInvalid = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, cache);
        CHECK_NEAR(stillInvalid.z, botPosition.z);
        CHECK(bot.map.heightLookups == 1);
    }

    // ---- a zero or out-of-search-range height is invalid too ----
    {
        Player bot;
        bot.z = 310.0f;
        bg::WsgPoint const midpoint = { 500.0f, 0.0f, 348.6f };
        bg::WsgPoint const botPosition = { bot.x, bot.y, bot.z };
        bot.map.groundHeight = 0.0f;
        bg::WsgMidfieldCache zeroCache;
        bg::WsgPoint const zero = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, zeroCache);
        CHECK_NEAR(zero.z, botPosition.z);

        bot.map.groundHeight = 100.0f;                 // far below the field, outside the search
        bg::WsgMidfieldCache farCache;
        bg::WsgPoint const far = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, farCache);
        CHECK_NEAR(far.z, botPosition.z);

        bot.map.groundHeight = 400.0f;                 // above the averaged stands: not the field
        bg::WsgMidfieldCache aboveCache;
        bg::WsgPoint const above = bg::WsgMidfieldStepPoint(&bot, &bot.map, midpoint, botPosition, aboveCache);
        CHECK_NEAR(above.z, botPosition.z);
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
