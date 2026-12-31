// Pure policy: how a dispatched travel leg replays its stored route over
// the live navmesh (MovementAction::DispatchMovement, multi-point branch).
//
// A stored leg (ai_playerbot_travelnode_path, shipped data computed on
// another server's mesh) goes straight into one spline today, so corners cut
// through walls and points float off the mesh. The replay asks this server's
// navmesh for a path from the bot to a stored point ahead and walks the
// mesh's answer instead, so the stored route only says where to go.
//
// Tested in tools/test_route_replay_policy.cpp.
#pragma once

#include "LandWalkPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace ai
{
    // How the goal is picked when the full stretch cannot be replayed: halve
    // the index into the leg a bounded number of times and try each nearer
    // stored point. The stretch's tail halves toward the head, so the first
    // fallback goal still covers most of the leg.
    constexpr std::uint32_t kRouteReplayHalvings = 2;

    // A mesh answer far longer than the stored stretch means the mesh goes
    // around something the stored route crosses (a jump down, a gap): walk
    // the stored stretch as it is instead of the detour.
    constexpr float kRouteReplayDetourRatio = 3.0f;

    // How far above the ground or water under it a stored route point may lie
    // before the point counts as floating. A ledge, a bridge or a stair reads
    // well under this; a bad travel point thousands of yards up does not.
    constexpr float kStoredLegMaxAirYd = 15.0f;

    // Whether a stored route point hangs in the air. `surfaceZ` is
    // Map::GetWaterOrGroundLevel at the point. A map with no static sample
    // there (a dock, pier or water gap answers INVALID_HEIGHT, -100000) proves
    // nothing about the point's height, so it is never refused as floating:
    // treating the missing sample as ground far below refused a taxi-landed
    // bot standing on Rut'theran's dock on every tick. NaN is a missed
    // lookup too, not a height.
    inline bool StoredLegHangsInTheAir(float pointZ, float surfaceZ)
    {
        if (pointZ != pointZ || surfaceZ != surfaceZ)
            return false;
        if (surfaceZ <= -100000.0f)
            return false;
        return pointZ - surfaceZ > kStoredLegMaxAirYd;
    }

    // Whether a dispatched walk point hangs in the air. Flying bots and
    // transport passengers are exempt; a point confirmed by a walkable navmesh
    // polygon at its own height (a WMO deck or bridge whose static surface
    // lookup missed) is a real floor, not empty sky.
    inline bool DispatchPointHangsInTheAir(bool botFlying, bool onTransport,
        float pointZ, float surfaceZ, bool hasNavmeshFloor)
    {
        if (botFlying || onTransport || hasNavmeshFloor)
            return false;
        return StoredLegHangsInTheAir(pointZ, surfaceZ);
    }

    // Where a multi-point dispatch cuts its path: the first point past the
    // head that hangs in the air, or `pointCount` when every point is
    // walkable. Points are asked in path order, so a lower floating point
    // ahead of a higher one is cut too: the walked prefix never keeps an
    // airborne point a highest-point check would miss. The head is where the
    // bot stands, so it is never asked.
    template <typename Airborne>
    std::size_t FirstAirborneIndex(std::size_t pointCount, Airborne&& airborne)
    {
        for (std::size_t i = 1; i < pointCount; ++i)
            if (airborne(i))
                return i;
        return pointCount;
    }

    // A segment no walker can take: a sheer climb or drop (more than 5 yd up or down, at least
    // twice as steep as it is long). Stored legs recorded along a lift shaft carry them: walked as
    // a spline, the bot slid straight down the Undercity lift hub from the Ruins (z 61 -> -25)
    // instead of riding a car. Stairs and walkable ramps stay under the ratio.
    //
    // A live navmesh path (PathGenerator) only connects across walkable polygons, so short steep
    // stair chords (such as spiral staircases, e.g. z 87.5 -> 94.0 over a tight turn) pass up to
    // kNavmeshStairMaxDzYd while sheer floor drops (76.2 -> 0.0) and stored lift shafts still stop.
    inline constexpr float kShaftSegmentMinDropYd = 5.0f;
    inline constexpr float kNavmeshStairMaxDzYd = 10.0f;
    inline constexpr float kShaftSegmentSteepness = 2.0f;
    inline bool SegmentIsShaft(float ax, float ay, float az, float bx, float by, float bz, bool navmeshPath)
    {
        float const dz = std::fabs(bz - az);
        float const horizontal = std::hypot(bx - ax, by - ay);
        float const minDrop = navmeshPath ? kNavmeshStairMaxDzYd : kShaftSegmentMinDropYd;
        return dz > minDrop && dz > kShaftSegmentSteepness * horizontal;
    }
    inline bool SegmentIsShaft(float ax, float ay, float az, float bx, float by, float bz)
    {
        return SegmentIsShaft(ax, ay, az, bx, by, bz, false);
    }

    inline constexpr float kGroundWalkCheckDz = 6.0f;
    inline constexpr float kGroundDepartureYd = 2.0f;
    inline constexpr float kGroundMeshHorizontalYd = 0.5f;
    inline constexpr float kGroundMeshVerticalYd = 2.0f;
    inline constexpr uint32_t kGroundWalkCheckMs = 300u;
    inline constexpr float kGroundDropMaxHeightYd = 8.0f;
    inline constexpr float kGroundDropMaxUnsupportedYd = 20.0f;
    inline constexpr float kGroundDropLandingFloorYd = 1.5f;
    inline constexpr float kGroundDropTargetLevelYd = 3.0f;
    inline constexpr float kGroundDropEndGapYd = 1.5f;

    template <typename Point, typename Height, typename Mesh>
    std::optional<float> GroundFloorSupport(Point const& point, Height const& height, Mesh&& mesh)
    {
        if (auto const floor = height(point))
            return floor;
        return mesh(point);
    }

    template <typename Point>
    bool GroundMeshFloorNear(Point const& point, Point const& floor)
    {
        return std::fabs(floor.z - point.z) <= kGroundMeshVerticalYd &&
            std::hypot(floor.x - point.x, floor.y - point.y) <= kGroundMeshHorizontalYd;
    }

    enum class GroundPathProof { Unchecked, Partial, Complete };

    template <typename Point, typename Height, typename Mesh>
    std::optional<float> GroundPathFloor(Point const& point, Height const& height, Mesh const& mesh, bool complete)
    {
        auto const floor = complete ? mesh(point) : std::optional<float>(point.z);
        if (!floor)
            return std::nullopt;
        float const surface = height(point, *floor);
        float const drop = *floor - surface;
        if (!complete)
            return drop >= -0.1f && drop < kGroundDepartureYd ? std::optional<float>(surface) : std::nullopt;
        // A nearby lower floor can show through a missing plank. Deep terrain is a height lookup miss.
        return drop >= kGroundDepartureYd && drop <= 30.0f ? std::nullopt : floor;
    }

    // A smoothed stair path can run inside its step: the solid step just above the point carries the walk.
    inline constexpr float kGroundTreadAboveYd = 1.0f;

    template <typename Point, typename Height>
    std::optional<float> GroundTreadAbove(Point const& point, Height const& height)
    {
        float const tread = height(point, point.z + kGroundTreadAboveYd);
        return tread >= point.z && tread <= point.z + kGroundTreadAboveYd ? std::optional<float>(tread) : std::nullopt;
    }

    inline bool GroundDropPathReaches(uint32_t type, float endGap)
    {
        return (type & (kLandPathNormal | kLandPathIncomplete)) &&
            !(type & (kLandPathNoPath | kLandPathNotUsingPath | kLandPathShortcut)) &&
            endGap >= 0.0f && endGap < kGroundDropEndGapYd;
    }

    template <typename Point>
    bool GroundDropAllowed(Point from, Point to, Point target, float unsupportedYd, float floorOffset,
        bool landingOnMesh, bool lineClear, bool island = false)
    {
        auto const distance = [&](Point p) { return std::hypot(p.x - target.x, p.y - target.y, p.z - target.z); };
        float const drop = from.z - to.z;
        return drop > 0.0f && drop <= kGroundDropMaxHeightYd &&
            unsupportedYd >= 0.0f && unsupportedYd <= kGroundDropMaxUnsupportedYd &&
            std::fabs(floorOffset) <= kGroundDropLandingFloorYd &&
            (island || (std::fabs(to.z - target.z) <= kGroundDropTargetLevelYd && distance(to) < distance(from))) &&
            landingOnMesh && lineClear;
    }

    inline constexpr uint32_t kFollowRefusalRetryMs = 2000u;
    inline constexpr uint32_t kGroundFightRetryMs = kFollowRefusalRetryMs;

    template <typename Point>
    float GroundDistanceSquared(Point const& from, Point const& to)
    {
        float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
        return dx * dx + dy * dy + dz * dz;
    }

    template <typename Point>
    struct GroundReachRetry
    {
        std::optional<uint32_t> refusedMs;
        Point from{}, goal{};
        uint32_t firstRefusedMs = 0;

        bool Waiting(uint32_t now) const { return refusedMs && now - *refusedMs < kFollowRefusalRetryMs; }
        bool Recent(uint32_t now) const { return refusedMs && now - *refusedMs < 2 * kFollowRefusalRetryMs; }

        bool Due(uint32_t now, Point const& bot, Point const& target) const
        {
            return !Waiting(now) || (now != *refusedMs &&
                (GroundDistanceSquared(from, bot) >= 4.0f || GroundDistanceSquared(goal, target) >= 4.0f));
        }

        void Refused(uint32_t now, Point const& bot, Point const& target)
        {
            if (!Recent(now) ||
                GroundDistanceSquared(from, bot) >= 4.0f || GroundDistanceSquared(goal, target) >= 4.0f)
                firstRefusedMs = now;
            refusedMs = now;
            from = bot;
            goal = target;
        }
    };

    struct FollowRefusalRetry
    {
        std::optional<uint32_t> sinceMs;
        std::optional<uint32_t> unsupportedSinceMs;
        uint32_t checkedMs = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        bool wakePending = false;

        bool Changed(uint32_t now, float leaderX, float leaderY, float leaderZ) const
        {
            float const dx = leaderX - x, dy = leaderY - y, dz = leaderZ - z;
            return now - checkedMs >= kFollowRefusalRetryMs || dx * dx + dy * dy + dz * dz >= 1.0f;
        }

        bool ProbeDue(uint32_t now, float leaderX, float leaderY, float leaderZ) const
        {
            return wakePending || !sinceMs || Changed(now, leaderX, leaderY, leaderZ);
        }

        void Read(uint32_t now, float leaderX, float leaderY, float leaderZ)
        {
            checkedMs = now;
            x = leaderX;
            y = leaderY;
            z = leaderZ;
        }

        bool WakeDue(uint32_t now, float leaderX, float leaderY, float leaderZ)
        {
            if ((sinceMs || wakePending) && !Changed(now, leaderX, leaderY, leaderZ))
                return false;
            Read(now, leaderX, leaderY, leaderZ);
            wakePending = true;
            return true;
        }

        void Probed(uint32_t now, float leaderX, float leaderY, float leaderZ)
        {
            if (!sinceMs)
                sinceMs = now;
            Read(now, leaderX, leaderY, leaderZ);
            wakePending = false;
        }

        bool SupportRefusalDue(uint32_t now) const
        {
            return unsupportedSinceMs && now - *unsupportedSinceMs >= kFollowRefusalRetryMs;
        }

        bool CanTell(uint32_t now) const { return sinceMs && now - *sinceMs >= 10000u; }
    };

    template <typename Point>
    float GroundWalkDistance(Point const& a, Point const& b)
    {
        return std::hypot(b.x - a.x, b.y - a.y, b.z - a.z);
    }

    template <typename Point>
    struct GroundWalkFailure
    {
        Point point{};
        float walked = 0.0f;
        char const* reason = nullptr;
    };

    template <typename Point>
    struct RefusedFollowWalk
    {
        bool pending = false;
        std::optional<Point> prefixEnd;
        std::optional<Point> refusedAt;
        std::optional<uint32_t> prefixSpline;
    };

    template <typename Route>
    Route RefusedFollowPrefix(Route const& route, float badAt)
    {
        if (route.size() < 2 || badAt < 3.0f)
            return {};
        Route prefix{route.front()};
        float remaining = badAt - 1.0f;
        for (std::size_t i = 1; i < route.size(); ++i)
        {
            auto const& from = route[i - 1];
            auto const& to = route[i];
            float const length = GroundWalkDistance(from, to);
            if (remaining <= length)
            {
                float const t = remaining / length;
                prefix.emplace_back(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t,
                    from.z + (to.z - from.z) * t);
                return prefix;
            }
            if (length > 0.0f)
                prefix.push_back(to);
            remaining -= length;
        }
        return {};
    }

    inline constexpr float kFollowDetourSpotYd = 25.0f;
    inline constexpr float kPlayerFollowDetourSpotYd = 40.0f;
    inline constexpr float kFollowDetourRatio = 2.5f;
    inline constexpr float kFollowDetourExtraYd = 20.0f;
    inline constexpr float kFollowDetourHoldYd = 15.0f;

    inline bool IsFollowDetour(float straight, float walked, float spotLimit = kFollowDetourSpotYd)
    {
        return straight <= spotLimit && walked > kFollowDetourRatio * straight &&
            walked - straight > kFollowDetourExtraYd;
    }

    inline bool FollowDetourHoldNear(float playerDistance, bool seesPlayer)
    {
        return playerDistance <= kFollowDetourHoldYd && seesPlayer;
    }

    struct GroundFollowRead
    {
        uint32_t splineId = 0, checkedMs = 0;
        bool seen = false;

        bool Due(uint32_t id, uint32_t now)
        {
            if (seen && splineId == id && now - checkedMs < kGroundWalkCheckMs)
                return false;
            splineId = id;
            checkedMs = now;
            seen = true;
            return true;
        }
    };

    template <typename Point, typename At, typename HasFloor>
    std::optional<Point> LastGroundWalkPoint(Point current, int32_t begin, int32_t next, At at, HasFloor floor)
    {
        if (floor(current))
            return current;
        for (int32_t i = next; i > begin;)
        {
            Point const point = at(--i);
            if (floor(point))
                return point;
        }
        return std::nullopt;
    }

    inline bool GroundStopBelowFloor(float z, float floor)
    {
        return z < floor - 0.001f;
    }

    inline constexpr float kGroundStopNoPacketYd = 0.05f;

    inline bool GroundStopFloorNear(float z, float floor)
    {
        return floor - z < kGroundStopNoPacketYd && floor >= z - 0.5f;
    }

    inline bool GroundStopHeightInReach(float z, float floor)
    {
        return std::fabs(floor - z) <= kGroundMeshVerticalYd;
    }

    template <typename Point, typename Height, typename Mesh>
    bool GroundStopMeshSupport(Point const& point, Height const& height, Mesh&& mesh)
    {
        auto const floor = height(point);
        return (!floor || !GroundStopHeightInReach(point.z, *floor)) && mesh(point).has_value();
    }

    template <typename HeightAt>
    std::optional<float> GroundStopFloorAbove(float z, HeightAt heightAt)
    {
        float const top = z + 1.0f;
        float probe = std::nextafter(top, std::numeric_limits<float>::infinity());
        std::optional<float> nearest;
        // Height queries look down, so each hit can hide a lower floor closer to the feet.
        while (probe >= z)
        {
            float const floor = heightAt(probe);
            if (!(floor >= z && floor <= top && floor <= probe))
                break;
            nearest = floor;
            if (floor == z)
                break;
            probe = std::nextafter(floor, z);
        }
        return nearest;
    }

    struct GroundAnchorSupport
    {
        std::optional<float> height;
        bool mesh = false;

        explicit operator bool() const { return height.has_value() || mesh; }
    };

    template <typename Point>
    struct GroundStopAnchor
    {
        std::optional<Point> last;
        bool lastOnMesh = false;

        bool InReach(Point const& feet) const
        {
            return last && GroundDistanceSquared(*last, feet) <= 9.0f;
        }

        void Remember(Point feet, GroundAnchorSupport const& support)
        {
            if (support.height)
            {
                feet.z = *support.height;
                last = feet;
                lastOnMesh = false;
            }
            else if (support.mesh && (lastOnMesh || !InReach(feet)))
            {
                last = feet;
                lastOnMesh = true;
            }
        }

        bool StandOn(Point feet, float floor)
        {
            bool const needsLift = !GroundStopFloorNear(feet.z, floor);
            Remember(feet, {floor});
            return needsLift;
        }

        std::optional<Point> Correction(Point const& feet, bool hasFloor) const
        {
            if (!hasFloor && InReach(feet))
                return last;
            return std::nullopt;
        }
    };

    template <typename Point>
    Point GroundCrossingEnd(Point from, Point goal, float range)
    {
        float const dx = goal.x - from.x, dy = goal.y - from.y, dz = goal.z - from.z;
        float const distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance <= range)
            return goal;
        float const t = range / distance;
        return {from.x + dx * t, from.y + dy * t, from.z + dz * t};
    }

    template <typename Point, typename At, typename Floor>
    int32_t FirstGroundDeparture(Point from, int32_t first, int32_t end, At at, Floor floor,
        GroundWalkFailure<Point>* failure = nullptr, bool checkEveryStep = false, float maxDrop = kGroundDepartureYd)
    {
        auto support = floor(from);
        if (checkEveryStep && !support && first < end)
        {
            if (failure)
                *failure = {from, 0.0f, "start floor"};
            return first;
        }
        int32_t unsupportedAt = end;
        float walked = 0.0f;
        for (int32_t i = first; i < end; ++i)
        {
            Point const to = at(i);
            if (checkEveryStep || to.z < from.z)
            {
                float const dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
                int const samples = static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy + dz * dz) * 2.0f));
                for (int j = 1; j <= samples; ++j)
                {
                    float const t = float(j) / float(samples);
                    Point const point{from.x + dx * t, from.y + dy * t, from.z + dz * t};
                    auto const nextFloor = floor(point);
                    if (nextFloor && (!support || (*support - *nextFloor <= maxDrop &&
                            (!checkEveryStep || *nextFloor - *support <= kGroundDepartureYd))))
                    {
                        support = nextFloor;
                        unsupportedAt = end;
                        continue;
                    }
                    if (unsupportedAt == end)
                    {
                        unsupportedAt = i;
                        if (failure)
                            *failure = {point, walked + GroundWalkDistance(from, point), nextFloor ? "step height" : "gap"};
                    }
                    if (checkEveryStep || (support && *support - point.z > kGroundDepartureYd))
                        return unsupportedAt;
                }
            }
            else if (auto const nextFloor = floor(to))
            {
                support = nextFloor;
                unsupportedAt = end;
            }
            if (failure)
                walked += GroundWalkDistance(from, to);
            from = to;
        }
        return end;
    }

    // The walk's floor with the steps above the path. A point without any floor right beside such a step is a hole:
    // then the rule without the steps has to allow the whole walk too.
    template <typename Point, typename At, typename Floor, typename Height>
    int32_t GroundTreadDeparture(Point const& from, int32_t first, int32_t end, At const& at, Floor const& floor,
        Height const& height, GroundWalkFailure<Point>* failure = nullptr)
    {
        bool tread = false, missing = false, hole = false;
        GroundWalkFailure<Point> note;
        int32_t const departure = FirstGroundDeparture(from, first, end, at, [&](Point const& p) -> std::optional<float>
        {
            if (auto const known = floor(p))
            {
                tread = missing = false;
                return known;
            }
            auto const step = GroundTreadAbove(p, height);
            hole = hole || (step ? missing : tread);
            tread = tread || step.has_value();
            missing = !step;
            return step;
        }, failure ? &note : nullptr);
        // The stricter answer counts: a walk refused with the steps stays refused without them.
        if (hole && departure == end)
            return FirstGroundDeparture(from, first, end, at, floor, failure);
        if (failure && note.reason)
            *failure = note;
        return departure;
    }

    template <typename Point, typename At, typename Floor>
    int32_t FirstUnsupportedFollowClimb(Point from, int32_t first, int32_t end, At at, Floor floor)
    {
        constexpr float minRise = 2.5f;
        constexpr float minSlope = 1.55f; // The climb from the lower pool to the ledge is about 58 degrees.
        constexpr float floorTolerance = 1.0f;
        Point unchecked = from;
        float startZ = from.z;
        int32_t next = first;
        for (int32_t i = first; i < end; ++i)
        {
            Point const to = at(i);
            float const rise = to.z - from.z;
            float const run = std::hypot(to.x - from.x, to.y - from.y);
            if (rise <= minSlope * run && (rise != 0.0f || run != 0.0f))
            {
                startZ = to.z;
                unchecked = to;
                next = i + 1;
            }
            else if (to.z - startZ > minRise)
            {
                for (; next <= i; ++next)
                {
                    Point const step = at(next);
                    int const samples = static_cast<int>(std::ceil(2.0f * GroundWalkDistance(unchecked, step)));
                    for (int j = 0; j < samples; ++j)
                    {
                        float const t = (j + 0.5f) / samples;
                        float const x = unchecked.x + (step.x - unchecked.x) * t;
                        float const y = unchecked.y + (step.y - unchecked.y) * t;
                        float const z = unchecked.z + (step.z - unchecked.z) * t;
                        if (std::fabs(floor(x, y, z) - z) > floorTolerance)
                            return next;
                    }
                    unchecked = step;
                }
            }
            from = to;
        }
        return end;
    }

    // Steeper than anybody can walk: more height than way.
    inline bool GroundWalkLegSteep(float ax, float ay, float az, float bx, float by, float bz)
    {
        float const dx = bx - ax, dy = by - ay;
        return std::fabs(bz - az) > 1.2f * std::sqrt(dx * dx + dy * dy);
    }

    template <typename HasFloor>
    bool GroundWalkLegSupported(float ax, float ay, float az, float bx, float by, float bz, HasFloor const& floor)
    {
        float const dx = bx - ax, dy = by - ay, dz = bz - az;
        if (std::fabs(dz) <= kGroundWalkCheckDz)
            return true;
        int const samples = static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy + dz * dz) / 2.0f));
        for (int i = 1; i < samples; ++i)
        {
            float const t = float(i) / float(samples);
            if (!floor(ax + dx * t, ay + dy * t, az + dz * t))
                return false;
        }
        return true;
    }

    template <typename Point, typename At, typename HasFloor, typename AllowsDrop>
    int32_t FirstUnsupportedGroundLeg(Point from, int32_t first, int32_t end, At at, HasFloor floor, AllowsDrop allowsDrop,
        GroundWalkFailure<Point>* failure = nullptr)
    {
        auto steepFrom = from;
        int32_t steepFirst = first;
        float walked = 0.0f, steepWalked = 0.0f;
        for (int32_t i = first; i < end; ++i)
        {
            Point const to = at(i);
            if (GroundWalkLegSteep(from.x, from.y, from.z, to.x, to.y, to.z))
            {
                if ((from.z - steepFrom.z) * (to.z - from.z) < 0.0f)
                {
                    steepFrom = from;
                    steepFirst = i;
                    steepWalked = walked;
                }
                auto const supported = [&](float x, float y, float z)
                {
                    if (floor(x, y, z))
                        return true;
                    if (failure)
                    {
                        Point const sample{x, y, z};
                        *failure = {sample, steepWalked + GroundWalkDistance(steepFrom, sample), "gap"};
                    }
                    return false;
                };
                if (!GroundWalkLegSupported(steepFrom.x, steepFrom.y, steepFrom.z, to.x, to.y, to.z, supported) &&
                    !allowsDrop(steepFrom, to, steepFirst))
                    return steepFirst;
            }
            else if (from.x != to.x || from.y != to.y || from.z != to.z)
            {
                steepFrom = to;
                steepFirst = i + 1;
                if (failure)
                    steepWalked = walked + GroundWalkDistance(from, to);
            }
            if (failure)
                walked += GroundWalkDistance(from, to);
            from = to;
        }
        return end;
    }

    template <typename Point>
    bool FollowFloorStep(Point const& previous, Point const& sample, Point const& reached)
    {
        return std::hypot(sample.x - reached.x, sample.y - reached.y) <= 0.5f &&
            std::fabs(previous.z - reached.z) <= 1.5f;
    }

    template <typename Point>
    bool FollowFloorEnd(Point const& reached, Point const& end)
    {
        return std::fabs(reached.z - end.z) <= 0.5f;
    }

    inline constexpr float kFollowMapLinkHeightYd = 2.5f; // the reach of the follower's own floor check

    template <typename Point>
    bool FollowMapLinkMatches(Point const& from, Point const& to, Point const& entry, Point const& exit)
    {
        auto const matches = [](Point const& a, Point const& b)
        {
            // The path builder moves a corner to the drawn floor (0.46 yd at the end of Sunken Temple's stair link, perhaps
            // more at its start), so the ground plan names the link. The height only keeps other floors out.
            return std::hypot(a.x - b.x, a.y - b.y) <= 0.25f && std::fabs(a.z - b.z) <= kFollowMapLinkHeightYd;
        };
        return matches(from, entry) && matches(to, exit) && std::hypot(exit.x - entry.x, exit.y - entry.y) <= 10.0f &&
            std::fabs(exit.z - entry.z) <= 2.5f;
    }

    template <typename Point, typename Floor, typename Clear>
    bool FollowMapLinkSafe(Point const& from, Point const& to, Floor floor, Clear clear)
    {
        return floor(from) && floor(to) && clear(from, to);
    }

    // The core's launch drops a point closer than 0.1 yd to the one before it. They go first here, so that the link
    // numbers still fit the launched spline.
    template <typename Route>
    Route FollowPointsApart(Route const& route)
    {
        Route apart;
        for (auto const& p : route)
            if (apart.empty() || std::hypot(std::hypot(p.x - apart.back().x, p.y - apart.back().y),
                p.z - apart.back().z) >= 0.1f)
                apart.push_back(p);
        return apart;
    }

    struct FollowFloorRepair
    {
        std::size_t floorPoint = 0;
        std::vector<int32_t> links;

        explicit operator bool() const { return floorPoint || !links.empty(); }
    };

    template <typename Route, typename BlockedAt, typename SampleLeg, typename AcceptLink>
    std::pair<Route, FollowFloorRepair> FollowFloorPoints(Route const& route, BlockedAt blockedAt, SampleLeg sampleLeg,
        AcceptLink acceptLink)
    {
        constexpr int pointLimit = 40;
        FollowFloorRepair repair;
        Route repaired = route;
        int pointsLeft = pointLimit;
        for (std::size_t blocked = blockedAt(repaired, repair.links); blocked < repaired.size();)
        {
            auto const& from = repaired[blocked - 1];
            auto const& to = repaired[blocked];
            auto end = blocked;
            if (acceptLink(from, to))
                repair.links.push_back(static_cast<int32_t>(blocked));
            else
            {
                float const samples = std::ceil(std::hypot(to.x - from.x, to.y - from.y));
                Route leg;
                if (!(samples > 1 && samples <= pointsLeft + 1) ||
                    !sampleLeg(from, to, static_cast<int>(samples), leg) || leg.size() != std::size_t(samples) - 1)
                    return {};
                if (!repair.floorPoint)
                    repair.floorPoint = blocked;
                end += leg.size();
                repaired.insert(repaired.begin() + blocked, leg.begin(), leg.end());
                pointsLeft -= static_cast<int>(leg.size());
            }
            blocked = blockedAt(repaired, repair.links);
            if (blocked <= end)
                return {};
        }
        if (!repair)
            return {};
        return {std::move(repaired), std::move(repair)};
    }

    // Where a multi-point dispatch cuts its path at a shaft: the end point of the first sheer
    // segment (so the walked prefix stops at its top or bottom), or `pointCount` when none.
    // `at(i, x, y, z)` reads point i; points with index < `navmeshPointCount` came from a live
    // navmesh query and allow short stair segments up to kNavmeshStairMaxDzYd.
    template <typename At>
    std::size_t FirstShaftIndex(std::size_t pointCount, At&& at, std::size_t navmeshPointCount = 0)
    {
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        for (std::size_t i = 0; i < pointCount; ++i)
        {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            at(i, x, y, z);
            if (i && SegmentIsShaft(px, py, pz, x, y, z, i < navmeshPointCount))
                return i;
            px = x;
            py = y;
            pz = z;
        }
        return pointCount;
    }

    // Per-bot memory of the last move refused at a shaft: repeating the exact
    // same refused move from the same origin cell backs off for kShaftRefusalMs
    // instead of clearing motion and re-pathing every tick.
    inline constexpr std::uint32_t kShaftRefusalMs = 5000;
    inline constexpr float kShaftRefusalGridYd = 2.0f;

    struct ShaftRefusal
    {
        bool set = false;
        std::uint32_t mapId = 0;
        std::int32_t cellX = 0, cellY = 0, cellZ = 0;
        std::int32_t originX = 0, originY = 0, originZ = 0;
        std::uint32_t sinceMs = 0;
    };

    inline std::int32_t ShaftRefusalCell(float v)
    {
        if (v != v)
            return 0;
        return static_cast<std::int32_t>(std::floor(v / kShaftRefusalGridYd));
    }

    inline ShaftRefusal ShaftRefusalFor(std::uint32_t mapId, float x, float y, float z,
        float fromX, float fromY, float fromZ, std::uint32_t nowMs)
    {
        ShaftRefusal r;
        r.set = true;
        r.mapId = mapId;
        r.cellX = ShaftRefusalCell(x);
        r.cellY = ShaftRefusalCell(y);
        r.cellZ = ShaftRefusalCell(z);
        r.originX = ShaftRefusalCell(fromX);
        r.originY = ShaftRefusalCell(fromY);
        r.originZ = ShaftRefusalCell(fromZ);
        r.sinceMs = nowMs;
        return r;
    }

    inline bool ShaftRefusalActive(ShaftRefusal const& r, std::uint32_t mapId, float x, float y, float z,
        float fromX, float fromY, float fromZ, std::uint32_t nowMs, std::uint32_t retryMs = kShaftRefusalMs)
    {
        if (!r.set || static_cast<std::uint32_t>(nowMs - r.sinceMs) >= retryMs)
            return false;
        return r.mapId == mapId &&
            r.cellX == ShaftRefusalCell(x) && r.cellY == ShaftRefusalCell(y) && r.cellZ == ShaftRefusalCell(z) &&
            r.originX == ShaftRefusalCell(fromX) && r.originY == ShaftRefusalCell(fromY) && r.originZ == ShaftRefusalCell(fromZ);
    }

    // What the leg replay decided (RouteReplayDecide).
    enum class RouteReplayVerdict : std::uint8_t
    {
        WalkMeshPath = 0, // a goal ahead is reachable: walk the mesh's path
        WalkStored = 1,   // no goal ahead is reachable: keep today's behaviour
    };

    // A mesh goal answer the dispatch measured (RouteReplayDecide).
    struct RouteReplayProbe
    {
        bool reachable = false; // the mesh path reaches the goal
        float meshLengthYd = 0.0f; // the mesh path's own length
        float storedLengthYd = 0.0f; // bot to the goal along the stored points
        bool lastPoint = false; // the answer concerns the leg's first goal
    };

    // A goal ahead is kept when the mesh reaches it and the answer is not an
    // absurd detour around the stored stretch (a jump down, a gap): the
    // player-like walk holds the stored line, not the mesh around it.
    inline bool RouteReplayAcceptsProbe(RouteReplayProbe const& probe)
    {
        if (!probe.reachable || probe.meshLengthYd <= 0.0f || probe.storedLengthYd <= 0.0f)
            return false;
        return probe.meshLengthYd <= kRouteReplayDetourRatio * probe.storedLengthYd;
    }

    // Which points to ask the mesh about, longest stretch first: the leg's
    // last point, then the index halved toward the head, kRouteReplayHalvings
    // times. Skips the head point (the bot stands on it). Returns leg indices
    // into the dispatched points (past the bot).
    inline std::vector<std::size_t> RouteReplayGoals(std::size_t pointCount)
    {
        std::vector<std::size_t> goals;
        if (pointCount < 2)
            return goals;
        std::size_t goal = pointCount - 1;
        for (std::uint32_t tried = 0; tried <= kRouteReplayHalvings; ++tried)
        {
            if (goal < 1)
                break;
            goals.push_back(goal);
            goal /= 2;
        }
        return goals;
    }

    // Whether the leg may be replayed at all: a route the hazards rewrote
    // keeps its own bent shape, and a mesh answer over a water or missing
    // leg must never replace the stored points (legs through water, over
    // missing mesh, special legs).
    inline bool RouteReplayApplies(bool hazardRewrotePath, bool botInWater)
    {
        return !hazardRewrotePath && !botInWater;
    }
}
