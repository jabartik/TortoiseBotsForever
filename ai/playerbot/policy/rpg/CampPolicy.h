#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{

// WoW Forever camping. A campfire is a game object with spell focus 4, placed by a 10 s cast from a consumed item; it lasts
// about 15 min and belongs to whoever placed it (the core removes it when that character logs out or leaves the map).
// Sitting near it starts the core's 60 s rest, renewed while the sitter stays down, and each rest gives the buffs of the camp
// features around the sitter. A fire that is part of the world (the adventurer camps) has no owner and never runs out.
inline constexpr uint32_t CAMP_FIRE_SPELL_BASIC = 1307227;
inline constexpr uint32_t CAMP_FIRE_SPELL_JOURNEYMAN = 1307252;
inline constexpr uint32_t CAMP_FIRE_SPELL_EXPERT = 1307237;
inline constexpr uint32_t CAMP_FIRE_SPELLS[] = { CAMP_FIRE_SPELL_BASIC, CAMP_FIRE_SPELL_JOURNEYMAN, CAMP_FIRE_SPELL_EXPERT };

inline constexpr uint32_t CAMP_SPELL_REST = 1289723;
inline constexpr uint32_t CAMP_SPELL_BENEFITS = 1229741;
inline constexpr uint32_t CAMP_SPELL_FOCUS_CAMPFIRE = 4;
inline constexpr uint32_t CAMP_SPELL_FOCUS_FEATURE = 2341;

inline constexpr float CAMP_SPOT_DETECT_RANGE_YD = 40.0f;
inline constexpr float CAMP_SPOT_OCCUPIED_RANGE_YD = 20.0f;   // a fire this close to a spot already is the spot's camp
inline constexpr float CAMP_JOIN_SCAN_RANGE_YD = 30.0f;
inline constexpr float CAMP_REST_RANGE_YD = 15.0f;            // the core's reach from the sitter to the fire
inline constexpr float CAMP_SEAT_MIN_YD = 2.5f;
inline constexpr float CAMP_SEAT_MAX_YD = 4.5f;
inline constexpr float CAMP_FIRE_FIND_RANGE_YD = 8.0f;        // where a bot looks for the fire it just placed
inline constexpr float CAMP_FEATURE_RANGE_YD = 20.0f;         // a feature this close to a fire is that fire's (the core's reach)
inline constexpr float CAMP_FEATURE_RING_YD = 6.0f;           // where a bot stands to put its feature down (at its feet)
inline constexpr float CAMP_ORDER_FIRE_RANGE_YD = 15.0f;      // a fire this close to the player is the party's fire
inline constexpr float CAMP_ORDER_BOT_RANGE_YD = 30.0f;       // party bots this close to the player take part
inline constexpr float CAMP_ROADSIDE_HOSTILE_CLEAR_YD = 40.0f;
inline constexpr float CAMP_ARRIVAL_RANGE_YD = 1.5f;
inline constexpr float CAMP_PLAYER_GREET_RANGE_YD = 10.0f;
inline constexpr float CAMP_MAX_SLOPE_Z_DIFF_YD = 3.0f;

inline constexpr uint32_t CAMP_SCAN_COOLDOWN_MS = 10000;
inline constexpr uint32_t CAMP_ROLL_RETRY_COOLDOWN_MS = 30000;
inline constexpr uint32_t CAMP_FIRE_CAST_TIMEOUT_MS = 15000;
inline constexpr uint32_t CAMP_ORDER_STEP_TIMEOUT_MS = 30000; // one party bot's walk and 10 s cast
inline constexpr uint32_t CAMP_MOVE_TIMEOUT_MS = 20000;
inline constexpr uint32_t CAMP_EMOTE_ROTATE_MS = 15000;
inline constexpr uint32_t CAMP_JOIN_MIN_FIRE_LEFT_SEC = 60;   // a joiner needs one full rest before the fire goes out

// What one fire costs and asks for, read from the client data at load: the placement spell, the item whose use casts it,
// the recipe that makes the item, and the skill and rank the item requires.
struct CampFireKit
{
    uint32_t placementSpell = 0;
    uint32_t itemId = 0;
    uint32_t recipeSpell = 0;
    uint32_t skillId = 0;
    uint32_t requiredRank = 0;
};

