#pragma once

// Player-led formation slot clearing (in a five-man instance, outside a dungeon run).
//
// A real player's party follows in formation. A member's place can lie inside the waking range of an idle, living
// group that fights nobody (the core's CanStartAttack range plus the 2 yd safety margin), and walking there starts a
// fight the player did not ask for. The formation place is then moved to the nearest clear place on the player's own
// recent path behind him; when no place on that path is clear the member stands 2 yd behind the player. A player who
// stands inside a group's waking range himself keeps his bots 2 yd behind him on the far side from that group.
//
// A new place is taken only when the old place has been worse (no longer the place the rule picks) for more than 1 s:
// this stops a member running back and forth as a patrol or a player's small moves cross the margin. The idle-unit
// read is cached: at most one scan every kFormationSlotClearScanMs per bot.
//
// Runs, raids, battlegrounds, the open world, stealthed bots and fights are unchanged and do not enter this rule.
// Pure logic; the caller owns the world reads, the trail and the movement.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>
#include "FollowTrailPolicy.h"
#include "policy/combat/StandPullLeashPolicy.h"

namespace ai
{
    constexpr float kFormationSlotClearSlackYd = 2.0f;     // waking range + this is no place
    constexpr float kFormationSlotClearBehindYd = 2.0f;    // fallback: this far behind the player
    constexpr std::uint32_t kFormationSlotClearScanMs = 500; // pack scan at most once this long per bot
    constexpr std::uint32_t kFormationSlotClearHoldMs = 1000; // a new place only after the old is worse longer than this
    constexpr float kFormationSlotClearBehindMinYd = 0.5f; // a trail point this close to the player is his own spot, not behind him
    constexpr float kFormationSlotClearPlaceSameYd = 0.5f; // a kept answer this close is the same place

    // A real player online and in the bot's party leads it in a five-man dungeon instance, outside a run; the bot is
    // not stealthed and nobody fights. Every other group is unchanged.
    inline bool FormationSlotClearScopeApplies(bool realPlayerMaster, bool masterInGroup, bool inDungeon, bool inRaid,
        bool inBattleground, bool inLiveRun, bool stealthed, bool botFighting, bool playerFighting)
    {
        return realPlayerMaster && masterInGroup && inDungeon && !inRaid && !inBattleground && !inLiveRun &&
            !stealthed && !botFighting && !playerFighting;
    }

    // Whether a place lies inside an idle living group's waking range plus 2 yd (3D, like the core's reach).
    inline bool FormationSlotClearWakes(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count)
    {
        for (std::size_t p = 0; p < count; ++p)
            if (packs[p].radius > 0.0f &&
                StandPullLeashDistance(x, y, z, packs[p].x, packs[p].y, packs[p].z) <=
                    packs[p].radius + kFormationSlotClearSlackYd)
                return true;
        return false;
    }

    inline bool FormationSlotClearClear(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count)
    {
        return !FormationSlotClearWakes(x, y, z, packs, count);
    }

    // The player stands inside a waking range himself (the range itself, without the place's 2 yd margin).
    inline bool FormationSlotClearPlayerInRange(float x, float y, float z, StandPullIdlePack const* packs, std::size_t count)
    {
        for (std::size_t p = 0; p < count; ++p)
            if (packs[p].radius > 0.0f &&
                StandPullLeashDistance(x, y, z, packs[p].x, packs[p].y, packs[p].z) <= packs[p].radius)
                return true;
        return false;
    }

    // Directly behind the player's facing at 2 yd.
    inline void FormationSlotClearBehindFacing(float playerX, float playerY, float playerZ, float facing,
        float& outX, float& outY, float& outZ)
    {
        outX = playerX - kFormationSlotClearBehindYd * std::cos(facing);
        outY = playerY - kFormationSlotClearBehindYd * std::sin(facing);
        outZ = playerZ;
    }

    // 2 yd from the player on the far side from the group whose waking range covers him most (the deepest one).
    // False when no group covers the player (the caller then uses the facing fallback).
    inline bool FormationSlotClearFarSide(float playerX, float playerY, float playerZ, StandPullIdlePack const* packs,
        std::size_t count, float& outX, float& outY, float& outZ)
    {
        std::size_t best = count;
        float bestInside = 0.0f;
        float bestDistance = 0.0f;
        for (std::size_t p = 0; p < count; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            float const d = StandPullLeashDistance(playerX, playerY, playerZ, packs[p].x, packs[p].y, packs[p].z);
            if (d > packs[p].radius)
                continue;
            float const inside = packs[p].radius - d;
            if (best == count || inside > bestInside || (inside == bestInside && d < bestDistance))
            {
                best = p;
                bestInside = inside;
                bestDistance = d;
            }
        }
        if (best == count)
            return false;
        float const dx = playerX - packs[best].x;
        float const dy = playerY - packs[best].y;
        float const length = std::sqrt(dx * dx + dy * dy);
        if (!(length > 0.0001f))
            return false;
        outX = playerX + kFormationSlotClearBehindYd * dx / length;
        outY = playerY + kFormationSlotClearBehindYd * dy / length;
        outZ = playerZ;
        return true;
    }

