// Boss plans without the core: what a player may change about a boss, how a plan is stored, which order wins, which target a
// damage dealer takes, and when the tank walks the boss to the player's spot. No core header; tested standalone by
// forever/tools/test_boss_plan.cpp. The live halves are TbBossPlanStore.cpp (the table), TbHostBossPlanFight.cpp (the fight),
// TbHostBossPlanCatalog.cpp (instances, bosses, adds) and TbHostBossPlanCmd.cpp (`.bot tactics`, the addon verb).
//
// A plan is a layer on top of the default rows (ai_boss_tactic, ai_boss_stand). An empty plan changes nothing.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "ai/playerbot/policy/combat/CcPermissionPolicy.h"

namespace TortoiseBots
{
namespace bossplan
{
enum class KillOrder : std::uint8_t { Default, AddsFirst, BossFirst, Custom };

inline char const* KillOrderWord(KillOrder order)
{
    switch (order)
    {
        case KillOrder::AddsFirst: return "adds";
        case KillOrder::BossFirst: return "boss";
        case KillOrder::Custom: return "custom";
        default: return "default";
    }
}

inline bool KillOrderFromWord(std::string_view word, KillOrder& out)
{
    for (KillOrder order : { KillOrder::Default, KillOrder::AddsFirst, KillOrder::BossFirst, KillOrder::Custom })
        if (word == KillOrderWord(order))
        {
            out = order;
            return true;
        }
    return false;
}

struct Spot
{
    bool set = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

constexpr std::size_t kMaxOrderEntries = 12;   // a custom order's length, the boss included

struct Plan
{
    KillOrder kill = KillOrder::Default;
    std::vector<std::uint32_t> order;   // Custom only: creature entries, first killed first; the boss's own entry has a place too
    bool noAoe = false;
    bool noFear = false;
    bool noCc = false;                  // every crowd-control kind but fear
    Spot spot;                          // on the plan's own map