// The best fire a bot can light: the highest required rank its skill reaches. -1 when none.
inline int PickBestFireKit(std::vector<CampFireKit> const& kits, uint32_t skillId, uint32_t skillRank)
{
    int best = -1;
    for (size_t i = 0; i < kits.size(); ++i)
    {
        CampFireKit const& kit = kits[i];
        if (!kit.itemId || !kit.placementSpell || kit.skillId != skillId || skillRank == 0 || skillRank < kit.requiredRank)
            continue;
        if (best < 0 || kit.requiredRank > kits[size_t(best)].requiredRank)
            best = int(i);
    }
    return best;
}

// One camp feature a bot can place, read from the core's placement list and the client data at load: the placement spell,
// the item whose use casts it, the skill and rank the item asks for, the object (or creature) it puts down, and what it may
// be placed over to replace it.
struct CampFeatureKit
{
    uint32_t placementSpell = 0;
    uint32_t itemId = 0;
    uint32_t skillId = 0;
    uint32_t requiredRank = 0;
    uint64_t raceMask = 0;              // the item's allowed races (RaceMask bits); 0 = every race
    uint32_t entry = 0;                 // the gameobject or creature the spell puts down
    bool isCreature = false;
    uint32_t replaces[2] = { 0, 0 };    // gameobject entries it may be placed over
    uint32_t replacesNpc = 0;           // or the creature entry
    std::string name;                   // gameobject or creature display name
};

inline char const* CampFireLabel(uint32_t placementSpell)
{
    if (placementSpell == CAMP_FIRE_SPELL_BASIC)
        return "Basic fire";
    if (placementSpell == CAMP_FIRE_SPELL_JOURNEYMAN)
        return "Journeyman fire";
    if (placementSpell == CAMP_FIRE_SPELL_EXPERT)
        return "Expert fire";
    return "";
}

inline uint8_t CampFeatureTier(std::vector<CampFeatureKit> const& kits, size_t index, uint8_t depth = 0)
{
    if (index >= kits.size() || depth >= 8)
        return 1;
    CampFeatureKit const& kit = kits[index];
    uint8_t bestPrev = 0;
    for (size_t i = 0; i < kits.size(); ++i)
    {
        if (i == index)
            continue;
        CampFeatureKit const& prev = kits[i];
        bool const replacesPrev = prev.isCreature
            ? (kit.replacesNpc != 0 && kit.replacesNpc == prev.entry)
            : (prev.entry != 0 && (kit.replaces[0] == prev.entry || kit.replaces[1] == prev.entry));
        if (replacesPrev)
        {
            uint8_t const t = CampFeatureTier(kits, i, uint8_t(depth + 1));
            if (t > bestPrev)
                bestPrev = t;
        }
    }
    return uint8_t(bestPrev + 1);
}

inline bool CampFeatureInChain(std::vector<CampFeatureKit> const& kits, size_t index)
{
    if (index >= kits.size())
        return false;
    CampFeatureKit const& kit = kits[index];
    if (kit.replaces[0] || kit.replaces[1] || kit.replacesNpc)
        return true;
    for (size_t i = 0; i < kits.size(); ++i)
    {
        if (i == index)
            continue;
        CampFeatureKit const& other = kits[i];
        bool const replacedByOther = kit.isCreature
            ? (other.replacesNpc != 0 && other.replacesNpc == kit.entry)
            : (kit.entry != 0 && (other.replaces[0] == kit.entry || other.replaces[1] == kit.entry));
        if (replacedByOther)
            return true;
    }
    return false;
}

