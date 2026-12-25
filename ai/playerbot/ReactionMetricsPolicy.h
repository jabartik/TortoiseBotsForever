#pragma once

// #18 reaction metrics (AiPlayerbot.ReactionMetrics): per-role GCD gap and interrupt latency tracking, 1-minute aggregation.
// #1281 adds the hazard exit: one record per stay of a bot in a harmful ground effect (BotHazardState, at the end of this file).
//
// Measures the reaction lag from the end of a bot's GCD (or cast/channel bar when longer than the GCD) to the next
// on-GCD cast accepted by the core in combat. Out-of-combat transitions, combat AI turns where nothing on-GCD was
// castable after GCD ended, and stale gaps past kDefaultMaxGcdGapMs are excluded from the latency buckets and
// counted separately. Pure policy/aggregator, no core types; tested by tools/test_reaction_metrics_policy.cpp.

#include "AvoidAoePolicy.h" // DynObjIsHostileHazard: the step-out's own test

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ai { namespace reaction {

constexpr std::uint32_t kGcdCategory = 133;
constexpr std::uint32_t kDefaultMaxGcdGapMs = 5000;
constexpr std::uint32_t kReportIntervalMs = 60000;
// A cast bar whose start cannot be worked out (the same value as kInterruptNoAge).
constexpr std::uint32_t kNoCastStart = 0xFFFFFFFFu;

enum class Role : std::uint8_t
{
    Dps = 0,
    Tank = 1,
    Healer = 2,
};

inline char const* RoleName(Role role)
{
    switch (role)
    {
        case Role::Tank:   return "tank";
        case Role::Healer: return "healer";
        case Role::Dps:    return "dps";
    }
    return "dps";
}

// Effective busy duration (ms) for an accepted cast: 0 for off-GCD spells, else max(haste-scaled GCD, cast/channel).
inline std::uint32_t EffectiveBusyMs(std::uint32_t startRecoveryCategory, std::int32_t startRecoveryTime,
    float castSpeedMod, std::int32_t castOrChannelMs)
{
    if (startRecoveryCategory != kGcdCategory || startRecoveryTime <= 0)
        return 0;
    std::int32_t gcd = startRecoveryTime;
    if (gcd >= 1000 && gcd <= 1500)
        gcd = std::min<std::int32_t>(1500, std::max<std::int32_t>(1000, std::int32_t(float(gcd) * castSpeedMod)));
    std::uint32_t const gcdU = gcd > 0 ? std::uint32_t(gcd) : 0u;
    std::uint32_t const castU = castOrChannelMs > 0 ? std::uint32_t(castOrChannelMs) : 0u;
    return std::max(gcdU, castU);
}

struct BucketCounts
{
    std::uint64_t n = 0;
    std::uint64_t sumMs = 0;
    std::uint32_t maxMs = 0;
    std::uint64_t b50 = 0;
    std::uint64_t b100 = 0;
    std::uint64_t b150 = 0;
    std::uint64_t b250 = 0;
    std::uint64_t b500 = 0;
    std::uint64_t gt500 = 0;
    std::uint64_t excludedNoCast = 0;
    std::uint64_t excludedOoc = 0;
    std::uint64_t excludedLong = 0;

    double MeanMs() const
    {
        return n > 0 ? double(sumMs) / double(n) : 0.0;
    }

    void AddSample(std::uint32_t gapMs)
    {
        ++n;
        sumMs += gapMs;
        if (gapMs > maxMs)
            maxMs = gapMs;
        if (gapMs <= 50)
            ++b50;
        else if (gapMs <= 100)
            ++b100;
        else if (gapMs <= 150)
            ++b150;
        else if (gapMs <= 250)
            ++b250;
        else if (gapMs <= 500)
            ++b500;
        else
            ++gt500;
    }
};

// Interrupt latency of one role: `landed` is the time from a bot's first pick of a cast to its own kick ending it.
struct KickCounts
{
    BucketCounts landed;
    std::uint64_t missed = 0;    // picked casts that ended without this bot's kick
    std::uint64_t seenN = 0;     // first picks of a cast whose start is known
    std::uint64_t seenSumMs = 0; // cast start to that first pick

    double SeenMeanMs() const
    {
        return seenN > 0 ? double(seenSumMs) / double(seenN) : 0.0;
    }
};

// ---- #1281 hazard exit ----
constexpr std::uint32_t kHazardLookMs = 250;         // at most one look per bot
constexpr std::uint32_t kHazardNoTime = 0xFFFFFFFFu;  // he was never ordered out and never started out
constexpr float kHazardStillYd = 0.5f;               // moved less than this between two looks: standing
constexpr float kHazardAwayYd = 1.0f;                // this much farther from the centre than he was: started out
constexpr std::uint32_t kHazardEarlyOrderMs = 1000;  // the step-out starts on the circle, before the aura lands
constexpr float kHazardOrderCentreYd = 1.0f;         // an order is for the cloud at this centre
constexpr float kHazardDefaultCombatReach = 1.5f;    // a player's base reach; a bot's own comes with its look
constexpr std::size_t kHazardMaxSamples = 4096;      // times kept for the medians of one window or fight
constexpr std::size_t kHazardMaxLines = 512;         // stay and fight lines waiting to be written

enum class StayEnd : std::uint8_t
{
    Out,         // the aura is gone and the effect is still there: he is out
    EffectEnded, // the effect ended under him: not a good exit
    Dead,
    RunOver,     // still in it when the dungeon run ended
};

// The ticket's interval: from the tick of the decision to leave to the first look outside the effect. Death, the effect's
// end, a teleport or the run's end before that are counted apart, not in the mean.
enum class HazardExitEnd : std::uint8_t
{
    Landed,
    Dead,
    EffectEnded,
    Teleport,
    RunOver,
};

struct HazardExitEvent
{
    std::uint32_t ms = 0; // landed: decision tick to the first look outside the effect
    HazardExitEnd end = HazardExitEnd::Landed;
};

// Which of a bot's ground effect auras count: a harmful one whose effect is still in the world, laid by no player or pet, and one the
// step-out would take (DynObjIsHostileHazard).
inline bool HazardAuraCounts(bool positive, bool effectInWorld, bool casterPlayerControlled, bool casterFriendly, float radius)
{
    return effectInWorld && !casterPlayerControlled && DynObjIsHostileHazard(positive, false, casterFriendly, radius);
}

// A harmful ground effect's aura on the bot at one look. `tickSpellId`: the spell its damage comes by (the aura's own, or the one
// it triggers). `effect` names the effect on the ground; (cx, cy) is its centre.
template <class Id>
struct HazardAura
{
    std::uint32_t spellId = 0;
    std::uint32_t tickSpellId = 0;
    Id effect{};
    float cx = 0.0f, cy = 0.0f;
    float radius = 0.0f; // the effect's own radius
    bool soughtUnknown = false; // a boss rule of the map has bots stand in this spell's cloud; whether this one does was not asked
};

// One stay: from the look that first saw the aura to the look that saw it end.
struct HazardStay
{
    std::uint32_t spellId = 0;
    std::uint32_t reactionMs = kHazardNoTime; // to the order out, or to the first step away, whichever came first
    std::uint32_t insideMs = 0;
    std::uint32_t stillMs = 0;                // standing while inside
    std::uint64_t damage = 0;                 // of this effect
    StayEnd end = StayEnd::Out;
    bool ordered = false;
    bool tankStayed = false;                  // a tank told to stay, never sent or moved out: counted apart
    bool soughtUnknown = false;
};

inline std::uint32_t MedianMs(std::vector<std::uint32_t> values)
{
    if (values.empty())
        return 0;
    std::sort(values.begin(), values.end());
    std::size_t const mid = values.size() / 2;
    return values.size() % 2 ? values[mid]
        : std::uint32_t((std::uint64_t(values[mid - 1]) + values[mid]) / 2);
}

// The summary of many stays: of one role in a minute, or of one bot in a fight.
struct HazardCounts
{
    BucketCounts reaction;
    std::vector<std::uint32_t> reactionMs, insideMs;
    std::uint64_t stays = 0, damage = 0, out = 0, ended = 0, dead = 0, runOver = 0, tankStayed = 0;
    std::uint32_t insideWorstMs = 0;

    bool Empty() const { return !stays && !tankStayed; }
    std::uint32_t ReactionMedianMs() const { return MedianMs(reactionMs); }
    std::uint32_t InsideMedianMs() const { return MedianMs(insideMs); }
    std::uint32_t InsideWorstMs() const { return insideWorstMs; }

    void Add(HazardStay const& stay)
    {
        if (stay.tankStayed)
        {
            ++tankStayed;
            return;
        }
        ++stays;
        damage += stay.damage;
        ++(stay.end == StayEnd::Out ? out : stay.end == StayEnd::Dead ? dead : stay.end == StayEnd::RunOver ? runOver : ended);
        insideWorstMs = std::max(insideWorstMs, stay.insideMs);
        if (insideMs.size() < kHazardMaxSamples)
            insideMs.push_back(stay.insideMs);
        if (stay.reactionMs == kHazardNoTime)
            return;
        reaction.AddSample(stay.reactionMs);
        if (reactionMs.size() < kHazardMaxSamples)
            reactionMs.push_back(stay.reactionMs);
    }
};

inline std::string FormatHazardStayLine(std::string const& bot, Role role, HazardStay const& s)
{
    return "[REACTION] hazard stay bot=" + bot +
        " role=" + RoleName(role) +
        " spell=" + std::to_string(s.spellId) +
        " reaction=" + (s.reactionMs == kHazardNoTime ? std::string("-") : std::to_string(s.reactionMs)) +
        " inside=" + std::to_string(s.insideMs) +
        " still=" + std::to_string(s.stillMs) +
        " damage=" + std::to_string(s.damage) +
        " ordered=" + (s.ordered ? "1" : "0") +
        " end=" + (s.end == StayEnd::Out ? "out" : s.end == StayEnd::Dead ? "dead"
            : s.end == StayEnd::RunOver ? "run-over" : "effect-ended") +
        (s.tankStayed ? " tank_stayed=1" : "") +
        (s.soughtUnknown ? " sought=unknown" : "");
}

// n, mean, median, max and the buckets are of the reaction times (the interrupt line's shape); inside_* of the time inside.
inline std::string FormatHazardCounts(HazardCounts const& c)
{
    char meanBuf[32];
    std::snprintf(meanBuf, sizeof(meanBuf), "%.1f", c.reaction.MeanMs());
    return " n=" + std::to_string(c.reaction.n) +
        " mean=" + meanBuf +
        " median=" + std::to_string(c.ReactionMedianMs()) +
        " max=" + std::to_string(c.reaction.maxMs) +
        " b50=" + std::to_string(c.reaction.b50) +
        " b100=" + std::to_string(c.reaction.b100) +
        " b150=" + std::to_string(c.reaction.b150) +
        " b250=" + std::to_string(c.reaction.b250) +
        " b500=" + std::to_string(c.reaction.b500) +
        " gt500=" + std::to_string(c.reaction.gt500) +
        " stays=" + std::to_string(c.stays) +
        " inside_median=" + std::to_string(c.InsideMedianMs()) +
        " inside_worst=" + std::to_string(c.InsideWorstMs()) +
        " damage=" + std::to_string(c.damage) +
        " out=" + std::to_string(c.out) +
        " ended=" + std::to_string(c.ended) +
        " dead=" + std::to_string(c.dead) +
        " run_over=" + std::to_string(c.runOver) +
        " tank_stayed=" + std::to_string(c.tankStayed);
}

inline std::string FormatHazardFightLine(std::string const& bot, Role role, HazardCounts const& c)
{
    return "[REACTION] hazard fight bot=" + bot + " role=" + RoleName(role) + FormatHazardCounts(c);
}

inline std::vector<std::string> FormatHazardWindowLines(std::array<HazardCounts, 3> const& snap)
{
    std::vector<std::string> out;
    for (Role role : { Role::Tank, Role::Healer, Role::Dps })
    {
        HazardCounts const& c = snap[std::size_t(role)];
        if (!c.Empty())
            out.push_back(std::string("[REACTION] hazard role=") + RoleName(role) + FormatHazardCounts(c));
    }
    return out;
}

// The longest stay of a run's bots; insideMs 0: there was none.
struct HazardLongest
{
    Role role = Role::Dps;
    std::uint32_t insideMs = 0;
};

inline std::string FormatHazardRunLine(HazardLongest const& longest)
{
    if (!longest.insideMs)
        return "longest in a harmful effect: none";
    char seconds[32];
    std::snprintf(seconds, sizeof(seconds), "%.1f", double(longest.insideMs) / 1000.0);
    return std::string("longest in a harmful effect: ") + RoleName(longest.role) + " " + seconds;
}

// Hazard-exit line: the interrupt line's shape over landed exits, the apart endings beside it.
struct HazardExitCounts
{
    BucketCounts landed;
    std::uint64_t dead = 0, ended = 0, teleport = 0, runOver = 0;

    bool Empty() const { return !landed.n && !dead && !ended && !teleport && !runOver; }
};

inline std::string FormatHazardExitLine(Role role, HazardExitCounts const& c)
{
    char meanBuf[32];
    std::snprintf(meanBuf, sizeof(meanBuf), "%.1f", c.landed.MeanMs());
    return std::string("[REACTION] hazard-exit") +
        " role=" + RoleName(role) +
        " n=" + std::to_string(c.landed.n) +
        " mean=" + meanBuf +
        " max=" + std::to_string(c.landed.maxMs) +
        " b50=" + std::to_string(c.landed.b50) +
        " b100=" + std::to_string(c.landed.b100) +
        " b150=" + std::to_string(c.landed.b150) +
        " b250=" + std::to_string(c.landed.b250) +
        " b500=" + std::to_string(c.landed.b500) +
        " gt500=" + std::to_string(c.landed.gt500) +
        " dead=" + std::to_string(c.dead) +
        " ended=" + std::to_string(c.ended) +
        " teleport=" + std::to_string(c.teleport) +
        " run_over=" + std::to_string(c.runOver);
}

inline std::vector<std::string> FormatHazardExitWindowLines(std::array<HazardExitCounts, 3> const& snap)
{
    std::vector<std::string> out;
    for (Role role : { Role::Tank, Role::Healer, Role::Dps })
    {
        HazardExitCounts const& c = snap[std::size_t(role)];
        if (!c.Empty())
            out.push_back(FormatHazardExitLine(role, c));
    }
    return out;
}

// Per-bot state: the stays under way, one for each harmful spell on the bot (overlapping clouds of one spell are one stay).
template <class Id>
class BotHazardState
{
public:
    static constexpr std::size_t kMaxOpen = 4;

    bool Due(std::uint32_t nowMs) const { return !looked_ || nowMs - lastLookMs_ >= kHazardLookMs; }
    bool AnyOpen() const
    {
        for (Open const& open : open_)
            if (open.used && !open.over)
                return true;
        return false;
    }
    void Reset() { *this = {}; }

    // The bot was ordered out of the cloud centred at (cx, cy): the step-out. One stay takes the order (the next look gives it
    // to the stay of that cloud, also one whose aura lands up to kHazardEarlyOrderMs later), and then it is used up.
    void OnOrder(std::uint32_t nowMs, float cx, float cy)
    {
        if (hasOrder_ && orderNamesCloud_ && Distance(cx, cy, orderX_, orderY_) <= kHazardOrderCentreYd)
        {
            std::int32_t const age = static_cast<std::int32_t>(nowMs - orderMs_);
            if (age >= 0 && age <= static_cast<std::int32_t>(kHazardEarlyOrderMs))
                return;
        }
        orderMs_ = nowMs;
        orderX_ = cx;
        orderY_ = cy;
        orderNamesCloud_ = true;
        hasOrder_ = true;
    }

    // An order that names no cloud (the run's walk out): for one stay already under way.
    void OnOrder(std::uint32_t nowMs)
    {
        if (hasOrder_)
        {
            std::int32_t const age = static_cast<std::int32_t>(nowMs - orderMs_);
            if (age >= 0 && age <= static_cast<std::int32_t>(kHazardEarlyOrderMs))
                return;
        }
        orderMs_ = nowMs;
        orderNamesCloud_ = false;
        hasOrder_ = true;
    }

    // A run starts: a stay under way counts from here, what was before the run is not its own.
    void OnRunStart(std::uint32_t nowMs)
    {
        for (Open& open : open_)
        {
            if (open.over)
                open = Open{};
            if (!open.used)
                continue;
            open.cameMs = nowMs;
            open.stay.insideMs = 0;
            open.stay.stillMs = 0;
            open.stay.damage = 0;
        }
    }

    // The run ended: every stay under way ends here. Its slot is held until the aura is off him, so the same standing
    // is not counted as a second stay.
    std::vector<HazardStay> CloseAll(std::uint32_t nowMs)
    {
        std::vector<HazardStay> ended;
        for (Open& open : open_)
        {
            if (!open.used || open.over)
                continue;
            Claim(open, open.cx, open.cy);
            if (open.exitOpen)
            {
                exits_.push_back(HazardExitEvent{ 0, HazardExitEnd::RunOver });
                open.exitOpen = false;
                open.exitDone = true;
            }
            open.stay.insideMs = nowMs - open.cameMs;
            open.stay.end = StayEnd::RunOver;
            open.stay.tankStayed = StayedByOrder(open);
            ended.push_back(open.stay);
            open.over = true;
        }
        return ended;
    }

    std::vector<HazardExitEvent> TakeExitEvents()
    {
        std::vector<HazardExitEvent> out;
        out.swap(exits_);
        return out;
    }

    // A teleport breaks off every stay under way; an exit waiting for its landing counts apart as teleport.
    std::vector<HazardExitEvent> OnTeleport()
    {
        for (Open& open : open_)
        {
            if (!open.used || open.over)
                continue;
            Claim(open, open.cx, open.cy);
            if (open.exitOpen)
                exits_.push_back(HazardExitEvent{ 0, HazardExitEnd::Teleport });
        }
        std::vector<HazardExitEvent> out;
        out.swap(exits_);
        Reset();
        return out;
    }

    // Damage the bot took by `spellId`.
    void OnDamage(std::uint32_t spellId, std::uint32_t damage)
    {
        for (Open& open : open_)
            if (open.used && !open.over && (open.stay.spellId == spellId || open.tickSpellId == spellId))
            {
                open.stay.damage += damage;
                return;
            }
    }

    // One look: what harmful ground auras are on the bot now. `toldToStay`: a tank with a stay order. `effectAlive(effect)`
    // says whether the effect is still on the ground. Returns the stays that ended at this look.
    template <class EffectAlive>
    std::vector<HazardStay> OnLook(std::uint32_t nowMs, bool alive, bool toldToStay, float x, float y,
        std::vector<HazardAura<Id>> const& auras, EffectAlive effectAlive,
        float combatReach = kHazardDefaultCombatReach)
    {
        std::vector<HazardStay> ended;
        bool const stood = looked_ && Distance(x, y, lastX_, lastY_) <= kHazardStillYd;
        std::uint32_t const since = looked_ ? nowMs - lastLookMs_ : 0;
        for (Open& open : open_)
        {
            if (!open.used)
                continue;
            if (open.over)
            {
                bool const still = alive && std::any_of(auras.begin(), auras.end(),
                    [&](HazardAura<Id> const& a) { return a.spellId == open.stay.spellId; });
                if (!still)
                    open = Open{};
                continue;
            }
            open.stay.insideMs = nowMs - open.cameMs;
            if (stood)
                open.stay.stillMs += std::min(since, open.stay.insideMs);
            ClaimAtLook(open, x, y, auras, combatReach);
            HazardAura<Id> const* aura = nullptr;
            for (HazardAura<Id> const& a : auras)
                if (alive && a.spellId == open.stay.spellId)
                {
                    if (!aura || a.effect == open.effect)
                        aura = &a;
                    open.stay.soughtUnknown = open.stay.soughtUnknown || a.soughtUnknown;
                }
            if (aura)
            {
                if (!open.clockSet || aura->effect == open.clockEffect)
                {
                    if (!(aura->effect == open.effect)) // another cloud of the same spell: judged from its own centre
                    {
                        open.effect = aura->effect;
                        open.nearestYd = Distance(x, y, aura->cx, aura->cy);
                    }
                    open.cx = aura->cx;
                    open.cy = aura->cy;
                    open.radius = aura->radius;
                }
                open.lastEffect = aura->effect;
                if (open.exitOpen) // a cloud he came into on the way out is still one to get out of, also when its aura is gone
                    for (HazardAura<Id> const& a : auras)
                        if (a.spellId == open.stay.spellId)
                            AddOrderCloud(open, a.effect, a.cx, a.cy, a.radius);
                open.toldToStay = open.toldToStay && toldToStay; // told to stay for all of it, or he counts like anybody
                CheckExit(open, alive, x, y, nowMs, auras, combatReach);
                Watch(open, x, y, nowMs);
                continue;
            }
            CheckExit(open, alive, x, y, nowMs, auras, combatReach);
            open.stay.end = !alive ? StayEnd::Dead : effectAlive(open.lastEffect) ? StayEnd::Out : StayEnd::EffectEnded;
            if (open.exitOpen)
            {
                exits_.push_back(HazardExitEvent{ 0, open.stay.end == StayEnd::Dead ? HazardExitEnd::Dead
                    : HazardExitEnd::EffectEnded });
                open.exitOpen = false;
                open.exitDone = true;
            }
            if (open.stay.end == StayEnd::Out)
                Watch(open, x, y, nowMs); // the step that took him out may be his first one away
            // A death under a stay order is no healed tank: it counts like any other.
            open.stay.tankStayed = open.stay.end != StayEnd::Dead && StayedByOrder(open);
            ended.push_back(open.stay);
            open = Open{};
        }
        if (alive)
            for (HazardAura<Id> const& aura : auras)
                Begin(aura, nowMs, toldToStay, x, y, auras, combatReach);
        if (hasOrder_ && static_cast<std::int32_t>(nowMs - orderMs_) > static_cast<std::int32_t>(kHazardEarlyOrderMs))
            hasOrder_ = false; // no stay came for it
        lastLookMs_ = nowMs;
        lastX_ = x;
        lastY_ = y;
        looked_ = true;
        return ended;
    }

private:
    struct CloudRef
    {
        Id effect{};
        float cx = 0.0f, cy = 0.0f;
        float radius = 0.0f;
    };

    struct Open
    {
        bool used = false;
        bool over = false; // the run's end counted this standing
        bool toldToStay = false;
        Id effect{};
        Id lastEffect{}; // the cloud whose aura he had last: its end or his way out ends the stay
        bool clockSet = false; // the order set the cloud the clock is about
        Id clockEffect{};
        std::vector<CloudRef> orderClouds; // same-spell clouds he stood in at the order or came into on the way out
        std::uint32_t tickSpellId = 0;
        std::uint32_t cameMs = 0;
        float cx = 0.0f, cy = 0.0f;
        float radius = 0.0f;
        float nearestYd = 0.0f; // the closest he has been to the centre in this stay
        std::uint32_t exitStartMs = 0;
        bool exitOpen = false;
        bool exitDone = false;
        HazardStay stay;
    };

    static bool InsideCloud(float effectRadius, float combatReach, float x, float y, float cx, float cy)
    {
        return effectRadius > 0.0f &&
            Distance(x, y, cx, cy) <= AoeCircleRadius(effectRadius, combatReach, true);
    }

    void CheckExit(Open& open, bool alive, float x, float y, std::uint32_t nowMs,
        std::vector<HazardAura<Id>> const& auras, float combatReach)
    {
        if (!open.exitOpen)
            return;
        if (!alive)
        {
            exits_.push_back(HazardExitEvent{ 0, HazardExitEnd::Dead });
            open.exitOpen = false;
            open.exitDone = true;
            return;
        }
        bool inside = false;
        for (HazardAura<Id> const& a : auras)
            if (a.spellId == open.stay.spellId && InsideCloud(a.radius, combatReach, x, y, a.cx, a.cy))
            {
                inside = true;
                break;
            }
        if (!inside)
            for (CloudRef const& c : open.orderClouds)
                if (InsideCloud(c.radius, combatReach, x, y, c.cx, c.cy))
                {
                    inside = true;
                    break;
                }
        if (!inside && InsideCloud(open.radius, combatReach, x, y, open.cx, open.cy))
            inside = true;
        if (!inside)
        {
            exits_.push_back(HazardExitEvent{ nowMs - open.exitStartMs, HazardExitEnd::Landed });
            open.exitOpen = false;
            open.exitDone = true;
        }
    }

    static float Distance(float ax, float ay, float bx, float by)
    {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    static bool StayedByOrder(Open const& open)
    {
        return open.toldToStay && !open.stay.ordered && open.stay.reactionMs == kHazardNoTime;
    }

    static void AddOrderCloud(Open& open, Id effect, float cx, float cy, float radius)
    {
        for (CloudRef const& cloud : open.orderClouds)
            if (cloud.effect == effect)
                return;
        open.orderClouds.push_back(CloudRef{ effect, cx, cy, radius });
    }

    // Gives the waiting order to `open` at a look: a named cloud by its centre, an unnamed order to the nearest cloud
    // that hits him. The order's cloud sets the clock; every cloud of the spell he stood in at the order holds the exit.
    void ClaimAtLook(Open& open, float x, float y, std::vector<HazardAura<Id>> const& auras, float combatReach)
    {
        if (!hasOrder_)
            return;
        std::int32_t const after = static_cast<std::int32_t>(orderMs_ - open.cameMs);
        HazardAura<Id> const* clock = nullptr;
        bool own = false;
        if (orderNamesCloud_)
        {
            if (after < -static_cast<std::int32_t>(kHazardEarlyOrderMs))
                return;
            for (HazardAura<Id> const& a : auras)
                if (a.spellId == open.stay.spellId &&
                    Distance(a.cx, a.cy, orderX_, orderY_) <= kHazardOrderCentreYd)
                {
                    clock = &a;
                    own = true;
                    break;
                }
            if (!own && Distance(open.cx, open.cy, orderX_, orderY_) <= kHazardOrderCentreYd)
                own = true;
        }
        else
        {
            if (after < 0)
                return;
            own = true;
            float best = 0.0f;
            bool found = false;
            for (HazardAura<Id> const& a : auras)
                if (a.spellId == open.stay.spellId && InsideCloud(a.radius, combatReach, x, y, a.cx, a.cy))
                {
                    float const d = Distance(x, y, a.cx, a.cy);
                    if (!found || d < best)
                    {
                        best = d;
                        clock = &a;
                        found = true;
                    }
                }
            if (!found)
            {
                float nearest = 0.0f;
                for (HazardAura<Id> const& a : auras)
                    if (a.spellId == open.stay.spellId)
                    {
                        float const d = Distance(x, y, a.cx, a.cy);
                        if (!found || d < nearest)
                        {
                            nearest = d;
                            clock = &a;
                            found = true;
                        }
                    }
            }
        }
        if (!own)
            return;
        hasOrder_ = false;
        open.stay.ordered = true;
        std::uint32_t const reaction = after > 0 ? std::uint32_t(after) : 0u;
        if (open.stay.reactionMs == kHazardNoTime || reaction < open.stay.reactionMs)
            open.stay.reactionMs = reaction;
        if (clock)
        {
            open.clockSet = true;
            open.clockEffect = clock->effect;
            open.effect = clock->effect;
            open.cx = clock->cx;
            open.cy = clock->cy;
            open.radius = clock->radius;
        }
        else if (!open.clockSet)
        {
            open.clockSet = true;
            open.clockEffect = open.effect;
        }
        open.orderClouds.clear();
        for (HazardAura<Id> const& a : auras)
            if (a.spellId == open.stay.spellId && InsideCloud(a.radius, combatReach, x, y, a.cx, a.cy))
                AddOrderCloud(open, a.effect, a.cx, a.cy, a.radius);
        AddOrderCloud(open, open.clockEffect, open.cx, open.cy, open.radius);
        if (!open.exitOpen && !open.exitDone)
        {
            open.exitOpen = true;
            open.exitStartMs = orderMs_;
        }
    }

    // Gives the waiting order to `open` outside a look (a run's end or a teleport), judged by its cloud's centre.
    void Claim(Open& open, float cx, float cy)
    {
        if (!hasOrder_)
            return;
        std::int32_t const after = static_cast<std::int32_t>(orderMs_ - open.cameMs);
        bool const own = orderNamesCloud_
            ? Distance(cx, cy, orderX_, orderY_) <= kHazardOrderCentreYd && after >= -static_cast<std::int32_t>(kHazardEarlyOrderMs)
            : after >= 0;
        if (!own)
            return;
        hasOrder_ = false;
        open.stay.ordered = true;
        std::uint32_t const reaction = after > 0 ? std::uint32_t(after) : 0u;
        if (open.stay.reactionMs == kHazardNoTime || reaction < open.stay.reactionMs)
            open.stay.reactionMs = reaction;
        if (!open.exitOpen && !open.exitDone)
        {
            open.exitOpen = true;
            open.exitStartMs = orderMs_;
        }
    }

    static void Watch(Open& open, float x, float y, std::uint32_t nowMs)
    {
        float const dist = Distance(x, y, open.cx, open.cy);
        if (dist > open.nearestYd + kHazardAwayYd && open.stay.reactionMs == kHazardNoTime)
            open.stay.reactionMs = nowMs - open.cameMs;
        open.nearestYd = std::min(open.nearestYd, dist);
    }

    void Begin(HazardAura<Id> const& aura, std::uint32_t nowMs, bool toldToStay, float x, float y,
        std::vector<HazardAura<Id>> const& auras, float combatReach)
    {
        Open* free = nullptr;
        for (Open& open : open_)
        {
            if (open.used && open.stay.spellId == aura.spellId)
                return;
            if (!open.used && !free)
                free = &open;
        }
        if (!free)
            return;
        *free = Open{};
        free->used = true;
        free->toldToStay = toldToStay;
        free->effect = aura.effect;
        free->lastEffect = aura.effect;
        free->tickSpellId = aura.tickSpellId;
        free->cameMs = nowMs;
        free->cx = aura.cx;
        free->cy = aura.cy;
        free->radius = aura.radius;
        free->nearestYd = Distance(x, y, aura.cx, aura.cy);
        free->stay.spellId = aura.spellId;
        free->stay.soughtUnknown = aura.soughtUnknown;
        ClaimAtLook(*free, x, y, auras, combatReach);
        CheckExit(*free, true, x, y, nowMs, auras, combatReach);
    }

    std::array<Open, kMaxOpen> open_{};
    std::vector<HazardExitEvent> exits_;
    std::uint32_t lastLookMs_ = 0;
    std::uint32_t orderMs_ = 0;
    float orderX_ = 0.0f, orderY_ = 0.0f;
    bool orderNamesCloud_ = false;
    float lastX_ = 0.0f, lastY_ = 0.0f;
    bool looked_ = false;
    bool hasOrder_ = false;
};

class ReactionAggregator
{
public:
    void RecordSample(Role role, std::uint32_t gapMs)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        roles_[Index(role)].AddSample(gapMs);
    }

    void RecordExcludedNoCast(Role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++roles_[Index(role)].excludedNoCast;
    }

    void RecordExcludedOoc(Role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++roles_[Index(role)].excludedOoc;
    }

    void RecordExcludedLong(Role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++roles_[Index(role)].excludedLong;
    }

    void RecordKickSample(Role role, std::uint32_t latencyMs)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        kicks_[Index(role)].landed.AddSample(latencyMs);
    }

    void RecordKickMissed(Role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++kicks_[Index(role)].missed;
    }

    void RecordKickSeen(Role role, std::uint32_t sinceStartMs)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++kicks_[Index(role)].seenN;
        kicks_[Index(role)].seenSumMs += sinceStartMs;
    }

    void RecordHazardExit(Role role, HazardExitEvent const& exit)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        HazardExitCounts& c = hazardExits_[Index(role)];
        switch (exit.end)
        {
            case HazardExitEnd::Landed:      c.landed.AddSample(exit.ms); break;
            case HazardExitEnd::Dead:        ++c.dead; break;
            case HazardExitEnd::EffectEnded: ++c.ended; break;
            case HazardExitEnd::Teleport:    ++c.teleport; break;
            case HazardExitEnd::RunOver:     ++c.runOver; break;
        }
    }

    std::array<KickCounts, 3> TakeKickSnapshot()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::array<KickCounts, 3> copy = kicks_;
        kicks_ = {};
        return copy;
    }

    void RecordHazardStay(std::uint64_t botKey, std::string const& bot, Role role, HazardStay const& stay)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        hazards_[Index(role)].Add(stay);
        QueueLocked(FormatHazardStayLine(bot, role, stay));
        if (stay.tankStayed)
            return;
        HazardLongest& longest = longest_[botKey];
        if (stay.insideMs > longest.insideMs)
            longest = HazardLongest{ role, stay.insideMs };
    }

    void QueueHazardLine(std::string line)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        QueueLocked(std::move(line));
    }

    std::vector<std::string> TakeHazardLines()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> out;
        out.swap(lines_);
        return out;
    }

    std::array<HazardCounts, 3> TakeHazardSnapshot()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::array<HazardCounts, 3> copy = hazards_;
        hazards_ = {};
        return copy;
    }

    std::array<HazardExitCounts, 3> TakeHazardExitSnapshot()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::array<HazardExitCounts, 3> copy = hazardExits_;
        hazardExits_ = {};
        return copy;
    }

    // The longest stay of any of these bots since each was last asked (a run asks at its start and at its end).
    HazardLongest TakeHazardLongest(std::vector<std::uint64_t> const& botKeys)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        HazardLongest worst;
        for (std::uint64_t key : botKeys)
        {
            auto const found = longest_.find(key);
            if (found == longest_.end())
                continue;
            if (found->second.insideMs > worst.insideMs)
                worst = found->second;
            longest_.erase(found);
        }
        return worst;
    }

    std::array<BucketCounts, 3> TakeSnapshot()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::array<BucketCounts, 3> copy = roles_;
        roles_ = {};
        return copy;
    }

    void Clear()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        roles_ = {};
        kicks_ = {};
        hazards_ = {};
        hazardExits_ = {};
        lines_.clear();
        longest_.clear();
    }

