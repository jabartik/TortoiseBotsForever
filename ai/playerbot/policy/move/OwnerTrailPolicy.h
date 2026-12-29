// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) Karrz (Karrz1). From WoW Forever Bots (Karrz1/Karrz-playerbots-wow-forever, src/modules/PlayerbotV2/Fleet/OwnerTrail.h, 476b0ff), GPL-2.0-or-later; used in this AGPL-3.0 module under the "or later" grant.
// The file is Karrz's own work (listed under "Files that are Karrz's own work" in that repository's NOTICE.md). What changed here: the namespace (ai), the
// header comment's caller (our PlayerbotAI::UpdateOwnerSteps and FollowAction::FollowOwnerSteps), and the file name; the logic and the numbers are his.

// A player's bots take the way he went where the navmesh has none (AiPlayerbot.FollowOwnerSteps).
//
// Karrz 2026-10-31: "On the way up to the UBRS, that they jump up the chains and run along and then jump onto the ledge. And if they
// can't, after 15 seconds, they automatically appear on you." The climb from the Blackrock Mountain floor to the Spire is a run up a
// chain, a jump to the next and a jump onto the ledge: no walking route on the navmesh, so the follow stood under the chain. A player gets
// there by doing it, so the bots do what he did: each bot's own update keeps the last stretch of his way (OwnerTrail: a step every
// kTrailStepYd while he runs, and each jump with where he left the ground, where he came down and how long he was in the air), and a
// bot that has had no walking route to him for a moment while it stands on that way walks it step by step and makes his jumps.
// When it cannot (it fell off, the way is gone), the catch-up (OwnerCatchUpPolicy.h) sets it down beside him after its 15 s.
//
// Pure logic for PlayerbotAI::UpdateOwnerSteps and FollowAction::FollowOwnerSteps; the world state is read and the moves are made by the caller. Tested in
// tools/test_follow_owner_steps.cpp.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <type_traits>

namespace ai
{

struct TrailStep
{
    float x = 0.f, y = 0.f, z = 0.f;
    uint32_t ms = 0;              // when he was here
    bool jump = false;            // the way into this step from the one before is a jump
    uint32_t air_ms = 0;          // a jump: how long he was in the air
};

constexpr float    kTrailStepYd      = 3.0f;      // a step is kept every this far while he runs
constexpr float    kTrailTeleportYd  = 40.0f;     // farther than this between two looks is a teleport, not a run: the way is forgotten
constexpr uint32_t kTrailKeepMs      = 120000u;   // steps older than this are forgotten
constexpr size_t   kTrailMaxSteps    = 160u;
constexpr float    kTrailJoinYd      = 6.0f;      // a bot this close to a step (and kTrailJoinDz in height) can join the way there
constexpr float    kTrailJoinDz      = 3.0f;
constexpr float    kTrailArriveYd    = 1.5f;      // a bot this close to its next step goes on to the one after
constexpr float    kTrailArriveDz    = 2.5f;
constexpr uint32_t kTrailStepMaxMs   = 4000u;     // a step the bot does not reach in this long ends the walk (catch-up takes over)
constexpr float    kTrailJumpMinYd   = 1.0f;      // a jump shorter than this (a hop on the spot) is not kept as a jump
constexpr float    kTrailJumpMaxYd   = 25.0f;     // nor one longer (a fall off a cliff is follow_drop's, a long one a knockback)

struct OwnerTrail
{
    std::deque<TrailStep> steps;
    struct { std::optional<uint32_t> reached, end; } ground;
    bool falling = false;
    bool has_ground = false;
    float gx = 0.f, gy = 0.f, gz = 0.f;          // where he last stood on the ground
    uint32_t fall_start_ms = 0;
    bool has_last = false;
    float lx = 0.f, ly = 0.f, lz = 0.f;          // where he was at the last look

    void Clear()
    {
        steps.clear();
        ground = {};
        falling = false;
        has_ground = false;
        has_last = false;
    }
};

inline float TrailDist(float ax, float ay, float az, float bx, float by, float bz)
{
    return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz));
}

constexpr float kOwnerGapHopYd = 15.0f;
constexpr float kOwnerGapHeightYd = 6.0f;
constexpr float kFollowGroundTrailPieceYd = 7.0f;
constexpr float kFollowGroundTrailResumeYd = 0.5f;
constexpr float kFollowTrailLeaderYd = 80.0f;
constexpr float kFollowTrailJoinYd = 10.0f;
constexpr float kFollowTrailDetourRatio = 2.0f;
constexpr float kOwnerGapTrailYd = kFollowTrailLeaderYd;
constexpr float kGroundTrailHeightYd = 1.5f;

