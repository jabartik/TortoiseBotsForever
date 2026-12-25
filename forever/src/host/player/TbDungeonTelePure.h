// `.bot dungeon` without the core: the dungeons a player may be sent to, where each one lands, how a typed word
// finds its row, and which refusal comes first. No core header; tested standalone by forever/tools/test_dungeon_tele.cpp. The
// host half is forever/src/host/player/TbPlayerDungeonTele.cpp: it reads the live objects, resolves the destination and
// teleports the caller, then summons the caller's bots to the caller once it has landed (the one bot teleport path,
// h4::TeleportBotNextTo, so the bots' map, combat and death rules stay the ones `.bot summon` uses).
//
// Where a row lands, in this order (the first that the world data knows):
//   1. `stone`: the spawn of the dungeon's meeting stone (gameobject entry), a few yards in front of it;
//   2. `safeLoc`: a world_safe_locs row outside the entrance (the Forever dungeons' "exit outside" rows);
//   3. `x/y/z` on `destMap`: a fixed point outside the entrance (only for a dungeon neither of the above covers);
//   4. the dungeon's own exit: the areatrigger_teleport row that leads out of `mapId` (ObjectMgr::GetGoBackTrigger), when it
//      lands on an Eastern Kingdoms or Kalimdor map.
#pragma once

