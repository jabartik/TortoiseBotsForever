#pragma once

// Formation slot-keeping, moving or idle. A follow slot is usually closer to
// the leader than the follow generator's own dead zone (the two combat
// reaches plus the asked range, about 4.5 yd), so a bot left to the core
// follow stands several yards off its slot and the shape is gone. This header
// owns the pure decision (walk to the slot now, keep the walk aimed at a
// moving slot, or leave the bot alone) and the trigger and action own the
// game state, so the rule stays testable in
// tools/test_formation_station_policy.cpp. No core includes.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>
#include "FollowDeadZonePolicy.h"
#include "policy/combat/StandPullLeashPolicy.h"   // StandPullTargetNearIdlePack: whether an idle enemy's waking range covers a point

namespace ai
{
    // Hysteresis band (2D yards). The station re-arms when the bot stands
    // more than kEnter off its slot and keeps aiming until it is inside
    // kExit. Walking for less than the band would jitter the bot every tick;
    // kEnter sits well inside the shared follow dead zone (FollowDeadZonePolicy.h),
    // so a bot the core follow parked out of formation still corrects.
    constexpr float kFormationStationEnterYd = 1.5f;
    constexpr float kFormationStationExitYd = 1.0f;

    // A moving leader carries the slot with it. The walk is re-aimed at most
    // once per kReaimMs, and only after the slot moved kReaimYd from the aim,
    // so a walk in flight is not re-planned every tick.
    constexpr std::uint32_t kFormationStationReaimMs = 500;
    constexpr float kFormationStationReaimYd = 0.5f;

    // No headway: a walk the navmesh refuses, or one it accepts and the bot
    // never lands, is retried a few times; then the bot gives the station walk
    // up until the leader has moved on (the follow action then takes the bot
    // back; a walk that never lands cannot repeat forever).
    constexpr int kFormationStationAims = 3;
    constexpr float kFormationStationHeadwayYd = 0.5f;

    // A leader that has not moved this far since the bot last settled does
    // not re-arm a walk. The chaos formation re-rolls its random slot every
    // 3 s; chasing each roll would fidget the bot in place.
    constexpr float kFormationStationLeaderStillYd = 0.5f;

    // A leader turning in place moves a facing-relative slot without moving
    // the leader. Small turns (up to ~45 degrees) are ignored: the station
    // keeps the facing it settled with, so the slot does not move under the
    // bot. A larger turn is a new facing; the station re-arms only when the
    // slot actually moved past the exit tolerance.
    constexpr float kFormationStationTurnRad = 0.7853981633974483f;

    // The station owns the bot only near its slot. The slot can stand well out
    // from the leader (the outer column of a five-wide line at the dungeon
    // follow range is 8 yd out), so the reach follows the slot, not the
    // leader: past the slot's own leader distance plus the shared follow dead
    // zone the follow action's walk is the cheaper route, and a slot aimed at
    // from there is stale by the time the bot gets there.
    constexpr float kFormationStationOwnYd = kFollowDeadZoneYd;

    // The trigger's reach test, kept here so the dungeon line case has a
    // standalone check: the bot may stand farther from the leader than the
    // slot does, but not farther than the margin allows.
    inline bool FormationStationInReach(float botLeaderYd, float slotLeaderYd)
    {
        return botLeaderYd <= slotLeaderYd + kFormationStationOwnYd;
    }

    // How long the leader has to stand still before its stop re-arms one walk
    // down to the exit tolerance (the moving band alone leaves a bot 1-1.5 yd
    // off after every walk).
    constexpr std::uint32_t kFormationStationStopMs = 250;

    // What a tick's read of the slot against the idle enemies said (FormationStationSafeSlot). Clear: the slot stands.
    // Replaced: it was refused and another spot took its place. Waiting: the tick's sight rays ran out, nothing is walked
    // and the next tick goes on. NoSpot: refused and no spot takes its place, the follow action keeps him by the leader.
    enum class FormationSlotRead : std::uint8_t { Clear, Replaced, Waiting, NoSpot };

    // What the sight rays said, kept over ticks. One answer is one enemy (its guid) seen or not from one spot: it is reused
    // only for that enemy with both ends where they were, and read again once it is old (FormationStationSafeSlot).
    struct FormationSightMemory
    {
        struct Ray
        {
            std::uint64_t enemy;
            float fromX, fromY, fromZ; // the spot judged
            float toX, toY, toZ;       // the enemy
            std::uint32_t readMs;
            bool seen;
        };
        std::vector<Ray> rays;
    };

