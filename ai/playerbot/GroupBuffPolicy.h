#pragma once

#include <cstdint>
#include <string>

// Pure decision rules for the group-buff port (issue #468): refresh a LONG
// buff shortly before it expires, and upgrade a single-target buff to its
// group variant when enough party members lack both. No core includes:
// callers in strategy/ translate game state into these plain inputs, so the
// rules stay testable in tools/test_group_buff_policy.cpp without the server.
//
// Donor: mod-playerbots GenericBuffUtils (BuffBelowRefreshTarget /
// HasEnoughSameMapMissingPlayersForGroupVariant / GroupVariantFor) plus the
// beforeDuration plumbing in GenericTriggers/GenericSpellActions. Adapted:
// the donor passes beforeDuration = 0 at every buff registration, so stock
// donor also only rebuffs on fall-off outside its out-of-combat force-rebuff
// pass; the window here is a named 15 s applied only to long buffs (max >=
// 5 min), so short combat buffs and combo finishers (Slice and Dice,
// Rupture) still run to expiry. Greater blessings stay out (donor
// GroupVariantFor excludes them too - coordinated by a separate system,
// here by the GreaterBlessing gates).

namespace ai
{
    // Ms before expiry at which a long buff counts as needing a refresh.
    // Donor scale for explicit windows is 5-10 s (pet/prot short buffs); 15 s
    // covers the buff trigger re-evaluation interval with margin.
    std::uint32_t const kBuffRefreshWindowMs = 15000;

    // Only long upkeep buffs (party buffs, armors, seals...) are refreshed
    // early. Short combat buffs and combo finishers (Slice and Dice 9-36 s,
    // Rupture 6-14 s, Holy Shield 10 s...) must run to expiry: a 15 s window
    // on a 12 s aura would keep its trigger permanently active and clip it.
    std::int32_t const kBuffRefreshMinMaxDurationMs = 5 * 60 * 1000;

    // Donor quorum: prefer singles until at least three living, in-world
    // group members on the bot's map lack both the single-target buff and
    // its group variant (requiredCount = 3, presence check on both).
    std::uint32_t const kGroupBuffMinMissing = 3;

    // True when the buff should be (re)cast: missing outright, or a LONG
    // buff expiring inside the refresh window. Durations are ms, matching
    // the Aura::GetAuraDuration()/GetAuraMaxDuration() units the gates read.
    // Permanent auras report <= 0 remaining and never count (donor
    // force-rebuff branch treats them the same way). Short auras (max
    // below the floor) only rebuff on fall-off, exactly as before #468.
    inline bool BuffNeedsRefresh(bool hasAura, std::int32_t remainingMs,
        std::int32_t maxDurationMs, std::uint32_t windowMs = kBuffRefreshWindowMs)
    {
        if (!hasAura)
            return true;
        if (remainingMs <= 0 || maxDurationMs < kBuffRefreshMinMaxDurationMs)
            return false;
        return std::uint32_t(remainingMs) < windowMs;
    }

    // Group variant of a single-target buff, or empty when there is none.
    // Greater blessings deliberately excluded (donor GroupVariantFor too):
    // vanilla 1.12 group buffs are Gift of the Wild, Arcane Brilliance,
    // Prayer of Fortitude / Spirit / Shadow Protection only.
    inline std::string GroupBuffVariantFor(std::string const& baseName)
    {
        if (baseName == "mark of the wild")
            return "gift of the wild";
        if (baseName == "arcane intellect")
            return "arcane brilliance";
        if (baseName == "power word: fortitude")
            return "prayer of fortitude";
        if (baseName == "divine spirit")
            return "prayer of spirit";
        if (baseName == "shadow protection")
            return "prayer of shadow protection";
        return std::string();
    }

    inline bool IsPrimaryPartyBuff(std::string const& spell)
    {
        return spell == "power word: fortitude" || spell == "prayer of fortitude" ||
            spell == "mark of the wild" || spell == "gift of the wild" ||
            spell == "arcane intellect" || spell == "arcane brilliance";
    }