private:
    void QueueLocked(std::string line)
    {
        if (lines_.size() < kHazardMaxLines)
            lines_.push_back(std::move(line));
    }

    static std::size_t Index(Role role)
    {
        std::size_t const idx = std::size_t(role);
        return idx < 3 ? idx : 0u;
    }

    std::mutex mutex_;
    std::array<BucketCounts, 3> roles_{};
    std::array<KickCounts, 3> kicks_{};
    std::array<HazardCounts, 3> hazards_{};
    std::array<HazardExitCounts, 3> hazardExits_{};
    std::vector<std::string> lines_;
    std::map<std::uint64_t, HazardLongest> longest_;
};

// Stays that ended, into the window and the bot's fight.
inline void RecordHazardStays(std::vector<HazardStay> const& ended, std::uint64_t botKey, std::string const& bot, Role role,
    HazardCounts& fight, ReactionAggregator& agg)
{
    for (HazardStay const& stay : ended)
    {
        agg.RecordHazardStay(botKey, bot, role, stay);
        fight.Add(stay);
    }
}

inline void RecordHazardExits(std::vector<HazardExitEvent> const& exits, Role role, ReactionAggregator& agg)
{
    for (HazardExitEvent const& exit : exits)
        agg.RecordHazardExit(role, exit);
}

