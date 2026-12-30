#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ai
{
    // A follower under water whose dry way to the player (or the nearest dry member) is short, while the floor path
    // is much longer, swims up and out to a walkable edge instead.
    inline constexpr float kUnderwaterShortcutMaxStraightYd = 60.0f, kUnderwaterShortcutPathRatio = 2.0f,
        kUnderwaterShortcutEdgeAboveYd = 2.0f;
    inline constexpr std::uint32_t kUnderwaterShortcutProbeMs = 3000;
    inline constexpr std::uint32_t kUnderwaterShortcutClimbMs = 10000;
    inline constexpr float kUnderwaterShortcutRetryMoveYd = 5.0f;
    inline constexpr float kUnderwaterShortcutRingYd = 2.0f, kUnderwaterShortcutRingSlackYd = 6.0f;
    inline constexpr std::size_t kUnderwaterShortcutPathSearches = 4;

    inline bool UnderwaterShortcutWanted(bool real, bool wet, bool fight, bool botLed, float straight, float path)
    {
        return real && wet && !fight && !botLed && straight > 0.0f &&
            straight <= kUnderwaterShortcutMaxStraightYd && path > kUnderwaterShortcutPathRatio * straight;
    }

    inline bool UnderwaterEdgeInBand(float ground, float surface)
    {
        return ground >= surface && ground <= surface + kUnderwaterShortcutEdgeAboveYd;
    }

    // One attempt is kept for three seconds, and tried again after the bot or the goal moved over 5 yd.
    struct UnderwaterShortcutWatch
    {
        std::uint32_t lastMs = 0;
        float botX = 0.0f, botY = 0.0f, botZ = 0.0f;
        float goalX = 0.0f, goalY = 0.0f, goalZ = 0.0f;
    };

    struct UnderwaterClimbMemory
    {
        UnderwaterShortcutWatch watch;
        std::uint32_t spline = 0;
        std::uint32_t startMs = 0;
    };

    // The running climb-out holds its bot for at most ten seconds: a station walk, loot or a new follow order waits.
    inline bool UnderwaterShortcutClimbRunning(std::uint32_t spline, std::uint32_t botSpline, bool finalized,
        std::uint32_t startMs, std::uint32_t nowMs)
    {
        return spline != 0 && spline == botSpline && !finalized && nowMs - startMs < kUnderwaterShortcutClimbMs;
    }

    inline bool UnderwaterShortcutWaitOver(UnderwaterShortcutWatch const& watch, std::uint32_t nowMs)
    {
        return !watch.lastMs || nowMs - watch.lastMs >= kUnderwaterShortcutProbeMs;
    }

    inline bool UnderwaterShortcutRetryDue(UnderwaterShortcutWatch const& watch, std::uint32_t nowMs,
        float botX, float botY, float botZ, float goalX, float goalY, float goalZ)
    {
        if (!UnderwaterShortcutWaitOver(watch, nowMs)) return false;
        if (!watch.lastMs) return true;
        float const botDx = botX - watch.botX, botDy = botY - watch.botY, botDz = botZ - watch.botZ;
        float const goalDx = goalX - watch.goalX, goalDy = goalY - watch.goalY, goalDz = goalZ - watch.goalZ;
        float const moved2 = kUnderwaterShortcutRetryMoveYd * kUnderwaterShortcutRetryMoveYd;
        return botDx * botDx + botDy * botDy + botDz * botDz > moved2 ||
            goalDx * goalDx + goalDy * goalDy + goalDz * goalDz > moved2;
    }

    inline void UnderwaterShortcutRecordAttempt(UnderwaterShortcutWatch& watch, std::uint32_t nowMs,
        float botX, float botY, float botZ, float goalX, float goalY, float goalZ)
    {
        watch.lastMs = nowMs;
        watch.botX = botX; watch.botY = botY; watch.botZ = botZ;
        watch.goalX = goalX; watch.goalY = goalY; watch.goalZ = goalZ;
    }

    struct UnderwaterShortcutPlace { float x = 0.0f, y = 0.0f; };

    // Seven directions within 90 degrees left and right of the straight line to the goal, rings of 2 yards,
    // at most the straight distance plus 6 yards; the straight line first.
    inline std::vector<UnderwaterShortcutPlace> UnderwaterShortcutPlaces(float botX, float botY, float goalX,
        float goalY, float straight)
    {
        std::vector<UnderwaterShortcutPlace> places;
        float const heading = std::atan2(goalY - botY, goalX - botX);
        float const offsets[] = {
            0.0f, -0.5235988f, 0.5235988f, -1.0471976f, 1.0471976f, -1.5707963f, 1.5707963f };
        float const reach = straight + kUnderwaterShortcutRingSlackYd + 0.001f;
        for (float radius = kUnderwaterShortcutRingYd; radius <= reach; radius += kUnderwaterShortcutRingYd)
            for (float offset : offsets)
                places.push_back({ botX + std::cos(heading + offset) * radius,
                    botY + std::sin(heading + offset) * radius });
        return places;
    }

    enum class UnderwaterPlaceVerdict { Skip, Searched, Found };

    // The floor path is read once per attempt, before at most four path searches for candidate edges.
    template <class BottomPathYd, class TryPlace>
    inline bool UnderwaterShortcutAttempt(bool real, bool wet, bool fight, bool botLed, float botX, float botY,
        float goalX, float goalY, float straight, BottomPathYd bottomPathYd, TryPlace tryPlace)
    {
        float const pathYd = bottomPathYd();
        if (!UnderwaterShortcutWanted(real, wet, fight, botLed, straight, pathYd)) return false;
        std::size_t searches = 0;
        for (UnderwaterShortcutPlace const& place : UnderwaterShortcutPlaces(botX, botY, goalX, goalY, straight))
        {
            UnderwaterPlaceVerdict const verdict = tryPlace(place);
            if (verdict == UnderwaterPlaceVerdict::Found) return true;
            if (verdict == UnderwaterPlaceVerdict::Searched && ++searches >= kUnderwaterShortcutPathSearches)
                return false;
        }
        return false;
    }
}