    // Per-bot station memory for the formation the bot is set to. Shared by
    // the trigger and both movement actions through the bot's last movement
    // value, so the yield decision and the walk read one state.
    struct FormationStationMemory
    {
        unsigned int formation = 0; // serial of the formation this memory is for
        bool walking = false;       // the station walks this bot to its slot
        bool settled = false;       // leave the bot alone until the leader moves
        bool gaveUp = false;        // the slot failed: only the leader re-arms it
        float settleLeaderX = 0.0f; // leader when the bot last settled
        float settleLeaderY = 0.0f;
        float settleLeaderFacing = 0.0f; // leader facing when the bot last settled
        float settleSlotX = 0.0f;   // slot when the bot last settled
        float settleSlotY = 0.0f;
        float settleBotX = 0.0f;    // bot when it last settled
        float settleBotY = 0.0f;
        float leaderX = 0.0f;       // leader at this tick
        float leaderY = 0.0f;
        float stableLeaderFacing = 0.0f; // facing the slot is computed with
        bool hasStableFacing = false;
        float prevLeaderX = 0.0f;   // leader at the previous tick
        float prevLeaderY = 0.0f;
        std::uint32_t stillSinceMs = 0; // when the leader last moved
        bool stillConfirmed = false;    // the current stop was already detected
        bool stopWalkDue = false;       // the stop re-arms one walk down to kExit
        float aimX = 0.0f;          // slot the last walk was sent to
        float aimY = 0.0f;
        std::uint32_t aimMs = 0;    // when that walk was sent
        float aimDistanceYd = 0.0f; // slot distance when it was sent
        bool aimAccepted = false;   // the last walk was accepted, not refused
        int aims = 0;               // walks that failed: refused or stopped short
        // The slot of this tick, stamped by the trigger and read by the
        // action: one formation location per tick.
        float slotX = 0.0f;
        float slotY = 0.0f;
        float slotZ = 0.0f;
        unsigned int slotMap = 0;
        bool slotFresh = false;
        bool wantWalk = false;      // issue a walk to the slot this tick
        FormationSlotRead slotRead = FormationSlotRead::Clear; // Replaced: slotX/Y/Z is the spot that took the slot's place
        FormationSightMemory sight; // the rays already read for this slot
        bool wakeRetrySet = false;  // a formation-place walk woke an idle pack: ask again once per 2 s
        std::uint32_t wakeRetryMs = 0;
    };

    // 2D distance between two points. The caller passes the bot and slot
    // coordinates; kept here so the test exercises the same math.
    inline float FormationStationDistance(float botX, float botY, float slotX, float slotY)
    {
        float const dx = botX - slotX;
        float const dy = botY - slotY;
        return std::sqrt(dx * dx + dy * dy);
    }

    inline float FormationStationNormalizeAngle(float angle)
    {
        constexpr float kPi = 3.14159265358979323846f;
        while (angle > kPi)
            angle -= 2.0f * kPi;
        while (angle < -kPi)
            angle += 2.0f * kPi;
        return angle;
    }

    inline float FormationStationAngleDiff(float a, float b)
    {
        if (!std::isfinite(a) || !std::isfinite(b))
            return 0.0f;
        return std::fabs(FormationStationNormalizeAngle(a - b));
    }

    inline void FormationStationRotatePoint(float cx, float cy, float x, float y, float angle,
        float& outX, float& outY)
    {
        float const dx = x - cx;
        float const dy = y - cy;
        float const c = std::cos(angle);
        float const s = std::sin(angle);
        outX = cx + dx * c - dy * s;
        outY = cy + dx * s + dy * c;
    }

    // The trigger's fast path: the leader has neither moved nor turned far
    // enough to change the station's facing, so the settled slot is unchanged.
    inline bool FormationStationLeaderStill(FormationStationMemory const& memory,
        float leaderX, float leaderY, float leaderFacing)
    {
        if (FormationStationDistance(leaderX, leaderY, memory.settleLeaderX, memory.settleLeaderY) >
            kFormationStationLeaderStillYd)
            return false;
        return !memory.hasStableFacing ||
            FormationStationAngleDiff(leaderFacing, memory.stableLeaderFacing) <= kFormationStationTurnRad;
    }

    // Gives this slot up: the station stands aside until the leader moves on,
    // and the follow action owns the bot again.
    inline void FormationStationGiveUp(FormationStationMemory& memory, float botX, float botY)
    {
        memory.walking = false;
        memory.settled = true;
        memory.gaveUp = true;
        memory.stopWalkDue = false;
        memory.settleLeaderX = memory.leaderX;
        memory.settleLeaderY = memory.leaderY;
        memory.settleLeaderFacing = memory.stableLeaderFacing;
        memory.settleSlotX = memory.slotX;
        memory.settleSlotY = memory.slotY;
        memory.settleBotX = botX;
        memory.settleBotY = botY;
    }

    // #1265: in a server-led dungeon run a slot inside an idle enemy's waking range plus this is refused.
    constexpr float kFormationStationPackMarginYd = 3.0f;
    constexpr float kFormationStationSafeStepYd = 1.0f;