// What one look reads of the bot.
struct HazardBotLook
{
    std::uint32_t nowMs = 0;
    bool alive = false;
    bool inCombat = false;
    bool toldToStay = false; // a tank with a stay order
    float x = 0.0f, y = 0.0f;
    std::uint64_t key = 0;
    std::string name;
    float combatReach = kHazardDefaultCombatReach;
};

// One look of one bot (PlayerbotAI::TickReactionHazard): the stays that ended are written, and a fight that is over (out of combat,
// nothing under way) gets its line. `roleOf` is asked only when there is something to write.
template <class Id, class EffectAlive, class RoleOf>
void HazardLook(BotHazardState<Id>& state, HazardCounts& fight, ReactionAggregator& agg, HazardBotLook const& bot,
    std::vector<HazardAura<Id>> const& auras, EffectAlive effectAlive, RoleOf roleOf)
{
    std::vector<HazardStay> const ended =
        state.OnLook(bot.nowMs, bot.alive, bot.toldToStay, bot.x, bot.y, auras, effectAlive, bot.combatReach);
    std::vector<HazardExitEvent> const exits = state.TakeExitEvents();
    bool const over = !bot.inCombat && !state.AnyOpen();
    if (ended.empty() && exits.empty() && (!over || fight.Empty()))
        return;
    Role const role = roleOf();
    RecordHazardStays(ended, bot.key, bot.name, role, fight, agg);
    RecordHazardExits(exits, role, agg);
    if (over && !fight.Empty())
    {
        agg.QueueHazardLine(FormatHazardFightLine(bot.name, role, fight));
        fight = {};
    }
}