inline TrailStep const* GroundTrailSupport(OwnerTrail const* trail, TrailStep const& point)
{
    if (!trail)
        return nullptr;
    auto const found = std::find_if(trail->steps.rbegin(), trail->steps.rend(), [&](TrailStep const& step)
    {
        return !step.jump && std::fabs(step.z - point.z) <= kGroundTrailHeightYd &&
            std::hypot(step.x - point.x, step.y - point.y) <= kTrailStepYd;
    });
    return found != trail->steps.rend() ? &*found : nullptr;
}

inline bool GroundTrailSupports(OwnerTrail const* trail, TrailStep const& point)
{
    return GroundTrailSupport(trail, point) != nullptr;
}

template <typename Reachable>
int FollowTrailDetourJoin(OwnerTrail const& trail, TrailStep const& bot, TrailStep const& leader, float walked,
    Reachable reachable, bool refused = false)
{
    float const gap = TrailDist(bot.x, bot.y, bot.z, leader.x, leader.y, leader.z);
    if (trail.falling || gap > kFollowTrailLeaderYd || walked <= kFollowTrailDetourRatio * gap)
        return -1;

    int join = -1;
    float nearest = kFollowTrailJoinYd;
    for (int i = int(trail.steps.size()) - (refused ? 2 : 1); i >= 0; --i)
    {
        auto const& step = trail.steps[i];
        float const distance = TrailDist(bot.x, bot.y, bot.z, step.x, step.y, step.z);
        if (distance <= nearest && (join < 0 || distance < nearest) && reachable(step))
        {
            join = i;
            nearest = distance;
        }
    }
    if (join < 0 || std::size_t(join) + 1 == trail.steps.size())
        return -1;

    float length = nearest;
    for (std::size_t i = join + 1; i < trail.steps.size(); ++i)
    {
        auto const& from = trail.steps[i - 1];
        auto const& to = trail.steps[i];
        if (to.jump)
            return -1;
        length += TrailDist(from.x, from.y, from.z, to.x, to.y, to.z);
    }
    auto const& last = trail.steps.back();
    length += TrailDist(last.x, last.y, last.z, leader.x, leader.y, leader.z);
    return walked > kFollowTrailDetourRatio * length ? join : -1;
}

struct GroundTrailPiece
{
    std::size_t nextJoin = 0;
    std::optional<uint32_t> reached;
};