inline bool CampFeatureTransitivelyReplacedBy(std::vector<CampFeatureKit> const& kits, size_t lowerIdx, size_t upperIdx,
    uint8_t depth = 0)
{
    if (lowerIdx == upperIdx || lowerIdx >= kits.size() || upperIdx >= kits.size() || depth >= 8)
        return false;
    CampFeatureKit const& lower = kits[lowerIdx];
    CampFeatureKit const& upper = kits[upperIdx];
    bool const direct = lower.isCreature
        ? (upper.replacesNpc != 0 && upper.replacesNpc == lower.entry)
        : (lower.entry != 0 && (upper.replaces[0] == lower.entry || upper.replaces[1] == lower.entry));
    if (direct)
        return true;
    for (size_t mid = 0; mid < kits.size(); ++mid)
    {
        if (mid == lowerIdx || mid == upperIdx)
            continue;
        CampFeatureKit const& m = kits[mid];
        bool const upperReplacesMid = m.isCreature
            ? (upper.replacesNpc != 0 && upper.replacesNpc == m.entry)
            : (m.entry != 0 && (upper.replaces[0] == m.entry || upper.replaces[1] == m.entry));
        if (upperReplacesMid && CampFeatureTransitivelyReplacedBy(kits, lowerIdx, mid, uint8_t(depth + 1)))
            return true;
    }
    return false;
}

// One-line summary of what a bot brings to a camp: best campfire (from Cooking) and the highest-tier camp feature(s) it
// can place in each upgrade chain, e.g. "Journeyman fire · Molten Foundry T3". Empty when the bot has neither.
template <typename SkillRankFn>
inline std::string FormatBotCampSummary(std::vector<CampFireKit> const& fireKits,
    std::vector<CampFeatureKit> const& featureKits, SkillRankFn skillRank, uint64_t raceBit)
{
    std::string fireLabel;
    if (!fireKits.empty())
    {
        uint32_t const cookingSkill = fireKits.front().skillId;
        int const bestFire = PickBestFireKit(fireKits, cookingSkill, skillRank(cookingSkill));
        if (bestFire >= 0)
            fireLabel = CampFireLabel(fireKits[size_t(bestFire)].placementSpell);
    }

    std::vector<size_t> qualified;
    for (size_t i = 0; i < featureKits.size(); ++i)
    {
        CampFeatureKit const& kit = featureKits[i];
        if (!kit.placementSpell || !kit.itemId || !kit.entry || !kit.skillId || kit.name.empty())
            continue;
        if (kit.raceMask && raceBit && !(kit.raceMask & raceBit))
            continue;
        uint32_t const rank = skillRank(kit.skillId);
        if (rank == 0 || rank < kit.requiredRank)
            continue;
        qualified.push_back(i);
    }

    std::vector<size_t> top;
    for (size_t i : qualified)
    {
        bool superseded = false;
        for (size_t j : qualified)
        {
            if (CampFeatureTransitivelyReplacedBy(featureKits, i, j))
            {
                superseded = true;
                break;
            }
        }
        if (!superseded)
            top.push_back(i);
    }

    std::sort(top.begin(), top.end(), [&](size_t a, size_t b)
    {
        if (featureKits[a].skillId != featureKits[b].skillId)
            return featureKits[a].skillId < featureKits[b].skillId;
        if (featureKits[a].requiredRank != featureKits[b].requiredRank)
            return featureKits[a].requiredRank > featureKits[b].requiredRank;
        return featureKits[a].name < featureKits[b].name;
    });

    std::string features;
    for (size_t idx : top)
    {
        if (!features.empty())
            features += " / ";
        features += featureKits[idx].name;
        if (CampFeatureInChain(featureKits, idx))
            features += " T" + std::to_string(CampFeatureTier(featureKits, idx));
    }

    if (fireLabel.empty())
        return features;
    if (features.empty())
        return fireLabel;
    return fireLabel + " \xC2\xB7 " + features;
}

inline bool CampFeatureReplacesEntry(CampFeatureKit const& kit, uint32_t entry, bool isCreature)
{
    if (!entry)
        return false;
    if (isCreature)
        return kit.replacesNpc == entry;
    return kit.replaces[0] == entry || kit.replaces[1] == entry;
}

// What stands at the fire: the feature entries within reach (gameobjects and creatures apart), how many count against the
// fire's limit, and the limit (0: a fire of the world, no limit).
struct CampFeatureFacts
{
    std::vector<uint32_t> objects;
    std::vector<uint32_t> creatures;
    uint32_t placed = 0;
    uint32_t limit = 0;
};

