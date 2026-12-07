#pragma once

// The core-free half of `.tb gearup`: the role, the role stat weights and the slot choice. The handler (host/TbGearup.cpp) reads the
// item facts from the core's templates and calls in here; tested standalone by forever/tools/test_gearup_pure.cpp.
//
// The item pool is the module's existing bot gear index (host/gear/TbGearGen.cpp, `gear::SlotCandidates`), and the class/level rules are
// the same `ai::CandidateFitsSlotPolicy` the gear passes use. This file adds only what a test kit needs: the role weights (stats, tank
// armour, weapon damage, a caster weapon's implicit power), the blue-before-green quality order and the item-level/item-id tie-breaks, so
// the same character, level and role always get the same piece.

#include "ai/playerbot/policy/item/GearSetPolicy.h"
#include "runtime/GearEffectiveLevelPolicy.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace TortoiseBots
{
namespace gearup
{

enum class Role : uint8_t
{
    None = 0,
    Tank,
    Healer,
    Melee,
    Caster,
};

// The ItemModType ids the weights read (ItemTemplate.h). Numeric so this header needs no core include.
enum StatType : uint8_t
{
    StatAgility = 3,
    StatStrength = 4,
    StatIntellect = 5,
    StatSpirit = 6,
    StatStamina = 7,
    StatDefense = 12,
    StatDodge = 13,
    StatParry = 14,
    StatBlock = 15,
    StatHitSpell = 18,
    StatCritSpell = 21,
    StatHit = 31,
    StatCrit = 32,
    StatExpertise = 37,
    StatAttackPower = 38,
    StatSpellHealing = 41,
    StatSpellDamage = 42,
    StatManaRegen = 43,
    StatArmorPenetration = 44,
    StatSpellPower = 45,
};

inline constexpr uint32_t kMaxItemStats = 10;   // MAX_ITEM_PROTO_STATS
inline constexpr uint8_t kQualityUncommon = 2;  // ITEM_QUALITY_UNCOMMON
inline constexpr uint8_t kQualityRare = 3;      // ITEM_QUALITY_RARE

inline char const* RoleName(Role role)
{
    switch (role)
    {
    case Role::Tank: return "tank";
    case Role::Healer: return "healer";
    case Role::Melee: return "melee";
    case Role::Caster: return "caster";
    default: return "none";
    }
}

inline std::string LowerWord(std::string_view text)
{
    std::string out(text);
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// tank | healer | melee | caster, with the words a test driver is likely to type as aliases.
inline bool ParseRole(std::string_view word, Role& role)
{
    std::string const w = LowerWord(word);
    if (w == "tank" || w == "prot" || w == "protection")
        role = Role::Tank;
    else if (w == "healer" || w == "heal" || w == "healing" || w == "resto")
        role = Role::Healer;
    else if (w == "melee" || w == "dps" || w == "physical")
        role = Role::Melee;
    else if (w == "caster" || w == "spell" || w == "ranged")
        role = Role::Caster;
    else
        return false;
    return true;
}

// The class's usual kit when the command names no role.
inline Role DefaultRole(uint8_t playerClass)
{
    switch (playerClass)
    {
    case 5:  // Priest
    case 8:  // Mage
    case 9:  // Warlock
    case 11: // Druid
        return Role::Caster;
    case 1:  // Warrior
    case 2:  // Paladin
    case 3:  // Hunter
    case 4:  // Rogue
    case 7:  // Shaman
        return Role::Melee;
    default:
        return Role::Melee;
    }
}

// The canonical spec the PROFICIENCY rules are read under for this class and role (ai::CanonicalSpecName words). The spec decides which
// armour subclass the character may wear at its level and which weapons and off-hand (shield, frill, second one-hander) fit the role.
inline std::string_view SpecForRole(uint8_t playerClass, Role role)
{
    switch (playerClass)
    {
    case 1: // Warrior
        return role == Role::Tank ? "prot" : "arms";
    case 2: // Paladin
        if (role == Role::Tank) return "prot";
        if (role == Role::Healer || role == Role::Caster) return "holy";
        return "retrib";
    case 3: // Hunter
        return "marks";
    case 4: // Rogue
        return "combat";
    case 5: // Priest
        if (role == Role::Healer) return "holy";
        if (role == Role::Caster) return "shadow";
        return "disc";
    case 7: // Shaman
        if (role == Role::Tank) return "shamantank";
        if (role == Role::Healer) return "resto";
        if (role == Role::Caster) return "elem";
        return "enhance";
    case 8: // Mage
        return "frost";
    case 9: // Warlock
        return "afflic";
    case 11: // Druid
        if (role == Role::Tank) return "feraltank";
        if (role == Role::Healer) return "resto";
        if (role == Role::Caster) return "balance";
        return "feraldps";
    default:
        return "";
    }
}

// The item facts the scorer reads: armour, weapon DPS, the core's implicit caster power and at most ten (ItemModType, value) pairs.
struct ItemFacts
{
    struct Stat
    {
        uint8_t type = 0;
        int32_t value = 0;
    };

    uint32_t armour = 0;
    uint32_t weaponDps = 0;
    // ItemTemplate::GetClassicCasterPower, the tooltip's implicit spell power or healing (and its third as spell damage).
    int32_t spellPower = 0;
    int32_t spellHealing = 0;
    int32_t spellDamage = 0;
    uint8_t statCount = 0;
    std::array<Stat, kMaxItemStats> stats{};

    void Add(uint8_t type, int32_t value)
    {
        if (statCount < kMaxItemStats)
            stats[statCount++] = { type, value };
    }
};

// One point of a stat is worth this under the role. A stat the role does not value scores 0.
inline int32_t StatWeight(Role role, uint8_t type)
{
    switch (role)
    {
    case Role::Tank:
        switch (type)
        {
        case StatStamina: return 10;
        case StatDefense: return 8;
        case StatDodge: return 6;
        case StatParry: return 6;
        case StatBlock: return 5;
        case StatAgility: return 2;
        case StatStrength: return 2;
        case StatHit: return 2;
        case StatExpertise: return 1;
        default: return 0;
        }
    case Role::Healer:
        switch (type)
        {
        case StatIntellect: return 8;
        case StatSpirit: return 6;
        case StatSpellPower: return 6;
        case StatSpellHealing: return 6;
        case StatManaRegen: return 2;
        case StatCritSpell: return 2;
        case StatStamina: return 1;
        default: return 0;
        }
    case Role::Melee:
        switch (type)
        {
        case StatStrength: return 8;
        case StatAgility: return 6;
        case StatAttackPower: return 2;
        case StatHit: return 5;
        case StatCrit: return 5;
        case StatExpertise: return 3;
        case StatArmorPenetration: return 2;
        case StatStamina: return 1;
        default: return 0;
        }
    case Role::Caster:
        switch (type)
        {
        case StatIntellect: return 8;
        case StatSpellPower: return 6;
        case StatSpellDamage: return 6;
        case StatHitSpell: return 6;
        case StatCritSpell: return 6;
        case StatSpirit: return 3;
        case StatManaRegen: return 2;
        case StatStamina: return 1;
        default: return 0;
        }
    default:
        return 0;
    }
}

// One point of weapon DPS is worth this under the role. Without the term a weapon whose template carries no stat pair (many
// random-stat and vendor greens) scores 0 whatever its damage, and the item-id tie-break then picks the lowest id.
inline int32_t DpsWeight(Role role)
{
    switch (role)
    {
    case Role::Melee: return 4;   // a melee's damage tier is its main upgrade
    case Role::Tank: return 2;    // threat, below the stamina and avoidance kit
    case Role::Healer: return 1;
    case Role::Caster: return 1;  // a wand or staff still hits
    default: return 0;
    }
}

inline int32_t ScoreItem(ItemFacts const& facts, Role role)
{
    int32_t score = 0;
    for (uint8_t i = 0; i < facts.statCount && i < kMaxItemStats; ++i)
        score += facts.stats[i].value * StatWeight(role, facts.stats[i].type);
    // Armour is the tank's own stat; a tenth of it keeps it beside the stat weights instead of drowning them.
    if (role == Role::Tank)
        score += int32_t((facts.armour * 3) / 10);
    score += int32_t(facts.weaponDps) * DpsWeight(role);
    // The core applies a flagged weapon's implicit caster power on equip; the role's spell weights read it like a stat line.
    score += facts.spellPower * StatWeight(role, StatSpellPower);
    score += facts.spellHealing * StatWeight(role, StatSpellHealing);
    score += facts.spellDamage * StatWeight(role, StatSpellDamage);
    return score;
}

// One candidate as the handler read it from the core's template and the gear index.
struct Candidate
{
    uint32_t itemId = 0;
    uint32_t requiredExpansion = 0;
    uint32_t randomBonusListTemplateId = 0;
    uint32_t allowableClass = 0xFFFFFFFFu;
    uint16_t itemLevel = 0;
    uint8_t requiredLevel = 0;
    uint8_t quality = 0;
    uint8_t inventoryType = 0;
    uint8_t itemClass = 0;
    uint8_t subClass = 0;
    int32_t score = 0;
};

struct Context
{
    uint8_t playerClass = 0;
    Role role = Role::None;
    uint32_t level = 0;
    uint8_t slot = 0;
    bool canDualWield = false;
    bool mainHandIsTwoHanded = false;
};

inline bool LevelAllows(Candidate const& candidate, uint32_t level)
{
    return TortoiseBots::GearEffectiveRequiredLevel(candidate.requiredLevel, candidate.itemLevel) <= level;
}

// The command draws only from blue and green: a rare is preferred, an uncommon is the fallback.
inline bool QualityAllowed(uint8_t quality)
{
    return quality == kQualityUncommon || quality == kQualityRare;
}

// The armour types a class can wear at all at its level, not only the top one its spec prefers. The gear passes read the spec's own type
// (a feral druid is given leather); the test kit also fills a slot from a lower type the class can still wear, so a level band in which
// the top type has no blue or green item at all (a low-level leather helm) still gets a piece instead of an empty slot.
inline bool ClassCanWearAnyArmorSubClass(uint8_t playerClass, std::string_view specName, uint32_t level, uint8_t slot, uint8_t subClass)
{
    if (slot == 14) // CLOAK
        return subClass == 1; // CLOTH
    if (slot == 1 || slot == 10 || slot == 11 || slot == 12 || slot == 13) // NECK / FINGER / TRINKET
        return subClass == 0; // MISC
    if (slot == 16 && subClass == 6) // SHIELD
        return playerClass == 1 || playerClass == 2 || playerClass == 7;
    if (slot == 16) // HOLDABLE (frill offhand), never for a tank-shield spec
        return !ai::IsTankShieldSpec(playerClass, specName) && subClass == 0;
    if (slot == 17) // RELIC
    {
        if (playerClass == 2) return subClass == 7;  // LIBRAM
        if (playerClass == 11) return subClass == 8; // IDOL
        if (playerClass == 7) return subClass == 9;  // TOTEM
        return false;
    }

    switch (playerClass)
    {
    case 1: // Warrior
    case 2: // Paladin
        return subClass == 1 || subClass == 2 || subClass == 3 || (level >= 40 && subClass == 4);
    case 3: // Hunter
        return subClass == 1 || subClass == 2 || (level >= 40 && subClass == 3);
    case 4: // Rogue
    case 11: // Druid
        return subClass == 1 || subClass == 2;
    case 5: // Priest
    case 8: // Mage
    case 9: // Warlock
        return subClass == 1;
    case 7: // Shaman
        return subClass == 1 || subClass == 2 || (level >= 40 && subClass == 3);
    default:
        return false;
    }
}

// The lower armour type a slot may fall back to: every same checks `ai::CandidateFitsSlotPolicy` makes before the subclass gate, then the
// wider worn-type rule above. Read only when the spec's own type has no candidate for the slot.
inline bool ArmorFallbackFits(Candidate const& candidate, Context const& context)
{
    if (candidate.itemClass != 4) // ITEM_CLASS_ARMOR
        return false;
    if (context.slot == 16 && context.mainHandIsTwoHanded)
        return false;
    if (!ai::IsClassicItemCandidate(candidate.itemId, candidate.requiredExpansion, candidate.quality, candidate.randomBonusListTemplateId))
        return false;
    if (candidate.quality > kQualityRare)
        return false;
    ai::GearLevelBracket const bracket = ai::LevelBracketForLevel(context.level);
    if (TortoiseBots::GearEffectiveRequiredLevel(candidate.requiredLevel, candidate.itemLevel) > bracket.maxRequiredLevel)
        return false;
    if (candidate.itemLevel < bracket.minItemLevel || candidate.itemLevel > bracket.maxItemLevel)
        return false;
    if (candidate.allowableClass != 0 && (candidate.allowableClass & (1u << (context.playerClass - 1))) == 0)
        return false;
    if (!ai::InventoryTypeFitsSlot(candidate.inventoryType, context.slot))
        return false;
    return ClassCanWearAnyArmorSubClass(context.playerClass, SpecForRole(context.playerClass, context.role),
        context.level, context.slot, candidate.subClass);
}

// The class/level/role gate: the same policy the gear passes read (armour subclass, weapon subclass, shield, two-hand and off-hand rules).
// `armorFallback` widens only the armour subclass, for a slot the strict gate left without a candidate.
inline bool Eligible(Candidate const& candidate, Context const& context, bool armorFallback = false)
{
    if (!QualityAllowed(candidate.quality))
        return false;
    if (!LevelAllows(candidate, context.level))
        return false;

    ai::GearItemCandidate policy;
    policy.itemId = candidate.itemId;
    policy.requiredExpansion = candidate.requiredExpansion;
    policy.randomBonusListTemplateId = candidate.randomBonusListTemplateId;
    policy.allowableClass = candidate.allowableClass;
    policy.itemLevel = candidate.itemLevel;
    policy.requiredLevel = candidate.requiredLevel;
    policy.quality = candidate.quality;
    policy.inventoryType = candidate.inventoryType;
    policy.itemClass = candidate.itemClass;
    policy.subClass = candidate.subClass;
    policy.score = candidate.score;

    if (ai::CandidateFitsSlotPolicy(policy, context.playerClass, SpecForRole(context.playerClass, context.role),
        context.level, context.slot, kQualityRare, context.canDualWield, context.mainHandIsTwoHanded))
        return true;
    return armorFallback && ArmorFallbackFits(candidate, context);
}

// The order the command picks by: blue before green, then the role score, then the higher item level, then the lower item id
// (deterministic).
inline bool Preferred(Candidate const& candidate, Candidate const& other)
{
    if (candidate.quality != other.quality)
        return candidate.quality > other.quality;
    if (candidate.score != other.score)
        return candidate.score > other.score;
    if (candidate.itemLevel != other.itemLevel)
        return candidate.itemLevel > other.itemLevel;
    return candidate.itemId < other.itemId;
}

// Whether the equip swap moves the worn off hand into the bags: only a two-hander onto the main hand, and only when Titan Grip
// cannot keep the pair (the core mails the off hand when it finds no room). Numbers so this header needs no core include.
inline bool OffhandMovesForSwap(uint8_t slot, uint8_t inventoryType, bool titanGrip)
{
    return slot == 15 /* EQUIPMENT_SLOT_MAINHAND */ && inventoryType == 17 /* INVTYPE_2HWEAPON */ && !titanGrip;
}

// A slot's final piece is reserved for the rest of the run, equipped or kept: the paired slot must not grant a second copy of a
// piece already worn (a rerun of an unchanged character then makes no change).
inline void ReserveSlot(uint32_t itemId, std::vector<uint32_t>& picked)
{
    if (itemId && std::find(picked.begin(), picked.end(), itemId) == picked.end())
        picked.push_back(itemId);
}

// The other slot of a pair (two rings, two trinkets), or 255 for a single-slot position. Numbers so this header needs no core include.
inline uint8_t PairedSlot(uint8_t slot)
{
    switch (slot)
    {
    case 10: return 11; // FINGER1 <-> FINGER2
    case 11: return 10;
    case 12: return 13; // TRINKET1 <-> TRINKET2
    case 13: return 12;
    default: return 255;
    }
}

// Whether granting this candidate into the slot would duplicate the piece worn in its pair. A non-unique ring or trinket the core lets
// the character wear twice would otherwise be granted again and displace the piece already worn in the other slot.
inline bool DuplicatesPairedSlot(uint32_t candidateId, uint32_t wornHereId, uint32_t wornPairedId)
{
    return candidateId != 0 && candidateId == wornPairedId && candidateId != wornHereId;
}

// Whether a worn piece gives way: the same role score, then the higher item level. An equal piece stays, which is the "only empty or
// worse slots" rule (the id tie-break is for choosing between candidates, not for churning equal gear). Quality is deliberately not
// a gate: a high-level green is not swapped for a low-level blue.
inline bool Replaces(Candidate const& candidate, Candidate const& worn)
{
    if (candidate.score != worn.score)
        return candidate.score > worn.score;
    return candidate.itemLevel > worn.itemLevel;
}

// The pieces a slot may still grant, in the order the handler walks them. With a worn piece only the candidates that beat it stay,
// whatever the mode: `replace` ranks the whole pool, so the worn piece (usually the best or second best) and every weaker piece are
// in the list, and granting one of those would equip a downgrade and destroy the better piece the swap displaced. An empty slot
// keeps the whole list.
inline std::vector<Candidate> GrantableAttempts(std::vector<Candidate> attempts, Candidate const* worn)
{
    if (worn)
        attempts.erase(std::remove_if(attempts.begin(), attempts.end(),
            [worn](Candidate const& candidate) { return !Replaces(candidate, *worn); }), attempts.end());
    return attempts;
}

// Whether granting a two-hander onto the main hand improves the worn weapon setup: it also takes the off hand, so without `replace`
// it must beat the worn main hand and the worn off hand together (no worn main hand scores 0). The two scores add because they are the
// same role value per slot.
inline bool TwoHandBeatsPair(int32_t candidateScore, int32_t wornMainScore, int32_t wornOffhandScore)
{
    return candidateScore > wornMainScore + wornOffhandScore;
}

// The best item id for the slot, or 0 when the pool holds nothing usable. A worn piece passed in restricts the pool to pieces that
// replace it (the same rule as Replaces), so a weaker rare cannot hide an uncommon that would improve the slot.
inline uint32_t ChooseBest(std::vector<Candidate> const& pool, Context const& context, Candidate const* worn = nullptr)
{
    Candidate const* best = nullptr;
    for (Candidate const& candidate : pool)
    {
        if (!Eligible(candidate, context))
            continue;
        if (worn && !Replaces(candidate, *worn))
            continue;
        if (!best || Preferred(candidate, *best))
            best = &candidate;
    }
    return best ? best->itemId : 0;
}

// Whether the piece `.tb gearup <character> ... replace` swapped off the body is destroyed (it goes to the bags otherwise). The handler reads
// the facts from the core:
//   replaceAsked:   the command said `replace` (a plain upgrade keeps the piece it displaces, as before);
//   hostBot:        the target is a host bot (the test kit's TB-1 gate; another real player's character is refused before this);
//   senderIsTarget: the target is the sender's own character, a real player's, so it keeps its gear;
//   playerOwned:    an owner's alt, a hired companion or a claimed bot: a real player's bot keeps its gear, soulbound or not;
//   questItem:      a quest item, or an item an active quest requires (TbReplacePure.h IsQuestItem): never destroyed;
//   accountAllowed: the character's account is a pool account (TBPOOL<nnnn>) or a test account that TortoiseBots.Create.TestAccounts names
//                   (the `.tb create` rule, world::CreateAccountAllowed). `.tb login` takes a character from ANY account, so a real player's
//                   alt that a GM logs in is not a test or run bot and keeps its gear.
// Soulbound is not a fact here: a soulbound piece on a test bot is destroyed as well.
inline bool DestroysReplacedPiece(bool replaceAsked, bool hostBot, bool senderIsTarget, bool playerOwned, bool questItem, bool accountAllowed)
{
    return replaceAsked && hostBot && !senderIsTarget && !playerOwned && !questItem && accountAllowed;
}

} // namespace gearup
} // namespace TortoiseBots