    // The clear place on the player's own path behind him nearest the formation slot. A point at the player's own
    // spot (within kFormationSlotClearBehindMinYd) is not behind him. False when the trail has no clear place.
    inline bool FormationSlotClearTrailPlace(float slotX, float slotY, float slotZ, float playerX, float playerY,
        float playerZ, std::vector<FollowTrailPoint> const& trail, StandPullIdlePack const* packs, std::size_t count,
        float& outX, float& outY, float& outZ)
    {
        bool found = false;
        float best = 0.0f;
        for (FollowTrailPoint const& point : trail)
        {
            if (StandPullLeashDistance(point.x, point.y, point.z, playerX, playerY, playerZ) <=
                kFormationSlotClearBehindMinYd)
                continue;
            if (!FormationSlotClearClear(point.x, point.y, point.z, packs, count))
                continue;
            float const d = StandPullLeashDistance(point.x, point.y, point.z, slotX, slotY, slotZ);
            if (!found || d < best)
            {
                found = true;
                best = d;
                outX = point.x;
                outY = point.y;
                outZ = point.z;
            }
        }
        return found;
    }

    struct FormationSlotClearPlace
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        bool replaced = false; // the place is not the formation slot
        bool switched = false; // this call adopted a new place
    };

    struct FormationSlotClearState
    {
        // The cached idle-pack read (at most one scan every kFormationSlotClearScanMs per bot).
        bool read = false;
        std::uint32_t readMs = 0;
        std::uint32_t mapId = 0xFFFFFFFFu;
        std::uint32_t instanceId = 0xFFFFFFFFu;
        std::vector<StandPullIdlePack> packs;
        // The rule is active under this bot's current formation; the caller resets the state when it stops.
        bool applied = false;
        // The place chosen by the last scan (replacement, or the formation slot when replaced is false).
        bool replaced = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        // How long the old place has been worse (not the place the rule picks now).
        bool worse = false;
        std::uint32_t worseSinceMs = 0;
    };

    inline bool FormationSlotClearReadDue(FormationSlotClearState const& last, std::uint32_t nowMs,
        std::uint32_t mapId, std::uint32_t instanceId)
    {
        return !last.read || last.mapId != mapId || last.instanceId != instanceId ||
            nowMs < last.readMs || nowMs - last.readMs >= kFormationSlotClearScanMs;
    }

    inline void FormationSlotClearNoteRead(FormationSlotClearState& state, std::uint32_t nowMs,
        std::uint32_t mapId, std::uint32_t instanceId)
    {
        state.read = true;
        state.readMs = nowMs;
        state.mapId = mapId;
        state.instanceId = instanceId;
    }

    // One scan: decides the rule's place and applies the 1 s hold before changing the old one.
    inline FormationSlotClearPlace FormationSlotClearUpdate(FormationSlotClearState& st, std::uint32_t nowMs,
        float slotX, float slotY, float slotZ, float playerX, float playerY, float playerZ, float playerFacing,
        std::vector<FollowTrailPoint> const& trail, StandPullIdlePack const* packs, std::size_t count)
    {
        bool desiredReplaced = false;
        float desiredX = slotX, desiredY = slotY, desiredZ = slotZ;
        if (FormationSlotClearPlayerInRange(playerX, playerY, playerZ, packs, count))
        {
            if (!FormationSlotClearFarSide(playerX, playerY, playerZ, packs, count, desiredX, desiredY, desiredZ))
                FormationSlotClearBehindFacing(playerX, playerY, playerZ, playerFacing, desiredX, desiredY, desiredZ);
            desiredReplaced = true;
        }
        else if (!FormationSlotClearClear(slotX, slotY, slotZ, packs, count))
        {
            if (!FormationSlotClearTrailPlace(slotX, slotY, slotZ, playerX, playerY, playerZ, trail, packs, count,
                    desiredX, desiredY, desiredZ))
                FormationSlotClearBehindFacing(playerX, playerY, playerZ, playerFacing, desiredX, desiredY, desiredZ);
            desiredReplaced = true;
        }

        float const curX = st.replaced ? st.x : slotX;
        float const curY = st.replaced ? st.y : slotY;
        float const curZ = st.replaced ? st.z : slotZ;
        bool const same = (!st.replaced && !desiredReplaced) ||
            (st.replaced && desiredReplaced &&
                StandPullLeashDistance(curX, curY, curZ, desiredX, desiredY, desiredZ) <= kFormationSlotClearPlaceSameYd);
        if (same)
        {
            st.worse = false;
            st.worseSinceMs = 0;
            FormationSlotClearPlace place;
            place.x = curX;
            place.y = curY;
            place.z = curZ;
            place.replaced = st.replaced;
            place.switched = false;
            return place;
        }

        // The old place is worse than the rule's place now: keep it until it has been worse longer than the hold.
        if (!st.worse || nowMs < st.worseSinceMs)
        {
            st.worse = true;
            st.worseSinceMs = nowMs ? nowMs : 1u;
        }
        if (nowMs >= st.worseSinceMs && nowMs - st.worseSinceMs <= kFormationSlotClearHoldMs)
        {
            FormationSlotClearPlace place;
            place.x = curX;
            place.y = curY;
            place.z = curZ;
            place.replaced = st.replaced;
            place.switched = false;
            return place;
        }

        st.replaced = desiredReplaced;
        st.x = desiredX;
        st.y = desiredY;
        st.z = desiredZ;
        st.worse = false;
        st.worseSinceMs = 0;
        FormationSlotClearPlace place;
        place.x = desiredX;
        place.y = desiredY;
        place.z = desiredZ;
        place.replaced = desiredReplaced;
        place.switched = true;
        return place;
    }
}
