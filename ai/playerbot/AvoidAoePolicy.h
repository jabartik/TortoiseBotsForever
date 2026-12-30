#pragma once

// Pure decision rules for POS-2 (proactive AoE avoidance).
// Ported donor behaviour (mod-playerbots @ 79bd4281):
//   AvoidAoeAction::Execute (3-case sensor: dynobj aura, trap GO,
//     trigger NPC) + BestPositionForMeleeToFlee /
//     BestPositionForRangedToFlee (strafe-first, stay-in-range) +
//     MaxAoeAvoidRadius cap.
// Donor shape kept: radius cap 15yd; melee strafes +-90 degrees off the
// angle to the target first (non-strict), straight away only when tanking
// or as fallback; ranged strafes +-90 degrees off the angle to the target
// first, then straight away from the target, then straight away from the
// hazard. Strict candidates (the straight-line ones) must keep the bot in
// its combat band: melee stays within TooClose reach of the target, ranged
// stays inside the TooClose..Spell band.
// Adapted: callers own game state (positions, LoS, path, aggro checks via
// FindStep); this header owns the candidate ordering and the band tests so
// the rules stay testable in tools/test_avoid_aoe_policy.cpp.
// No core includes.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace ai
{
    // Donor radius cap: hazards bigger than this are not dodged by stepping.
    constexpr float kMaxAoeAvoidRadiusYd = 15.0f;

    // Trap discovery range: wide enough that a held destination can be checked
    // against the fire around it, not only the fire under the bot (max(30 yd,
    // the largest supported hazard + 15 yd)).
    constexpr float kTrapScanRangeYd = 30.0f;

    // A retry step for a fire wider than the escape step (which is capped at
    // the flee distance).
    constexpr float kAoeFallbackStepYd = 12.0f;

    // The widened last-resort search: a full ring of headings at a third, wider
    // step, for the fires the ordered candidate list misses.
    constexpr float kAoeFallbackWideStepYd = 20.0f;
    constexpr int kAoeFallbackHeadings = 16;

    // Trap hazard radius. A trap GO's data2 radius (10 yd on Zul'Gurub's Inferno
    // 177764) is the activation radius, not the reach of its spell: Flames 19628
    // is school damage at the source with SpellRadius index 8 = 5 yd. A step out
    // and a walk back in use the spell's own circle plus this margin, so the
    // no-go zone is where the spell hits, not the whole trap trigger.
    constexpr float kTrapHazardMarginYd = 2.0f;

    inline float TrapHazardRadius(float spellRadiusYd, float trapRadius)
    {
        return spellRadiusYd > 0.0f ? spellRadiusYd + kTrapHazardMarginYd : trapRadius;
    }

    // A trap object that casts without a break and hurts nobody: 176211 Cannonball (spell 17278 Cannon Fire) among Cannon Master
    // Willey's riflemen in Stratholme, 1580 casts without a hit (30 December 2026). Tank and melee fight the riflemen there, so they
    // do not step out of its circle: with the stepping the riflemen lived for minutes and the healer ran dry. For healers and casters
    // it stays a no-go zone, because it lies in the riflemen's crossfire.
    inline bool HarmlessTrapForMelee(std::uint32_t entry, bool melee) { return melee && entry == 176211; }

    constexpr std::uint32_t kSludgeAuraSpell = 22638;
    constexpr std::uint32_t kSludgeCloudSpell = 21070;
    constexpr std::uint32_t kCreepingSludgeEntry = 12222;

    // Poison Shock deals 180–220 every 2 s and Noxious Cloud deals 150 every second.
    constexpr bool MaraudonSludgeHazard(std::uint32_t map, std::uint32_t spell)
    {
        return map == 349 && (spell == kSludgeAuraSpell || spell == kSludgeCloudSpell);
    }

    constexpr bool MaraudonSludgeEnemy(std::uint32_t entry) { return entry == kCreepingSludgeEntry || entry == 12221; }

    constexpr float kAoeFlatDzYd = 5.0f; // a flat circle more than this above or below is another floor's

    // A damaging ground effect as plain numbers (a trap GO's spell circle, a
    // damaging dynamic object). Centre to centre in 3D; `flat`: on the floor, the core's measure for a ground cloud.
    struct AoeHazardCircle
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float radius = 0.0f;
        // The spell that lays the hazard, or 0 when unknown.
        unsigned spellId = 0;
        // Its caster is a friend of the reader (a dynamic object or ring a friendly creature or player laid). Only the run's hazard rest
        // reads it (an own side's effect never holds a rest); no circle test does.
        bool friendlyCaster = false;
        // The effect's own radius, without this bot's reach (InsideAoeEffect); 0: `radius` is that already.
        float effectRadius = 0.0f;
        // #1265 (TortoiseBots.Run.HazardWalkOutFirm): the core ticks a ground cloud by the distance on the floor, whatever the height
        // within one level, and a landing keeps landOutYd more than that.
        bool flat = false;
        float landOutYd = 0.0f;
        float contactRadius = 0.0f; // The landing margin can expand radius while the aura lingers.
        bool corpseCloud = false;
        bool affectsBot = false;
        float flatDzYd = kAoeFlatDzYd;
    };

    inline float AoeHazardDistance(const AoeHazardCircle& hazard, float x, float y, float z)
    {
        float const dx = hazard.x - x, dy = hazard.y - y, dz = hazard.z - z;
        if (!hazard.flat)
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        return std::fabs(dz) > hazard.flatDzYd ? 1000.0f : std::sqrt(dx * dx + dy * dy);
    }

    // #1265 the aura is the truth (Scholomance 2026-12-24: two stood poisoned 20 s at a spot the circle called clear). While the bot
    // has the cloud's aura, and for a second after, the circle reaches to the landing distance; still poisoned and standing
    // kAoeStillPoisonedMs, past where he stands, so the next landing lies further out.
    constexpr float kAoeLandOutYd = 1.5f;
    constexpr std::uint32_t kAoeAuraGoneMs = 1000;
    constexpr std::uint32_t kAoeStillPoisonedMs = 1500;
    struct AoeAuraClock
    {
        std::uint32_t auraMs = 0, stillMs = 0; // the last aura seen; since when he stands (poisoned)
        float x = 0.0f, y = 0.0f;
    };
    inline void AoeFloorCircle(AoeHazardCircle& circle, AoeAuraClock& clock, bool hasAura, float x, float y, std::uint32_t nowMs)
    {
        circle.flat = true;
        circle.contactRadius = circle.radius;
        if (hasAura)
            clock.auraMs = nowMs ? nowMs : 1u;
        bool const poisoned = clock.auraMs && static_cast<std::uint32_t>(nowMs - clock.auraMs) < kAoeAuraGoneMs;
        if (!poisoned || std::fabs(x - clock.x) > 0.5f || std::fabs(y - clock.y) > 0.5f)
        {
            clock.x = x;
            clock.y = y;
            clock.stillMs = nowMs;
        }
        if (!poisoned)
        {
            circle.landOutYd = kAoeLandOutYd;
            return;
        }
        float const dist = std::sqrt((circle.x - x) * (circle.x - x) + (circle.y - y) * (circle.y - y));
        float const base = circle.radius;
        circle.radius = base + kAoeLandOutYd;
        circle.landOutYd = 0.0f;
        if (static_cast<std::uint32_t>(nowMs - clock.stillMs) >= kAoeStillPoisonedMs && dist < base + 6.0f)
            circle.radius = std::max(circle.radius, dist + kAoeLandOutYd);
    }

    // Implicit target pair of an effect that hits enemies around its source
    // (Flames 19628: CASTER_SRC + ENEMY_AOE_AT_SRC_LOC).
    constexpr int kAoeAtSourceTargetA = 22;
    constexpr int kAoeAtSourceTargetB = 15;

    // The escape hold also applies in a player-led dungeon. A config line overrides the default everywhere.
    inline bool AoeKeepLandingOn(bool value, bool lineSet, bool run, bool raid, bool playerLedDungeon = false)
    {
        return lineSet ? value : (run || playerLedDungeon) && !raid;
    }

    // The core's area test (WorldObjectSpellAreaTargetCheck -> IsInRange2d) reaches a unit whose centre is within the effect's
    // radius plus its own combat reach, so a circle without it calls a bot clear that still takes every tick.
    inline float AoeCircleRadius(float effectRadiusYd, float combatReachYd, bool bodyReach)
    {
        return bodyReach ? effectRadiusYd + combatReachYd : effectRadiusYd;
    }

    inline AoeHazardCircle CreaturePulseCircle(float x, float y, float z, float radius, float combatReach)
    {
        AoeHazardCircle circle{x, y, z, AoeCircleRadius(radius, combatReach, true)};
        circle.flat = true;
        circle.flatDzYd = radius;
        return circle;
    }

    inline bool InsideAoeHazard(const AoeHazardCircle& hazard, float x, float y, float z)
    {
        return hazard.radius > 0.0f && AoeHazardDistance(hazard, x, y, z) < hazard.radius;
    }

    // Whether the straight walk from (fx, fy, fz) to (tx, ty) enters a circle, or goes deeper into one it starts in. A walk that only
    // leads away from the centre is no crossing. A circle more than kAoeWalkFloorDzYd above or below the walker is another floor's.
    constexpr float kAoeWalkFloorDzYd = 5.0f;
    inline bool AoeWalkCrosses(std::vector<AoeHazardCircle> const& hazards, float fx, float fy, float fz, float tx, float ty)
    {
        float const dx = tx - fx, dy = ty - fy;
        float const squared = dx * dx + dy * dy;
        for (AoeHazardCircle const& h : hazards)
        {
            if (h.radius <= 0.0f || std::fabs(h.z - fz) > kAoeWalkFloorDzYd)
                continue;
            float const t = squared > 0.0f ? std::max(0.0f, std::min(1.0f, ((h.x - fx) * dx + (h.y - fy) * dy) / squared)) : 0.0f;
            float const nx = fx + dx * t - h.x, ny = fy + dy * t - h.y;
            float const nearest = std::sqrt(nx * nx + ny * ny);
            float const start = std::sqrt((fx - h.x) * (fx - h.x) + (fy - h.y) * (fy - h.y));
            if (nearest < h.radius && nearest < start - 0.5f)
                return true;
        }
        return false;
    }

    // #1265 a spot past a ledge row's line, for a member with no landing on his side: the line serves against sleeping packs, not
    // against life. `free`: a walk to it exists, it is clear of every effect and neither it nor the way wakes anybody.
    struct AoeLineExit
    {
        float x, y, z, walkYd;
        bool free;
        bool trail = false; // a point of the bot's own way: AoeTrailWalks judges it first
    };
    constexpr float kAoeLineExitDzYd = 3.0f;
    inline int AoeLineExitPick(std::vector<AoeLineExit> const& spots, float fromZ)
    {
        int best = -1;
        for (std::size_t i = 0; i < spots.size(); ++i)
            if (spots[i].free && std::fabs(spots[i].z - fromZ) <= kAoeLineExitDzYd &&
                (best < 0 || spots[i].walkYd < spots[static_cast<std::size_t>(best)].walkYd))
                best = static_cast<int>(i);
        return best;
    }

    // #1265 a step out of a ground effect in a run is judged from the fight (Scholomance 2026-12-24: steps judged from the last landing
    // drifted a tank and two others into sleeping packs). Of the spots within limitYd of the anchor: a walk that crosses no other
    // cloud first, then the shortest walk; `free` is asked in that order. -1: none within this limit (the caller widens it).
    constexpr float kAoeTankAnchorYd = 8.0f;   // melee and tank
    constexpr float kAoeRangedAnchorYd = 20.0f; // ranged and healer, and the second try of the others
    constexpr int kAoeStepPathQueries = 6;      // path reads of one try of the anchored search (every member in a cloud runs it)
    constexpr int kAoeStepPathQueriesTotal = 18; // ... and of one decision: its three tries
    // Each try has its own reads, so failed near paths never starve the 20 yd try.
    struct AoeQueryBudget
    {
        int attempt = 0, total = 0;
        void NextTry() { attempt = 0; }
        bool Take()
        {
            if (attempt >= kAoeStepPathQueries || total >= kAoeStepPathQueriesTotal)
                return false;
            ++attempt;
            ++total;
            return true;
        }
    };
    // #1265 a point of the bot's own way may be near on the map and a long walk off (up a ramp, round a wall): it lies on the bot's
    // floor, its walk is at most the cloud's radius and kAoeTrailWalkExtraYd, and a tank takes none farther from his anchor than
    // kAoeTankAnchorYd. One decision reads at most kAoeTrailPathQueries paths for them and keeps each.
    constexpr float kAoeTrailWalkExtraYd = 12.0f;
    constexpr std::size_t kAoeTrailPathQueries = 4;
    struct AoeTrailWalks
    {
        float botX = 0.0f, botY = 0.0f, botZ = 0.0f, anchorX = 0.0f, anchorY = 0.0f;
        float radius = 0.0f;
        bool tank = false;
        std::vector<std::pair<std::size_t, float>> read; // point, walk in yards (-1: no path)
        // The walk to point i of the way, -1: no candidate. `path()` reads it: its length, -1 without one.
        template <class Spot, class Path>
        float Of(std::size_t i, Spot const& spot, Path path, std::size_t reads = kAoeTrailPathQueries)
        {
            float const maxYd = radius + kAoeTrailWalkExtraYd;
            float const dx = spot.x - botX, dy = spot.y - botY;
            float const ax = spot.x - anchorX, ay = spot.y - anchorY;
            if (std::fabs(spot.z - botZ) > kAoeLineExitDzYd || std::sqrt(dx * dx + dy * dy) > maxYd ||
                (tank && std::sqrt(ax * ax + ay * ay) > kAoeTankAnchorYd))
                return -1.0f;
            float yd = -1.0f;
            auto const kept = std::find_if(read.begin(), read.end(),
                [&](std::pair<std::size_t, float> const& one) { return one.first == i; });
            if (kept != read.end())
                yd = kept->second;
            else if (read.size() < reads)
            {
                yd = path();
                read.push_back({ i, yd });
            }
            return yd <= maxYd ? yd : -1.0f;
        }
    };
    // A way's length, point to point.
    template <class Way>
    inline float AoeWayLength(Way const& way)
    {
        float yd = 0.0f;
        for (std::size_t i = 1; i < way.size(); ++i)
        {
            float const dx = way[i].x - way[i - 1].x, dy = way[i].y - way[i - 1].y, dz = way[i].z - way[i - 1].z;
            yd += std::sqrt(dx * dx + dy * dy + dz * dz);
        }
        return yd;
    }
    // `walk(i)` of a trail spot: its walk, -1: no candidate. It ranks by that walk, any other spot by the straight line.
    template <class Free, class Crosses, class Walk>
    inline int AoeTankSpotPick(std::vector<AoeLineExit> const& spots, float anchorX, float anchorY, float botX, float botY, float limitYd,
        Free free, Crosses crosses, Walk walk)
    {
        std::vector<std::pair<std::pair<int, float>, std::size_t>> order;
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            float const ax = spots[i].x - anchorX, ay = spots[i].y - anchorY;
            if (std::sqrt(ax * ax + ay * ay) > limitYd)
                continue;
            float const dx = spots[i].x - botX, dy = spots[i].y - botY;
            order.push_back({ { crosses(i) ? 1 : 0, std::sqrt(dx * dx + dy * dy) }, i });
        }
        std::vector<bool> walked(spots.size(), false);
        while (!order.empty())
        {
            auto const at = std::min_element(order.begin(), order.end());
            auto const next = *at;
            order.erase(at);
            std::size_t const i = next.second;
            if (spots[i].trail && !walked[i])
            {
                walked[i] = true;
                float const yd = walk(i); // never shorter than the straight line it stood in the order with
                if (yd >= 0.0f)
                    order.push_back({ { next.first.first, yd }, i });
                continue;
            }
            if (free(i))
                return static_cast<int>(i);
        }
        return -1;
    }
    // Without a way of the bot's own among the spots.
    template <class Free, class Crosses>
    inline int AoeTankSpotPick(std::vector<AoeLineExit> const& spots, float anchorX, float anchorY, float botX, float botY, float limitYd,
        Free free, Crosses crosses)
    {
        return AoeTankSpotPick(spots, anchorX, anchorY, botX, botY, limitYd, free, crosses, [](std::size_t) { return -1.0f; });
    }

    // The effect's own circle: whether a unit that is not this bot (his target) stands in it. `radius` carries this bot's reach.
    inline bool InsideAoeEffect(AoeHazardCircle hazard, float x, float y, float z)
    {
        if (hazard.effectRadius > 0.0f)
            hazard.radius = hazard.effectRadius;
        return InsideAoeHazard(hazard, x, y, z);
    }

    // Where a move towards a unit stops: the unit's centre moved toward the
    // bot by the action's stop range (melee reach, spell/heal range). Judging
    // the centre holds a reach whose target stands in fire although the bot
    // stops at its edge; the clamp keeps the point from passing the bot.
    struct AoePoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    inline AoePoint ReachEndpoint(float targetX, float targetY, float targetZ, float botX, float botY, float botZ,
        float stopRange)
    {
        float const dx = botX - targetX;
        float const dy = botY - targetY;
        float const dz = botZ - targetZ;
        float const distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (stopRange <= 0.0f || distance <= 0.0f)
            return AoePoint{targetX, targetY, targetZ};
        if (stopRange >= distance)
            return AoePoint{botX, botY, botZ};
        float const scale = stopRange / distance;
        return AoePoint{targetX + dx * scale, targetY + dy * scale, targetZ + dz * scale};
    }

    // A step-out landing as plain numbers.
    struct AoeLanding
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        std::size_t route = 0;      // the caller's index of the route scored for it (a mine's)
        float exitYd = 0.0f;        // the walk to leave the effect (AvoidAoePackGuard); 0 for every landing without it
        bool nearIdle = false;      // within aggro range of an enemy nobody has pulled (read without AvoidAoePackGuard)
        bool skipCreatureGuard = false;
    };

    // A step-out's landing must clear every damaging circle, not only the one it
    // leaves: the next fire is usually beside the one under the bot.
    inline bool LandingInsideHazard(const std::vector<AoeHazardCircle>& hazards, float x, float y, float z,
        bool hostileOnly = false)
    {
        for (AoeHazardCircle hazard : hazards)
        {
            if (hostileOnly && hazard.friendlyCaster)
                continue;
            hazard.radius += hazard.landOutYd; // no landing just at the edge of a ground cloud
            if (InsideAoeHazard(hazard, x, y, z))
                return true;
        }
        return false;
    }

    enum class CloudWalk { Allow, Refuse, FindMeleePoint };

    inline bool CloudWalkAppliesTo(bool healer) { return !healer; }

    inline float CloudContactRadius(AoeHazardCircle const& cloud)
    {
        return cloud.contactRadius > 0.0f ? cloud.contactRadius : cloud.radius;
    }

    inline bool CloudWalkEnters(bool rule, const std::vector<AoeHazardCircle>& clouds, AoePoint from, AoePoint to)
    {
        return rule && LandingInsideHazard(clouds, to.x, to.y, to.z, true) &&
            std::none_of(clouds.begin(), clouds.end(), [&](AoeHazardCircle const& cloud)
            {
                return !cloud.friendlyCaster &&
                    AoeHazardDistance(cloud, from.x, from.y, from.z) < CloudContactRadius(cloud);
            });
    }

    inline bool CorpseCloudWalkEnters(std::vector<AoeHazardCircle> const& clouds, AoePoint from, AoePoint to)
    {
        return std::any_of(clouds.begin(), clouds.end(), [&](AoeHazardCircle cloud)
        {
            if (!cloud.corpseCloud || cloud.friendlyCaster ||
                AoeHazardDistance(cloud, from.x, from.y, from.z) < CloudContactRadius(cloud))
                return false;
            cloud.radius += cloud.landOutYd;
            return InsideAoeHazard(cloud, to.x, to.y, to.z);
        });
    }

    inline CloudWalk CloudWalkFor(bool enters, bool tankFighting,
        const std::vector<AoeHazardCircle>& clouds, AoePoint target, float reach)
    {
        if (!enters || tankFighting)
            return CloudWalk::Allow;
        if (reach <= 0.0f)
            return CloudWalk::Refuse;
        for (AoeHazardCircle const& cloud : clouds)
            if (!cloud.friendlyCaster && InsideAoeEffect(cloud, target.x, target.y, target.z) &&
                AoeHazardDistance(cloud, target.x, target.y, target.z) + reach <= CloudContactRadius(cloud))
                return CloudWalk::Allow;
        return CloudWalk::FindMeleePoint;
    }

    template <class InSight>
    inline bool CloudFollowInReachAndSight(AoePoint spot, AoePoint leader, float reach, InSight inSight)
    {
        return std::hypot(spot.x - leader.x, spot.y - leader.y, spot.z - leader.z) <= reach && inSight(spot);
    }

    template <class Usable>
    inline std::optional<AoePoint> CloudFollowStopOnSegment(const std::vector<AoeHazardCircle>& clouds,
        AoePoint from, AoePoint to, Usable usable)
    {
        constexpr float sampleSpacing = 0.5f;
        float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
        float const length = std::hypot(dx, dy, dz);
        int const steps = static_cast<int>(std::ceil(length / sampleSpacing));
        AoePoint lastClear = from;
        for (int step = 1; step <= steps; ++step)
        {
            float const fraction = float(step) * sampleSpacing / length;
            AoePoint const point = step == steps ? to :
                AoePoint{from.x + dx * fraction, from.y + dy * fraction, from.z + dz * fraction};
            if (LandingInsideHazard(clouds, point.x, point.y, point.z, true))
                return lastClear;
            if (usable(point))
                return point;
            lastClear = point;
        }
        return std::nullopt;
    }

    template <class TryPoint>
    inline bool FindCloudMeleePoint(const std::vector<AoeHazardCircle>& clouds, AoePoint target, AoePoint goal,
        float reach, TryPoint tryPoint)
    {
        for (AoeHazardCircle cloud : clouds)
        {
            cloud.radius += cloud.landOutYd;
            if (cloud.friendlyCaster || !InsideAoeHazard(cloud, goal.x, goal.y, goal.z))
                continue;
            float const away = std::atan2(target.y - cloud.y, target.x - cloud.x);
            constexpr float halfPi = 1.5707963268f;
            constexpr float offsets[] = {0.0f, halfPi, -halfPi, 2.0f * halfPi};
            for (float offset : offsets)
            {
                float const angle = away + offset;
                float const radius = reach * 0.99f;
                AoePoint const point{target.x + radius * std::cos(angle), target.y + radius * std::sin(angle), target.z};
                if (!LandingInsideHazard(clouds, point.x, point.y, point.z, true) && tryPoint(point))
                    return true;
            }
            break;
        }
        return false;
    }

    // Heading ring for the widened last-resort search: evenly spaced headings
    // all round the bot, so a fire the ordered candidate list steps the bot
    // past cannot wedge the bot in place.
    inline void AoeFallbackHeadings(float* out)
    {
        constexpr float twoPi = 6.2831853072f;
        for (int i = 0; i < kAoeFallbackHeadings; ++i)
            out[i] = twoPi * float(i) / float(kAoeFallbackHeadings);
    }

    // The widened search's pick: the landing with the shortest exit (all equal
    // without AvoidAoePackGuard), then the first in search order (nearest step
    // first, then heading), that clears every damaging circle and the circle
    // being stepped out of. -1 when every candidate stands in fire - the caller
    // then stays put; a landing in the next fire is not an escape from this one.
    inline int ChooseClearAoeLanding(const std::vector<AoeHazardCircle>& hazards, const AoeHazardCircle& current,
        const AoeLanding* landings, int count, bool idleLast = false)
    {
        int best = -1;
        for (int i = 0; i < count; ++i)
        {
            if (best >= 0)
            {
                // `idleLast`: a landing by an idle pack only when no other is clear.
                if (idleLast && landings[i].nearIdle != landings[best].nearIdle)
                {
                    if (landings[i].nearIdle)
                        continue;
                }
                // Shorter by half a yard, or not at all: the 6, 12 and 20 yd steps of one heading leave at the same yard.
                else if (!(landings[i].exitYd + 0.5f < landings[best].exitYd))
                    continue;
            }
            if (!InsideAoeHazard(current, landings[i].x, landings[i].y, landings[i].z) &&
                !LandingInsideHazard(hazards, landings[i].x, landings[i].y, landings[i].z))
                best = i;
        }
        return best;
    }

    // How a picked landing's dispatch ended: OverLine = refused by a ledge line (the path the launch got was rewritten across it);
    // NotLaunched = the core dropped the walk (Launch() returned 0) where only a launched step counts.
    enum class AoeDispatch { Moved, Refused, OverLine, NotLaunched, Postponed };
    constexpr float kAoeLineShortStepsYd[2] = { 3.0f, 6.0f };
    constexpr int kAoeLineDispatchTries = 3;            // picks of one ring refused over the line before it is given up
    constexpr int kAoeLineRefusedTries = 5;             // with a line: picks the move refused outright before the search gives up
    constexpr float kAoeLineRefusedApartYd = 5.0f;      // ... and landings this near a refused one are left out with it

    // The widened search: `collect(stepYd, landings)` adds one ring, `dispatch(landing)` walks a pick (ChooseClearAoeLanding).
    // Without a ledge line (`lineLeftOut` false and no OverLine) it is one ring of the three steps and one pick. A pick refused over
    // the line gives way to the next, at most kAoeLineDispatchTries a ring. When the line left landings out and none was walked, the
    // ring is searched again at the short steps (a mine's too: `collect` puts them through the same exit checks).
    // A pick the move refuses for another reason ends a search without a line. With one, the next pick is taken on another side
    // (at most kAoeLineRefusedTries): the refusal says nothing of the other sides, and staying in the effect kills (#1265). Those
    // extra sides take a landing by an idle pack last; under AvoidAoePackGuard `collect` and the dispatch refuse it anyway.
    template <class Collect, class Dispatch>
    inline bool AoeRingSearch(const std::vector<AoeHazardCircle>& hazards, const AoeHazardCircle& current, const float (&steps)[3],
        bool& lineLeftOut, Collect collect, Dispatch dispatch)
    {
        std::vector<AoeLanding> landings;
        std::optional<AoeLanding> postponed;
        int refused = 0;
        for (int ring = 0; ring < 2; ++ring)
        {
            if (ring == 1 && !lineLeftOut)
                break;
            landings.clear();
            if (ring == 0)
                for (float stepYd : steps)
                    collect(stepYd, landings);
            else
                for (float stepYd : kAoeLineShortStepsYd)
                    collect(stepYd, landings);
            for (int tries = 0; tries < kAoeLineDispatchTries;)
            {
                int const pick = ChooseClearAoeLanding(hazards, current, landings.data(), int(landings.size()), refused > 0);
                if (pick < 0)
                    break;
                AoeDispatch const result = dispatch(landings[pick]);
                if (result == AoeDispatch::Moved)
                    return true;
                if (result == AoeDispatch::Refused)
                {
                    if (!lineLeftOut || ++refused >= kAoeLineRefusedTries)
                        return false;
                    AoeLanding const no = landings[pick];
                    for (std::size_t i = landings.size(); i > 0; --i)
                    {
                        float const dx = landings[i - 1].x - no.x, dy = landings[i - 1].y - no.y;
                        if (dx * dx + dy * dy <= kAoeLineRefusedApartYd * kAoeLineRefusedApartYd)
                            landings.erase(landings.begin() + (i - 1));
                    }
                    continue;
                }
                if (result == AoeDispatch::OverLine)
                    lineLeftOut = true;
                if (result == AoeDispatch::Postponed && !postponed)
                    postponed = landings[pick];
                landings.erase(landings.begin() + pick);
                tries += result != AoeDispatch::Postponed;
            }
        }
        if (!postponed)
            return false;
        postponed->skipCreatureGuard = true;
        return dispatch(*postponed) == AoeDispatch::Moved;
    }

    // The trap hold (the avoid_cast CastHoldsMove shape): a move whose destination
    // lies in a damaging circle is held, so a bot does not walk back into fire it
    // stepped out of. Not the step-out itself and not a move whose target is the
    // bot.
    inline bool HazardsHoldMove(bool isWalkOut, bool targetIsSelf, bool hasDestination, float x, float y, float z,
                                const std::vector<AoeHazardCircle>& hazards)
    {
        if (isWalkOut || targetIsSelf || !hasDestination)
            return false;
        return LandingInsideHazard(hazards, x, y, z);
    }

    // AiPlayerbot.AvoidAoePackGuard (#1265): the step out of a ground effect neither lands by nor walks past a pack nobody has
    // pulled. Every distance is the sleeper's real wake range (AggroWakeRangeYd, read by the caller) plus the margin.
    constexpr float kAoePackMarginYd = 2.0f;
    constexpr float kAoePackFloorDzYd = 6.0f;    // a sleeper farther above or below is on another floor
    constexpr float kAoePackSampleYd = 3.0f;     // the way is judged every this many yards
    constexpr float kAoePackTrailBackYd = 30.0f; // how far back along its own trail a bot goes when no heading is free
    constexpr unsigned kAoePackRetryMs = 1000;   // a search that found nothing is not repeated sooner

    // A step out on a row with a ledge line that found no way (#1265): tried again after kAoePackRetryMs for the first
    // kAoeStayQuickTries, then every kAoeStaySlowRetryMs, for a search costs some two hundred path reads.
    constexpr int kAoeStayQuickTries = 3;
    constexpr unsigned kAoeStaySlowRetryMs = 3000;
    constexpr unsigned kAoeStayResetMs = 10000;  // a failure this long after the last one starts the count again
    struct AoeStayClock
    {
        std::uint32_t atMs = 0;
        int fails = 0;
    };
    inline void AoeStayNote(AoeStayClock& clock, bool moved, std::uint32_t nowMs)
    {
        if (moved)
        {
            clock = AoeStayClock();
            return;
        }
        bool const again = clock.fails > 0 && std::uint32_t(nowMs - clock.atMs) < kAoeStayResetMs;
        clock.fails = !again ? 1 : clock.fails > kAoeStayQuickTries ? clock.fails : clock.fails + 1;
        clock.atMs = nowMs;
    }
    inline bool AoeStayBackedOff(AoeStayClock const& clock, std::uint32_t nowMs)
    {
        return clock.fails > 0 && std::uint32_t(nowMs - clock.atMs) <
            (clock.fails > kAoeStayQuickTries ? kAoeStaySlowRetryMs : kAoePackRetryMs);
    }

    // Whether the engine stops a walk when it PICKS the step out, before anything is searched. Not on a row with a ledge line:
    // the step may find no way there, and the walk under way (the run's own walk out of the effect) goes on. A step that
    // launches replaces it.
    inline bool AoeStepStopsAtPick(bool ledgeStepArmed)
    {
        return !ledgeStepArmed;
    }

    struct AoeSleeper
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float wakeYd = 0.0f; // 0: it never wakes by itself
        float upYd = kAoePackFloorDzYd;
    };

    // Mines and creature keep-outs have their own picks, which the key does not change.
    inline bool AoePackGuardOn(bool key, bool mine, bool keepout)
    {
        return key && !mine && !keepout;
    }

    inline float AoePointDistance(float ax, float ay, float az, float bx, float by, float bz)
    {
        float const dx = ax - bx, dy = ay - by, dz = az - bz;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // #1265 a step out never ends nearer to a sleeping pack than its aggro radius and kAoeStepSleeperYd, whatever it sees from there
    // (Scholomance 2026-12-24: the steps took a rogue and a hunter yard by yard into the west pack). Farther from it than where he
    // stands is no harm.
    constexpr float kAoeStepSleeperYd = 5.0f;
    inline bool AoeEndNearSleeper(std::vector<AoeSleeper> const& sleepers, AoePoint const& from, AoePoint const& end,
        float marginYd = kAoeStepSleeperYd)
    {
        for (AoeSleeper const& s : sleepers)
        {
            if (s.wakeYd <= 0.0f || std::fabs(end.z - s.z) > s.upYd)
                continue;
            float const after = AoePointDistance(end.x, end.y, end.z, s.x, s.y, s.z);
            if (after < s.wakeYd + marginYd &&
                after < AoePointDistance(from.x, from.y, from.z, s.x, s.y, s.z) - 0.5f)
                return true;
        }
        return false;
    }

    // Whether standing at `p` wakes a sleeper the bot at `from` is not already as near to: a bot inside a margin may walk out
    // of it, never deeper (half a yard of slack outside the wake range only, so that repeated steps cannot creep into it).
    // `sees(index, p)` is the sleeper's sight of the point, asked only for one near enough.
    template <class Sees>
    inline bool AoePointWakes(std::vector<AoeSleeper> const& sleepers, AoePoint const& from, AoePoint const& p, Sees sees,
        float marginYd)
    {
        for (std::size_t i = 0; i < sleepers.size(); ++i)
        {
            AoeSleeper const& s = sleepers[i];
            if (s.wakeYd <= 0.0f || std::fabs(p.z - s.z) > s.upYd)
                continue;
            float const dist = AoePointDistance(p.x, p.y, p.z, s.x, s.y, s.z);
            float const slack = dist >= s.wakeYd ? 0.5f : 0.01f;
            if (dist >= s.wakeYd + marginYd || !sees(i, p))
                continue;
            // No nearer than the bot stands is no harm only from a mob that sees him there and could reach that height:
            // round a corner, or from a ledge above it, it is news.
            if (dist >= AoePointDistance(from.x, from.y, from.z, s.x, s.y, s.z) - slack &&
                std::fabs(from.z - s.z) <= s.upYd && sees(i, from))
                continue;
            return true;
        }
        return false;
    }

    // `way`: the walk's points, the bot's own first. Every kAoePackSampleYd of it, each corner and the end are judged.
    template <class Sees>
    inline bool AoeWalkWakes(std::vector<AoeSleeper> const& sleepers, std::vector<AoePoint> const& way, Sees sees,
        float marginYd = kAoePackMarginYd)
    {
        if (sleepers.empty())
            return false;
        for (std::size_t n = 1; n < way.size(); ++n)
        {
            AoePoint const& a = way[n - 1];
            AoePoint const& b = way[n];
            int const samples = 1 + int(AoePointDistance(a.x, a.y, a.z, b.x, b.y, b.z) / kAoePackSampleYd);
            for (int k = 1; k <= samples; ++k)
            {
                float const t = float(k) / float(samples);
                AoePoint const p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                if (AoePointWakes(sleepers, way.front(), p, sees, marginYd))
                    return true;
            }
        }
        return false;
    }

    // How far a walk goes before it has left `current`; a walk that never leaves it ranks last.
    inline float AoeExitYd(AoeHazardCircle const& current, std::vector<AoePoint> const& way)
    {
        float walked = 0.0f;
        for (std::size_t n = 1; n < way.size(); ++n)
        {
            AoePoint const& a = way[n - 1];
            AoePoint const& b = way[n];
            if (!InsideAoeHazard(current, a.x, a.y, a.z))
                return walked;
            float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (!InsideAoeHazard(current, b.x, b.y, b.z) && length > 0.0f)
            {
                // Where the segment crosses the circle: |a + u * d - centre| = radius, the root ahead of a.
                float const ox = a.x - current.x, oy = a.y - current.y, oz = a.z - current.z;
                float const along = (ox * dx + oy * dy + oz * dz) / length;
                float const outside = ox * ox + oy * oy + oz * oz - current.radius * current.radius;
                return walked + std::sqrt(std::max(0.0f, along * along - outside)) - along;
            }
            walked += length;
        }
        return 1.0e6f;
    }

    // Back along the bot's own trail (oldest first): the newest point `passes` takes, at most kAoePackTrailBackYd of walking
    // back from `bot`. -1: none.
    template <class Point, class Passes>
    inline int AoeTrailStep(std::vector<Point> const& trail, AoePoint const& bot, Passes passes)
    {
        float along = 0.0f;
        AoePoint previous = bot;
        for (std::size_t i = trail.size(); i > 0; --i)
        {
            Point const& point = trail[i - 1];
            along += AoePointDistance(previous.x, previous.y, previous.z, point.x, point.y, point.z);
            if (along > kAoePackTrailBackYd)
                break;
            previous = AoePoint{point.x, point.y, point.z};
            if (passes(point))
                return int(i - 1);
        }
        return -1;
    }

    // The walk back after an anchored step that found nothing (`walks`; null without one): the same judging of each point first.
    // `clear(point)` is the cheap test, asked before `path(k)` reads the walk to point k. One read is left for this walk when the
    // anchored step used them all.
    template <class Point, class Clear, class Path, class Passes>
    inline int AoeTrailBack(std::vector<Point> const& trail, AoePoint const& bot, AoeTrailWalks* walks, Clear clear, Path path,
        Passes passes)
    {
        std::size_t const reads = walks ? std::max(kAoeTrailPathQueries, walks->read.size() + 1) : 0;
        return AoeTrailStep(trail, bot, [&](Point const& point)
        {
            std::size_t const k = static_cast<std::size_t>(&point - trail.data());
            return clear(point) && (!walks || walks->Of(k, point, [&] { return path(k); }, reads) >= 0.0f) && passes(point);
        });
    }

    // The last resort, when no landing and no way is free: a party member who stands outside every effect, within this reach.
    constexpr float kAoePackMemberYd = 30.0f;

    struct AoeMember
    {
        AoePoint pos;
        bool tank = false;
    };

    // The member to walk to: the tank first, else the nearest, of those within kAoePackMemberYd that `passes`. -1: none.
    template <class Passes>
    inline int AoePickMember(std::vector<AoeMember> const& members, AoePoint const& bot, Passes passes)
    {
        std::vector<std::pair<float, int>> order;
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            AoePoint const& p = members[i].pos;
            float const yd = AoePointDistance(bot.x, bot.y, bot.z, p.x, p.y, p.z);
            if (yd <= kAoePackMemberYd)
                order.emplace_back(members[i].tank ? yd - 1000.0f : yd, int(i));
        }
        std::sort(order.begin(), order.end());
        for (auto const& candidate : order)
            if (passes(members[std::size_t(candidate.second)]))
                return candidate.second;
        return -1;
    }

    constexpr float kAoePackMemberKeepYd = 5.0f;

    // Where a walk towards a party member (the end of `way`) stops: the first point of it (every kAoePackSampleYd, each corner)
    // that `clear` takes, at least kAoePackMemberKeepYd from him. Nearer would put a healer in cleave range and bring a tank's
    // mobs to the healer. False: none.
    template <class Clear>
    inline bool AoeFirstClearOnWay(std::vector<AoePoint> const& way, Clear clear, AoePoint& out)
    {
        for (std::size_t n = 1; n < way.size(); ++n)
        {
            AoePoint const& a = way[n - 1];
            AoePoint const& b = way[n];
            int const samples = 1 + int(AoePointDistance(a.x, a.y, a.z, b.x, b.y, b.z) / kAoePackSampleYd);
            for (int k = 1; k <= samples; ++k)
            {
                float const t = float(k) / float(samples);
                AoePoint const p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                AoePoint const& member = way.back();
                if (AoePointDistance(p.x, p.y, p.z, member.x, member.y, member.z) >= kAoePackMemberKeepYd && clear(p))
                {
                    out = p;
                    return true;
                }
            }
        }
        return false;
    }

    // In a fight the party (a member, then the ways without the margin) comes before the bot's own trail; out of one the trail
    // is first. Stays: none of them, and nothing is walked.
    enum class AoeLastResort { Member, NoMargin, Trail, Stays };

    template <class ToMember, class NoMargin, class Trail>
    inline AoeLastResort AoeLastResortRun(bool inFight, ToMember member, NoMargin noMargin, Trail trail)
    {
        if (!inFight && trail())
            return AoeLastResort::Trail;
        if (member())
            return AoeLastResort::Member;
        if (noMargin())
            return AoeLastResort::NoMargin;
        if (inFight && trail())
            return AoeLastResort::Trail;
        return AoeLastResort::Stays;
    }

    // The longest walk (30 yd) plus the core's widest aggro range (45 yd), the margin and both bodies.
    constexpr float kAoePackReadYd = 85.0f;
    constexpr unsigned kAoePackReadMs = 1000;

    // The guard reads the enemies itself: a shared value list is refreshed on one clock per bot and may hand back an old or an
    // empty one. `lastMs` 0: never read.
    inline bool AoeEnemyReadDue(std::uint32_t lastMs, std::uint32_t nowMs)
    {
        return !lastMs || std::uint32_t(nowMs - lastMs) >= kAoePackReadMs;
    }

    // What is really launched, judged right before it: the core starts at the mover, so the first vertex is replaced by his
    // spot. `endHurts(end)`: the end lies in an effect (the destination's own read); `wakes(way)`: the pack test.
    template <class EndHurts, class Wakes>
    inline bool AoeLaunchAllowed(AoePoint const& mover, std::vector<AoePoint> const& vertices, EndHurts endHurts, Wakes wakes)
    {
        if (vertices.empty())
            return false;
        std::vector<AoePoint> way{ mover };
        way.insert(way.end(), vertices.size() > 1 ? vertices.begin() + 1 : vertices.begin(), vertices.end());
        return !endHurts(way.back()) && !wakes(way);
    }

    constexpr std::uint32_t kAoeKeepStallMs = 1000;
    struct AoeKeptStep
    {
        std::uint32_t splineId = 0;
        AoePoint landing, last; // `last`: where the bot last moved to, at `movedMs`
        std::uint32_t movedMs = 0;
        std::vector<AoePoint> way; // as launched and judged by the pack guard; empty without it
        float marginYd = kAoePackMarginYd; // ... and the margin it was judged with
        bool keepout = false;
    };

    // The part of a walk still ahead: from the bot on, past the corners behind the segment he is nearest to.
    inline std::vector<AoePoint> AoeRemainingWay(std::vector<AoePoint> const& way, AoePoint const& bot)
    {
        std::vector<AoePoint> ahead{ bot };
        std::size_t next = 1;
        float best = 1.0e9f;
        for (std::size_t n = 1; n < way.size(); ++n)
        {
            AoePoint const& a = way[n - 1];
            float const dx = way[n].x - a.x, dy = way[n].y - a.y, dz = way[n].z - a.z;
            float const squared = dx * dx + dy * dy + dz * dz;
            float const t = squared > 0.0f
                ? std::max(0.0f, std::min(1.0f, ((bot.x - a.x) * dx + (bot.y - a.y) * dy + (bot.z - a.z) * dz) / squared))
                : 0.0f;
            float const off = AoePointDistance(bot.x, bot.y, bot.z, a.x + dx * t, a.y + dy * t, a.z + dz * t);
            if (off <= best)
            {
                best = off;
                next = n;
            }
        }
        if (way.size() > 1)
            ahead.insert(ahead.end(), way.begin() + next, way.end());
        return ahead;
    }

    // What the running reaction does with its walk. Over: no longer ours (another movement, arrived). Stop: unsafe, our walk
    // is stopped. Release: the bot is clear of every effect, the walk goes on as any other. Keep: hold on.
    enum class AoeKeptVerdict { Keep, Release, Stop, Over };

    // `walking`: that very spline is under way. `wakes(way, margin)`: the pack guard, over what is still ahead. A command
    // waiting for the engine (`commandWaits`) ends the hold only after an unsafe walk is stopped.
    template <class Wakes>
    inline AoeKeptVerdict AoeKeptJudge(AoeKeptStep& step, bool walking, AoePoint const& bot, std::uint32_t nowMs,
        std::vector<AoeHazardCircle> const& hazards, Wakes wakes, bool commandWaits = false,
        std::vector<AoeHazardCircle> const& creaturePulses = {})
    {
        if (!walking)
            return AoeKeptVerdict::Over;

        float const dx = bot.x - step.last.x, dy = bot.y - step.last.y;
        if (dx * dx + dy * dy > 0.25f)
        {
            step.last = bot;
            step.movedMs = nowMs;
        }
        if (LandingInsideHazard(hazards, step.landing.x, step.landing.y, step.landing.z) ||
            LandingInsideHazard(creaturePulses, step.landing.x, step.landing.y, step.landing.z) ||
            std::uint32_t(nowMs - step.movedMs) >= kAoeKeepStallMs || wakes(AoeRemainingWay(step.way, bot), step.marginYd))
            return AoeKeptVerdict::Stop;
        if (commandWaits)
            return AoeKeptVerdict::Release;
        if (step.keepout)
            return AoeKeptVerdict::Keep;
        for (AoeHazardCircle circle : hazards)
        {
            circle.radius += kTrapHazardMarginYd; // the usual margin
            if (circle.affectsBot || InsideAoeHazard(circle, bot.x, bot.y, bot.z))
                return AoeKeptVerdict::Keep;
        }
        return AoeKeptVerdict::Release;
    }

    // Radius gate shared by all three sensor cases.
    inline bool IsAvoidableAoeRadius(float radius)
    {
        return radius > 0.0f && radius <= kMaxAoeAvoidRadiusYd;
    }

    // A dynamic object that marks a hazard: a non-positive spell effect within
    // the dodge cap, from a caster that is not a friend of the bot. The
    // friendly exemption applies to a player-controlled caster only (a player,
    // its pet or its charm): a friendly mage's Blizzard marks no hazard, but a
    // trigger NPC's damaging cloud hurts everyone, so a creature's cloud is a
    // hazard whatever its faction.
    inline bool DynObjIsHostileHazard(bool positiveEffect, bool casterPlayerControlled, bool casterFriendly,
        float radius)
    {
        return !positiveEffect && IsAvoidableAoeRadius(radius) && !(casterPlayerControlled && casterFriendly);
    }
    // One effect of a live ground ring's spell (a CREATE_AREATRIGGER effect,
    // e.g. Flamestrike 8422 on this core: school damage, a create-areatrigger
    // effect and a periodic-dummy aura): only a hurting effect marks the ring,
    // school damage or a periodic-damage aura, both non-positive. The
    // create-areatrigger effect itself only places the ring, the periodic
    // dummy only tags its victims, and a persistent-area aura is the dynobj
    // sensor's cloud, not a ring. Effect-only test (no radius gate, no caster
    // test): callers own those, and the unit test feeds bare triples.
    inline bool DamagingAreaTriggerEffect(int effect, int aura, bool positiveEffect)
    {
        if (positiveEffect)
            return false;
        if (effect == 2) // SPELL_EFFECT_SCHOOL_DAMAGE
            return true;
        return effect == 6 && aura == 3; // SPELL_EFFECT_APPLY_AURA + SPELL_AURA_PERIODIC_DAMAGE
    }

    // A periodic-trigger aura whose triggered spell hurts around the caster
    // marks a hazard — but not the same one for every unit (#971 review):
    // school damage keeps the old rule (invisible NOT_SELECTABLE emitters
    // only: selectable mobs with a permanent burning aura such as Fire
    // Shield II 184 on the Scarlet Conjuror 4297 must stay fightable, or
    // melee would step out forever), while self-centred weapon-damage spins
    // (Herod's Whirlwind 8989 -> 15578: EFFECT_WEAPON_DAMAGE_NOSCHOOL at
    // TgtA CASTER_SRC / TgtB ENEMY_AOE_AT_SRC_LOC, 8 yd) are accepted on any
    // unit, selectable bosses included. Effect-only test (no radius check):
    // callers own the radius gate and the range test, and the unit test
    // feeds bare effect/target/selectable triples.
    inline bool TriggerSpellMarksSpinHazard(int effect, int targetA, int targetB, bool selectable)
    {
        if (effect == 2) // SPELL_EFFECT_SCHOOL_DAMAGE
            return !selectable;
        if (targetA != kAoeAtSourceTargetA || targetB != kAoeAtSourceTargetB)
            return false;
        return effect == 17 || // SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL (Herod 15578)
            effect == 58 ||    // SPELL_EFFECT_WEAPON_DAMAGE
            effect == 31;      // SPELL_EFFECT_WEAPON_PERCENT_DAMAGE
    }

    // A periodic-trigger aura whose triggered spell lays a ground cloud
    // (SPELL_EFFECT_PERSISTENT_AREA_AURA 27) on every tick: Sapphiron's
    // Blizzard emitter 16474 carries Chill 28534, which drops Chill 28547 (a
    // persistent periodic-damage aura at the emitter's feet) every 3 s. The
    // circle is the effect-27 spell's own radius around the emitter, and the
    // emitter is a hazard between ticks too, not only while a cloud exists.
    // Harmful effects only, and invisible (NOT_SELECTABLE) emitters only, the
    // school-damage rule: a selectable mob that drops a cloud on itself must
    // stay fightable; the cloud it leaves behind is seen by the dynamic-object
    // sensor (it does not follow the mob). No placement-target check: a
    // periodic tick casts on the aura holder, so the cloud lands on the
    // emitter. Effect-only test; callers own the radius gate and the range.
    inline bool TriggerSpellMarksGroundHazard(int effect, bool positiveEffect, bool selectable)
    {
        return effect == 27 && !positiveEffect && !selectable; // SPELL_EFFECT_PERSISTENT_AREA_AURA
    }

    // Strafe-first candidate order. Returns the ordered heading offsets
    // (radians, relative to the angle bot->target) for the melee case:
    // left/right strafe, then straight away from the target.
    // `tanking` appends the straight-through-target and away-from-hazard
    // fallbacks the donor adds when the target is on the bot.
    constexpr int kAoeCandidatesMelee = 3;
    constexpr int kAoeCandidatesMeleeTanking = 5;

    // Donor BestPositionForMeleeToFlee order: left/right strafe (non-strict),
    // toward the target (strict — re-approach guard), then, when the target
    // is on the bot, away from the target and away from the hazard (both
    // non-strict fallbacks so a tank can always leave a wide zone).
    inline int MeleeAoeCandidates(bool tanking, float* out)
    {
        float const half = 1.5707963268f; // PI/2
        out[0] = half;
        out[1] = -half;
        out[2] = 0.0f; // toward target (strict)
        if (!tanking)
            return kAoeCandidatesMelee;
        out[3] = 3.1415926536f; // away from target (fallback, non-strict)
        out[4] = 3.1415926536f; // away from hazard (fallback, non-strict)
        return kAoeCandidatesMeleeTanking;
    }

    // Ranged order: left/right strafe, straight away from the target,
    // toward the target (re-approach guard), away from the hazard.
    constexpr int kAoeCandidatesRanged = 5;

    inline int RangedAoeCandidates(float* out)
    {
        float const half = 1.5707963268f; // PI/2
        out[0] = half;
        out[1] = -half;
        out[2] = 3.1415926536f;
        out[3] = 0.0f;
        out[4] = 3.1415926536f; // away-from-hazard slot (caller anchors it)
        return kAoeCandidatesRanged;
    }

    // Melee band test for strict (straight-line) candidates: the landing
    // must stay within TooClose reach of the target (donor:
    // fleePos - reach > TooCloseDistance is rejected while in melee).
    inline bool MeleeAoeLandingInRange(float landingToTarget, float tooCloseDistance)
    {
        return landingToTarget <= tooCloseDistance;
    }

    // Ranged band test for strict candidates: the landing must stay inside
    // the TooClose..Spell band (donor rejects past SpellDistance and inside
    // TooCloseDistance).
    inline bool RangedAoeLandingInRange(float landingToTarget,
        float tooCloseDistance, float spellDistance)
    {
        return landingToTarget >= tooCloseDistance && landingToTarget <= spellDistance;
    }

    // Escape step length: just past the hazard edge, capped at the flee
    // distance (donor: min(radius + 1, FleeDistance)).
    inline float AoeEscapeStep(float radius, float fleeDistance)
    {
        float step = radius + 1.0f;
        return step < fleeDistance ? step : fleeDistance;
    }

    // The landing test for the drag: the landing point clears the hazard by the
    // circle plus both reaches and a margin, so the boss the tank drags stops
    // outside it.
    inline float TankDragNeedYd(float radius, float targetReach, float botReach)
    {
        return radius + targetReach + botReach + 0.5f;
    }

    inline bool TankLandingDragsTargetOut(float landingToCentre, float radius, float targetReach, float botReach)
    {
        return landingToCentre >= TankDragNeedYd(radius, targetReach, botReach);
    }

    // The drag step's ceiling: a landing this far from the cloud's centre can
    // no longer be checked against the next cloud (the hazard scan reaches this
    // far), so it is the sensor's own reach. The cap must never fall below
    // TankDragNeedYd or the drag pass could never satisfy the landing test and
    // would silently degrade to the bot-only escape; TankDragFitsCap is the
    // caller's gate for the geometries where it does.
    constexpr float kMaxTankDragStepYd = kTrapScanRangeYd;

    // The widest landing any step-out search tries: the widened last-resort
    // pass, or the tank drag cap for a landing away from another hazard.
    constexpr float kWidestAoeStepYd = kAoeFallbackWideStepYd > kMaxTankDragStepYd ? kAoeFallbackWideStepYd : kMaxTankDragStepYd;

    inline bool TankDragFitsCap(float radius, float targetReach, float botReach)
    {
        return TankDragNeedYd(radius, targetReach, botReach) <= kMaxTankDragStepYd;
    }

    // A tank that steps out of a ground effect drops the boss at melee reach:
    // the boss keeps standing in the circle it landed in and the melee follow
    // it back. The drag step clears the circle plus the target's reach plus the
    // bot's reach, so the boss ends up outside it.
    inline float TankDragStep(float radius, float targetReach, float botReach)
    {
        float const step = radius + targetReach + botReach + 1.5f;
        return step < kMaxTankDragStepYd ? step : kMaxTankDragStepYd;
    }

    // ---- Proximity mines (#1080) -------------------------------------------
    //
    // A hostile, attackable creature that a pack summons at its own feet and
    // that blows up on any player who comes near. None of the sensors above
    // sees it: it carries no periodic-trigger aura, is no trap object and lays
    // no cloud, so a party that stood still while the pack fought around it was
    // blown up where it stood. Gnomeregan, Dark Iron Land Mine 8035: the Dark
    // Iron Agent 6212 casts spell 11802 on itself every 20-24 s in combat
    // (smart_scripts entry 6212), which summons the mine for 1 minute; the mine
    // arms for about 11 s (script 803500, aura 11816), then its out-of-combat
    // and in-combat line-of-sight events (ids 1 and 2, range 10 yd) cast
    // Detonation 4043 and it kills itself. The 12-08 live run lost its healer
    // to one at the stand and the whole party after it. There is no spawn row
    // for it, so no plan row can route round it: the bots step out of its ring.
    // A tank in combat holds its pack while a mine still has more than the lead
    // time of arming left, then starts stepping out before the arming aura ends
    // (the mine can fire the moment it is gone), dragging its target along
    // (#1133).
    struct ProximityMine
    {
        std::uint32_t mapId;
        std::uint32_t entry;
        float triggerYd; // the range of its line-of-sight events, before both combat reaches
        std::uint32_t armingAura; // the aura it carries while arming (0: always armed)
    };

    constexpr ProximityMine kProximityMines[] = {
        { 90, 8035, 10.0f, 11816 }, // Gnomeregan, Dark Iron Land Mine (arming aura 'Land Mine Arming')
    };

    // How long before its arming aura ends a tank in combat starts the step-out:
    // the move has to be under way before the core can fire the mine, and the
    // worst case is crossing the whole ring from the mine's centre (the escape
    // path leaves the ring in at most the ring's radius) at the bot's current
    // run speed. This margin covers the bot's next AI tick and the move reaching
    // the core. Not a config key: it is bot scheduling plus travel, not a server
    // setting.
    constexpr std::uint32_t kProximityMineScheduleMarginMs = 400;

    inline std::uint32_t ProximityMineLeadTimeMs(float ringYd, float runSpeedYdPerSec)
    {
        constexpr float baselineRunSpeedYdPerSec = 7.0f; // the pinned core's player run speed
        float const speed = runSpeedYdPerSec > 0.0f ? runSpeedYdPerSec : baselineRunSpeedYdPerSec;
        return std::uint32_t(ringYd / speed * 1000.0f) + kProximityMineScheduleMarginMs;
    }

    // Extra yards past the core's trigger range and both combat reaches, so a
    // step-out that lands on the rim does not stand inside the range after the
    // core's own 3D rounding.
    constexpr float kProximityMineMarginYd = 1.5f;

    inline ProximityMine const* FindProximityMine(std::uint32_t mapId, std::uint32_t entry)
    {
        for (ProximityMine const& mine : kProximityMines)
            if (mine.mapId == mapId && mine.entry == entry)
                return &mine;
        return nullptr;
    }

    // Whether the map lists any proximity mine at all: the chase hold's tank
    // early return must not skip a map on which a mine can hold a tank's
    // target (#1116).
    inline bool ProximityMineMapListed(std::uint32_t mapId)
    {
        for (ProximityMine const& mine : kProximityMines)
            if (mine.mapId == mapId)
                return true;
        return false;
    }

    // The ring without the combat reaches: the trigger range plus the margin,
    // capped at the sensors' own radius. The step-out, the leash walk and the
    // follow/chase hold use the reach-aware ring below; this one is for a
    // caller with no reaches to give.
    inline float ProximityMineRingYd(ProximityMine const& mine)
    {
        float const ring = mine.triggerYd + kProximityMineMarginYd;
        return ring < kMaxAoeAvoidRadiusYd ? ring : kMaxAoeAvoidRadiusYd;
    }

    // The reach-aware ring (#1133): the core tests a mine's line-of-sight
    // events with IsWithinDistInMap(unit, triggerYd), which adds the mine's and
    // the bot's combat reaches to the range, so the ring carries both plus the
    // margin. Centre to centre in 3D, the same measure as InsideAoeHazard.
    inline float ProximityMineRingYd(ProximityMine const& mine, float mineReach, float botReach)
    {
        return mine.triggerYd + mineReach + botReach + kProximityMineMarginYd;
    }

    // Whether a mine counts for this bot: alive, hostile to it, and (for a tank
    // in combat) at the point where the step-out has to start: the mine is
    // armed, or its arming aura has no more than the lead time left (the travel
    // to clear the ring at the bot's speed plus the scheduling margin,
    // ProximityMineLeadTimeMs). Every other role steps out of an arming mine
    // too. `armingLeftMs` is the arming aura's remaining duration (negative:
    // permanent, so it never arms and the tank keeps holding). An ARMED mine
    // counts for the tank too (#1133: live Gnomeregan step 169 lost the tank to
    // one): the step-out drags the target it holds along (StrafeToSafety's tank
    // drag).
    inline bool ProximityMineAvoidedBy(bool toggleOn, bool mineAlive, bool mineHostile, bool isTank, bool inCombat,
        bool armed, std::int32_t armingLeftMs, std::uint32_t leadMs)
    {
        bool const stepsOutNow = armed || (armingLeftMs >= 0 && std::uint32_t(armingLeftMs) <= leadMs);
        return toggleOn && mineAlive && mineHostile && (!(isTank && inCombat) || stepsOutNow);
    }

    // How far from the bot a grid scan for the mine must reach when a check
    // point can lie up to `extraYd` from the bot (a step-out landing, a leash
    // walk's end): the point is inside the ring only when the mine is no farther
    // than this. The scan's own query adds both units' combat reaches to its
    // radius (IsWithinDist), exactly the ring's reach terms, so they are not
    // part of this radius. The cached 15 yd trigger list does not reach the
    // wider landings, so a landing is judged against a scan of this radius
    // (Codex review of #1083).
    inline float ProximityMineScanYd(ProximityMine const& mine, float extraYd)
    {
        return extraYd + mine.triggerYd + kProximityMineMarginYd + 1.0f;
    }

    // The radius a live mine is registered with as a movement hazard (chase, follow and position moves keep their end
    // points and paths out of it): the ring plus a yard, so a bot that just stepped out is not chased back to the rim
    // (the keep-out rows' own margin, kCreatureAuraHazardMargin).
    constexpr float kProximityMineHazardMarginYd = 1.0f;

    inline float ProximityMineHazardYd(ProximityMine const& mine, float mineReach, float botReach)
    {
        return ProximityMineRingYd(mine, mineReach, botReach) + kProximityMineHazardMarginYd;
    }

    // A walk enters the hazard if it ends inside or crosses the ring from outside. An exit from inside is allowed.
    // A mine armed on the route can blow even when both endpoints are clear.
    inline bool WalkEntersAoeHazard(const AoeHazardCircle& hazard, float ax, float ay, float az, float bx, float by, float bz)
    {
        if (hazard.radius <= 0.0f)
            return false;
        if (InsideAoeHazard(hazard, bx, by, bz))
            return true;
        if (InsideAoeHazard(hazard, ax, ay, az))
            return false;
        float const dx = bx - ax, dy = by - ay, dz = bz - az;
        if (hazard.flat)
        {
            float const zLow = hazard.z - hazard.flatDzYd, zHigh = hazard.z + hazard.flatDzYd;
            if (std::max(az, bz) < zLow || std::min(az, bz) > zHigh)
                return false;
            float first = 0.0f, last = 1.0f;
            if (dz != 0.0f)
            {
                float const atLow = (zLow - az) / dz, atHigh = (zHigh - az) / dz;
                first = std::max(first, std::min(atLow, atHigh));
                last = std::min(last, std::max(atLow, atHigh));
            }
            float const horizontalSq = dx * dx + dy * dy;
            float const closest = horizontalSq > 0.0f ? ((hazard.x - ax) * dx + (hazard.y - ay) * dy) / horizontalSq : 0.0f;
            float const t = std::clamp(closest, first, last);
            return std::hypot(ax + dx * t - hazard.x, ay + dy * t - hazard.y) < hazard.radius;
        }
        float const len2 = dx * dx + dy * dy + dz * dz;
        float t = 0.0f;
        if (len2 > 0.0f)
        {
            t = ((hazard.x - ax) * dx + (hazard.y - ay) * dy + (hazard.z - az) * dz) / len2;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        }
        return InsideAoeHazard(hazard, ax + dx * t, ay + dy * t, az + dz * t);
    }

    // How much ground a route (the bot's position first, then its waypoints)
    // covers before it first leaves the circle it starts inside. The exit on a
    // segment is interpolated, so a sparse navmesh leg is measured by the ground
    // it crosses, not by its waypoints. 0 when the route already starts outside;
    // -1 when it ends inside.
    inline float RouteInsideLengthYd(const AoeHazardCircle& circle, const std::vector<AoePoint>& route)
    {
        if (route.empty() || circle.radius <= 0.0f)
            return 0.0f;
        float const sx = route.front().x - circle.x;
        float const sy = route.front().y - circle.y;
        float const sz = route.front().z - circle.z;
        float const radiusSq = circle.radius * circle.radius;
        if (sx * sx + sy * sy + sz * sz >= radiusSq)
            return 0.0f;
        float total = 0.0f;
        AoePoint prev = route.front();
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            AoePoint const& cur = route[i];
            float const dx = cur.x - prev.x, dy = cur.y - prev.y, dz = cur.z - prev.z;
            float const seg = std::sqrt(dx * dx + dy * dy + dz * dz);
            float const ex = cur.x - circle.x, ey = cur.y - circle.y, ez = cur.z - circle.z;
            if (ex * ex + ey * ey + ez * ez >= radiusSq)
            {
                float const ax = prev.x - circle.x, ay = prev.y - circle.y, az = prev.z - circle.z;
                float const qa = dx * dx + dy * dy + dz * dz;
                float const qb = 2.0f * (ax * dx + ay * dy + az * dz);
                float const qc = ax * ax + ay * ay + az * az - radiusSq;
                float exitT = 1.0f;
                if (qa > 0.0f)
                {
                    float const disc = qb * qb - 4.0f * qa * qc;
                    if (disc >= 0.0f)
                    {
                        float const t = (-qb + std::sqrt(disc)) / (2.0f * qa); // the outward crossing
                        exitT = t >= 0.0f && t <= 1.0f ? t : 1.0f;
                    }
                }
                return total + seg * exitT;
            }
            total += seg;
            prev = cur;
        }
        return -1.0f;
    }

    // Whether a route comes back into a circle after leaving it: a leg whose
    // closest approach to the centre (3D, the same measure as InsideAoeHazard)
    // lies inside the radius. A route that starts outside is judged from its
    // first leg; one that starts inside may walk out, and only the legs after
    // the exit count (a straight leg with both ends outside cannot re-enter).
    inline bool RouteReentersAoe(const AoeHazardCircle& circle, const std::vector<AoePoint>& route)
    {
        if (route.size() < 2 || circle.radius <= 0.0f)
            return false;
        bool outside = !InsideAoeHazard(circle, route.front().x, route.front().y, route.front().z);
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            AoePoint const& a = route[i - 1];
            AoePoint const& b = route[i];
            if (!outside)
            {
                outside = !InsideAoeHazard(circle, b.x, b.y, b.z);
                continue;
            }
            float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            float const len2 = dx * dx + dy * dy + dz * dz;
            float t = 0.0f;
            if (len2 > 0.0f)
            {
                t = ((circle.x - a.x) * dx + (circle.y - a.y) * dy + (circle.z - a.z) * dz) / len2;
                t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            }
            if (InsideAoeHazard(circle, a.x + dx * t, a.y + dy * t, a.z + dz * t))
                return true;
        }
        return false;
    }

    // #1116: the path a pathfinding walk actually takes, not only the straight
    // line from A to B (the navmesh bends a walk around geometry). Consecutive
    // points under 0.1 yd apart collapse first: a stitched path repeats its
    // start, and a repeated start would be a zero-length first leg ending
    // inside the ring, refusing the way out. Every leg that ends at or before
    // the first point outside the ring is that way out and is allowed; a leg
    // after it counts as entering when it starts or ends inside the ring or
    // crosses it, so re-entering is refused. Fewer than two points: no walk.
    inline bool PathEntersAoeHazard(const AoeHazardCircle& hazard, std::vector<std::array<float, 3>> const& pts)
    {
        std::vector<std::array<float, 3>> clean;
        clean.reserve(pts.size());
        for (std::array<float, 3> const& p : pts)
        {
            if (!clean.empty())
            {
                std::array<float, 3> const& prev = clean.back();
                float const dx = p[0] - prev[0], dy = p[1] - prev[1], dz = p[2] - prev[2];
                if (dx * dx + dy * dy + dz * dz < 0.01f)
                    continue;
            }
            clean.push_back(p);
        }
        if (clean.size() < 2)
            return false;
        std::size_t firstOutside = 0;
        while (firstOutside < clean.size() &&
            InsideAoeHazard(hazard, clean[firstOutside][0], clean[firstOutside][1], clean[firstOutside][2]))
            ++firstOutside;
        if (firstOutside == clean.size())
            return true; // the walk never leaves the ring
        for (std::size_t i = firstOutside + 1; i < clean.size(); ++i)
        {
            if (InsideAoeHazard(hazard, clean[i - 1][0], clean[i - 1][1], clean[i - 1][2]) ||
                InsideAoeHazard(hazard, clean[i][0], clean[i][1], clean[i][2]) ||
                WalkEntersAoeHazard(hazard, clean[i - 1][0], clean[i - 1][1], clean[i - 1][2],
                    clean[i][0], clean[i][1], clean[i][2]))
                return true;
        }
        return false;
    }

    // Whether a route walks into a circle it does not start in: a leg that ends
    // inside it, or that starts outside and passes within the radius. A leg
    // that starts inside is no entry (the route is already in it and may leave,
    // or stay inside until its own exit and re-entry rule decides).
    inline bool RouteEntersAoeHazard(const AoeHazardCircle& hazard, const std::vector<AoePoint>& route)
    {
        if (hazard.radius <= 0.0f)
            return false;
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            AoePoint const& a = route[i - 1];
            if (InsideAoeHazard(hazard, a.x, a.y, a.z))
                continue;
            AoePoint const& b = route[i];
            if (WalkEntersAoeHazard(hazard, a.x, a.y, a.z, b.x, b.y, b.z))
                return true;
        }
        return false;
    }

    // The ground a route out of a mine's ring covers before it leaves, or -1
    // when it is no exit: it still stands inside at the end, or it comes back
    // into the ring on the way. The step-out prefers a route under one ring
    // radius (the lead time's travel); a longer one is only the last resort,
    // measured here so the shortest is kept.
    inline float MineEscapeRouteExitYd(const AoeHazardCircle& ring, const std::vector<AoePoint>& route)
    {
        if (route.size() < 2)
            return -1.0f;
        float const exitYd = RouteInsideLengthYd(ring, route);
        if (exitYd < 0.0f || RouteReentersAoe(ring, route))
            return -1.0f;
        return exitYd;
    }

    // Whether a route out of a mine's ring holds to the lead time's travel
    // budget: it leaves the ring within one ring radius of walking (the lead is
    // the time the bot needs to cross the ring at run speed, plus a scheduling
    // margin, so more ground than that inside is slower than the mine's clock),
    // and it never comes back into the ring on the way. Bends toward the mine
    // are the escape itself while the route is inside; outside, only a leg that
    // actually comes within the ring is a return (a corridor corner that stays
    // clear is fine).
    inline bool MineEscapeRouteFits(const AoeHazardCircle& ring, const std::vector<AoePoint>& route)
    {
        float const exitYd = MineEscapeRouteExitYd(ring, route);
        return exitYd >= 0.0f && exitYd <= ring.radius + 0.5f;
    }

    // The mine's ring as a damaging circle for a caller with no reaches to
    // give (the pure policy tests' hand-drawn walks).
    inline AoeHazardCircle ProximityMineCircle(ProximityMine const& mine, float mx, float my, float mz)
    {
        return AoeHazardCircle{ mx, my, mz, ProximityMineRingYd(mine) };
    }

    // The mine's ring as a damaging circle (centre to centre in 3D, InsideAoeHazard's
    // measure and the core's for the mine's events), so a landing of a step-out (from
    // this mine or another hazard) never lands in another mine's ring.
    inline AoeHazardCircle ProximityMineCircle(ProximityMine const& mine, float mx, float my, float mz,
        float mineReach, float botReach)
    {
        return AoeHazardCircle{ mx, my, mz, ProximityMineRingYd(mine, mineReach, botReach) };
    }
} // namespace ai