template <typename Clear, typename Append>
bool FollowGroundTrailWalk(OwnerTrail const& trail, TrailStep from, TrailStep const& leader, Clear clear, Append append,
    bool continuing = false, GroundTrailPiece* piece = nullptr)
{
    auto const distance = [](auto const& a, auto const& b) { return TrailDist(a.x, a.y, a.z, b.x, b.y, b.z); };
    auto const between = [](auto const& a, auto const& b, float t)
    { return TrailStep{a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)}; };
    if (trail.steps.empty() || trail.falling || distance(from, leader) > kFollowTrailLeaderYd)
        return false;
    auto const step = [&](std::size_t i) -> TrailStep const& { return i < trail.steps.size() ? trail.steps[i] : leader; };
    std::size_t first = trail.steps.size() + 1;
    float nearest = kFollowTrailLeaderYd;
    bool nearestIsJump = false;
    bool recordedJoin = false;
    TrailStep join;
    auto const firstJump = std::find_if(trail.steps.begin(), trail.steps.end(), [](auto const& p) { return p.jump; });
    auto const clearLeg = [&](TrailStep const& to, bool recorded, bool afterJump)
    {
        if constexpr (std::is_invocable_v<Clear, TrailStep const&, TrailStep const&, bool, bool>)
            return clear(from, to, recorded, afterJump);
        else
            return clear(from, to, recorded);
    };
    auto const latest = trail.steps.back().ms;
    bool const longTail = distance(trail.steps.back(), leader) > kTrailStepYd;
    for (std::size_t i = trail.steps.size(); i > (piece ? piece->nextJoin : 0); --i)
    {
        auto const &a = step(i - 1), &b = step(i);
        if (trail.ground.reached && latest - a.ms > latest - *trail.ground.reached)
            break;
        float const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        float const lengthSquared = dx * dx + dy * dy + dz * dz;
        float const dot = (from.x - a.x) * dx + (from.y - a.y) * dy + (from.z - a.z) * dz;
        auto const point = lengthSquared > 0.0f ? between(a, b, std::clamp(dot / lengthSquared, 0.f, 1.f)) : a;
        float const gap = distance(from, point);
        bool const pastTakeoff = b.jump && dot > 0.0f;
        bool const afterJump = (longTail && i == trail.steps.size()) || trail.steps.begin() + (i - 1) >= firstJump;
        bool const resume = (continuing || trail.ground.reached) && gap <= kFollowGroundTrailResumeYd &&
            !afterJump && !b.jump;
        if (gap >= nearest || gap > kOwnerGapHopYd)
            continue;
        if (!pastTakeoff && gap > 0.001f && !clearLeg(point, resume, afterJump))
            continue;
        nearest = gap;
        nearestIsJump = pastTakeoff;
        // The jump chord can place the bot past takeoff, but only a later walk can be joined from it.
        if (nearestIsJump)
            continue;
        join = point;
        recordedJoin = resume;
        first = i - 1;
    }
    if (!nearestIsJump && nearest > kFollowTrailJoinYd)
        return false;
    float remaining = kFollowGroundTrailPieceYd;
    for (std::size_t i = first; i <= trail.steps.size() && remaining > 0.001f; ++i)
    {
        if (i != first && step(i).jump)
            break;
        auto const& end = i == first ? join : step(i);
        float const length = distance(from, end);
        bool const live = i == trail.steps.size();
        bool const unrecorded = longTail && (live || (i == first && i + 1 == trail.steps.size()));
        bool const needsOwnFloor = unrecorded || (i == first && trail.steps.begin() + first >= firstJump);
        auto const to = length <= remaining ? end : between(from, end, remaining / length);
        if (length > 0.001f && !clearLeg(to, !unrecorded && (i != first || recordedJoin), needsOwnFloor))
        {
            if (piece && i != first && !live)
                piece->nextJoin = i;
            return false;
        }
        if (piece && !live && length <= remaining)
            piece->reached = step(i).ms;
        if (length <= 0.001f)
            continue;
        append(to, live && (!longTail || length <= remaining));
        from = to;
        remaining -= std::min(remaining, length);
    }
    return remaining < kFollowGroundTrailPieceYd;
}

inline bool FollowFallbackTooLow(float fromZ, float leaderZ, float endZ, bool hasTrail)
{
    constexpr float maxDrop = 4.0f;
    return std::min(fromZ, leaderZ) - endZ > maxDrop && (hasTrail || std::fabs(fromZ - leaderZ) <= maxDrop);
}

inline void TrimOwnerGapTrail(OwnerTrail& trail, float x, float y, float z)
{
    float length = 0.0f;
    for (std::size_t i = trail.steps.size(); i > 0; --i)
    {
        auto const& step = trail.steps[i - 1];
        length += TrailDist(x, y, z, step.x, step.y, step.z);
        if (length > kOwnerGapTrailYd)
        {
            trail.steps.erase(trail.steps.begin(), trail.steps.begin() + i);
            if (trail.steps.empty())
                trail.ground = {};
            break;
        }
        x = step.x;
        y = step.y;
        z = step.z;
    }
}

inline bool OwnerTrailFollowsDrop(OwnerTrail const& trail, TrailStep const& from, TrailStep const& to)
{
    if (trail.falling || from.z - to.z <= kOwnerGapHeightYd)
        return false;
    auto const closeToStep = [](TrailStep const& a, TrailStep const& b) {
        return std::fabs(a.z - b.z) <= kTrailArriveDz && TrailDist(a.x, a.y, b.z, b.x, b.y, b.z) <= kTrailJoinYd;
    };
    for (std::size_t i = trail.steps.size(); i > 1; --i)
    {
        auto const& landing = trail.steps[i - 1];
        auto const& takeoff = trail.steps[i - 2];
        if (landing.jump && takeoff.z - landing.z > kOwnerGapHeightYd)
            return closeToStep(from, takeoff) && closeToStep(to, landing);
    }
    return false;
}

inline bool FollowLedgeLandingTooLow(OwnerTrail const* trail, TrailStep const& from, float leaderZ, TrailStep const& landing)
{
    return FollowFallbackTooLow(from.z, leaderZ, landing.z, trail && !trail->falling && trail->steps.size() >= 2) &&
        (!trail || !OwnerTrailFollowsDrop(*trail, from, landing));
}