    // A real player's party walks past a pack, and a member's place beside him must not wake it: its slot is read too.
    constexpr float kFormationStationPlayerPackMarginYd = 2.0f;
    constexpr std::uint32_t kFormationPackReadMs = 1000; // one unit read per bot and this long
    constexpr std::size_t kFormationPackLookCap = 40;    // units looked at in one read, at most: the nearest to the player
    constexpr float kFormationPackReadYd = 55.0f;        // from the player: the longest waking range and a wide line's place
    constexpr int kFormationPackWorldLevelsBelow = 5;    // open world: a pack lower than the bot by more is walked by
    constexpr float kFormationPackFloorYd = 5.0f;        // a unit this far above or below the player is on another floor
    constexpr std::uint32_t kFormationPlayerStillMs = 1000; // the check counts once the player has stood this long
    constexpr float kFormationPlayerStillYd = 0.5f;

    // How long the real player who leads a member has stood where he is. His party follows him as ever while he walks.
    struct FormationPlayerStand
    {
        bool seen = false;
        bool stands = false;
        float x = 0.0f;
        float y = 0.0f;
        std::uint32_t sinceMs = 0;
    };

    // Clocks his stand. True once, on the tick it has lasted kFormationPlayerStillMs.
    inline bool FormationPlayerStandTick(FormationPlayerStand& stand, float x, float y, bool moving, std::uint32_t nowMs)
    {
        if (!stand.seen || moving ||
            FormationStationDistance(x, y, stand.x, stand.y) > kFormationPlayerStillYd)
        {
            stand = FormationPlayerStand{true, false, x, y, nowMs};
            return false;
        }
        if (stand.stands || nowMs - stand.sinceMs < kFormationPlayerStillMs)
            return false;
        stand.stands = true;
        return true;
    }

    // Which rule a member's slot is read under. None: nothing is read and every slot stands.
    enum class FormationPackRule : std::uint8_t { None, BotLedRun, PlayerLedInstance, PlayerLedWorld };

    // instance: a dungeon or raid map. botLedRun: the member is in a server-led run (dungeons only, as #1265 had it).
    // playerLeads: a real player on the member's map leads it.
    inline FormationPackRule FormationPackRuleFor(bool instance, bool raid, bool battleground, bool botLedRun, bool playerLeads)
    {
        if (battleground)
            return FormationPackRule::None;
        if (botLedRun)
            return instance && !raid ? FormationPackRule::BotLedRun : FormationPackRule::None;
        if (!playerLeads)
            return FormationPackRule::None;
        return instance ? FormationPackRule::PlayerLedInstance : FormationPackRule::PlayerLedWorld;
    }

    // Whether a sleeping unit counts for a player's party: never one on another floor. In the open world also not one too
    // low for the member, or one whose waking range the player stands inside himself (he means to). A kept unit's radius is shortened so that the
    // shared slot reads, which add kFormationStationPackMarginYd, come out at kFormationStationPlayerPackMarginYd.
    inline bool FormationPlayerPack(FormationPackRule rule, int packLevel, int botLevel, float leaderX, float leaderY,
        float leaderZ, StandPullIdlePack& pack)
    {
        if (std::fabs(pack.z - leaderZ) > kFormationPackFloorYd)
            return false;
        if (rule == FormationPackRule::PlayerLedWorld &&
            (botLevel - packLevel > kFormationPackWorldLevelsBelow ||
             StandPullLeashDistance(leaderX, leaderY, leaderZ, pack.x, pack.y, pack.z) <= pack.radius))
            return false;
        pack.radius -= kFormationStationPackMarginYd - kFormationStationPlayerPackMarginYd;
        return true;
    }

    // The units (distance from the player, unit) a read looks at: those within kFormationPackReadYd, nearest first,
    // kFormationPackLookCap at most.
    template <class Unit>
    inline void FormationPackNearest(std::vector<std::pair<float, Unit>>& units)
    {
        using Entry = std::pair<float, Unit>;
        units.erase(std::remove_if(units.begin(), units.end(),
            [](Entry const& unit) { return unit.first > kFormationPackReadYd; }), units.end());
        std::stable_sort(units.begin(), units.end(), [](Entry const& a, Entry const& b) { return a.first < b.first; });
        if (units.size() > kFormationPackLookCap)
            units.erase(units.begin() + kFormationPackLookCap, units.end());
    }

    // A player's party's last unit read, kept for kFormationPackReadMs; the slot is judged against it every tick.
    struct FormationPackRead
    {
        bool read = false;
        std::uint32_t readMs = 0;
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
        std::vector<StandPullIdlePack> packs;
    };