    bool Empty() const { return kill == KillOrder::Default && !noAoe && !noFear && !noCc && !spot.set; }
};

// ---- the stored text ----
// `kill=adds;aoe=none;fear=never;cc=never;spot=1.00,2.00,3.00` and `kill=custom;order=636,639`. Only what differs from the default
// is written. A key or a word this build does not know is skipped, so an older build reads a newer plan and the other way round.

inline std::vector<std::string_view> SplitText(std::string_view text, char separator)
{
    std::vector<std::string_view> parts;
    while (!text.empty())
    {
        std::size_t const at = text.find(separator);
        parts.push_back(text.substr(0, at));
        if (at == std::string_view::npos)
            break;
        text.remove_prefix(at + 1);
    }
    return parts;
}

inline bool ParseEntry(std::string_view text, std::uint32_t& out)
{
    if (text.empty() || text.size() > 9)
        return false;
    std::uint32_t value = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + std::uint32_t(c - '0');
    }
    out = value;
    return value != 0;
}

// The entries of a comma list: unreadable and repeated ones are dropped, the rest keeps its order.
inline std::vector<std::uint32_t> ParseOrder(std::string_view text)
{
    std::vector<std::uint32_t> order;
    for (std::string_view part : SplitText(text, ','))
    {
        std::uint32_t entry = 0;
        if (order.size() < kMaxOrderEntries && ParseEntry(part, entry) &&
            std::find(order.begin(), order.end(), entry) == order.end())
            order.push_back(entry);
    }
    return order;
}

inline std::string OrderText(std::vector<std::uint32_t> const& order)
{
    std::string text;
    for (std::uint32_t entry : order)
        text += (text.empty() ? "" : ",") + std::to_string(entry);
    return text;
}

inline bool ParseSpot(std::string_view text, Spot& out)
{
    std::vector<std::string_view> const parts = SplitText(text, ',');
    if (parts.size() != 3)
        return false;
    float values[3] = {};
    for (std::size_t i = 0; i < 3; ++i)
    {
        std::string const part(parts[i]);
        char* end = nullptr;
        values[i] = std::strtof(part.c_str(), &end);
        if (part.empty() || !end || *end || !std::isfinite(values[i]) || std::fabs(values[i]) > 20000.0f)
            return false;
    }
    out = { true, values[0], values[1], values[2] };
    return true;
}

inline std::string PlanText(Plan const& plan)
{
    std::string text;
    auto const add = [&text](std::string const& part) { text += (text.empty() ? "" : ";") + part; };
    if (plan.kill != KillOrder::Default)
        add(std::string("kill=") + KillOrderWord(plan.kill));
    if (plan.kill == KillOrder::Custom)
        add("order=" + OrderText(plan.order));
    if (plan.noAoe)
        add("aoe=none");
    if (plan.noFear)
        add("fear=never");
    if (plan.noCc)
        add("cc=never");
    if (plan.spot.set)
    {
        char spot[64];
        std::snprintf(spot, sizeof(spot), "spot=%.2f,%.2f,%.2f", plan.spot.x, plan.spot.y, plan.spot.z);
        add(spot);
    }
    return text;
}

inline Plan ParsePlan(std::string_view text)
{
    Plan plan;
    for (std::string_view part : SplitText(text, ';'))
    {
        std::size_t const at = part.find('=');
        if (at == std::string_view::npos)
            continue;
        std::string_view const key = part.substr(0, at);
        std::string_view const value = part.substr(at + 1);
        if (key == "kill")
            KillOrderFromWord(value, plan.kill);
        else if (key == "order")
            plan.order = ParseOrder(value);
        else if (key == "aoe")
            plan.noAoe = value == "none";
        else if (key == "fear")
            plan.noFear = value == "never";
        else if (key == "cc")
            plan.noCc = value == "never";
        else if (key == "spot")
            ParseSpot(value, plan.spot);
    }
    if (plan.kill != KillOrder::Custom)
        plan.order.clear();
    else if (plan.order.empty())
        plan.kill = KillOrder::Default;   // an order with nothing left to order
    return plan;
}

// ---- fights with several bosses ----
// One plan for the fight, stored under the first entry. Kill order is off there: the encounter decides who dies when.

struct MultiFight
{
    std::uint32_t map;
    char const* name;
    std::uint32_t entries[8];
};

inline constexpr MultiFight kMultiFights[] =
{
    { 70,  "The Lost Dwarves",        { 6906, 6907, 6908 } },
    { 109, "Morphaz and Hazzas",      { 5719, 5722 } },
    { 189, "Mograine and Whitemane",  { 3976, 3977 } },
    { 230, "The Seven",               { 9039, 9034, 9035, 9036, 9037, 9038, 9040 } },
    { 309, "High Priest Thekal",      { 14509, 11347, 11348 } },
    { 329, "Jarien and Sothos",       { 16101, 16102 } },
    { 531, "The Bug Trio",            { 15544, 15511, 15543 } },
    { 531, "The Twin Emperors",       { 15276, 15275 } },
    { 533, "The Four Horsemen",       { 16064, 16065, 16062, 16063 } },
    { 3052, "Khalith and Arrax",      { 259902, 271308 } },
    // Raid stand-ins got their live ids (ForeverCore 0.1.44): the old ids stay first, so a saved plan keeps its key and an
    // older core is still matched.
    { 3052, "Ravus and Darlissa",     { 8387023, 8387024, 259905, 259906 } },
    { 2981, "Council of Thorns",      { 8387011, 8387012, 8387013, 250082, 250083, 250084, 250085 } },
    { 2981, "Time-Lost Battalion",    { 263564, 250081, 250080, 261790 } },
    { 2981, "Sylvestris and Stormwraith", { 257638, 8387004, 250071 } },
};

inline MultiFight const* MultiFightOf(std::uint32_t map, std::uint32_t entry)
{
    for (MultiFight const& fight : kMultiFights)
        if (fight.map == map && entry != 0)
            for (std::uint32_t member : fight.entries)
                if (member == entry)
                    return &fight;
    return nullptr;
}

// ---- bosses no data table names ----
// `ai_dungeon_boss`, the dungeon plans, the core's dungeon-boss flag and the boss rank of the spawns name most bosses. These are the rest
// of the core's own encounter lists (scripts/Custom/Classic/instances): a script or an event brings them, or their template carries no
// mark.

struct MapBoss
{
    std::uint32_t map;
    std::uint32_t entry;
};

inline constexpr MapBoss kMoreBosses[] =
{
    { 43, 3654 },                                                       // Mutanus the Devourer
    { 90, 7361 },                                                       // Grubbis
    { 109, 8443 },                                                      // Avatar of Hakkar
    { 129, 7354 }, { 129, 7355 }, { 129, 7356 },                        // Ragglesnout, Tuten'kash, Plaguemaw the Rotting
    { 189, 3976 },                                                      // Scarlet Commander Mograine
    { 209, 7273 }, { 209, 7796 }, { 209, 7797 },                        // Gahz'rilla, Nekrum Gutchewer, Ruuzlu
    { 229, 10264 }, { 229, 10268 }, { 229, 10339 }, { 229, 10584 },     // Solakar Flamewreath, Gizrul, Gyth, Urok Doomhowl
    { 229, 10899 }, { 229, 16042 }, { 229, 16080 },                     // Goraluk Anvilcrack, Lord Valthalak, Mor Grayhoof
    { 230, 8929 },                                                      // Princess Moira Bronzebeard
    { 230, 9027 }, { 230, 9028 }, { 230, 9029 }, { 230, 9030 }, { 230, 9031 }, { 230, 9032 },   // the Ring of Law
    { 230, 9042 }, { 230, 9476 }, { 230, 9537 }, { 230, 16059 },        // Verek, Watchman Doomgrip, Hurley Blackbreath, Theldren
    { 289, 1853 }, { 289, 10506 }, { 289, 16118 },                      // Darkmaster Gandling, Kirtonos the Herald, Kormok
    { 329, 10393 }, { 329, 10516 }, { 329, 10809 }, { 329, 10812 },     // Skul, The Unforgiven, Stonespine, Dathrohan
    { 329, 11058 }, { 329, 11120 }, { 329, 11121 }, { 329, 11143 },     // Ezra Grimm, the two smiths, Postmaster Malown
    { 329, 16101 },                                                     // Jarien and Sothos
    { 429, 11467 }, { 429, 11486 }, { 429, 11492 }, { 429, 14354 },     // Tsu'zee, Prince Tortheldrin, Alzzin, Pusillin
    { 429, 14506 }, { 429, 16097 },                                     // Lord Hel'nurath, Isalien
    { 469, 11583 },                                                     // Nefarian
    { 531, 15511 }, { 531, 15517 }, { 531, 15543 },                     // Lord Kri, Ouro, Princess Yauj
    { 2970, 263886 },                                                   // Primeval Elemental
    { 2974, 247996 },                                                   // Clawbert
    { 2998, 260322 }, { 2998, 260325 }, { 2998, 260808 }, { 2998, 260326 }, // Saltspine, Shadetooth, Highland Horror, Relic Guardian
    { 2999, 256035 },                                                   // Viktor the Vile
    { 3001, 253201 }, { 3001, 261974 }, { 3001, 262081 }, { 3001, 262297 }, { 3001, 272561 },   // Titanosaur, Cinder, Bolt, Snowtalon, Vitrix
    { 3052, 259902 }, { 3052, 259904 }, { 3052, 271308 },               // Khalith the Dreadspinner, Elder Tangleclaw, Broodweaver Arrax
    { 3052, 8387023 }, { 3052, 8387024 }, { 3052, 8387025 }, { 3052, 8387026 },  // Ravus, Darlissa, Del'lynar Songwood, Sonya Darkhallow
    { 3052, 259905 }, { 3052, 259906 }, { 3052, 259911 }, { 3052, 259912 },      // the same four on ForeverCore 0.1.44
    { 2981, 250082 },                                                            // Elder Sendariel: the live council is only elite
};

// Units with the boss rank or flag nobody fights: the dragons that help or tell a story, and Nefarian's human shape.
inline bool IsStoryUnit(std::uint32_t entry)
{
    return entry == 15378 || entry == 15379 || entry == 15380 || entry == 15963 || entry == 10162;
}

// The entry a boss's plan is stored under.
inline std::uint32_t FightKey(std::uint32_t map, std::uint32_t entry)
{
    MultiFight const* const fight = MultiFightOf(map, entry);
    return fight ? fight->entries[0] : entry;
}

// ---- plans stored before the core renumbered a boss ----
// ForeverCore 0.1.44 gave these raid stand-ins their live ids. Which creatures make one fight is kMultiFights; a
// creature's id is replaced by this table only on a core that has the new creature and not the old one.

struct Renumbered
{
    std::uint32_t map;
    std::uint32_t oldEntry;
    std::uint32_t newEntry;
};

inline constexpr Renumbered kRenumbered[] =
{
    { 2981, 263564, 250081 },      // Vaelorian, of the Time-Lost Battalion
    { 2981, 8387004, 250071 },     // Stormwraith
    { 2981, 8387015, 250079 },     // the Wild King
    { 3052, 8387023, 259905 },     // Ravus
    { 3052, 8387024, 259906 },     // Darlissa
    { 3052, 8387025, 259911 },     // Del'lynar Songwood
    { 3052, 8387026, 259912 },     // Sonya Darkhallow
    { 3052, 8387027, 259913 },     // Umbrinoth
};

// `has(entry)`: this core has that creature. The id itself when nothing renumbered it here.
template <class Has>
inline std::uint32_t CurrentEntry(std::uint32_t map, std::uint32_t entry, Has has)
{
    for (Renumbered const& row : kRenumbered)
        if (row.map == map && row.oldEntry == entry && has(row.newEntry) && !has(row.oldEntry))
            return row.newEntry;
    return entry;
}

// The key a row stored under `stored` belongs under: the one the fight looks its plan up by (FightKey of today's
// creature), so storage and combat agree on every core. A stored row of one member of a fight is folded into it.
template <class Has>
inline std::uint32_t CurrentKey(std::uint32_t map, std::uint32_t stored, Has has)
{
    return FightKey(map, CurrentEntry(map, stored, has));
}

struct Carried
{
    std::map<std::uint32_t, Plan> plans;   // as they are now, by key
    std::vector<std::uint32_t> write;      // keys whose row has to be written
    std::vector<std::uint32_t> drop;       // stored keys whose row has moved
};

// One account's plans on one map: rows move to today's key and saved custom orders name today's creatures. A row already
// under that key is the newer plan and wins.
template <class Has>
inline Carried CarryOver(std::uint32_t map, std::map<std::uint32_t, Plan> const& stored, Has has)
{
    Carried out;
    auto translated = [&](Plan const& plan, bool& changed)
    {
        Plan next = plan;
        for (std::uint32_t& entry : next.order)
        {
            std::uint32_t const now = CurrentEntry(map, entry, has);
            changed = changed || now != entry;
            entry = now;
        }
        return next;
    };
    for (auto const& [key, plan] : stored)
        if (CurrentKey(map, key, has) == key)
        {
            bool changed = false;
            out.plans[key] = translated(plan, changed);
            if (changed)
                out.write.push_back(key);
        }
    for (auto const& [key, plan] : stored)
    {
        std::uint32_t const now = CurrentKey(map, key, has);
        if (now == key)
            continue;
        out.drop.push_back(key);
        bool changed = false;
        if (out.plans.try_emplace(now, translated(plan, changed)).second)
            out.write.push_back(now);
    }
    return out;
}

// ---- which order decides a damage dealer's target ----

enum class TargetSource : std::uint8_t { HardRule, PlayerOrder, Plan, RunOrder, Default };

struct TargetFacts
{
    bool hardRule = false;          // an encounter's own logic or a die-together group picks the target
    bool playerAttack = false;      // a live attack order a player (or a GM) gave
    bool playerMark = false;        // a live raid mark a player set
    bool markYieldsToTank = false;  // ... which is the skull, while the tank fights another mob
    bool planKillOrder = false;     // the active plan of this fight sets a kill order
    bool runOrder = false;          // the bot-led run's own focus or attack order
};

inline TargetSource DecideTargetSource(TargetFacts const& facts)
{
    if (facts.hardRule)
        return TargetSource::HardRule;
    if (facts.playerAttack || (facts.playerMark && !facts.markYieldsToTank))
        return TargetSource::PlayerOrder;
    if (facts.planKillOrder)
        return TargetSource::Plan;
    return facts.runOrder ? TargetSource::RunOrder : TargetSource::Default;
}

// ---- the plan's target ----

constexpr float kAddRangeYd = 40.0f;    // nobody runs to an add further away
constexpr float kBossRangeYd = 80.0f;
constexpr int kNoPriority = 256;        // no kill_first row names the unit

struct Candidate
{
    std::uint32_t entry = 0;
    bool boss = false;
    bool attackable = false;        // may be attacked and reached now, and no hold rule spares it
    bool crowdControlled = false;
    bool onHealer = false;          // it hits one of the group's healers
    bool current = false;           // this bot's target already
    float distance = 0.0f;
    int priority = kNoPriority;     // the lowest kill_first priority naming it
};

inline bool CandidateUsable(Candidate const& c)
{
    return c.attackable && !c.crowdControlled && c.distance <= (c.boss ? kBossRangeYd : kAddRangeYd);
}

// The place of a unit in the plan's order (lower first), or -1 when this plan never sends a damage dealer to it by itself.
inline int PlanRank(Plan const& plan, Candidate const& c)
{
    switch (plan.kill)
    {
        case KillOrder::AddsFirst:
            return c.boss ? -1 : c.priority;
        case KillOrder::BossFirst:
            return c.boss ? 0 : -1;
        case KillOrder::Custom:
        {
            auto const at = std::find(plan.order.begin(), plan.order.end(), c.entry);
            // An add the player did not list comes after the listed ones.
            return at != plan.order.end() ? int(at - plan.order.begin()) : int(kMaxOrderEntries) + (c.boss ? 1 : 0);
        }
        default:
            return -1;
    }
}

// The index of the plan's target, or -1: the plan has nothing to say now and the default pick stands.
inline int PickPlanTarget(Plan const& plan, std::vector<Candidate> const& candidates)
{
    int best = -1;
    int bestRank = 0;
    for (std::size_t i = 0; i < candidates.size(); ++i)
    {
        Candidate const& c = candidates[i];
        int const rank = PlanRank(plan, c);
        if (rank < 0 || !CandidateUsable(c))
            continue;
        if (best >= 0)
        {
            Candidate const& have = candidates[std::size_t(best)];
            if (rank > bestRank)
                continue;
            if (rank == bestRank)
            {
                if (c.onHealer != have.onHealer)
                {
                    if (!c.onHealer)
                        continue;
                }
                else if (c.current != have.current)
                {
                    if (!c.current)
                        continue;
                }
                else if (!(c.distance < have.distance))
                    continue;
            }
        }
        best = int(i);
        bestRank = rank;
    }
    return best;
}

// ---- crowd control ----

// The kinds the plan denies for one cast. `playerMarked`: the target is the mob a player marked for this bot's crowd control, which
// the plan never takes away (the player's own permission setting still may).
inline std::uint32_t PlanDeniedCc(Plan const& plan, bool playerMarked)
{
    if (playerMarked)
        return 0;
    namespace cc = ai::CcPermissions;
    return (plan.noFear ? cc::kFear : 0u) | (plan.noCc ? (cc::kAll & ~cc::kFear) : 0u);
}

// ---- the tank's spot ----

enum class SpotRefusal : std::uint8_t { None, RowsPlaceTank, NotInside, NoRoute, Hazard };

struct SpotRequest
{
    bool rowsPlaceTank = false;     // the boss's own rows post the tank
    bool insideInstance = false;    // the player stands on the boss's map
    bool walkable = false;          // the ground there is on the navmesh and connects to the boss
    bool hazard = false;            // lava, slime or a known hazard covers it
};

inline SpotRefusal JudgeSpot(SpotRequest const& request)
{
    if (request.rowsPlaceTank)
        return SpotRefusal::RowsPlaceTank;
    if (!request.insideInstance)
        return SpotRefusal::NotInside;
    if (request.hazard)
        return SpotRefusal::Hazard;
    return request.walkable ? SpotRefusal::None : SpotRefusal::NoRoute;
}

inline char const* SpotRefusalCode(SpotRefusal refusal)
{
    switch (refusal)
    {
        case SpotRefusal::RowsPlaceTank: return "tank-placed";
        case SpotRefusal::NotInside: return "not-inside";
        case SpotRefusal::NoRoute: return "no-route";
        case SpotRefusal::Hazard: return "hazard";
        default: return "ok";
    }
}

inline char const* SpotRefusalText(SpotRefusal refusal)
{
    switch (refusal)
    {
        case SpotRefusal::RowsPlaceTank: return "This boss already has a fixed tank position.";
        case SpotRefusal::NotInside: return "Stand inside this instance to set the tank position.";
        case SpotRefusal::NoRoute: return "The tank cannot walk to this spot.";
        case SpotRefusal::Hazard: return "This spot is inside a hazard.";
        default: return "";
    }
}

constexpr float kSpotLeaveYd = 6.0f;                // further than this from the spot the tank starts to walk
constexpr float kSpotArriveYd = 1.5f;               // closer than this it has arrived
constexpr float kSpotShortYd = 3.0f;                // a walk that ended this close is good enough (a slope, a ledge)
constexpr std::uint32_t kSpotWaitMs = 5000;         // the time a boss gets to follow before the tank goes back to it
constexpr std::uint32_t kSpotWalkMs = 20000;        // a walk that takes longer is stuck
constexpr std::uint32_t kSpotRetryMs = 30000;       // the pause after a boss that would not follow or a stuck walk
constexpr int kSpotTries = 2;                       // a boss that stood and cast this often is fought where it stands

struct SpotState
{
    std::uint64_t boss = 0;
    std::uint32_t planVersion = 0;
    bool walking = false;
    std::uint32_t walkSinceMs = 0;
    std::uint32_t waitSinceMs = 0;      // 0: not waiting
    std::uint32_t gaveUpMs = 0;         // 0: did not
    int stayedAway = 0;                 // times the boss did not follow to the spot
};

struct SpotFacts
{
    std::uint64_t boss = 0;
    std::uint32_t planVersion = 0;
    bool bossOnBot = false;
    bool survival = false;              // the tank is getting out of a cast, a fear or a hazard
    bool bossInMelee = false;
    bool standing = false;              // no walk is under way
    float toSpot = 0.0f;
};

enum class SpotStep : std::uint8_t { Yield, Walk, Wait };

inline SpotStep StepTankSpot(SpotState& state, SpotFacts const& facts, std::uint32_t nowMs)
{
    std::uint32_t const now = nowMs ? nowMs : 1;    // 0 is "unset" in the state
    if (state.boss != facts.boss || state.planVersion != facts.planVersion)
    {
        state = SpotState();
        state.boss = facts.boss;
        state.planVersion = facts.planVersion;
    }
    if (!facts.bossOnBot || facts.survival)
    {
        state.walking = false;
        state.waitSinceMs = 0;
        return SpotStep::Yield;
    }
    if (state.gaveUpMs)
    {
        if (state.stayedAway >= kSpotTries || now - state.gaveUpMs < kSpotRetryMs)
            return SpotStep::Yield;
        state.gaveUpMs = 0;
    }
    if (!state.walking && facts.toSpot > kSpotLeaveYd)
    {
        state.walking = true;
        state.walkSinceMs = now;
        state.waitSinceMs = 0;
    }
    if (state.walking)
    {
        if (facts.toSpot > (facts.standing ? kSpotShortYd : kSpotArriveYd))
        {
            if (now - state.walkSinceMs <= kSpotWalkMs)
                return SpotStep::Walk;
            state.walking = false;
            state.gaveUpMs = now;
            return SpotStep::Yield;
        }
        state.walking = false;
        state.waitSinceMs = now;
    }
    if (facts.bossInMelee || !state.waitSinceMs)
    {
        if (facts.bossInMelee && facts.toSpot <= kSpotLeaveYd)
            state.stayedAway = 0;
        state.waitSinceMs = 0;
        return SpotStep::Yield;
    }
    if (now - state.waitSinceMs < kSpotWaitMs)
        return SpotStep::Wait;
    state.waitSinceMs = 0;
    state.gaveUpMs = now;
    ++state.stayedAway;
    return SpotStep::Yield;
}
}
}