enum class CampFeatureVerdict : uint8_t
{
    Place = 0,
    NoSkill = 1,       // no feature the bot's skills reach
    NothingNew = 2,    // every feature it could place is there already (or an upgrade of it is)
    NoFreeSlot = 3,    // something new, but the fire is full and nothing of it can be replaced
};

struct CampFeaturePick
{
    CampFeatureVerdict verdict = CampFeatureVerdict::NoSkill;
    int index = -1;
    bool replaces = false;
};

inline bool CampFeatureHas(std::vector<uint32_t> const& entries, uint32_t entry)
{
    for (uint32_t e : entries)
        if (e == entry)
            return true;
    return false;
}

inline bool CampFeaturePresent(CampFeatureFacts const& facts, uint32_t entry, bool isCreature)
{
    return CampFeatureHas(isCreature ? facts.creatures : facts.objects, entry);
}

// The feature a bot adds to the camp: the highest rank it reaches among those missing there. A feature already standing
// adds nothing, nor does one that a standing feature was placed over (its upgrade gives the buff). One that replaces a
// standing feature needs no free slot; any other needs the fire's limit not reached. `skillRank(skillId)` answers the
// bot's rank (0 = not learned).
template <typename SkillRankFn>
inline CampFeaturePick PickCampFeature(std::vector<CampFeatureKit> const& kits, SkillRankFn skillRank, uint64_t raceBit,
    CampFeatureFacts const& facts)
{
    CampFeaturePick out;
    bool anyReachable = false;
    bool anyNew = false;
    for (size_t i = 0; i < kits.size(); ++i)
    {
        CampFeatureKit const& kit = kits[i];
        if (!kit.placementSpell || !kit.itemId || !kit.entry || !kit.skillId)
            continue;
        if (kit.raceMask && raceBit && !(kit.raceMask & raceBit))
            continue;
        uint32_t const rank = skillRank(kit.skillId);
        if (rank == 0 || rank < kit.requiredRank)
            continue;
        anyReachable = true;
        if (CampFeaturePresent(facts, kit.entry, kit.isCreature))
            continue;
        bool upgradeStands = false;
        for (CampFeatureKit const& other : kits)
            if (&other != &kit && CampFeatureReplacesEntry(other, kit.entry, kit.isCreature) &&
                CampFeaturePresent(facts, other.entry, other.isCreature))
                upgradeStands = true;
        if (upgradeStands)
            continue;
        anyNew = true;
        bool const replaces = CampFeaturePresent(facts, kit.replaces[0], false) ||
            CampFeaturePresent(facts, kit.replaces[1], false) || CampFeaturePresent(facts, kit.replacesNpc, true);
        if (!replaces && facts.limit && facts.placed >= facts.limit)
            continue;
        bool better = out.index < 0 || kit.requiredRank > kits[size_t(out.index)].requiredRank ||
            (kit.requiredRank == kits[size_t(out.index)].requiredRank && replaces && !out.replaces);
        if (better)
        {
            out.index = int(i);
            out.replaces = replaces;
        }
    }
    if (out.index >= 0)
        out.verdict = CampFeatureVerdict::Place;
    else if (!anyReachable)
        out.verdict = CampFeatureVerdict::NoSkill;
    else if (!anyNew)
        out.verdict = CampFeatureVerdict::NothingNew;
    else
        out.verdict = CampFeatureVerdict::NoFreeSlot;
    return out;
}

inline bool CampFeatureNameIs(std::string const& name, std::string const& wanted)
{
    if (name.empty() || name.size() != wanted.size())
        return false;
    for (size_t i = 0; i < name.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(name[i])) != std::tolower(static_cast<unsigned char>(wanted[i])))
            return false;
    return true;
}