    // Whether the member stands to a real player's party here: only that read is kept.
    inline bool FormationPackReadLive(FormationPackRead const& last, std::uint32_t mapId, std::uint32_t instanceId)
    {
        return last.read && last.mapId == mapId && last.instanceId == instanceId;
    }

    inline bool FormationPackReadDue(FormationPackRead const& last, std::uint32_t nowMs, std::uint32_t mapId,
        std::uint32_t instanceId)
    {
        return !last.read || last.mapId != mapId || last.instanceId != instanceId || nowMs - last.readMs >= kFormationPackReadMs;
    }

    inline bool FormationStationPointClear(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count)
    {
        return !StandPullTargetNearIdlePack(x, y, z, packs, count, kFormationStationPackMarginYd);
    }

    // The plain follow spot behind the leader when no formation place is free: the same pack check as a slot (distance
    // plus the margin, and sight from the point). False: the follower stays where he is and looks again soon.
    template <class Sees>
    inline bool FormationFallbackClear(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count,
        Sees&& sees)
    {
        for (std::size_t p = 0; p < count; ++p)
            if (!FormationStationPointClear(x, y, z, &packs[p], 1) && sees(packs[p], x, y, z))
                return false;
        return true;
    }

    // Where a refused member of a player's party waits: `distance` from the leader on the side away from the pack nearest
    // him that sees him, else 45 or 90 degrees off that. A pack wakes at a spot as at a slot: in range and `sees(pack, x, y,
    // z)`, so one behind a wall counts for nothing. False: no such spot, the follow keeps him behind the leader.
    template <class Sees>
    inline bool FormationAwaySpot(float leaderX, float leaderY, float leaderZ, float distance, StandPullIdlePack const* packs,
        std::size_t count, float& x, float& y, Sees&& sees)
    {
        std::size_t nearest = count;
        float best = 0.0f;
        for (std::size_t p = 0; p < count; ++p)
        {
            float const away = StandPullLeashDistance(leaderX, leaderY, leaderZ, packs[p].x, packs[p].y, packs[p].z);
            if ((nearest == count || away < best) && sees(packs[p], leaderX, leaderY, leaderZ))
            {
                nearest = p;
                best = away;
            }
        }
        if (nearest == count)
            return false;
        float const away = std::atan2(leaderY - packs[nearest].y, leaderX - packs[nearest].x);
        float const eighth = 0.78539816f;
        for (float turn : {0.0f, eighth, -eighth, 2.0f * eighth, -2.0f * eighth})
        {
            x = leaderX + distance * std::cos(away + turn);
            y = leaderY + distance * std::sin(away + turn);
            bool clear = true;
            for (std::size_t p = 0; clear && p < count; ++p)
                clear = FormationStationPointClear(x, y, leaderZ, &packs[p], 1) || !sees(packs[p], x, y, leaderZ);
            if (clear)
                return true;
        }
        return false;
    }

    // The sight rays one member's slot may cost a tick; how far either end of a kept answer may have moved, and how long it is
    // kept.
    constexpr int kFormationStationMaxRays = 6;
    constexpr float kFormationStationSightSameYd = 0.5f;
    constexpr std::uint32_t kFormationStationSightKeptMs = 2000;

    // The kept answer for this enemy from this spot, both ends where they were; null: ask anew.
    inline FormationSightMemory::Ray const* FormationSightKept(FormationSightMemory const& sight, StandPullIdlePack const& pack,
        float px, float py, float pz)
    {
        for (FormationSightMemory::Ray const& ray : sight.rays)
            if (ray.enemy == pack.id &&
                StandPullLeashDistance(ray.fromX, ray.fromY, ray.fromZ, px, py, pz) <= kFormationStationSightSameYd &&
                StandPullLeashDistance(ray.toX, ray.toY, ray.toZ, pack.x, pack.y, pack.z) <= kFormationStationSightSameYd)
                return &ray;
        return nullptr;
    }

    // At most one member per replaced spot: they are at least this far apart, from each other and from the leader.
    constexpr float kFormationStationApartYd = 1.5f;

    // A spot that replaced another member's refused slot.
    struct FormationStationSpot
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    // A player's party's away spot is looked for this often; the answer stands meanwhile.
    constexpr std::uint32_t kFormationAwayMs = 1000;

    struct FormationAwayMemory
    {
        bool read = false;
        bool found = false;
        std::uint32_t readMs = 0;
        float x = 0.0f;
        float y = 0.0f;
    };

