#pragma once

// TortoiseBots.Run.NoPathStepBack (default 0): the run's plain move of the lead bot is refused with NOPATH from the exact
// spot he stands on, although the way is open from half a yard away (live Deadmines step 168: a tank on the lip of the
// ship's stair). Before the pause he takes ONE short step to a spot he can reach, and the same order is sent once more.
// Once per step; never a teleport; both paths are read BEFORE he moves, at most kMaxQueries of them; no spot: the pause
// as before. The rule's steps are in runtime/DungeonRunPolicy.h (OrderRefused, NoPathStepBackRead,
// NoPathStepBackTick), the reads in forever/src/host/run/TbRunOrders.cpp (FindNoPathStepBack).
//
// Only the lead bot moves, so nothing here counts party members: the rule is the same in a raid.
//
// Nothing here touches a core type. Unit-tested in tools/test_dungeon_run_policy.cpp.

#include "../ai/playerbot/policy/combat/RunnerFinishPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace TortoiseBots {
namespace NoPathBack {

// The words of the move judge's NOPATH refusal (TbRunOrdersPure.h JudgeMove): the mark this rule reads. An off-mesh
// point, a liquid on the way and a point too far are other refusals and take the pause as before.
constexpr char kNoRouteMark[] = "(no navmesh route reaches it)";

constexpr float kReachedMaxYd = 6.0f;   // the last spot he really stood on is taken up to this far away
constexpr float kMinStepYd = 1.5f;      // half a yard past kArriveYd: a nearer spot is reached where he stands, the try wasted
constexpr float kRingYd = 1.5f;         // else a spot this far from him
constexpr float kFloorDz = 2.0f;        // the spot, and the way to it, stay on his floor
constexpr float kRangeYd = 0.5f;        // the step's stay range (the follow range, 4 yd, would leave him where he is)
constexpr float kArriveYd = 1.0f;       // he is on the spot
constexpr std::uint32_t kWalkCapMs = 5000;  // a step that takes longer is given up and the order is sent from where he is
constexpr unsigned kMaxQueries = 8;     // path queries per refusal
constexpr float kTrailStepYd = 1.0f;    // the spots he stood on are kept this far apart ...
constexpr std::size_t kTrailSpots = 8;  // ... and this many of them
constexpr float kNearerSlackYd = 0.5f;  // a pack whose range he already stands in: he may not come this much nearer

struct Spot
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Pack
{
    std::uint64_t guid = 0;             // never 0 (ai::RunnerBesidePack passes over 0)
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float reachYd = 0.0f;
};

enum class StepPhase : std::uint8_t
{
    Idle,
    Read,   // the refusal would pause: the host looks for a spot now (NoPathStepBackRead answers at once)
    Walk,   // the step to the spot is under way
};

struct Memory
{
    StepPhase phase = StepPhase::Idle;
    std::size_t step = static_cast<std::size_t>(-1); // the plan step the one try was spent on
    std::string order;                  // the refused order as sent, sent once more after the step
    std::string answer;                 // its refusal: the pause's own, should no step be taken
    Spot spot;
    bool sent = false;                  // the step's order went out
    std::uint32_t ms = 0;               // the step's clock
    std::vector<Spot> trail;            // the spots the living lead bot stood on, newest last
};

// What a refused move's answer adds for the log, whatever the key: the path type bits and why the path was incomplete.
inline std::string PathFactsNote(std::uint32_t pathType, std::string const& reason)
{
    char type[16];
    std::snprintf(type, sizeof(type), "0x%02x", static_cast<unsigned>(pathType));
    return std::string(" [path type ") + type + "; incomplete path reason: " + (reason.empty() ? std::string("none") : reason) +
        "]";
}

inline float Distance(Spot const& a, Spot const& b)
{
    float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline void Note(Memory& memory, Spot const& stood)
{
    if (!memory.trail.empty() && Distance(memory.trail.back(), stood) < kTrailStepYd)
        return;
    memory.trail.push_back(stood);
    if (memory.trail.size() > kTrailSpots)
        memory.trail.erase(memory.trail.begin());
}

// The spots tried, in order: the last one he really stood on (kMinStepYd to kReachedMaxYd away, on his floor), then eight
// around him at kRingYd, the one straight away from the target first and straight toward it last. The ring's z is his own:
// the host puts each on the floor.
inline std::vector<Spot> Candidates(Memory const& memory, Spot const& from, Spot const& target)
{
    std::vector<Spot> out;
    for (std::size_t i = memory.trail.size(); i-- > 0;)
    {
        Spot const& stood = memory.trail[i];
        float const yd = Distance(stood, from);
        if (yd >= kMinStepYd && yd <= kReachedMaxYd && std::fabs(stood.z - from.z) <= kFloorDz)
        {
            out.push_back(stood);
            break;
        }
    }
    float const away = std::atan2(from.y - target.y, from.x - target.x);
    constexpr float kEighth = 0.785398163f;
    for (int turn : {0, 1, -1, 2, -2, 3, -3, 4})
    {
        float const angle = away + kEighth * static_cast<float>(turn);
        out.push_back(Spot{from.x + kRingYd * std::cos(angle), from.y + kRingYd * std::sin(angle), from.z});
    }
    return out;
}

struct Found
{
    bool found = false;
    Spot spot;
    unsigned queries = 0;
};

// The first candidate with a floor (place: may move its z; no path query) that he can walk to (reach: one query) and
// from which the target can be walked to (onward: one query). At most kMaxQueries queries in all.
template <class Place, class Reach, class Onward>
Found Find(std::vector<Spot> const& candidates, Place place, Reach reach, Onward onward)
{
    Found result;
    for (Spot spot : candidates)
    {
        if (result.queries + 2 > kMaxQueries)
            break;
        if (!place(spot))
            continue;
        ++result.queries;
        if (!reach(spot))
            continue;
        ++result.queries;
        if (!onward(spot))
            continue;
        result.found = true;
        result.spot = spot;
        break;
    }
    return result;
}

// Whether a walked way takes him into a live pack's aggro range, by the run's own rule (ai::RunnerBesidePack with
// `marginYd`), each pack on its own, sampled every half yard. A pack that already reaches where he stands (the way's
// first point) refuses only a way that comes nearer to it. `sees`: the pack has a line to that spot (no aggro without).
template <class Sees>
bool WayEntersPack(std::vector<Spot> const& way, std::vector<Pack> const& packs, float marginYd, Sees sees)
{
    if (way.empty())
        return false;
    auto const none = [](std::uint64_t) { return false; };
    Spot const from = way.front();
    for (Pack const& pack : packs)
    {
        std::vector<Pack> const one{pack};
        auto const holds = [&](Spot const& s)
        {
            return ai::RunnerBesidePack(0, s.x, s.y, s.z, one, none, marginYd) && sees(pack, s);
        };
        Spot const at{pack.x, pack.y, pack.z};
        bool const inside = holds(from);
        for (std::size_t i = 1; i < way.size(); ++i)
        {
            Spot const& a = way[i - 1];
            Spot const& b = way[i];
            unsigned const samples = 1 + static_cast<unsigned>(Distance(a, b) / 0.5f);
            for (unsigned s = 1; s <= samples; ++s)
            {
                float const t = static_cast<float>(s) / static_cast<float>(samples);
                Spot const p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                if (holds(p) && (!inside || Distance(p, at) < Distance(from, at) - kNearerSlackYd))
                    return true;
            }
        }
    }
    return false;
}

} // namespace NoPathBack

// TortoiseBots.Run.RetryRefusedMove (default 0): a bot-led five-man run's walk of the lead bot refused `unreachable` is
// ordered again before today's pause (live Blackfathom Deeps step 67: the lead bot swam at the surface of a pit, which is a
// navmesh island; the same order went through seconds later). The rule's steps are in runtime/DungeonRunPolicy.h
// (MoveRetryRefused, MoveRetryTick). Off in a raid and in a player-led run.
namespace RetryMove {

constexpr std::uint32_t kTries = 3;     // retries a step and walk point
constexpr std::uint32_t kGapMs = 2000;  // the wait before each
constexpr float kSwimMaxYd = 25.0f;     // the straight swim of the second retry, at most

struct MoveRetryState
{
    std::size_t step = static_cast<std::size_t>(-1); // the plan step the tries were spent on ...
    float x = 0.0f, y = 0.0f, z = 0.0f;              // ... and the walk's point (Run::walkX/Y/Z)
    float goalZ = 0.0f;                              // Run::walkGoalZ: over deep water the surface
    std::uint32_t tries = 0;                         // retries sent
    std::uint32_t ms = 0;                            // the wait's clock
    bool waiting = false;                            // a retry is due
    bool sent = false;                               // a retry went out and no refusal has come back
    bool swim = false;                               // that retry is the straight swim
    std::string order;                               // the retry order sent: its refusal goes on with the tries
    std::string first, answer;                       // the first refused order and its answer: the pause's own text
};

} // namespace RetryMove
} // namespace TortoiseBots