// The feature the player chose for this bot by name, under the same rules as the bot's own pick. NoSkill when the bot cannot
// place a feature of that name.
template <typename SkillRankFn>
inline CampFeaturePick PickNamedCampFeature(std::vector<CampFeatureKit> const& kits, SkillRankFn skillRank, uint64_t raceBit,
    CampFeatureFacts const& facts, std::string const& wanted)
{
    CampFeaturePick best;
    for (size_t i = 0; i < kits.size(); ++i)
    {
        if (!CampFeatureNameIs(kits[i].name, wanted))
            continue;
        // The whole list stays in view, so a standing upgrade of the feature still counts; only this one may be picked.
        std::vector<CampFeatureKit> only = kits;
        for (size_t j = 0; j < only.size(); ++j)
            if (j != i)
                only[j].placementSpell = 0;
        CampFeaturePick const pick = PickCampFeature(only, skillRank, raceBit, facts);
        if (pick.verdict == CampFeatureVerdict::Place)
            return pick;
        if (pick.verdict != CampFeatureVerdict::NoSkill)
            best = pick;
    }
    return best;
}

// Picks a horizontal distance in front of the caster so the 3D distance to (fx, fy, groundZ) fits inside [minRange, maxRange].
// When the height step alone would push the target outside maxRange, keeps the caster's Z and uses the midpoint of the range.
inline void AdjustFirePlaceOffset(float minRange, float maxRange, float dz, float& outHorizDist, float& outDz)
{
    float const mid = maxRange > 0.0f ? (minRange + maxRange) * 0.5f : 0.0f;
    outHorizDist = mid;
    outDz = dz;
    if (maxRange <= 0.0f)
        return;
    float const distSq = outHorizDist * outHorizDist + dz * dz;
    if (distSq <= maxRange * maxRange && distSq >= minRange * minRange)
        return;
    float const absDz = std::fabs(dz);
    if (absDz < maxRange - 0.1f && mid > absDz)
    {
        outHorizDist = std::sqrt(mid * mid - dz * dz);
        return;
    }
    outDz = 0.0f;
}

// Whole minutes left of a cooldown, rounded up, for the bot's short reply.
inline uint32_t CampCooldownMinutes(uint32_t leftMs)
{
    return (leftMs + 59999u) / 60000u;
}

// The bot that lights the party's fire: the highest Cooking rank among those that have a fire kit and no fire cooldown.
// -1 when none.
inline int PickPartyFireLighter(std::vector<uint32_t> const& cookingRanks, std::vector<bool> const& canLight)
{
    int best = -1;
    for (size_t i = 0; i < cookingRanks.size() && i < canLight.size(); ++i)
        if (canLight[i] && (best < 0 || cookingRanks[i] > cookingRanks[size_t(best)]))
            best = int(i);
    return best;
}

inline bool IsCampFireSpell(uint32_t spellId)
{
    for (uint32_t id : CAMP_FIRE_SPELLS)
        if (id == spellId)
            return true;
    return false;
}

inline bool IsCampBlockedZone(uint32_t zoneId)
{
    switch (zoneId)
    {
        case 1519: // Stormwind City
        case 1637: // Orgrimmar
        case 1497: // Undercity
        case 1537: // Ironforge
        case 1657: // Darnassus
        case 1638: // Thunder Bluff
            return true;
        default:
            return false;
    }
}

inline bool IsCampNightHour(uint32_t hour0To23)
{
    return hour0To23 >= 21 || hour0To23 < 6;
}

inline uint32_t EffectiveCampChancePct(uint32_t dayChancePct, uint32_t nightChancePct, bool isNight)
{
    return isNight ? nightChancePct : dayChancePct;
}

inline bool CampRollPasses(uint32_t chancePct, uint32_t roll0To99)
{
    if (chancePct == 0)
        return false;
    if (chancePct >= 100)
        return true;
    return roll0To99 < chancePct;
}

inline bool IsBotEligibleForCamp(bool campEnabled,
                                 bool isAutonomousFreeBot,
                                 bool hasRealPlayerMaster,
                                 bool isHired,
                                 bool hasRealPlayerInGroup,
                                 uint32_t level,
                                 uint32_t minLevel,
                                 bool inDungeon,
                                 bool inBattleground)
{
    if (!campEnabled || !isAutonomousFreeBot)
        return false;
    if (hasRealPlayerMaster || isHired || hasRealPlayerInGroup)
        return false;
    if (level < minLevel)
        return false;
    if (inDungeon || inBattleground)
        return false;
    return true;
}