    // FormationAwaySpot, once per kFormationAwayMs and with the slot's sight memory: an answer of the last
    // kFormationStationSightKeptMs for the same enemy and spot is not asked again.
    template <class Sees>
    inline bool FormationAwaySpotKept(FormationAwayMemory& kept, FormationSightMemory& sight, std::uint32_t nowMs, float leaderX,
        float leaderY, float leaderZ, float distance, StandPullIdlePack const* packs, std::size_t count, float& x, float& y,
        Sees&& sees)
    {
        if (!kept.read || nowMs - kept.readMs >= kFormationAwayMs)
        {
            sight.rays.erase(std::remove_if(sight.rays.begin(), sight.rays.end(), [nowMs](FormationSightMemory::Ray const& ray) {
                return nowMs - ray.readMs > kFormationStationSightKeptMs;
            }), sight.rays.end());
            kept.read = true;
            kept.readMs = nowMs;
            kept.found = FormationAwaySpot(leaderX, leaderY, leaderZ, distance, packs, count, kept.x, kept.y,
                [&](StandPullIdlePack const& pack, float px, float py, float pz) {
                    if (FormationSightMemory::Ray const* const ray = FormationSightKept(sight, pack, px, py, pz))
                        return ray->seen;
                    bool const seen = sees(pack, px, py, pz);
                    sight.rays.push_back({pack.id, px, py, pz, pack.x, pack.y, pack.z, nowMs, seen});
                    return seen;
                });
        }
        x = kept.x;
        y = kept.y;
        return kept.found;
    }

    // Reads the slot against the idle enemies and replaces a refused one by a spot on its line to the leader: the clear spot
    // nearest the slot, else the end of the line beside the leader if it is farther than the slot from every enemy that would
    // wake at the slot or there. An enemy wakes at a point when the point is inside its waking range plus the margin and
    // `sees(pack, x, y, z)` says that very point sees it. The sight is asked only for a point in range, at most
    // kFormationStationMaxRays times a tick; `sight` keeps what was asked, so a tick that runs out goes on where it stopped;
    // what is not read is not clear yet. Replaced: (x, y, z) is the replacement.
    template <class Sees>
    inline FormationSlotRead FormationStationSafeSlot(float& x, float& y, float& z, float leaderX, float leaderY,
        float leaderZ, StandPullIdlePack const* packs, std::size_t count, FormationStationSpot const* taken,
        std::size_t takenCount, FormationSightMemory& sight, std::uint32_t nowMs, Sees&& sees)
    {
        sight.rays.erase(std::remove_if(sight.rays.begin(), sight.rays.end(), [nowMs](FormationSightMemory::Ray const& ray) {
            return nowMs - ray.readMs > kFormationStationSightKeptMs;
        }), sight.rays.end());
        int used = 0;
        bool spent = false; // a ray more was needed: nothing further is decided this tick
        auto const wakes = [&](std::size_t p, float px, float py, float pz) {
            StandPullIdlePack const& pack = packs[p];
            if (FormationStationPointClear(px, py, pz, &pack, 1))
                return false;
            if (FormationSightMemory::Ray const* const ray = FormationSightKept(sight, pack, px, py, pz))
                return ray->seen;
            if (used == kFormationStationMaxRays)
            {
                spent = true;
                return true;
            }
            ++used;
            bool const seen = sees(pack, px, py, pz);
            sight.rays.push_back({pack.id, px, py, pz, pack.x, pack.y, pack.z, nowMs, seen});
            return seen;
        };
        auto const clear = [&](float px, float py, float pz) {
            for (std::size_t p = 0; p < count; ++p)
                if (wakes(p, px, py, pz))
                    return false;
            return true;
        };
        if (clear(x, y, z))
            return FormationSlotRead::Clear;
        if (spent)
            return FormationSlotRead::Waiting;
        float const dx = leaderX - x, dy = leaderY - y, dz = leaderZ - z;
        float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
        float const reach = length - kFormationStationApartYd;
        if (!(reach > 0.0f))
            return FormationSlotRead::NoSpot;
        auto const free = [&](float px, float py) {
            for (std::size_t t = 0; t < takenCount; ++t)
                if (FormationStationDistance(px, py, taken[t].x, taken[t].y) < kFormationStationApartYd)
                    return false;
            return true;
        };
        auto const take = [&](float t) {
            x += dx * t;
            y += dy * t;
            z += dz * t;
            return FormationSlotRead::Replaced;
        };
        int const steps = static_cast<int>(std::ceil(reach / kFormationStationSafeStepYd));
        for (int i = 1; i <= steps; ++i)
        {
            float const along = i * kFormationStationSafeStepYd;
            float const t = (along < reach ? along : reach) / length;
            float const px = x + dx * t, py = y + dy * t, pz = z + dz * t;
            if (free(px, py) && clear(px, py, pz))
                return take(t);
            if (spent)
                return FormationSlotRead::Waiting;
        }
        float const end = reach / length;
        float const ex = x + dx * end, ey = y + dy * end, ez = z + dz * end;
        if (!free(ex, ey))
            return FormationSlotRead::NoSpot;
        for (std::size_t p = 0; p < count; ++p)
        {
            // Only an enemy the end is no farther from can refuse it.
            if (StandPullLeashDistance(ex, ey, ez, packs[p].x, packs[p].y, packs[p].z) >
                StandPullLeashDistance(x, y, z, packs[p].x, packs[p].y, packs[p].z))
                continue;
            if (wakes(p, x, y, z) || wakes(p, ex, ey, ez))
                return spent ? FormationSlotRead::Waiting : FormationSlotRead::NoSpot;
        }
        return take(end);
    }

