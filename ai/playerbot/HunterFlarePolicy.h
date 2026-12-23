#pragma once

#include <cstddef>
#include <cstdint>

// Flare (hunter) is thrown at the GROUND where a stealthed or invisible enemy was last seen, never at a unit and never
// when no such enemy exists. The bot remembers the last visible position of the units it already tracks as attackers
// (no new search) and flares that spot when the enemy is stealthed or invisible now.

namespace ai
{
    // Flare's reach, and how long a sighting of a unit that no longer fights the group stays good.
    constexpr float kFlareRangeYd = 30.0f;
    constexpr uint32_t kFlareRecentMs = 10000;
    constexpr uint32_t kFlareAttackerMs = 30000; // an attacker's spot: older than this it belongs to an old fight
    constexpr size_t kFlareSightSlots = 8;

    struct FlareSighting
    {
        uint64_t guid = 0; // 0 = free slot
        uint32_t mapId = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        uint32_t seenMs = 0; // WorldTimer ms of the last visible sighting
        bool flared = false; // a Flare already went to this spot since the sighting
        bool hidden = false; // hidden at the last pass that saw the unit: Flare is for it, so it is dropped last
    };

    // The spot the cast reads, set by the trigger and consumed by the action.
    struct FlareSightMemory
    {
        FlareSighting slots[kFlareSightSlots];
        bool pending = false;
        uint64_t pendingGuid = 0;
        uint32_t pendingMapId = 0;
        float pendingX = 0.0f, pendingY = 0.0f, pendingZ = 0.0f;
    };

    // The state of one unit as the trigger reads it this tick.
    struct FlareUnitView
    {
        uint64_t guid = 0;
        bool attacker = false;   // fights the group now (the bot's "attackers" list)
        bool hostileAlive = true;
        bool hidden = false;     // stealthed or invisible now
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    inline FlareSighting* FlareSlotOf(FlareSightMemory& memory, uint64_t guid)
    {
        for (FlareSighting& slot : memory.slots)
            if (slot.guid != 0 && slot.guid == guid)
                return &slot;
        return nullptr;
    }

    // Remember where a visible attacker stands. A known unit keeps its slot; a new one takes a free slot, else the oldest
    // of the units not hidden (a hidden one only when every slot is hidden, or its spot is too old to be thrown at).
    inline void FlareRemember(FlareSightMemory& memory, uint64_t guid, uint32_t mapId, float x, float y, float z,
                              uint32_t nowMs)
    {
        if (guid == 0)
            return;
        FlareSighting* slot = FlareSlotOf(memory, guid);
        if (!slot)
        {
            for (FlareSighting& candidate : memory.slots)
                if (candidate.guid == 0)
                {
                    slot = &candidate;
                    break;
                }
        }
        if (!slot)
        {
            auto kept = [nowMs](FlareSighting const& s) { return s.hidden && uint32_t(nowMs - s.seenMs) <= kFlareAttackerMs; };
            slot = &memory.slots[0];
            for (FlareSighting& candidate : memory.slots)
                if (kept(candidate) != kept(*slot) ? kept(*slot)
                        : uint32_t(nowMs - candidate.seenMs) > uint32_t(nowMs - slot->seenMs))
                    slot = &candidate;
        }
        slot->guid = guid;
        slot->mapId = mapId;
        slot->x = x;
        slot->y = y;
        slot->z = z;
        slot->seenMs = nowMs;
        slot->flared = false;
        slot->hidden = false;
    }

    inline void FlareForget(FlareSightMemory& memory, uint64_t guid)
    {
        if (FlareSighting* slot = FlareSlotOf(memory, guid))
            *slot = FlareSighting();
    }

    // Whether a remembered sighting of a hidden unit is worth a Flare: it is in reach of the bot, no Flare went there since,
    // and it was seen in the last 10 s, or in the last 30 s when it fights the group.
    inline bool FlareWorthy(FlareSighting const& sighting, bool attacker, uint32_t mapId, float botX, float botY,
                            float botZ, uint32_t nowMs)
    {
        if (sighting.guid == 0 || sighting.flared || sighting.mapId != mapId)
            return false;
        if (uint32_t(nowMs - sighting.seenMs) > (attacker ? kFlareAttackerMs : kFlareRecentMs))
            return false;
        float const dx = sighting.x - botX, dy = sighting.y - botY, dz = sighting.z - botZ;
        return dx * dx + dy * dy + dz * dz <= kFlareRangeYd * kFlareRangeYd;
    }

    // One trigger pass: visible attackers are remembered, dead or non-hostile units forgotten, and the first hidden unit
    // with a worthy sighting becomes the pending spot. Returns whether a spot is pending; with no such enemy nothing is.
    inline bool FlarePass(FlareSightMemory& memory, FlareUnitView const* views, size_t count, uint32_t mapId, float botX,
                          float botY, float botZ, uint32_t nowMs)
    {
        memory.pending = false;
        // Who is hidden now, before any new attacker may take a slot.
        for (size_t i = 0; i < count; ++i)
            if (FlareSighting* slot = FlareSlotOf(memory, views[i].guid))
                slot->hidden = views[i].hidden;
        for (size_t i = 0; i < count; ++i)
        {
            FlareUnitView const& view = views[i];
            if (!view.hostileAlive)
                FlareForget(memory, view.guid);
            else if (!view.hidden && view.attacker)
                FlareRemember(memory, view.guid, mapId, view.x, view.y, view.z, nowMs);
        }
        for (size_t i = 0; i < count; ++i)
        {
            FlareUnitView const& view = views[i];
            if (!view.hostileAlive || !view.hidden)
                continue;
            FlareSighting* slot = FlareSlotOf(memory, view.guid);
            if (!slot || !FlareWorthy(*slot, view.attacker, mapId, botX, botY, botZ, nowMs))
                continue;
            memory.pending = true;
            memory.pendingGuid = slot->guid;
            memory.pendingMapId = slot->mapId;
            memory.pendingX = slot->x;
            memory.pendingY = slot->y;
            memory.pendingZ = slot->z;
            return true;
        }
        return false;
    }

    // The Flare went out: this spot is not thrown at again until the unit is seen again.
    inline void FlareMarkCast(FlareSightMemory& memory)
    {
        if (FlareSighting* slot = FlareSlotOf(memory, memory.pendingGuid))
            slot->flared = true;
        memory.pending = false;
    }
}