    // True when (groupName, baseName) is a recognized upgrade pair: scopes
    // the quorum/reagent gates so unrecognized pairs (paladin greater
    // blessings, which the map above excludes) keep their existing
    // first-missing-member behavior untouched.
    inline bool IsGroupBuffUpgradePair(std::string const& groupName, std::string const& baseName)
    {
        return !baseName.empty() && GroupBuffVariantFor(baseName) == groupName;
    }

    // Buffs whose effect is a mana pool (more maximum mana, or spirit for a caster): only a unit that uses mana can carry them. The core refuses the cast on a rage,
    // energy or focus user (SPELL_FAILED_BAD_TARGETS), so a party search for "a member without the aura" must never return one: it would pick the same
    // warrior or rogue on every check, the cast would be refused each time and the members that DO use mana would be starved of the re-buff (Slice 8 live run:
    // 48 refused Arcane Intellect casts in 20 minutes). Rank-less names, as the buff actions and values spell them.
    inline bool BuffNeedsManaUser(std::string const& spell)
    {
        return spell == "arcane intellect" || spell == "arcane brilliance" || spell == "divine spirit" || spell == "prayer of spirit";
    }

    // A unit uses mana when its display power is mana AND it has a mana pool. Either one alone is not proof on every core: ForeverCore's display power is a
    // field the bot's own login sets, the pool is the class's own, so both are asked.
    inline bool UsesMana(bool displayPowerIsMana, std::uint32_t maxMana)
    {
        return displayPowerIsMana && maxMana > 0;
    }

    // Whether a unit may be a target of `spell`: any unit for an ordinary buff, a mana user for a mana buff.
    inline bool BuffTargetFits(std::string const& spell, bool displayPowerIsMana, std::uint32_t maxMana)
    {
        return !BuffNeedsManaUser(spell) || UsesMana(displayPowerIsMana, maxMana);
    }

    // Donor UpgradeToGroupIfAppropriate, quorum half: upgrade only when the
    // group variant is trained and stocked (every 1.12 group buff spends a
    // reagent: Wild Thornroot / Arcane Powder / candles) and at least
    // minMissing members lack both auras. No master gate: buffs are
    // autonomous upkeep with no explicit-order path to conflict with (donor
    // has none either); the mana floor, retry cooldown and claim registry
    // already protect the master's mana and GCDs.
    inline bool ShouldUpgradeToGroupBuff(bool knowsGroupSpell, bool hasReagents,
        std::uint32_t missingBothCount, std::uint32_t minMissing = kGroupBuffMinMissing)
    {
        if (!knowsGroupSpell || !hasReagents)
            return false;
        return missingBothCount >= minMissing;
    }

    // Mana percent an upkeep buff waits for before it is (re)cast. Charge
    // buffs (Inner Fire, shields, Shadowguard: spent by being hit, re-cast
    // at full price) use the higher floor. A bot with a real player master
    // buffs on the master's schedule - the master watches the bar and pulls
    // around it - so the floor drops: the healer veto (HealerManaPolicy,
    // mediumMana) still guards the actual heal casts, which is the reserve
    // that matters. Pool bots keep the conservative floor.
    std::uint8_t const kBuffMinManaPercent = 40;
    std::uint8_t const kChargeBuffMinManaPercent = 70;
    std::uint8_t const kHiredBuffMinManaPercent = 20;
    std::uint8_t const kHiredChargeBuffMinManaPercent = 40;

    inline std::uint8_t BuffManaFloor(bool isChargeBuff, bool hasRealPlayerMaster)
    {
        if (hasRealPlayerMaster)
            return isChargeBuff ? kHiredChargeBuffMinManaPercent : kHiredBuffMinManaPercent;
        return isChargeBuff ? kChargeBuffMinManaPercent : kBuffMinManaPercent;
    }