    // The read while the leader walks (or the bot is far behind): no spot is looked for. The slot stands only if no enemy
    // wakes at it (in its range plus the margin and in the slot's sight), else NoSpot: the follow action takes the bot by the
    // leader himself. Rays that run out count as NoSpot.
    template <class Sees>
    inline FormationSlotRead FormationStationMovingRead(float x, float y, float z, StandPullIdlePack const* packs,
        std::size_t count, Sees&& sees)
    {
        int rays = 0;
        for (std::size_t p = 0; p < count; ++p)
        {
            if (FormationStationPointClear(x, y, z, &packs[p], 1))
                continue;
            if (++rays > kFormationStationMaxRays || sees(packs[p], x, y, z))
                return FormationSlotRead::NoSpot;
        }
        return FormationSlotRead::Clear;
    }

    // Whether the read just took the slot away: what already moves the bot toward it (a follow started with the slot's offset,
    // the station's own walk) is then ended.
    inline bool FormationStationDropsSlot(FormationSlotRead before, FormationSlotRead now)
    {
        return before == FormationSlotRead::Clear && now != FormationSlotRead::Clear;
    }

    // #1265: a slot in an instance exit is none. Judged on the stored point, where the walk goes: the tick turns the
    // formation's checked spot to the settled facing. True when it was dropped.
    template <class InExit>
    inline bool FormationStationDropExitSlot(FormationStationMemory& memory, InExit const& inExit)
    {
        if ((memory.slotRead != FormationSlotRead::Clear && memory.slotRead != FormationSlotRead::Replaced) ||
            !inExit(memory.slotX, memory.slotY, memory.slotZ))
            return false;
        memory.slotRead = FormationSlotRead::NoSpot;
        memory.walking = false;
        memory.wantWalk = false;
        return true;
    }

