#pragma once
#include <cstdint>

namespace ai
{
    inline constexpr std::uint32_t kBetweenRunsVendorFreeSlotsFloor = 12;
    inline constexpr std::uint32_t kBetweenRunsVendorCooldownSec = 30;
    inline constexpr std::uint32_t kBetweenRunsVendorMaxQuality = 3; // up to Rare (blue)

    inline bool ShouldVendorBetweenRuns(bool inWorld, bool alive, bool inCombat, bool inBattleground,
        bool hasRealPlayerMaster, bool isHired, bool inRunningRun, std::uint32_t freePlainSlots,
        bool hasVendorInReach, bool cooldownActive)
    {
        if (!inWorld || !alive || inCombat || inBattleground)
            return false;
        if (hasRealPlayerMaster || isHired || inRunningRun || cooldownActive)
            return false;
        if (freePlainSlots >= kBetweenRunsVendorFreeSlotsFloor)
            return false;
        return hasVendorInReach;
    }

    // A piece the bot can still use later stays out of the automatic vendor: a recoverable equip refusal, or
    // equippable green (2) or blue (3) gear whose only blocker is its level. The run-start cleanup relieves that
    // level-gated gear only as its second tier, when the junk cannot reach the floor; a permanent refusal is sold.
    inline bool IsKeptForFutureUse(bool recoverableRefusal, bool permanentRefusal, bool isEquipGear,
        std::uint32_t quality, bool levelGated)
    {
        bool const greenOrBlue = quality == 2 || quality == 3;
        return recoverableRefusal || (isEquipGear && greenOrBlue && levelGated && !permanentRefusal);
    }

    // Between-runs auto-vendor sells grey junk and non-soulbound unneeded items
    // up to Rare quality, never soulbound non-grey items, open-trade stacks,
    // run-given items, guild-order stock, or a piece kept for future use.
    inline bool IsBetweenRunsVendorItem(std::uint32_t quality, std::uint32_t sellPrice,
        bool isSoulbound, bool inTrade, bool isRunGiven, bool isGuildOrderProtected,
        bool isKeptForFutureUse)
    {
        if (sellPrice == 0 || inTrade || isRunGiven || isGuildOrderProtected || isKeptForFutureUse)
            return false;
        if (quality > kBetweenRunsVendorMaxQuality)
            return false;
        if (quality > 0 && isSoulbound)
            return false;
        return true;
    }

    // Whether a piece is level-gated for a bot at botLevel: the instance's own required level, or the effective level the
    // pool top-up gate reads for a placeholder requirement (0 when that gate is off). Either one above the level gates it.
    inline bool LevelGatedFor(std::int32_t instanceRequired, std::int32_t effectiveRequired, std::uint32_t botLevel)
    {
        std::int32_t const level = static_cast<std::int32_t>(botLevel);
        return instanceRequired > level || effectiveRequired > level;
    }

    // The between-runs automatic sale runs only when AiPlayerbot.DungeonRunBetweenRunsVendor is set. It is off by default:
    // the step stays opt-in until a live run with the key on, and a stack any quest in the log still awaits a turn-in
    // for is never sold.
    inline bool BetweenRunsVendorStepAllowed(bool configEnabled)
    {
        return configEnabled;
    }

    // The fresh usage verdict that lets the between-runs sale take a piece: the set the vendor visitor accepts (vendor,
    // auction, or none on an item the vendor buys). Raw ItemUsage values: NONE 0, AH 9, BROKEN_AH 10, VENDOR 12.
    inline bool IsVendorUsageToSell(std::uint8_t usage, std::uint32_t sellPrice)
    {
        if (usage == 12 || usage == 9 || usage == 10)
            return true;
        return usage == 0 && sellPrice > 0;
    }
}