inline ReactionAggregator& GlobalReactionAggregator()
{
    static ReactionAggregator agg;
    return agg;
}

// Per-bot state tracking when the bot's GCD (or cast bar) finishes and excluding turns with no castable spell
// or out-of-combat transitions.
class BotGcdState
{
public:
    void OnCastAccepted(std::uint32_t nowMs, bool inCombat, std::uint32_t busyMs, Role role, ReactionAggregator& agg,
        std::uint32_t maxTrackedGapMs = kDefaultMaxGcdGapMs)
    {
        if (busyMs == 0)
            return;
        castAcceptedThisTurn_ = true;
        if (armed_)
        {
            if (!inCombat)
            {
                agg.RecordExcludedOoc(role);
            }
            else
            {
                std::int32_t const diff = static_cast<std::int32_t>(nowMs - readyAtMs_);
                std::uint32_t const gapMs = diff > 0 ? std::uint32_t(diff) : 0u;
                if (gapMs > maxTrackedGapMs)
                    agg.RecordExcludedLong(role);
                else
                    agg.RecordSample(role, gapMs);
            }
        }
        if (inCombat)
        {
            armed_ = true;
            readyAtMs_ = nowMs + busyMs;
        }
        else
        {
            armed_ = false;
            readyAtMs_ = 0;
        }
    }