    // The trigger owns the "where and when" half: it stamps this tick's slot
    // and decides whether a walk should be issued now. A new formation serial
    // starts the memory over. The bot settles inside kExit; a bot inside the
    // band but past kEnter keeps its old walk (hysteresis); a slot that moves
    // is re-aimed on the throttle above, and a walk that stopped short of the
    // slot is re-sent once the bot has stopped moving.
    // `refuse(x, y, z, leaderStands)` reads the slot once it stands on the station's facing and may replace it
    // (FormationStationSafeSlot when the leader stands, else FormationStationMovingRead). Waiting and NoSpot: the slot is no
    // walk target. leaderMoving: the leader's own movement flag (his position alone is only moved now and then).
    template <class Refuse>
    inline void FormationStationTick(FormationStationMemory& memory, unsigned int formation,
        float botX, float botY, float leaderX, float leaderY, float leaderFacing,
        float slotX, float slotY, float slotZ, unsigned int slotMap,
        bool botMoving, std::uint32_t nowMs, bool leaderMoving, Refuse&& refuse)
    {
        if (memory.formation != formation)
        {
            memory = FormationStationMemory();
            memory.formation = formation;
        }

        // Keep the slot on the facing the station settled with until the
        // leader turns past the threshold; then take the new facing. The
        // caller's slot is computed from the live facing, so rotate it back
        // to the stable facing about the leader.
        if (!memory.hasStableFacing ||
            FormationStationAngleDiff(leaderFacing, memory.stableLeaderFacing) > kFormationStationTurnRad)
        {
            memory.stableLeaderFacing = leaderFacing;
            memory.hasStableFacing = true;
        }
        float const facingCorrection = FormationStationNormalizeAngle(memory.stableLeaderFacing - leaderFacing);
        if (std::fabs(facingCorrection) > 1e-4f)
            FormationStationRotatePoint(leaderX, leaderY, slotX, slotY, facingCorrection, slotX, slotY);
        // The leader's own stop re-arms one walk, down to the exit tolerance:
        // after walking, the followers re-take their exact slots, not just the
        // moving band. Detected from the leader's movement, so a client whose
        // movement flag never reaches the server still re-arms.
        bool const leaderMovedThisTick =
            FormationStationDistance(leaderX, leaderY, memory.prevLeaderX, memory.prevLeaderY) > 0.02f;
        memory.prevLeaderX = leaderX;
        memory.prevLeaderY = leaderY;
        bool const firstTick = memory.stillSinceMs == 0;
        if (firstTick || leaderMovedThisTick)
            memory.stillSinceMs = nowMs;
        // The first tick only starts the clock: a bot already standing beside
        // a standing leader is not a stop.
        if (firstTick)
            memory.stillConfirmed = true;
        else
        {
            bool const still = nowMs - memory.stillSinceMs >= kFormationStationStopMs;
            if (still && !memory.stillConfirmed)
            {
                memory.stillConfirmed = true;
                memory.stopWalkDue = true;
            }
            else if (!still)
                memory.stillConfirmed = false;
        }

        // A spot in a refused slot's place is looked for only beside a leader who stands (#1265): a walking one would move
        // the line under the search every tick.
        bool const leaderStands = !leaderMoving && (firstTick || !leaderMovedThisTick);
        memory.slotRead = refuse(slotX, slotY, slotZ, leaderStands);

        memory.leaderX = leaderX;
        memory.leaderY = leaderY;
        memory.slotX = slotX;
        memory.slotY = slotY;
        memory.slotZ = slotZ;
        memory.slotMap = slotMap;
        memory.slotFresh = true;
        memory.wantWalk = false;

        if (memory.slotRead == FormationSlotRead::Waiting || memory.slotRead == FormationSlotRead::NoSpot)
        {
            memory.walking = false; // a refused slot is never walked to; a stop's walk stays due
            return;
        }

        float const distance = FormationStationDistance(botX, botY, slotX, slotY);
        if (distance != distance) // NaN: no slot this tick
        {
            memory.walking = false;
            return;
        }

        if (distance <= kFormationStationExitYd)
        {
            memory.walking = false;
            memory.aims = 0;
            memory.settled = true;
            memory.settleLeaderX = leaderX;
            memory.settleLeaderY = leaderY;
            memory.settleLeaderFacing = memory.stableLeaderFacing;
            memory.settleSlotX = slotX;
            memory.settleSlotY = slotY;
            memory.settleBotX = botX;
            memory.settleBotY = botY;
            return;
        }

        // The leader moving on, or the bot itself leaving the slot it settled
        // on (a formation change, a knockback), arms the walk again. A slot
        // that only moved under the bot is the chaos re-roll and stays quiet.
        // A slot the station gave up on waits for the leader: the follow
        // action moving the bot must not re-arm it (that would oscillate).
        bool const leaderMovedSinceSettle =
            FormationStationDistance(leaderX, leaderY, memory.settleLeaderX, memory.settleLeaderY) >
                kFormationStationLeaderStillYd;
        bool const leaderTurnedSinceSettle = memory.hasStableFacing &&
            FormationStationAngleDiff(memory.stableLeaderFacing, memory.settleLeaderFacing) >
                kFormationStationTurnRad;
        bool const slotMovedSinceSettle =
            FormationStationDistance(slotX, slotY, memory.settleSlotX, memory.settleSlotY) >
                kFormationStationExitYd;
        bool const leaderReArmed = leaderMovedSinceSettle ||
            (leaderTurnedSinceSettle && slotMovedSinceSettle);
        bool const botMovedSinceSettle =
            FormationStationDistance(botX, botY, memory.settleBotX, memory.settleBotY) > kFormationStationExitYd;
        if (memory.gaveUp && leaderReArmed)
            memory.gaveUp = false;
        bool const armed = !memory.settled || leaderReArmed ||
            (!memory.gaveUp && botMovedSinceSettle);

        if (!memory.walking)
        {
            bool const stopWalk = memory.stopWalkDue && !memory.gaveUp;
            // Walking needs the enter band; the leader's own stop re-arms a
            // walk down to the exit tolerance so the followers re-take their
            // slots. Otherwise the still-leader gate keeps a re-rolled slot
            // (chaos) from walking the bot to a new random spot every few
            // seconds.
            if (!(distance > kFormationStationEnterYd || (stopWalk && distance > kFormationStationExitYd)))
                return;
            if (!armed && !stopWalk)
                return;

            memory.stopWalkDue = false;
            memory.walking = true;
            memory.aims = 0;
            memory.aimMs = 0;
            memory.wantWalk = true;
            return;
        }
        memory.stopWalkDue = false;

        if (memory.aimMs == 0)
        {
            memory.wantWalk = true;
            return;
        }

        bool const slotMoved =
            FormationStationDistance(slotX, slotY, memory.aimX, memory.aimY) > kFormationStationReaimYd;
        bool const stoppedShort = !botMoving && distance > kFormationStationEnterYd;
        // A walk MoveTo accepted but the bot never landed: the same failure as
        // a refusal, and it spends the same budget. A re-aim at a moving slot
        // is normal travel and is never counted.
        bool const landedShort = stoppedShort && memory.aimAccepted;
        if ((slotMoved || stoppedShort) && nowMs - memory.aimMs >= kFormationStationReaimMs)
        {
            if (landedShort && !slotMoved && ++memory.aims >= kFormationStationAims)
            {
                FormationStationGiveUp(memory, botX, botY);
                return;
            }
            memory.wantWalk = true;
        }
    }