    // The upkeep rules (mana floor, retry window) are skipped only for a
    // real fight: the unit combat flag AND the combat engine. The non-combat
    // engine also runs while the flag is still set (the last mob is on the
    // tank but no longer counts as the bot's attacker, or the flag lags the
    // kill), and a holy priest used that window to spend its last mana on
    // party buffs instead of drinking (Uldaman run: 930 -> 138 of 3051).
    inline bool UpkeepBuffRulesApply(bool unitInCombat, bool combatEngine)
    {
        return !(unitInCombat && combatEngine);
    }

    // Fortitude first: the priest's other upkeep buffs, which tie with or follow her Fortitude rows and took the mana
    // it needed (class test priest-holy-fort-ooc).
    inline bool BuffFollowsFortitude(std::string const& action)
    {
        return action == "shadow protection" || action == "shadow protection on party" ||
            action == "prayer of shadow protection on party" || action == "divine spirit" ||
            action == "divine spirit on party" || action == "prayer of spirit on party" || action == "inner fire" ||
            action == "fear ward" || action == "touch of weakness" || action == "shadowguard";
    }

    // Out of combat, while somebody in reach lacks Fortitude: hold those buffs when the core allows the cast now and
    // the upkeep rules do too, or when the priest is under the drink start line and drinks for it next (the rules or
    // the mana itself are what stops it). A Fortitude the core refuses for another reason holds nothing.
    inline bool HoldBuffForFortitude(bool inCombat, bool missingInReach, bool possible, bool useful, bool manaShort,
        std::uint8_t manaPct, std::uint8_t drinkStartPct)
    {
        return !inCombat && missingInReach &&
            ((possible && useful) || (manaPct < drinkStartPct && (possible || manaShort)));
    }

    // The hold is bounded: a Fortitude that does not land must not keep the other buffs off. It ends 10 s after it
    // began (each landed Fortitude starts the 10 s again) or at the second refused cast, and none starts for 60 s.
    inline constexpr std::uint32_t FortitudeHoldMs = 10000;
    inline constexpr std::uint32_t FortitudeHoldRetryMs = 60000;
    inline constexpr std::int32_t FortitudeHoldRefusals = 2;

    struct FortitudeHold
    {
        bool holding = false;
        bool released = false;
        std::uint32_t beganMs = 0;
        std::uint32_t askedMs = 0;
        std::uint32_t releasedMs = 0;

        // `refused` counts the Fortitude casts refused since it was last cleared here; `landedMs` is the last one
        // that went out, 0 for none. Returns whether the other buffs are held now.
        bool Update(bool wanted, std::uint32_t nowMs, std::uint32_t landedMs, std::int32_t& refused)
        {
            if (released && nowMs - releasedMs < FortitudeHoldRetryMs)
                return false;
            released = false;
            // Not asked for a while (a drink, a fight): the next hold is a new one.
            if (!wanted || nowMs - askedMs > FortitudeHoldMs)
                holding = false;
            if (!wanted)
                return false;
            askedMs = nowMs;
            if (!holding)
            {
                holding = true;
                beganMs = nowMs;
                refused = 0;
            }
            else if (landedMs && std::int32_t(landedMs - beganMs) > 0)
                beganMs = landedMs;
            if (refused < FortitudeHoldRefusals && nowMs - beganMs < FortitudeHoldMs)
                return true;
            holding = false;
            released = true;
            releasedMs = nowMs;
            refused = 0;
            return false;
        }
    };

    // The floor holds for the mana LEFT after the cast, so a buff never takes
    // the bot below it (checked before the cast only, a 20% floor still let a
    // 240-340 mana party buff end the priest near 10%).
    inline bool ManaStaysAboveFloor(std::uint32_t mana, std::uint32_t maxMana,
        std::uint32_t cost, std::uint8_t floorPercent)
    {
        if (!maxMana)
            return true;
        if (cost > mana)
            return false;
        return std::uint64_t(mana - cost) * 100 >= std::uint64_t(floorPercent) * maxMana;
    }
}