#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace TortoiseBots
{
namespace dtele
{
struct Dungeon
{
    char const* key = "";        // the word the list shows and the addon sends; lowercase, no spaces
    char const* aliases = "";    // more words that find the row, space-separated, lowercase
    char const* name = "";       // the display name
    std::uint32_t mapId = 0;     // the instance map
    std::uint8_t minLevel = 0;   // the recommended band; 0 0 = unknown
    std::uint8_t maxLevel = 0;
    bool raid = false;
    std::uint32_t stone = 0;     // meeting stone gameobject entry, 0 = none
    std::uint32_t safeLoc = 0;   // world_safe_locs id outside the entrance, 0 = none
    std::uint32_t destMap = 0;   // a fixed point outside the entrance (used when x, y and z are not all 0)
    float x = 0.0f, y = 0.0f, z = 0.0f, o = 0.0f;
};

// The classic dungeons and raids (bands as the 1.15 Group Finder shows them, TbGroupFinderPure.h) and the WoW Forever dungeons
// (exit rows of the pinned core's custom SQL, world_safe_locs 1104100-1104152).
inline constexpr Dungeon kDungeons[] =
{
    // key            aliases                                   name                              map  min max raid  stone    safeLoc
    { "rfc",          "ragefire ragefirechasm",                 "Ragefire Chasm",                 389, 13, 18, false, 659181, 0 },
    { "wc",           "wailing wailingcaverns",                 "Wailing Caverns",                 43, 17, 24, false, 178884, 0 },
    { "dm",           "deadmines vc",                           "The Deadmines",                   36, 17, 26, false, 178834, 0 },
    { "sfk",          "shadowfang shadowfangkeep",              "Shadowfang Keep",                 33, 22, 30, false, 178845, 0 },
    { "bfd",          "blackfathom blackfathomdeeps",           "Blackfathom Deeps",               48, 20, 27, false, 178828, 0 },
    { "stocks",       "stockade stockades thestockade",         "The Stockade",                    34, 22, 30, false, 696777, 0 },
    { "gnomer",       "gnomeregan gnome",                       "Gnomeregan",                      90, 24, 34, false, 179555, 0 },
    { "rfk",          "kraul razorfenkraul",                    "Razorfen Kraul",                  47, 25, 35, false, 178825, 0 },
    { "smgy",         "sm graveyard",                           "Scarlet Monastery - Graveyard",  189, 26, 36, false, 178844, 0 },
    { "smlib",        "library",                                "Scarlet Monastery - Library",    189, 29, 39, false, 178844, 0 },
    { "smarm",        "armory armoury",                         "Scarlet Monastery - Armory",     189, 32, 42, false, 178844, 0 },
    { "smcath",       "cathedral",                              "Scarlet Monastery - Cathedral",  189, 34, 45, false, 178844, 0 },
    { "rfd",          "downs razorfendowns",                    "Razorfen Downs",                 129, 33, 43, false, 178824, 0 },
    { "ulda",         "uldaman",                                "Uldaman",                         70, 35, 45, false, 178833, 0 },
    { "zf",           "zulfarrak farrak",                       "Zul'Farrak",                     209, 40, 50, false, 178829, 0 },
    { "mara",         "maraudon",                               "Maraudon",                       349, 42, 52, false, 178827, 0 },
    { "st",           "sunken sunkentemple atalhakkar",  "Sunken Temple",                  109, 45, 55, false, 179554, 0 },
    { "brd",          "blackrockdepths depths",                 "Blackrock Depths",               230, 48, 58, false, 179584, 0 },
    { "lbrs",         "lowerblackrockspire spire brs",          "Lower Blackrock Spire",          229, 50, 60, false, 179585, 0 },
    { "dme",          "diremaul diremaul-east east",            "Dire Maul (East)",               429, 54, 60, false, 178826, 0 },
    { "dmw",          "diremaul-west west",                     "Dire Maul (West)",               429, 54, 60, false, 178826, 0 },
    { "dmn",          "diremaul-north north tribute",           "Dire Maul (North)",              429, 54, 60, false, 178826, 0 },
    { "strat",        "stratholme strath",                      "Stratholme",                     329, 55, 60, false, 178831, 0 },
    { "scholo",       "scholomance",                            "Scholomance",                    289, 55, 60, false, 178832, 0 },
    { "ubrs",         "upperblackrockspire",                    "Upper Blackrock Spire",          229, 55, 60, true,  179585, 0 },
    { "zg",           "zulgurub gurub",                         "Zul'Gurub",                      309, 60, 60, true,  185433, 0 },
    { "ony",          "onyxia onyxialair",                      "Onyxia's Lair",                  249, 60, 60, true,  185321, 0 },
    // Molten Core opens from Blackrock Depths and Blackwing Lair from Upper Blackrock Spire: the mountain's stones.
    { "mc",           "moltencore molten",                      "Molten Core",                    409, 60, 60, true,  179584, 0 },
    { "bwl",          "blackwinglair blackwing",                "Blackwing Lair",                 469, 60, 60, true,  179585, 0 },
    { "aq20",         "ruins ruinsofahnqiraj raq",              "Ruins of Ahn'Qiraj",             509, 60, 60, true,  0, 0 },
    { "aq40",         "temple templeofahnqiraj taq",            "Temple of Ahn'Qiraj",            531, 60, 60, true,  0, 0 },
    // Classic Naxxramas floats over Plaguewood; its exit row leads to Northrend, so the landing is fixed: the Stratholme stone.
    { "naxx",         "naxxramas",                              "Naxxramas",                      533, 60, 60, true,  178831, 0 },
    // WoW Forever dungeons: no meeting stone; the exit row outside the entrance.
    { "lordaeron",    "ruinsoflordaeron ruins-lordaeron",       "Ruins of Lordaeron",            2999,  0,  0, false, 0, 1104101 },
    { "thanes",       "hallofthanes hall",                      "The Hall of Thanes",            3065,  0,  0, false, 0, 1104103 },
    { "excavation",   "excavationsite wetlands",                "Excavation Site: Wetlands",     2998,  0,  0, false, 0, 1104105 },
    { "drownedcity",  "drowned",                                "The Drowned City",              2970,  0,  0, false, 0, 1104121 },
    { "kroldok",      "kroldokstronghold",                      "Krol'dok Stronghold",           3039,  0,  0, false, 0, 1104123 },
    { "alcaz",        "alcazprison",                            "Alcaz Prison",                  2994,  0,  0, false, 0, 1104125 },
    { "blackmaw",     "blackmawhold",                           "Blackmaw Hold",                 2974,  0,  0, false, 0, 1104127 },
    { "shaper",       "shapersterrace terrace",                 "The Shaper's Terrace",          3001,  0,  0, false, 0, 1104129 },
    { "sewers",       "dalaran dalaransewers",                  "City of Dalaran (sewers)",      2959,  0,  0, false, 0, 1104148 },
    { "hyjal",        "hyjalsummit",                            "Hyjal Summit",                  2981,  0,  0, true,  0, 1104150 },
    { "barrow",       "barrowdeeps",                            "The Barrow Deeps",              3052,  0,  0, true,  0, 1104152 },
};

inline std::string Lower(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text)
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

// The name folded to one word: lowercase letters and digits only ("Zul'Farrak" -> "zulfarrak").
inline std::string Folded(std::string_view text)
{
    std::string out;
    for (char c : text)
        if (std::isalnum(static_cast<unsigned char>(c)))
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

inline bool HasWord(std::string_view words, std::string_view word)
{
    std::size_t pos = 0;
    while (pos < words.size())
    {
        std::size_t const end = words.find(' ', pos);
        std::string_view const one = words.substr(pos, end == std::string_view::npos ? std::string_view::npos : end - pos);
        if (!one.empty() && one == word)
            return true;
        if (end == std::string_view::npos)
            break;
        pos = end + 1;
    }
    return false;
}

// The row a typed word (or several, "dire maul east") names: the key, an alias, the folded display name, or the map id; then a
// unique prefix of a key or of a folded name. nullptr when nothing or more than one row matches the prefix.
inline Dungeon const* Find(std::string_view typed)
{
    std::string const word = Lower(typed);
    std::string const folded = Folded(typed);
    if (folded.empty())
        return nullptr;
    for (Dungeon const& d : kDungeons)
        if (word == d.key || HasWord(d.aliases, word) || folded == Folded(d.name) || folded == d.key)
            return &d;
    bool numeric = true;
    for (char c : folded)
        numeric = numeric && std::isdigit(static_cast<unsigned char>(c));
    if (numeric && folded.size() <= 9)
    {
        std::uint32_t const map = static_cast<std::uint32_t>(std::stoul(folded));
        for (Dungeon const& d : kDungeons)
            if (d.mapId == map)
                return &d;
        return nullptr;
    }
    Dungeon const* found = nullptr;
    for (Dungeon const& d : kDungeons)
    {
        std::string const key = d.key;
        std::string const name = Folded(d.name);
        if (key.compare(0, folded.size(), folded) == 0 || name.compare(0, folded.size(), folded) == 0)
        {
            if (found && found->mapId != d.mapId)
                return nullptr;   // ambiguous
            if (!found)
                found = &d;
        }
    }
    return found;
}

// One `.bot dungeon list` row: `TortoiseBots: dungeon list: <key> <min> <max> <dungeon|raid> <stone|entrance> <Name>`.
inline std::string ListLine(Dungeon const& d)
{
    return "TortoiseBots: dungeon list: " + std::string(d.key) + " " + std::to_string(d.minLevel) + " " + std::to_string(d.maxLevel) +
           " " + (d.raid ? "raid" : "dungeon") + " " + (d.stone ? "stone" : "entrance") + " " + d.name;
}

enum class Refusal
{
    None,
    Disabled,
    InCombat,
    Dead,
    InFlight,
    Teleporting,
    Battleground,
    GroupTooSmall,
    GroupRoles,
    OnCooldown,
};

// The caller's group as the anti-abuse rule sees it: the online members and the role each one plays (a member counts once, as
// its one role: tank, then healer, then damage).
struct Composition
{
    std::uint32_t members = 0;
    std::uint32_t tanks = 0;
    std::uint32_t healers = 0;
    std::uint32_t dps = 0;
};

// One member's one role, from role bits (1 tank, 2 healer, 4 damage): what the player named (Group Finder tick, party role,
// remembered), else what the spent talents say. Tank, then healer, then damage.
inline std::uint8_t MemberRoleBit(std::uint8_t named, std::uint8_t built)
{
    std::uint8_t const mask = named ? named : built;
    return mask & 1 ? 1 : mask & 2 ? 2 : 4;
}

// A full group, so the teleport saves a group's gathering, not one player's travel: at least `minGroup` online members and,
// with `requireRoles`, at least one tank, one healer and three damage dealers.
inline constexpr std::uint32_t kNeedTanks = 1;
inline constexpr std::uint32_t kNeedHealers = 1;
inline constexpr std::uint32_t kNeedDps = 3;

struct Facts
{
    bool enabled = false;          // TortoiseBots.Player.DungeonTeleport (a GM always may)
    bool gm = false;
    bool inCombat = false;         // the caller
    bool dead = false;             // the caller
    bool inFlight = false;         // the caller rides a taxi
    bool teleporting = false;      // the caller is being teleported (or a dungeon trip of the caller is still in the air)
    bool inBattleground = false;   // the caller stands in a battleground or arena
    std::uint32_t cooldownLeftS = 0;
    Composition group;
    std::uint32_t minGroup = 5;     // TortoiseBots.Player.DungeonTeleportMinGroup, 0 = any
    bool requireRoles = true;       // TortoiseBots.Player.DungeonTeleportRequireRoles
};

// The first reason not to go, in the order the player is told: the switch, the caller's own state, the battleground, the group,
// the wait. A GM passes the switch, the group and the wait, never the state rules (a teleport out of a fight would still drag the
// fight along).
inline Refusal Decide(Facts const& f)
{
    if (!f.enabled && !f.gm)
        return Refusal::Disabled;
    if (f.inCombat)
        return Refusal::InCombat;
    if (f.dead)
        return Refusal::Dead;
    if (f.inFlight)
        return Refusal::InFlight;
    if (f.teleporting)
        return Refusal::Teleporting;
    if (f.inBattleground)
        return Refusal::Battleground;
    if (!f.gm && f.group.members < f.minGroup)
        return Refusal::GroupTooSmall;
    if (!f.gm && f.requireRoles &&
        (f.group.tanks < kNeedTanks || f.group.healers < kNeedHealers || f.group.dps < kNeedDps))
        return Refusal::GroupRoles;
    if (f.cooldownLeftS && !f.gm)
        return Refusal::OnCooldown;
    return Refusal::None;
}

inline char const* CodeOf(Refusal r)
{
    switch (r)
    {
        case Refusal::Disabled:     return "disabled";
        case Refusal::InCombat:     return "in-combat";
        case Refusal::Dead:         return "dead";
        case Refusal::InFlight:     return "in-flight";
        case Refusal::Teleporting:  return "teleporting";
        case Refusal::Battleground: return "in-battleground";
        case Refusal::GroupTooSmall: return "group-too-small";
        case Refusal::GroupRoles:   return "group-roles";
        case Refusal::OnCooldown:   return "on-cooldown";
        case Refusal::None:         break;
    }
    return "ok";
}

inline std::string TextOf(Refusal r, Facts const& f)
{
    switch (r)
    {
        case Refusal::Disabled:     return "dungeon teleport is off on this server (TortoiseBots.Player.DungeonTeleport = 0)";
        case Refusal::InCombat:     return "you are in combat; leave the fight first";
        case Refusal::Dead:         return "you are dead; resurrect first";
        case Refusal::InFlight:     return "you ride a taxi; wait until you land";
        case Refusal::Teleporting:  return "you are being teleported; try again when you land";
        case Refusal::Battleground: return "you cannot leave a battleground this way";
        case Refusal::GroupTooSmall:
            return "a dungeon teleport needs a group of at least " + std::to_string(f.minGroup) + " online members; yours has " +
                   std::to_string(f.group.members);
        case Refusal::GroupRoles:
            return "a dungeon teleport needs at least 1 tank, 1 healer and 3 damage dealers; your group has " +
                   std::to_string(f.group.tanks) + " tank(s), " + std::to_string(f.group.healers) + " healer(s), " +
                   std::to_string(f.group.dps) + " damage";
        case Refusal::OnCooldown:   return "you used a dungeon teleport moments ago; try again in " + std::to_string(f.cooldownLeftS) + " s";
        case Refusal::None:         break;
    }
    return std::string();
}

// The wait left in whole seconds (rounded up), 0 = ready. `cooldownS` 0 = no wait.
inline std::uint32_t CooldownLeft(std::uint64_t nowMs, std::uint64_t lastMs, std::uint32_t cooldownS)
{
    if (!cooldownS || !lastMs || nowMs < lastMs)
        return 0;
    std::uint64_t const waitMs = std::uint64_t(cooldownS) * 1000;
    std::uint64_t const passed = nowMs - lastMs;
    if (passed >= waitMs)
        return 0;
    return static_cast<std::uint32_t>((waitMs - passed + 999) / 1000);
}

// Where the caller lands in front of a meeting stone: `yards` along the stone's own facing (the side its model faces).
struct Point { float x = 0.0f, y = 0.0f; };
inline Point InFrontOf(float x, float y, float cosO, float sinO, float yards)
{
    return Point{ x + yards * cosO, y + yards * sinO };
}

// A pending trip waits for the caller's landing this long, then gives up (the bots stay where they were).
inline constexpr std::uint32_t kLandingTimeoutMs = 60000;
// The cap of TortoiseBots.Player.DungeonTeleportCooldown.
inline constexpr std::uint32_t kCooldownCapS = 3600;

// The landed trip is the caller's order, and it stands until every bot of it has arrived or has a reason: a bot between two
// places at that moment (the automatic catch-up just moved it, it still loads) is looked at again, not dropped. The wait the
// automatic catch-up puts on a bot is no part of this: the order summons it like the others.
inline constexpr std::uint32_t kBotWaitMs = 30000;
inline constexpr std::uint32_t kBotRetryMs = 500;
inline constexpr float kNearbyYards = 40.0f;

enum class CallerPlace { Entrance, Inside, Left };
enum class CallerState { Ready, Dead, InFlight };

struct PortalDistances
{
    float fromCaller;
    float fromLanding;
};

inline CallerPlace PlaceOfCaller(std::uint32_t map, std::uint32_t entranceMap, std::uint32_t dungeonMap, float landingYd,
    std::optional<PortalDistances> portal = std::nullopt)
{
    if (map == dungeonMap)
        return CallerPlace::Inside;
    if (map != entranceMap)
        return CallerPlace::Left;
    float const radius = portal ? portal->fromLanding + kNearbyYards : kNearbyYards;
    if (landingYd <= radius || (portal && portal->fromCaller <= radius))
        return CallerPlace::Entrance;
    return CallerPlace::Left;
}

// One bot of the order, as it stands now.
struct BotLook
{
    bool here = false;          // in the world
    bool teleporting = false;
    bool beside = false;        // on the caller's map and copy, close by
    bool mayBring = false;      // `.bot summon`'s own right
    bool inRun = false;         // in a running dungeon run
    bool gone = false;          // no longer part of the order (StillOrdered)
    bool battleground = false;  // `.bot summon`'s battleground and arena bar
};

// Asked again at every pass, so a summon after the wait obeys what the order obeyed: the bot is still in the caller's group,
// and no later dungeon order (the caller's or another player's) has claimed it (Claim). A bot this trip never claimed keeps
// an older serial or none, and is answered by the summon right.
inline bool StillOrdered(bool inCallersGroup, std::uint64_t trip, std::uint64_t newest)
{
    return inCallersGroup && newest <= trip;
}

// What the summon of one bot answered.
struct BotBring
{
    bool started = false;
    std::string code;
    std::string text;
    bool botInCombat = false;
    bool botDead = false;
};

template <typename Id>
struct Pending
{
    Id id;
    std::string name;
};

// Which order a bot belongs to: `serial` is recorded as the newest one only for the bots its caller may summon, so another
// player's order leaves an order over that player's own bots standing.
template <typename Id, typename May>
void Claim(std::unordered_map<Id, std::uint64_t>& newest, std::uint64_t serial, std::vector<Pending<Id>> const& bots, May may)
{
    for (Pending<Id> const& bot : bots)
        if (may(bot.id))
            newest[bot.id] = serial;
}

// What the caller is told, once, when nothing of the order is left to wait for.
struct Outcome
{
    std::uint32_t summoned = 0;
    std::vector<std::string> failed;
};

inline std::string PlainReason(BotBring const& r)
{
    if (r.code == "in-combat")
        return r.botInCombat ? "it is in combat" : "you are in combat";
    if (r.code == "dead")
        return r.botDead ? "it is dead" : "you are dead";
    if (r.code == "in-flight")
        return "it or you are on a taxi";
    if (r.code == "dest-aboard")
        return "you are on a moving platform";
    if (r.code == "teleporting")
        return "it is still being teleported";
    if (r.code == "pet-loading")
        return "its pet is still loading";
    if (r.code == "teleport-refused")
        return "the server refused the teleport";
    return r.text.empty() ? r.code : r.text;
}

// One pass over the bots still pending: `look(id)` reads a bot, `bring(id)` summons it to the caller. A bot that is finished
// leaves `pending`, so its reason is recorded once. Inside, the normal portal follow gets the rest of the wait.
template <typename Id, typename Look, typename Bring>
void TripPass(std::vector<Pending<Id>>& pending, Outcome& out, CallerPlace place, bool waitOver, CallerState state,
    Look look, Bring bring)
{
    for (auto it = pending.begin(); it != pending.end();)
    {
        BotLook const bot = look(it->id);
        bool const away = !bot.here || bot.teleporting;
        std::string why;
        if (bot.gone || (!away && bot.beside))
        {
            it = pending.erase(it);
            continue;
        }
        if (place == CallerPlace::Left)
            why = "you left the dungeon entrance before it was ready";
        else if (!away && bot.battleground)
            why = "it is in a battleground";
        else if (place == CallerPlace::Inside)
        {
            if (!waitOver)
            {
                ++it;
                continue;
            }
            why = "it has not entered the dungeon";
        }
        else if (bot.here && !bot.mayBring)
            why = bot.inRun ? "it is in a running dungeon run" : "it is not yours to summon";
        else if (state != CallerState::Ready)
        {
            if (!waitOver)
            {
                ++it;
                continue;
            }
            why = state == CallerState::Dead ? "you are dead" : "you are on a taxi";
        }
        else if (away)
        {
            if (!waitOver)
            {
                ++it;
                continue;
            }
            why = bot.here ? "it is still being teleported" : "it is not in the world";
        }
        else
        {
            BotBring const result = bring(it->id);
            if (result.started)
            {
                ++out.summoned;
                it = pending.erase(it);
                continue;
            }
            if (!waitOver && (result.code == "teleporting" || result.code == "pet-loading"))
            {
                ++it;
                continue;
            }
            why = PlainReason(result);
        }
        out.failed.push_back(it->name + " was not summoned: " + why);
        it = pending.erase(it);
    }
}

// The one chat line of a finished order; empty when there is nothing to say (every bot was already there).
inline std::string OutcomeLine(std::string const& key, Outcome const& out)
{
    if (!out.summoned && out.failed.empty())
        return std::string();
    std::string line = "TortoiseBots: dungeon " + key + ": " + std::to_string(out.summoned) + " bot(s) summoned";
    for (std::size_t i = 0; i < out.failed.size() && i < 10; ++i)    // a raid's line stays readable
        line += "; " + out.failed[i];
    if (out.failed.size() > 10)
        line += "; and " + std::to_string(out.failed.size() - 10) + " more were not summoned";
    return line;
}
}
}
