#pragma once

// The "Cast" row of bot_events.csv (AiPlayerbot.CastEvents): one row per bot, spell, rank, target kind and combat state
// for each window of AiPlayerbot.CastEventWindowSeconds, carrying the number of casts the core accepted in that window.
// A cast is counted when the core accepts it (Spell::prepare returned SPELL_CAST_OK); a cast that is interrupted later
// still counts, so the number reads "what the bot tried and the core allowed".
//
// Pure counting, no server types, so tools/test_cast_event_policy.cpp builds it on its own. One CastTally lives in each
// PlayerbotAI and is only touched from the world thread, so it holds no lock.

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace ai { namespace castevent {

enum class TargetKind : uint8_t
{
    Self,    // the bot itself
    Ally,    // a friendly unit other than the bot (party member, pet, friendly NPC)
    Enemy,   // a unit that is not friendly
    Ground,  // a destination point (Blizzard, Flamestrike, totems placed at a spot)
};

inline char const* TargetKindName(TargetKind kind)
{
    switch (kind)
    {
        case TargetKind::Self: return "self";
        case TargetKind::Ally: return "ally";
        case TargetKind::Enemy: return "enemy";
        case TargetKind::Ground: return "ground";
    }
    return "enemy";
}

// Where a cast went. A spell that carries a destination is Ground whatever unit the caller held; one that carries a
// source point (a burst around the caster) is Self; without either, the unit decides.
inline TargetKind ClassifyTarget(bool hasDestination, bool hasSource, bool hasUnit, bool unitIsSelf, bool unitIsFriendly)
{
    if (hasDestination)
        return TargetKind::Ground;
    if (hasSource)
        return TargetKind::Self;
    if (!hasUnit)
        return TargetKind::Ground;
    if (unitIsSelf)
        return TargetKind::Self;
    return unitIsFriendly ? TargetKind::Ally : TargetKind::Enemy;
}

struct CastKey
{
    uint32_t spellId = 0;
    uint8_t rank = 0;  // 0: the spell is in no rank chain
    TargetKind target = TargetKind::Enemy;
    bool inCombat = false;

    bool operator<(CastKey const& other) const
    {
        if (spellId != other.spellId)
            return spellId < other.spellId;
        if (rank != other.rank)
            return rank < other.rank;
        if (target != other.target)
            return target < other.target;
        return inCombat < other.inCombat;
    }
};

// The cheap per-cast read that closes an open window when it changes: the forced role (the dungeon finder's role bits).
struct CastWho
{
    uint8_t forcedRole = 0;

    bool operator==(CastWho const& other) const { return forcedRole == other.forcedRole; }
    bool operator!=(CastWho const& other) const { return !(*this == other); }
};

enum class Role : uint8_t { Dps, Tank, Healer };

inline char const* RoleName(Role role)
{
    switch (role)
    {
        case Role::Tank: return "tank";
        case Role::Healer: return "healer";
        case Role::Dps: return "dps";
    }
    return "dps";
}

// What the rows of a window say the bot was. Read once when the window opens (the spec is a talent scan, so never per
// cast), so a respec shows from the next window on.
struct CastLabels
{
    Role role = Role::Dps;
    int32_t tree = -1;  // talent tree 0-2, -1 = unknown
};

struct CastRow
{
    CastKey key;
    uint32_t count = 0;
    CastLabels labels;
};

// Distinct (spell, rank, target kind, combat) keys one bot may hold in one window. A real bot casts a few dozen
// spells; the cap only bounds memory against a runaway caller. Casts past it are counted in Dropped().
constexpr size_t kMaxKeysPerWindow = 256;

// The talent tree word for a class id (1 warrior ... 11 druid) and tree index 0-2, "?" for anything else.
inline char const* SpecWord(uint32_t classId, int32_t tree)
{
    static char const* const kWords[][3] = {
        {"arms", "fury", "protection"},                   // 1 warrior
        {"holy", "protection", "retribution"},            // 2 paladin
        {"beast_mastery", "marksmanship", "survival"},    // 3 hunter
        {"assassination", "combat", "subtlety"},          // 4 rogue
        {"discipline", "holy", "shadow"},                 // 5 priest
        {nullptr, nullptr, nullptr},                      // 6
        {"elemental", "enhancement", "restoration"},      // 7 shaman
        {"arcane", "fire", "frost"},                      // 8 mage
        {"affliction", "demonology", "destruction"},      // 9 warlock
        {nullptr, nullptr, nullptr},                      // 10
        {"balance", "feral", "restoration"},              // 11 druid
    };
    if (classId < 1 || classId > 11 || tree < 0 || tree > 2)
        return "?";
    char const* word = kWords[classId - 1][tree];
    return word ? word : "?";
}

// Window length as the config states it: 60 seconds when unset or zero, never below 10 (a row per few seconds would
// give back the flood the window exists to prevent) and never above one hour.
inline uint32_t ClampWindowSeconds(int64_t configured)
{
    if (configured <= 0)
        return 60;
    if (configured < 10)
        return 10;
    if (configured > 3600)
        return 3600;
    return uint32_t(configured);
}

class CastTally
{
public:
    // Counts one accepted cast at `nowSec`. The open window closes first (its rows go to `closed`) when it has run for
    // `windowSec` or when `who` differs from the one it opened with; the cast then opens the next window and
    // `readLabels` (returning CastLabels) is called once, for that window.
    template <class ReadLabels>
    void Note(CastKey const& key, CastWho who, uint64_t nowSec, uint32_t windowSec, std::vector<CastRow>& closed,
        ReadLabels&& readLabels)
    {
        CloseIfDue(nowSec, windowSec, closed, &who);
        if (counts_.empty())
        {
            windowStart_ = nowSec;
            who_ = who;
            labels_ = readLabels();
        }
        auto it = counts_.find(key);
        if (it != counts_.end())
            ++it->second;
        else if (counts_.size() < kMaxKeysPerWindow)
            counts_.emplace(key, 1u);
        else
            ++dropped_;
    }

    // Closes the open window when it is due, with no new cast: a bot that stopped casting still reports its last
    // window. One empty check per call when nothing is open.
    void Tick(uint64_t nowSec, uint32_t windowSec, std::vector<CastRow>& closed)
    {
        if (!counts_.empty())
            CloseIfDue(nowSec, windowSec, closed, nullptr);
    }

    // Closes the open window now, whatever its age (the bot's kit was rebuilt: later casts are a different kit's).
    void Drain(std::vector<CastRow>& closed)
    {
        CloseIfDue(0, 0, closed, nullptr);
    }

    bool Empty() const { return counts_.empty(); }
    size_t Keys() const { return counts_.size(); }
    uint64_t Dropped() const { return dropped_; }

    // Forgets the open window without reporting it (the switch went off, or the bot left).
    void Clear() { counts_.clear(); }

private:
    void CloseIfDue(uint64_t nowSec, uint32_t windowSec, std::vector<CastRow>& closed, CastWho const* who)
    {
        if (counts_.empty())
            return;
        // A clock that stepped back closes the window as well: a stale start must not hold it open for hours.
        bool const running = nowSec >= windowStart_ && nowSec - windowStart_ < windowSec;
        if (running && (!who || *who == who_))
            return;
        closed.reserve(closed.size() + counts_.size());
        for (auto const& entry : counts_)
            closed.push_back(CastRow{entry.first, entry.second, labels_});
        counts_.clear();
    }

    std::map<CastKey, uint32_t> counts_;
    uint64_t windowStart_ = 0;
    CastWho who_;
    CastLabels labels_;
    uint64_t dropped_ = 0;
};

// Each bot's window is a little longer than the setting, by an amount fixed per bot (up to a quarter), so bots that
// began casting in the same second (a pull) do not all write their rows in the same world tick.
inline uint32_t WindowForBot(uint32_t windowSec, uint64_t botKey)
{
    return windowSec + uint32_t(botKey % (windowSec / 4 + 1));
}

}}  // namespace ai::castevent