// The per-bot pause between two camps it lit. Millisecond clocks wrap, so the gap is taken as an unsigned difference.
inline bool IsCampCooldownOver(uint32_t nowMs, uint32_t lastCampEndMs, uint32_t cooldownMin)
{
    if (cooldownMin == 0 || lastCampEndMs == 0)
        return true;
    return uint32_t(nowMs - lastCampEndMs) >= cooldownMin * 60u * 1000u;
}

struct CampPlaceFacts
{
    bool eligible = false;
    bool inWater = false;
    bool outdoors = true;
    bool blockedZone = false;
};

inline bool CampPlaceOk(CampPlaceFacts const& place)
{
    return place.eligible && !place.inWater && place.outdoors && !place.blockedZone;
}

// Light a fire at a spot: nobody's fire there yet, the bot can light one now and the roll passes.
inline bool ShouldLightCampAtSpot(CampPlaceFacts const& place,
                                  bool fireNearSpot,
                                  bool hasFireKit,
                                  bool fireSpellReady,
                                  bool cooldownOver,
                                  uint32_t chancePct,
                                  uint32_t roll0To99)
{
    if (!CampPlaceOk(place) || fireNearSpot || !hasFireKit || !fireSpellReady || !cooldownOver)
        return false;
    return CampRollPasses(chancePct, roll0To99);
}

// Sit down at a fire someone else lit (a bot, a player or the world): one full rest must fit before it goes out, and a
// bot that still carries the last camp's buffs walks on.
inline bool ShouldJoinCamp(CampPlaceFacts const& place,
                           bool hasCampBenefits,
                           bool fireUnlimited,
                           uint32_t fireLeftSec,
                           uint32_t joinChancePct,
                           uint32_t roll0To99)
{
    if (!CampPlaceOk(place) || hasCampBenefits)
        return false;
    if (!fireUnlimited && fireLeftSec < CAMP_JOIN_MIN_FIRE_LEFT_SEC)
        return false;
    return CampRollPasses(joinChancePct, roll0To99);
}

// A fire on the road: only with the switch on, for a bot that already sat down to eat or drink, outdoors, away from towns
// and hostile creatures.
inline bool ShouldStartRoadsideCamp(bool roadsideEnabled,
                                    CampPlaceFacts const& place,
                                    bool sitting,
                                    bool inRestArea,
                                    bool hostileNear,
                                    bool hasFireKit,
                                    bool fireSpellReady,
                                    bool cooldownOver,
                                    uint32_t chancePct,
                                    uint32_t roll0To99)
{
    if (!roadsideEnabled || !CampPlaceOk(place) || !sitting || inRestArea || hostileNear)
        return false;
    if (!hasFireKit || !fireSpellReady || !cooldownOver)
        return false;
    return CampRollPasses(chancePct, roll0To99);
}

inline uint32_t ComputeJoinSitDurationMs(uint32_t minSec, uint32_t maxSec, uint32_t roll)
{
    if (minSec < CAMP_JOIN_MIN_FIRE_LEFT_SEC)
        minSec = CAMP_JOIN_MIN_FIRE_LEFT_SEC;
    if (maxSec <= minSec)
        return minSec * 1000;
    uint32_t const span = maxSec - minSec + 1;
    return (minSec + (roll % span)) * 1000;
}

// A camp lasts no longer than its fire.
inline uint32_t ClampStayToFireMs(uint32_t stayMs, bool fireUnlimited, uint32_t fireLeftSec)
{
    if (fireUnlimited)
        return stayMs;
    uint64_t const fireLeftMs = uint64_t(fireLeftSec) * 1000u;
    return stayMs < fireLeftMs ? stayMs : uint32_t(fireLeftMs);
}

inline bool HasCampMoveTimedOut(uint64_t elapsedMs, uint64_t timeoutMs)
{
    return elapsedMs >= timeoutMs;
}

inline bool ShouldFinishCampMove(float dist2d, float arrivalRangeYd, uint64_t elapsedMs, uint64_t timeoutMs)
{
    return dist2d <= arrivalRangeYd || HasCampMoveTimedOut(elapsedMs, timeoutMs);
}