    void OnTurnEnd(std::uint32_t nowMs, bool inCombat, bool alive, bool isCasting, Role role, ReactionAggregator& agg)
    {
        bool const castThisTurn = castAcceptedThisTurn_;
        castAcceptedThisTurn_ = false;
        if (!armed_ || castThisTurn)
            return;
        if (!inCombat || !alive)
        {
            agg.RecordExcludedOoc(role);
            armed_ = false;
            readyAtMs_ = 0;
            return;
        }
        if (!isCasting)
        {
            std::int32_t const diff = static_cast<std::int32_t>(nowMs - readyAtMs_);
            if (diff >= 0)
            {
                agg.RecordExcludedNoCast(role);
                armed_ = false;
                readyAtMs_ = 0;
            }
        }
    }

    void OnCastDelayed(std::uint32_t delayMs)
    {
        if (armed_ && delayMs > 0)
            readyAtMs_ += delayMs;
    }

    void Reset()
    {
        armed_ = false;
        readyAtMs_ = 0;
        castAcceptedThisTurn_ = false;
    }

    bool Armed() const { return armed_; }
    std::uint32_t ReadyAtMs() const { return readyAtMs_; }

private:
    bool armed_ = false;
    std::uint32_t readyAtMs_ = 0;
    bool castAcceptedThisTurn_ = false;
};