    inline void FormationStationTick(FormationStationMemory& memory, unsigned int formation,
        float botX, float botY, float leaderX, float leaderY, float leaderFacing,
        float slotX, float slotY, float slotZ, unsigned int slotMap,
        bool botMoving, std::uint32_t nowMs)
    {
        FormationStationTick(memory, formation, botX, botY, leaderX, leaderY, leaderFacing, slotX, slotY, slotZ, slotMap,
            botMoving, nowMs, false, [](float&, float&, float&, bool) { return FormationSlotRead::Clear; });
    }

    // The action reports the walk it just sent. A walk that closes the gap
    // resets the retry budget; a refusal spends it, and after
    // kFormationStationAims failures (refused, or accepted and stopped short,
    // see FormationStationTick) the station gives the bot up until the leader
    // moves (the follow action then owns it again).
    inline void FormationStationAimed(FormationStationMemory& memory, float botX, float botY,
        std::uint32_t nowMs, bool moved)
    {
        float const distance = FormationStationDistance(botX, botY, memory.slotX, memory.slotY);
        if (memory.aims > 0 && distance <= memory.aimDistanceYd - kFormationStationHeadwayYd)
            memory.aims = 0;

        memory.aimMs = nowMs;
        memory.aimDistanceYd = distance;
        memory.aimAccepted = moved;
        if (moved)
        {
            memory.aimX = memory.slotX;
            memory.aimY = memory.slotY;
            return;
        }

        if (++memory.aims >= kFormationStationAims)
            FormationStationGiveUp(memory, botX, botY);
    }

    // #1248: whether the bot's live point move is the station's own slot walk: the station's last walk was accepted and the bot's spline is still
    // running to that slot (the spline's own end, within kFormationWalkOwnYd of the slot it was sent to). A point move the station did not send (a
    // pull's walk, a stay walk, a spell's step) ends elsewhere and is not its.
    constexpr float kFormationWalkOwnYd = 3.0f;
    inline bool FormationWalkInFlight(FormationStationMemory const& memory, bool splineRunning, float destX, float destY)
    {
        return memory.aimAccepted && splineRunning && FormationStationDistance(destX, destY, memory.aimX, memory.aimY) <= kFormationWalkOwnYd;
    }

    // The station owns the bot while a slot walk is in flight; the follow
    // action yields to it, because the follow generator's dead zone would park
    // the bot out of formation.
    inline bool FormationStationOwns(FormationStationMemory const& memory, unsigned int formation)
    {
        return memory.walking && memory.formation == formation && memory.slotFresh;
    }

    // Whether the station holds the bot on (or within the hysteresis band of)
    // its slot. A bot there has been told to stand on the slot (the station
    // will not walk it until it passes kEnter), so a party member standing on
    // the slot must not push it off and have the station walk it back. A
    // station that gave up, or a bot far from its slot, does not hold it.
    inline bool FormationStationHoldsSlot(FormationStationMemory const& memory, unsigned int formation,
        unsigned int botMap, float botX, float botY)
    {
        if (memory.formation != formation || memory.gaveUp || memory.slotMap != botMap)
            return false;
        if (!memory.settled && !memory.walking)
            return false;
        float const slotX = memory.walking ? memory.slotX : memory.settleSlotX;
        float const slotY = memory.walking ? memory.slotY : memory.settleSlotY;
        return FormationStationDistance(botX, botY, slotX, slotY) <= kFormationStationEnterYd;
    }

    // #1265: the follow action leaves the bot be while this tick's read is still out (Waiting), and on the spot that replaced
    // a refused slot while the leader stands where the bot settled by him: its own follow would take him back toward the slot.
    inline bool FormationStationKeepsRefusedSpot(FormationStationMemory const& memory, unsigned int formation,
        unsigned int botMap, float botX, float botY, float leaderX, float leaderY, float leaderFacing)
    {
        if (memory.formation == formation && memory.slotFresh && memory.slotRead == FormationSlotRead::Waiting)
            return true;
        return memory.slotRead == FormationSlotRead::Replaced && memory.settled &&
            FormationStationHoldsSlot(memory, formation, botMap, botX, botY) &&
            FormationStationLeaderStill(memory, leaderX, leaderY, leaderFacing);
    }

    // Whether a collision with another unit should unstack the bot. A party
    // member overlapping a slot the station holds does not push it off; real
    // stacking with no settled slot (or with a non-party unit) still unstackes.
    inline bool CollisionUnstackAllowed(bool stationHoldsSlot, bool otherPartyOrLeader)
    {
        return !(stationHoldsSlot && otherPartyOrLeader);
    }
}
