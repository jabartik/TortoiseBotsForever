#pragma once

// Pure policy: which instance door a ghost's corpse run goes through.
//
// Scarlet Monastery r20-19z39 slot 7 (SM-GRAVEYARD-2026-10-22): the party died
// in the Library, every ghost released to the outdoor graveyard and walked to
// the door nearest the GHOST - the Graveyard wing's (trigger 45) - so the core
// raised them at 1687 1050, a wing with no way to the Library. The run leader
// then paused on a "navmesh island". The 300 s corpse-run timeout had the same
// flaw: sObjectMgr.GetMapEntranceTrigger(map) returns the first trigger into the
// map in a std::map keyed by trigger id, i.e. the lowest id: on a map with
// several doors one fixed door, whatever part the body lies in.
//
// A player runs to the door of the part where the body lies. The rule here:
// among the area triggers that lead onto the corpse's map, the one whose
// DESTINATION lies nearest the corpse (3D) wins; destinations within
// kCorpseEntranceTieYd of each other are a tie, broken by the door nearest the
// ghost (only a door on the ghost's own map has a distance), then by the lower
// trigger id, so the pick never depends on the store's order. A single-door
// map gets its one door, as before.
//
// No navmesh "destination reaches the corpse" test: the ghost stands on
// another map (the graveyard outside), and asking the instance's navmesh
// would need that instance's Map and a unit on it. Nearest destination is the
// right door for every multi-door map with a plan in use (the Scarlet
// Monastery wings lie 1300+ yd apart; the Uldaman and Gnomeregan back doors
// land beside their own halves). Dire Maul's wings may need it later.
//
// Only external entrances count (Codex review of 5e818595): a trigger that
// sits on an open-world map (not an instanceable one) and leads onto another
// map. An intra-instance scripted teleport (source map == destination map) and
// a door from inside another instance (Molten Core's 2886 in Blackrock Depths,
// Blackwing Lair's 3726 in Blackrock Spire) are never candidates. The walk
// takes only doors on the ghost's own map. The 300 s timeout (a teleport, no
// walk) takes the nearest external door only when it sits on the ghost's map
// or on the map the instance is entered from (MapEntry::ghostEntranceMap);
// with none, the caller keeps the core's GetMapEntranceTrigger as before.
//
// Callers own the core lookups; only numbers travel here (no core includes,
// mirrors GraveyardTeleportPolicy.h).

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace ai
{
    // Destinations this close to each other are the same distance from a corpse.
    constexpr float kCorpseEntranceTieYd = 1.0f;

    struct CorpseEntranceCandidate
    {
        std::uint32_t triggerId = 0;
        std::uint32_t sourceMap = 0;          // the map the trigger sits on
        bool sourceInstanceable = true;       // ... is a dungeon, raid or battleground (unknown: true, never taken)
        float destX = 0.0f, destY = 0.0f, destZ = 0.0f; // where the trigger puts the ghost (on the corpse's map)
        float ghostSqYd = -1.0f; // squared 2D distance ghost -> trigger; < 0: the trigger is on another map
    };

    inline float CorpseEntranceDestYd(CorpseEntranceCandidate const& c, float x, float y, float z)
    {
        float const dx = c.destX - x, dy = c.destY - y, dz = c.destZ - z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // Where the door search stands: the corpse's (destination) map, the
    // ghost's map, the map the instance is entered from (-1: none), and
    // whether it is the 300 s timeout's teleport rather than the walk.
    struct CorpseEntranceRules
    {
        std::uint32_t destMap = 0;
        std::uint32_t ghostMap = 0;
        std::int32_t entranceMap = -1;
        bool timeout = false;
    };

    // An external entrance: on an open-world map, leading onto another map.
    inline bool IsExternalEntrance(CorpseEntranceCandidate const& c, std::uint32_t destMap)
    {
        return c.sourceMap != destMap && !c.sourceInstanceable;
    }

    // Whether the door may be taken at all under these rules.
    inline bool CorpseEntranceEligible(CorpseEntranceCandidate const& c, CorpseEntranceRules const& rules)
    {
        if (!IsExternalEntrance(c, rules.destMap))
            return false;
        if (c.sourceMap == rules.ghostMap)
            return true;
        return rules.timeout && rules.entranceMap >= 0 && c.sourceMap == static_cast<std::uint32_t>(rules.entranceMap);
    }

    // Whether candidate `a` is a better door than `b` for a corpse at x,y,z.
    inline bool CorpseEntranceBetter(CorpseEntranceCandidate const& a, CorpseEntranceCandidate const& b,
        float x, float y, float z)
    {
        float const da = CorpseEntranceDestYd(a, x, y, z);
        float const db = CorpseEntranceDestYd(b, x, y, z);
        if (da + kCorpseEntranceTieYd < db)
            return true;
        if (db + kCorpseEntranceTieYd < da)
            return false;
        // A tie on the destination: the door the ghost can reach, then the nearer one.
        bool const aHere = a.ghostSqYd >= 0.0f, bHere = b.ghostSqYd >= 0.0f;
        if (aHere != bHere)
            return aHere;
        if (aHere && a.ghostSqYd != b.ghostSqYd)
            return a.ghostSqYd < b.ghostSqYd;
        return a.triggerId < b.triggerId;
    }

    // A managed bot that releases INSIDE a dungeon never becomes a ghost
    // outside: the core's RepopAtGraveyard revives it at once at a door
    // destination (SM-REVIVE-PATH-2026-10-23; core hook GetBotRepopEntrance).
    // The bot still stands on the dungeon map, so the doors it may take are
    // the 300 s timeout's: external entrances on the map the instance is
    // entered from (ghost_entrance_map), the destination nearest the corpse.
    // entranceMap < 0 (unknown): no door, and the core keeps its own trigger.
    // Only maps whose doors were checked against their wings get an answer
    // (Codex review of the repop hook): on Dire Maul, Maraudon or Stratholme
    // the nearest door may open on a wing with no way to the body, worse than
    // the core's fixed trigger. Single-door maps need no answer either.
    // Scarlet Monastery 189 (four wings, 1300+ yd apart) and Uldaman 70
    // (front 286, back 902) are validated.
    inline bool RepopDoorMapValidated(std::uint32_t dungeonMap)
    {
        return dungeonMap == 189 || dungeonMap == 70;
    }

    // entrance is the landing (world_safe_locs id, 1100902 for areatrigger 902), the id that the door pick and the wipe memo use.
    struct RepopEntranceGate { std::uint32_t map, entrance, entry, spawn; };
    inline constexpr RepopEntranceGate kRepopEntranceGates[] = {
        { 70, 1100902, 124370, 30033223 },
    };

    inline CorpseEntranceRules RepopEntranceRules(std::uint32_t dungeonMap, std::int32_t entranceMap)
    {
        CorpseEntranceRules rules;
        rules.destMap = dungeonMap;
        rules.ghostMap = dungeonMap;
        rules.entranceMap = entranceMap;
        rules.timeout = true;
        return rules;
    }

    // #1265: after a wipe in a dungeon with two entrances every bot of the group comes back at the SAME door. The first bot of a
    // group that releases in an instance fixes the door for that group and that instance, for ONE wipe: kRepopGroupDoorSec, and
    // it is dropped earlier when a member of the group is alive in the instance and out of combat for kRepopDoorCalmMs (the wipe
    // is over), when the group disbands, or when the instance is another map or another creation than when the door was fixed.
    // Every other bot of the group (normal release and late rescue alike) uses it. The door is the one nearest the LEADER's
    // body: a living leader's own position, a dead leader's corpse (its death place before the corpse exists). When the leader
    // cannot be found, is on another map or is being teleported, the bot uses its own body and fixes NOTHING for the group: the
    // next releaser tries again. Only the numbers live here; the callers own the core lookups and the clock.
    constexpr std::int64_t kRepopGroupDoorSec = 90;
    constexpr std::uint32_t kRepopDoorCalmMs = 10000;

    enum class RepopRef { Self, LeaderCorpse, LeaderPosition, OwnBodyNoMemo };

    // Where the door search stands for this release. leaderHasCorpseHere: the leader is dead and his corpse is on the instance's map.
    inline RepopRef RepopDoorReference(bool leaderFound, bool leaderIsSelf, bool leaderOnInstanceMap, bool leaderTeleporting,
        bool leaderHasCorpseHere)
    {
        if (leaderIsSelf)
            return RepopRef::Self;
        if (!leaderFound || !leaderOnInstanceMap || leaderTeleporting)
            return RepopRef::OwnBodyNoMemo;
        return leaderHasCorpseHere ? RepopRef::LeaderCorpse : RepopRef::LeaderPosition;
    }

    // How long a bot has been alive and out of combat inside a group's instance (0: dead, in combat, or not in one).
    inline std::uint32_t RepopDoorCalmAdvance(std::uint32_t calmMs, bool aliveInGroupInstance, bool inCombat, std::uint32_t stepMs)
    {
        return aliveInGroupInstance && !inCombat ? calmMs + stepMs : 0;
    }

    inline bool RepopDoorCalmReached(std::uint32_t calmMs) { return calmMs >= kRepopDoorCalmMs; }

    struct RepopDoorMemo
    {
        std::uint32_t instanceId = 0;
        std::uint32_t mapId = 0;           // the instance's map when the door was fixed
        std::uintptr_t identity = 0;       // the instance's Map object when the door was fixed (another creation: another value)
        std::uint64_t group = 0;
        std::uint32_t door = 0;            // world_safe_locs id
        std::int64_t untilSec = 0;
    };

    // The door fixed for this group in this instance, 0 when none. Expired memos are dropped, and so is every memo of this
    // instance id that belongs to another map or another creation of the instance.
    inline std::uint32_t RepopDoorMemoLookup(std::vector<RepopDoorMemo>& memos, std::uint32_t instanceId, std::uint32_t mapId,
        std::uintptr_t identity, std::uint64_t group, std::int64_t nowSec)
    {
        std::uint32_t found = 0;
        for (std::size_t i = 0; i < memos.size();)
        {
            RepopDoorMemo const& m = memos[i];
            bool const stale = m.untilSec <= nowSec ||
                (m.instanceId == instanceId && (m.mapId != mapId || m.identity != identity));
            if (stale)
            {
                memos[i] = memos.back();
                memos.pop_back();
                continue;
            }
            if (m.instanceId == instanceId && m.group == group)
                found = m.door;
            ++i;
        }
        return found;
    }

    // Fixes the door for kRepopGroupDoorSec. A memo that is still live is never replaced (the first release wins).
    inline void RepopDoorMemoStore(std::vector<RepopDoorMemo>& memos, std::uint32_t instanceId, std::uint32_t mapId,
        std::uintptr_t identity, std::uint64_t group, std::uint32_t door, std::int64_t nowSec)
    {
        if (!door || RepopDoorMemoLookup(memos, instanceId, mapId, identity, group, nowSec))
            return;
        RepopDoorMemo m;
        m.instanceId = instanceId;
        m.mapId = mapId;
        m.identity = identity;
        m.group = group;
        m.door = door;
        m.untilSec = nowSec + kRepopGroupDoorSec;
        memos.push_back(m);
    }

    // The wipe is over (a member is calm again in the instance): the group's memo in that instance goes.
    inline void RepopDoorMemoDrop(std::vector<RepopDoorMemo>& memos, std::uint32_t instanceId, std::uint64_t group)
    {
        for (std::size_t i = 0; i < memos.size();)
        {
            if (memos[i].instanceId == instanceId && memos[i].group == group)
            {
                memos[i] = memos.back();
                memos.pop_back();
            }
            else
                ++i;
        }
    }

    // The group is gone: every memo of it, in any instance.
    inline void RepopDoorMemoDropGroup(std::vector<RepopDoorMemo>& memos, std::uint64_t group)
    {
        for (std::size_t i = 0; i < memos.size();)
        {
            if (memos[i].group == group)
            {
                memos[i] = memos.back();
                memos.pop_back();
            }
            else
                ++i;
        }
    }

    // The index of the eligible door to take, or -1 when there is none.
    inline int PickCorpseEntrance(std::vector<CorpseEntranceCandidate> const& candidates,
        float corpseX, float corpseY, float corpseZ, CorpseEntranceRules const& rules)
    {
        int best = -1;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            if (!CorpseEntranceEligible(candidates[i], rules))
                continue;
            if (best < 0 || CorpseEntranceBetter(candidates[i], candidates[static_cast<std::size_t>(best)],
                    corpseX, corpseY, corpseZ))
                best = static_cast<int>(i);
        }
        return best;
    }

    // #1265: the door of an instance with none recorded (a teleported or summoned party, a login inside, a restart) is the
    // one nearest the start of the running plan, else where the party first stood there, else the bot.
    struct DoorRef { bool known = false; float x = 0.0f, y = 0.0f, z = 0.0f; };
    inline DoorRef UnrecordedDoorRef(DoorRef const& planStart, DoorRef const& arrived, DoorRef const& self)
    {
        return planStart.known ? planStart : arrived.known ? arrived : self;
    }
    // The core gives a destroyed instance's id to the next one, so what is kept per (map, instance) carries that map's weak
    // pointer (Weak: anything with expired()) and is gone with it.
    template <class Weak, class Value>
    struct PerInstance
    {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<Weak, Value>> entries;
        Value const* Find(std::uint32_t map, std::uint32_t instance) const
        {
            auto const it = entries.find({ map, instance });
            return it != entries.end() && !it->second.first.expired() ? &it->second.second : nullptr;
        }
        void Set(std::uint32_t map, std::uint32_t instance, Weak const& born, Value const& value) { entries[{ map, instance }] = { born, value }; }
    };
    // Dire Maul, Scarlet Monastery, Stratholme, Maraudon, Blackrock Spire: no guessed entrance is written for these.
    inline bool SeveralDoors(std::uint32_t map) { return map == 429 || map == 189 || map == 329 || map == 349 || map == 229; }
}