// The casts one bot has picked to interrupt and not yet seen end. A cast is its target and the core's cast id: the start
// worked out from the countdown is no identity, since damage pushback moves it (500 ms a hit, no cap).
template <class Id>
class BotKickState
{
public:
    static constexpr std::size_t kMaxPending = 4;

    // The interrupt pick returned this cast. The same cast keeps its first time; `startMs` only feeds `seen=`.
    void OnPick(std::uint32_t nowMs, Id const& target, Id const& cast, std::uint32_t startMs, Role role,
        ReactionAggregator& agg)
    {
        if (Find(target, cast))
            return;
        Free() = Entry{ true, false, target, cast, nowMs };
        std::int32_t const since = static_cast<std::int32_t>(nowMs - startMs);
        if (startMs != kNoCastStart && since >= 0)
            agg.RecordKickSeen(role, std::uint32_t(since));
    }

    // The core accepted the bot's interrupt of `cast`. `landed`: the cast bar is gone or changed. A kick that cannot be
    // confirmed there is neither a sample nor a miss.
    void OnKick(std::uint32_t nowMs, Id const& target, Id const& cast, bool landed, Role role, ReactionAggregator& agg)
    {
        Entry* entry = Find(target, cast);
        if (!entry)
            return;
        if (!landed)
        {
            entry->kicked = true;
            return;
        }
        std::int32_t const diff = static_cast<std::int32_t>(nowMs - entry->firstPickMs);
        agg.RecordKickSample(role, diff > 0 ? std::uint32_t(diff) : 0u);
        entry->used = false;
    }

