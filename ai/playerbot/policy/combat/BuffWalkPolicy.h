#pragma once
#include "StandPullLeashPolicy.h"

#include <cstddef>
#include <cstdint>
#include <string>

// The walk of a buff in a dungeon run (Scholomance, 2026-12-24, step 133: a mage walked south past a wall to renew a buff on a
// priest who was walking back from the entrance, and woke eleven sleeping enemies). A buff is never worth a fight: the member
// walks to another only when it sees him or he is within kBuffWalkMaxYd along the route, and never a route that comes within a
// sleeping creature's aggro radius + kBuffWalkPackMarginYd. A cast on somebody already in range and in sight needs no walk.
// No group size is assumed: it is one member's walk to one other, the same in a party and in a raid.
namespace ai
{
    constexpr float kBuffWalkMaxYd = 30.0f;       // the longest walk to a member out of sight
    constexpr float kBuffWalkPackMarginYd = 5.0f; // kept beyond a sleeper's aggro radius

    constexpr std::uint32_t kBuffWalkReadMs = 10000;     // one path read a target in this long: the verdict stands meanwhile
    constexpr std::uint32_t kBuffWalkPassOverMs = 30000; // a refused member is passed over this long, so the others get theirs

    // What a member keeps of its last path read towards one other.
    struct BuffWalkNote
    {
        std::uint32_t readMs = 0;
        bool read = false;
        bool held = false;
    };

    inline bool BuffWalkReadDue(BuffWalkNote const& note, std::uint32_t nowMs)
    {
        return !note.read || nowMs - note.readMs >= kBuffWalkReadMs;
    }

    inline void NoteBuffWalkRead(BuffWalkNote& note, bool held, std::uint32_t nowMs)
    {
        note.readMs = nowMs;
        note.read = true;
        note.held = held;
    }

    inline bool BuffWalkPassedOver(BuffWalkNote const& note, std::uint32_t nowMs)
    {
        return note.read && note.held && nowMs - note.readMs < kBuffWalkPassOverMs;
    }

    // The reach actions' targets whose walk is a buff's: the party and tank buffs (single and greater), a totem set beside a
    // member and the soulstone. A heal, a cleanse, a protection or a resurrection is not asked.
    inline bool IsBuffReachTarget(std::string const& targetName)
    {
        return targetName == "party member without aura" || targetName == "party tank without aura" ||
            targetName == "party member for totem" || targetName == "party member to soulstone";
    }

    // Whether the walk is not taken. `route` is the navmesh path, the member's spot first; `routeReaches` says it goes all the way.
    // `packs` are the sleeping creatures with the range each wakes on the member (the leash's own read); one the member already
    // stands within may be walked away from, not towards (StandPullSupportWalkPassesIdlePack).
    inline bool BuffWalkHeld(bool inSight, bool routeReaches, StandPullWalkPoint const* route, std::size_t routeCount,
        StandPullIdlePack const* packs, std::size_t packCount)
    {
        if (!inSight)
        {
            if (!routeReaches)
                return true;
            float yd = 0.0f;
            for (std::size_t i = 1; i < routeCount; ++i)
                yd += StandPullLeashDistance(route[i - 1].x, route[i - 1].y, route[i - 1].z, route[i].x, route[i].y, route[i].z);
            if (yd > kBuffWalkMaxYd)
                return true;
        }
        for (std::size_t p = 0; p < packCount; ++p)
        {
            if (packs[p].radius <= 0.0f)
                continue;
            if (!routeReaches)
                return true; // a walk that cannot be stated cannot be tested
            StandPullIdlePack wide = packs[p];
            wide.radius += kBuffWalkPackMarginYd;
            if (StandPullSupportWalkPassesIdlePack(route, routeCount, wide))
                return true;
        }
        return false;
    }
}