enum class CampCastWaitResult : uint8_t
{
    Wait = 0,
    Complete = 1,
    Failed = 2
};

// After the cast: the fire is there (done), the cast still runs (wait), or neither (failed, or timed out).
inline CampCastWaitResult EvaluateFireCastWait(bool isCasting, bool fireFound, uint64_t elapsedMs, uint64_t timeoutMs)
{
    if (fireFound)
        return CampCastWaitResult::Complete;
    if (elapsedMs >= timeoutMs)
        return CampCastWaitResult::Failed;
    if (isCasting)
        return CampCastWaitResult::Wait;
    // The object can appear a tick after the cast ends.
    return elapsedMs < 1500 ? CampCastWaitResult::Wait : CampCastWaitResult::Failed;
}

struct CampPoint
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float o = 0.0f;
};

// A seat on a ring round the fire at `angle`, facing it.
inline CampPoint ComputeSeatPoint(float fireX, float fireY, float fireZ, float angle, float radiusYd)
{
    float const sx = fireX + radiusYd * std::cos(angle);
    float const sy = fireY + radiusYd * std::sin(angle);
    return { sx, sy, fireZ, std::atan2(fireY - sy, fireX - sx) };
}

inline bool IsCampTerrainLevel(float aZ, float bZ, float maxDiffYd = CAMP_MAX_SLOPE_Z_DIFF_YD)
{
    return std::fabs(aZ - bZ) <= maxDiffYd;
}

inline bool ShouldAbandonCamp(bool inCombat,
                              bool isAlive,
                              bool eligible,
                              bool sameMap,
                              uint64_t elapsedMs,
                              uint64_t stayCapMs,
                              bool fireGone)
{
    if (inCombat || !isAlive || !eligible || !sameMap || fireGone)
        return true;
    return stayCapMs > 0 && elapsedMs >= stayCapMs;
}

// One-shot emotes a seated bot can play without standing up (standing would end the core's rest).
inline uint32_t PickSeatedCampEmote(uint32_t roll)
{
    static constexpr uint32_t kEmotes[] = { 1 /*talk*/, 7 /*eat*/, 11 /*laugh*/, 7 /*eat*/, 6 /*question*/ };
    return kEmotes[roll % (sizeof(kEmotes) / sizeof(kEmotes[0]))];
}

inline bool ShouldGreetPlayerAtCamp(uint32_t nowMs,
                                    uint32_t lastBotGreetMs,
                                    uint32_t lastPlayerGreetMs,
                                    uint32_t cooldownMs)
{
    if (lastBotGreetMs != 0 && (nowMs - lastBotGreetMs) < cooldownMs)
        return false;
    if (lastPlayerGreetMs != 0 && (nowMs - lastPlayerGreetMs) < cooldownMs)
        return false;
    return true;
}

inline bool ShouldSayCampLine(uint32_t greetChancePct, uint32_t roll0To99)
{
    return CampRollPasses(greetChancePct, roll0To99);
}

inline char const* PickCampGreetingLine(uint32_t roll)
{
    static char const* const kLines[] = {
        "Sit down, the fire's still warm.",
        "Care to share the campfire, traveler?",
        "Long road ahead. Good spot to catch your breath.",
        "Pull up a spot by the fire if you need a rest.",
        "Quiet out here. Stay a while."
    };
    constexpr uint32_t count = sizeof(kLines) / sizeof(kLines[0]);
    return kLines[roll % count];
}

struct CampSpotCoord
{
    uint32_t id = 0;
    uint32_t map = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline int PickNearestCampSpotIndex(uint32_t mapId,
                                    float botX,
                                    float botY,
                                    float botZ,
                                    float maxRangeYd,
                                    std::vector<CampSpotCoord> const& spots)
{
    float bestDistSq = maxRangeYd * maxRangeYd;
    int bestIdx = -1;
    for (size_t i = 0; i < spots.size(); ++i)
    {
        CampSpotCoord const& s = spots[i];
        if (s.map != mapId)
            continue;
        float const dx = s.x - botX;
        float const dy = s.y - botY;
        float const dz = s.z - botZ;
        float const distSq = dx * dx + dy * dy + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

}  // namespace TortoiseBots