    // `live(target, cast)` reads the id of the cast on the target's bar and returns false when there is none. Death or
    // leaving combat drops what is pending without counting it.
    template <class LiveCast>
    void OnTurnEnd(bool inCombat, bool alive, Role role, ReactionAggregator& agg, LiveCast live)
    {
        if (!inCombat || !alive)
        {
            Reset();
            return;
        }
        for (Entry& entry : entries_)
        {
            if (!entry.used)
                continue;
            Id cast{};
            if (live(entry.target, cast) && cast == entry.cast)
                continue;
            if (!entry.kicked)
                agg.RecordKickMissed(role);
            entry.used = false;
        }
    }

    void Reset() { entries_ = {}; }

    std::size_t Pending() const
    {
        std::size_t n = 0;
        for (Entry const& entry : entries_)
            n += entry.used ? 1 : 0;
        return n;
    }

private:
    struct Entry
    {
        bool used = false;
        bool kicked = false;
        Id target{};
        Id cast{};
        std::uint32_t firstPickMs = 0;
    };

    Entry* Find(Id const& target, Id const& cast)
    {
        for (Entry& entry : entries_)
            if (entry.used && entry.target == target && entry.cast == cast)
                return &entry;
        return nullptr;
    }

    // A free slot, else the one picked longest ago (dropped uncounted: whether it ended is not known).
    Entry& Free()
    {
        Entry* oldest = &entries_[0];
        for (Entry& entry : entries_)
        {
            if (!entry.used)
                return entry;
            if (static_cast<std::int32_t>(entry.firstPickMs - oldest->firstPickMs) < 0)
                oldest = &entry;
        }
        return *oldest;
    }