template <typename Safe>
TrailStep const* OwnerGapLanding(OwnerTrail const& trail, TrailStep const& bot, TrailStep const& owner, Safe safe)
{
    float const gap = TrailDist(bot.x, bot.y, bot.z, owner.x, owner.y, owner.z);
    if (trail.falling || std::fabs(owner.z - bot.z) > kOwnerGapHeightYd)
        return nullptr;
    for (std::size_t i = trail.steps.size(); i > 1; --i)
    {
        TrailStep const& to = trail.steps[i - 1];
        float const distance = TrailDist(bot.x, bot.y, bot.z, to.x, to.y, to.z);
        if (distance < kTrailStepYd || distance > kOwnerGapHopYd || std::fabs(to.z - bot.z) > kOwnerGapHeightYd ||
            TrailDist(to.x, to.y, to.z, owner.x, owner.y, owner.z) + kTrailStepYd > gap)
            continue;
        for (std::size_t j = i - 1; j > 0; --j)
        {
            TrailStep const& from = trail.steps[j - 1];
            if (std::fabs(from.z - bot.z) > kTrailArriveDz ||
                TrailDist(from.x, from.y, from.z, to.x, to.y, to.z) > kOwnerGapHopYd)
                break;
            if (TrailDist(bot.x, bot.y, bot.z, from.x, from.y, from.z) <= kTrailJoinYd)
            {
                if (safe(to))
                    return &to;
                break;
            }
            if (trail.steps[j].jump)
                break;
        }
    }
    return nullptr;
}

inline void TrailPush(OwnerTrail& t, float x, float y, float z, uint32_t now_ms, bool jump, uint32_t air_ms)
{
    t.steps.push_back({ x, y, z, now_ms, jump, air_ms });
    while (t.steps.size() > kTrailMaxSteps)
        t.steps.pop_front();
}

// Feeds one look at the owner. usable: on the ground or in the air of his own doing (not on a taxi, a ship, a vehicle, swimming, dead).
// falling: his movement says he is in the air (a jump or a fall).
inline void TrailRecord(OwnerTrail& t, float x, float y, float z, bool falling, bool usable, uint32_t now_ms)
{
    while (!t.steps.empty() && now_ms - t.steps.front().ms > kTrailKeepMs)
        t.steps.pop_front();
    if (t.steps.empty())
        t.ground = {};
    if (!usable || (t.has_last && TrailDist(x, y, z, t.lx, t.ly, t.lz) > kTrailTeleportYd))
    {
        t.Clear();
        if (!usable)
            return;
    }
    t.has_last = true;
    t.lx = x; t.ly = y; t.lz = z;

    if (falling)
    {
        if (!t.falling)
        {
            t.falling = true;
            t.fall_start_ms = now_ms;
            // The take-off is where he last stood: a step of its own, so the bot walks to it before it jumps.
            if (t.has_ground && (t.steps.empty() ||
                TrailDist(t.gx, t.gy, t.gz, t.steps.back().x, t.steps.back().y, t.steps.back().z) > 0.5f))
                TrailPush(t, t.gx, t.gy, t.gz, now_ms, false, 0);
        }
        return;
    }
    if (t.falling)
    {
        // He came down: the landing is reached by a jump from the take-off (the last step) when it is a jump a bot can copy.
        t.falling = false;
        bool const from_takeoff = !t.steps.empty();
        float const len = from_takeoff ? TrailDist(x, y, z, t.steps.back().x, t.steps.back().y, t.steps.back().z) : 0.f;
        if (from_takeoff && len >= kTrailJumpMinYd && len <= kTrailJumpMaxYd)
            TrailPush(t, x, y, z, now_ms, true, now_ms - t.fall_start_ms);
        else if (from_takeoff && len > kTrailJumpMaxYd)
        {
            t.steps.clear();   // not a jump to copy: the way before it does not lead on
            t.ground = {};
        }
        t.has_ground = true;
        t.gx = x; t.gy = y; t.gz = z;
        return;
    }
    t.has_ground = true;
    t.gx = x; t.gy = y; t.gz = z;
    if (t.steps.empty() || TrailDist(x, y, z, t.steps.back().x, t.steps.back().y, t.steps.back().z) >= kTrailStepYd)
        TrailPush(t, x, y, z, now_ms, false, 0);
}