    std::array<Entry, kMaxPending> entries_{};
};

inline std::string FormatKickLine(Role role, KickCounts const& c)
{
    char meanBuf[32];
    char seenBuf[32];
    std::snprintf(meanBuf, sizeof(meanBuf), "%.1f", c.landed.MeanMs());
    std::snprintf(seenBuf, sizeof(seenBuf), "%.1f", c.SeenMeanMs());
    return std::string("[REACTION] interrupt") +
        " role=" + RoleName(role) +
        " n=" + std::to_string(c.landed.n) +
        " mean=" + meanBuf +
        " max=" + std::to_string(c.landed.maxMs) +
        " b50=" + std::to_string(c.landed.b50) +
        " b100=" + std::to_string(c.landed.b100) +
        " b150=" + std::to_string(c.landed.b150) +
        " b250=" + std::to_string(c.landed.b250) +
        " b500=" + std::to_string(c.landed.b500) +
        " gt500=" + std::to_string(c.landed.gt500) +
        " missed=" + std::to_string(c.missed) +
        " seen=" + seenBuf;
}

inline std::vector<std::string> FormatKickWindowLines(std::array<KickCounts, 3> const& snap)
{
    std::vector<std::string> out;
    for (Role role : { Role::Tank, Role::Healer, Role::Dps })
    {
        KickCounts const& c = snap[std::size_t(role)];
        if (c.landed.n > 0 || c.missed > 0 || c.seenN > 0)
            out.push_back(FormatKickLine(role, c));
    }
    return out;
}

inline std::string FormatRoleLine(Role role, BucketCounts const& c)
{
    char meanBuf[32];
    std::snprintf(meanBuf, sizeof(meanBuf), "%.1f", c.MeanMs());
    return std::string("[REACTION] gcd") +
        " role=" + RoleName(role) +
        " n=" + std::to_string(c.n) +
        " mean=" + meanBuf +
        " max=" + std::to_string(c.maxMs) +
        " b50=" + std::to_string(c.b50) +
        " b100=" + std::to_string(c.b100) +
        " b150=" + std::to_string(c.b150) +
        " b250=" + std::to_string(c.b250) +
        " b500=" + std::to_string(c.b500) +
        " gt500=" + std::to_string(c.gt500) +
        " nocast=" + std::to_string(c.excludedNoCast) +
        " ooc=" + std::to_string(c.excludedOoc) +
        " long=" + std::to_string(c.excludedLong);
}

inline std::vector<std::string> FormatWindowLines(std::array<BucketCounts, 3> const& snap)
{
    std::vector<std::string> out;
    for (Role role : { Role::Tank, Role::Healer, Role::Dps })
    {
        BucketCounts const& c = snap[std::size_t(role)];
        if (c.n > 0)
            out.push_back(FormatRoleLine(role, c));
    }
    return out;
}

}} // namespace ai::reaction