// Where a bot at (x, y, z) joins his way: the latest step it stands by and can walk to (so a way that crossed itself is not walked twice,
// and a bot under a ledge does not take the steps on top of it), or -1. reachable(step) is the caller's walking check (a straight navmesh
// path from the bot to the step). The last step is never a start (there is nothing after it to walk), and only a way with a jump still
// ahead is worth walking: without one the ordinary follow finds the route.
template <typename Reachable>
inline int TrailJoin(OwnerTrail const& t, float x, float y, float z, Reachable&& reachable)
{
    for (size_t n = t.steps.size(); n >= 2; --n)
    {
        size_t const i = n - 2;
        TrailStep const& s = t.steps[i];
        float const dxy = std::sqrt((s.x - x) * (s.x - x) + (s.y - y) * (s.y - y));
        if (dxy > kTrailJoinYd || std::fabs(s.z - z) > kTrailJoinDz || !reachable(s))
            continue;
        for (size_t j = i + 1; j < t.steps.size(); ++j)
            if (t.steps[j].jump)
                return int(i);
        return -1;
    }
    return -1;
}

inline int TrailJoin(OwnerTrail const& t, float x, float y, float z)
{
    return TrailJoin(t, x, y, z, [](TrailStep const&) { return true; });
}

// A bot walking the way: the step it heads for and since when.
struct TrailWalk
{
    bool active = false;
    size_t next = 0;               // index into the owner's steps
    uint32_t step_since_ms = 0;    // when it started for that step
    uint32_t air_until_ms = 0;     // a jump in progress: it lands at this time
    bool jumped = false;           // its last move was a jump: it must be on the landing when it comes down
};

enum class TrailAction : uint8_t { None, Walk, Jump, Wait, Done, Lost };

// One look at a bot walking the way. Returns what to do now; `target` is the step to walk or jump to. The caller re-finds `next` after
// the owner's deque dropped steps at the front (TrailReindex).
inline TrailAction TrailStepFor(OwnerTrail const& t, TrailWalk& w, float x, float y, float z, uint32_t now_ms, TrailStep& target)
{
    if (!w.active)
        return TrailAction::None;
    if (w.air_until_ms && int32_t(now_ms - w.air_until_ms) < 0)
        return TrailAction::Wait;   // in the air
    w.air_until_ms = 0;
    bool const check_landing = w.jumped;
    w.jumped = false;
    while (w.next < t.steps.size())
    {
        TrailStep const& s = t.steps[w.next];
        float const dxy = std::sqrt((s.x - x) * (s.x - x) + (s.y - y) * (s.y - y));
        if (dxy > kTrailArriveYd || std::fabs(s.z - z) > kTrailArriveDz)
            break;
        ++w.next;
        w.step_since_ms = now_ms;
    }
    if (check_landing && w.next < t.steps.size() && t.steps[w.next].jump)
    {
        // Came down, but not on his landing (short of the ledge): one try, then the catch-up.
        w.active = false;
        return TrailAction::Lost;
    }
    if (w.next >= t.steps.size())
    {
        w.active = false;
        return TrailAction::Done;
    }
    if (now_ms - w.step_since_ms > kTrailStepMaxMs)
    {
        w.active = false;
        return TrailAction::Lost;
    }
    target = t.steps[w.next];
    if (target.jump)
    {
        // Only from where he left the ground: a bot that came down somewhere else (short of the landing) has lost the way.
        TrailStep const* from = w.next ? &t.steps[w.next - 1] : nullptr;
        if (!from || std::sqrt((from->x - x) * (from->x - x) + (from->y - y) * (from->y - y)) > kTrailArriveYd + 1.0f ||
            std::fabs(from->z - z) > kTrailArriveDz)
        {
            w.active = false;
            return TrailAction::Lost;
        }
        // A jump is made from its take-off: the step before, which the loop above has just passed.
        w.air_until_ms = now_ms + (target.air_ms ? target.air_ms : 600u) + 150u;
        w.step_since_ms = now_ms;
        w.jumped = true;
        return TrailAction::Jump;
    }
    return TrailAction::Walk;
}

// Starts a bot on the way at step `join`: it walks to that step first, then on along his way.
inline void TrailBegin(OwnerTrail const& t, TrailWalk& w, int join, uint32_t now_ms)
{
    w.active = join >= 0 && size_t(join) + 1 < t.steps.size();
    w.next = w.active ? size_t(join) : 0;
    w.step_since_ms = now_ms;
    w.air_until_ms = 0;
    w.jumped = false;
}

// After the owner's steps were trimmed at the front: the walk's next step by its time stamp, or the walk ends.
inline void TrailReindex(OwnerTrail const& t, TrailWalk& w, uint32_t next_ms)
{
    if (!w.active)
        return;
    for (size_t i = 0; i < t.steps.size(); ++i)
        if (t.steps[i].ms == next_ms)
        {
            w.next = i;
            return;
        }
    w.active = false;
}

} // namespace ai
