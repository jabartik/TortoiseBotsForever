#pragma once

#include <cstddef>
#include <cstdint>

namespace ai
{
    // Loot-roll vote gates, donor parity (E08): mod-playerbots gates auto
    // votes by recipe learnability, duplicate uniques, class tokens and the
    // loot method (LootRollAction::Execute, CanBotUseToken, RollUniqueCheck);
    // ours mapped everything to NEED/GREED/PASS by item usage only, so pool
    // bots GREEDed soulbound recipes they cannot learn, NEEDed duplicate
    // uniques they cannot loot, and voted in FFA/master-loot rolls. Pure
    // data rules here, tested on their own; RollAction::CalculateRollVote
    // supplies bot state. 1.12 adaptation: the core has no DISENCHANT vote
    // (Group::CountRollVote only records NEED/GREED/PASS, anything else is
    // silently dropped and the roll never completes), so DISENCHANT usage
    // stays GREED and enchanters disenchant after winning via the existing
    // "disenchant random item" maintenance - recorded divergence, not a gap.
    //
    // Votes mirror RollVote (PASS=0, NEED=1, GREED=2) without including game
    // headers, keeping the standalone test free of the core.
    enum class LootRollVote : int { Pass = 0, Need = 1, Greed = 2 };

    // Shared rolls only happen under group loot / need-before-greed: under
    // free-for-all there is no roll window and under master loot the master
    // distributes, so any auto vote is PASS. Takes the raw LootMethod
    // (FREE_FOR_ALL=0, MASTER_LOOT=2).
    inline bool LootMethodTakesRolls(int lootMethod)
    {
        return lootMethod != 0 && lootMethod != 2;
    }

    // Recipe rolls (pool bots only at the call site; owned bots keep today's
    // vote): a recipe the bot can learn is NEEDed, a soulbound recipe it
    // cannot learn is PASSED (nobody else can use it), a tradeable one is
    // GREEDed for the auction house. Donor puts all three behind
    // LootRollRecipe=0 (default PASS); the pool NEEDs learnable ones because
    // no player competes for them. Learnability arrives as usage==SKILL,
    // which for ITEM_CLASS_RECIPE already means unlearned + usable
    // (ItemUsageValue::IsItemNeededForSkill).
    inline LootRollVote RecipeRollVote(bool canLearn, bool bindOnPickup)
    {
        if (canLearn)
            return LootRollVote::Need;

        return bindOnPickup ? LootRollVote::Pass : LootRollVote::Greed;
    }

    // Cannot judge or use: GREED with bag room and settings allowing it, else PASS (CastRollVote floors and masks).
    inline LootRollVote FallbackRollVote(bool bagFloorBlocks, bool settingsAllow)
    {
        return (!bagFloorBlocks && settingsAllow) ? LootRollVote::Greed : LootRollVote::Pass;
    }

    // Duplicate-unique gate (donor RollUniqueCheck at LootNeedRollLevel=1,
    // the donor default: NEED becomes GREED): a unique already equipped, or
    // a stack already at its MaxCount, cannot be looted again, so NEED is
    // pointless. Applies to every bot; explicit FORCE_NEED still wins at
    // the call site. totalCount includes equipped copies (GetItemCount
    // walks equipment + bags).
    inline bool UniqueCopyOwned(bool isUniqueEquipped, bool equippedSameEntry,
        std::uint32_t totalCount, std::uint32_t maxCount)
    {
        if (isUniqueEquipped && equippedSameEntry)
            return true;

        return maxCount > 0 && totalCount >= maxCount;
    }

    // Class-token gate (donor CanBotUseToken): epic junk-class tokens are
    // NEEDed only by a class in their AllowableClass mask. An empty mask
    // means unrestricted (all classes can use it) - small fix inside the
    // port, the donor GREEDs those. Pool bots only at the call site.
    inline bool TokenUsableByClass(std::uint32_t allowableClass, std::uint32_t classMask)
    {
        return allowableClass == 0 || (allowableClass & classMask) != 0;
    }

    // "Never NEED against a player": does one real player in the roll stand
    // between this bot and the item? Only a NEED the bot actually saw
    // competes: the owner's own CMSG_LOOT_ROLL (forwarded to the owner's
    // bots) is the one vote the core shows it, so GREED or PASS steps aside.
    // Everyone else's vote stays private in the core, and "can use it" alone
    // must not demote: in an LFT/pool group every usable drop is usable by
    // someone, so that reading turned every upgrade NEED into GREED (#967).
    // The one exception is a hired companion grouped with its master: it
    // still steps aside for a usable item, because taking the hirer's
    // upgrade from their own companion is always wrong. Alts (the player's
    // own-account bots) wait like pool bots instead: if the player wants to
    // gear the alt, they click greed and the alt needs.
    inline bool RealPlayerCompetes(bool voteSeen, LootRollVote seenVote, bool canUse, bool yieldUnseenUsable = false)
    {
        if (voteSeen)
            return seenVote == LootRollVote::Need;

        return yieldUnseenUsable && canUse;
    }
    // Wire mapping for SMSG_LOOT_ROLL (Group::CountRollVote vs CountTheRoll):
    // a live vote is (number 0, type 0) NEED, (128, 2) GREED, (128, 128)
    // PASS. Anything with a real roll number is a post-resolution echo and
    // maps to Pass so the call site ignores it. Pure data rule, unit-tested.
    inline LootRollVote LootWireVote(std::uint8_t rollNumber, std::uint8_t rollType)
    {
        if (rollNumber == 0 && rollType == 0)
            return LootRollVote::Need;
        if (rollNumber == 128 && rollType == 2)
            return LootRollVote::Greed;
        if (rollNumber == 128 && rollType == 128)
            return LootRollVote::Pass;
        return LootRollVote::Pass;
    }

    // True for a post-resolution echo: any packet carrying a real roll
    // number. The roll is already decided; the vote recorder ignores it.
    inline bool LootVoteIsEcho(std::uint8_t rollNumber, std::uint8_t rollType)
    {
        return LootWireVote(rollNumber, rollType) == LootRollVote::Pass &&
            (rollNumber != 128 || rollType != 128);
    }

    // Roll-wait timing (#967): pool bots in a group with real players hold
    // their vote so the humans get the whole window. They vote this many
    // milliseconds before the core's group-loot window ends
    // (LOOT_ROLL_TIMEOUT = 60 s in Group.cpp): late enough that every human
    // had their chance, early enough that the vote always lands. The margin
    // must clear the worst-case gap between two vote checks: the "very
    // often" roll trigger only re-fires every 5 s (TimeTrigger interval,
    // second-resolution), plus AI tick jitter under load (1000+ bots slow
    // every bot's tick), so a 5 s margin could check at 5.01 s left, wait,
    // and find the window closed on the next tick. 15 s leaves room for a
    // missed check and slow ticks. Pure data rule, tested on its own; the
    // call site reads the live deadline.
    inline std::uint32_t RollWaitVoteMarginMs() { return 15000; }

    // True when the wait is over: the roll ends within the vote margin, or
    // every real player who can roll on the item already voted. remainingMs
    // is the live time left on the roll (0 = unknown: keep waiting, the
    // margin test cannot fire). allVotersVoted arrives precomputed so the
    // per-tick call stays trivial.
    inline bool RollWaitElapsed(std::uint32_t remainingMs, bool allVotersVoted)
    {
        if (allVotersVoted)
            return true;

        return remainingMs > 0 && remainingMs <= RollWaitVoteMarginMs();
    }

    // An automatic NEED becomes GREED while a real player competes. An
    // explicit FORCE_NEED order from the player still NEEDs (player control
    // first); GREED and PASS are never raised.
    inline LootRollVote PoliteRollVote(LootRollVote vote, bool realPlayerCompetes, bool forcedNeed)
    {
        if (vote == LootRollVote::Need && realPlayerCompetes && !forcedNeed)
            return LootRollVote::Greed;

        return vote;
    }

    // Raw ItemUsage values (ItemUsageValue.h) that represent vendor/junk-like
    // items and may be discarded to make room for loot:
    //   ITEM_USAGE_NONE = 0, ITEM_USAGE_AH = 9,
    //   ITEM_USAGE_BROKEN_AH = 10, ITEM_USAGE_VENDOR = 12.
    inline bool IsWonLootDisposableUsage(std::uint8_t usage)
    {
        return usage == 0 || usage == 9 || usage == 10 || usage == 12;
    }

    // How long a won roll item that stayed on its corpse or chest because the
    // winner's bags were full is chased for pickup before giving up (matches
    // LOOT_OBJECT_TTL_SECONDS, the window a queued corpse stays lootable for).
    inline constexpr std::int64_t kWonLootPendingTimeoutSec = 180;

    // A won-roll fetch refused by the idle-pack walk guard waits this long before it is offered again, while the source
    // is still there (LootObjectStack::HoldWonLootFetch / IsAbandoned).
    inline constexpr std::int64_t kWonLootPackHoldSec = 20;

    inline bool WonLootPendingExpired(std::int64_t wonAtSec, std::int64_t nowSec)
    {
        return wonAtSec <= 0 || (nowSec - wonAtSec) >= kWonLootPendingTimeoutSec;
    }

    // The won-roll fetch mark lives the same 180 s as the pending entry and the queued corpse
    // (LootObjectStack: HasWonLootFetch / TakeWonLootFetch / NoteWonLootFetch pruning).
    inline bool WonLootFetchMarkFresh(std::int64_t markedAtSec, std::int64_t nowSec)
    {
        return nowSec - markedAtSec <= kWonLootPendingTimeoutSec;
    }

    // One bag slot a room-making pass may throw out. The call site fills it
    // with the facts that make an item untouchable (quest, tool, ammo, a
    // reagent a spell uses, key, hearthstone, a bag, the guild's order stock).
    struct WonLootReliefCandidate
    {
        std::uint8_t bag = 0;
        std::uint8_t slot = 0;
        std::uint32_t itemId = 0;
        std::uint32_t quality = 0;        // 0 = ITEM_QUALITY_POOR (grey)
        std::uint32_t stackSellValue = 0; // SellPrice * stack count
        std::uint8_t usage = 0;           // raw ItemUsage
        bool bagFitsWonItem = true;
        bool hasForceUsage = false;
        bool isGuildOrderStock = false;
        bool isQuestItem = false;
        bool isBag = false;
        bool isAmmo = false;
        bool isReagentOrConsumableUsed = false;
        bool isProfessionTool = false;
        bool isHearthstone = false;
        bool isKey = false;
        bool isNoUserDestroy = false;    // ITEM_FLAG_NO_USER_DESTROY: the core refuses a player's own destroy
        bool isSoulbound = false;
        bool isEquippable = false;
        bool isNonTrashWhite = false;    // quality >= 1 item that is not disposable trade goods/vendor trash, or is used by professions/class
        // Facts for the run start's second tier (spare green/blue gear), filled by the call site.
        bool isEquipped = false;         // worn right now (never a bag slot, so a belt-and-braces guard)
        bool requiresHigherLevel = false;// RequiredLevel above the bot's level
        bool cannotUse = false;          // refused for good: class, race or faction, or a proficiency the class never learns (a mage's mail)
        bool recoverableBlock = false;   // refused for now, but the bot can lift it: a proficiency its class learns later, a skill rank, a spell, a reputation, a holiday
        bool duplicateOfWorn = false;    // the bot wears every copy it can wear of this item id already
        bool onTestOrPoolAccount = false;// the bot's OWN account is a pool (TBPOOL) or TortoiseBots.Create.TestAccounts account; a real player's alt is not
    };

    inline bool IsWonLootReliefEligible(WonLootReliefCandidate const& c, bool isAutonomousAlt)
    {
        if (isAutonomousAlt || c.itemId == 0 || !c.bagFitsWonItem)
            return false;
        if (c.quality > 1 || c.isSoulbound || c.isNoUserDestroy)
            return false;
        if (c.quality >= 1 && (c.isEquippable || c.isNonTrashWhite))
            return false;
        if (c.hasForceUsage || c.isGuildOrderStock || c.isQuestItem || c.isBag ||
            c.isAmmo || c.isReagentOrConsumableUsed || c.isProfessionTool ||
            c.isHearthstone || c.isKey)
            return false;
        return IsWonLootDisposableUsage(c.usage);
    }

    // Picks the single bag slot to destroy next to make room, or -1 when no
    // slot may be touched. Grey items (quality == 0) always go first,
    // cheapest stack first; only if no grey item is eligible does it pick
    // the lowest-vendor-value non-critical item (ties broken by quality).
    inline int SelectWonLootReliefIndex(WonLootReliefCandidate const* candidates,
        std::size_t count, bool isAutonomousAlt)
    {
        int best = -1;
        for (std::size_t i = 0; i < count; ++i)
        {
            WonLootReliefCandidate const& cur = candidates[i];
            if (!IsWonLootReliefEligible(cur, isAutonomousAlt))
                continue;
            if (best < 0)
            {
                best = static_cast<int>(i);
                continue;
            }
            WonLootReliefCandidate const& prev = candidates[best];
            bool const curGrey = (cur.quality == 0);
            bool const prevGrey = (prev.quality == 0);
            if (curGrey != prevGrey)
            {
                if (curGrey)
                    best = static_cast<int>(i);
                continue;
            }
            if (cur.stackSellValue != prev.stackSellValue)
            {
                if (cur.stackSellValue < prev.stackSellValue)
                    best = static_cast<int>(i);
                continue;
            }
            if (cur.quality < prev.quality)
                best = static_cast<int>(i);
        }
        return best;
    }

    // Read-only capacity check matching SelectWonLootReliefIndex: returns true
    // only when enough eligible disposable slots exist to cover `slotsNeeded`.
    inline bool HasWonLootReliefCapacity(WonLootReliefCandidate const* candidates,
        std::size_t count, std::size_t slotsNeeded, bool isAutonomousAlt)
    {
        if (slotsNeeded == 0)
            return true;
        if (!candidates || isAutonomousAlt)
            return false;

        std::size_t eligible = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (IsWonLootReliefEligible(candidates[i], isAutonomousAlt))
            {
                ++eligible;
                if (eligible >= slotsNeeded)
                    return true;
            }
        }
        return false;
    }

    // The run's own cleanup may throw out the same picks, but never a stack of
    // an item the plan still needs: the start's need check passed on the same
    // bags and may rely on that copy.
    inline bool IsRunBagReliefEligible(WonLootReliefCandidate const& c,
        bool isAutonomousAlt, std::uint32_t const* protectedIds, std::size_t protectedCount)
    {
        if (!IsWonLootReliefEligible(c, isAutonomousAlt) || c.isNoUserDestroy)
            return false;
        for (std::size_t i = 0; i < protectedCount; ++i)
            if (protectedIds[i] == c.itemId)
                return false;
        return true;
    }

    // ---- the run start's second tier: spare green/blue gear ----
    // Used only when greys and white trash cannot reach the free-slot floor. Cheapest vendor value
    // first within each tier; tier 1 (refused for good, whatever its level) goes before tier 2 (required
    // level above the bot), which goes before tier 3 (a duplicate of an item the bot wears). A piece the bot
    // can still lift a refusal on (recoverableBlock, no level gate) is kept.
    enum class RunGearReliefReason : std::uint8_t { None = 0, TooHighLevel, Unusable, DuplicateOfWorn };

    // The armour and weapon proficiency that CanUseItem(ItemTemplate) does not check (only the Item overload
    // does): an item that needs a skill (ItemTemplate::GetSkill, 0 when none) is lacking for a bot whose value in
    // that skill is 0, e.g. a mail chest on a mage.
    inline bool LacksItemProficiency(std::uint32_t itemSkill, std::uint32_t botSkillValue)
    {
        return itemSkill != 0 && botSkillValue == 0;
    }

    // What the core answered for CanUseItem (asked without the level check), reduced to the two facts the run-start
    // cleanup and the automatic vendor use. permanent: a class, race or faction mismatch, or a proficiency the class
    // never learns. recoverable: a refusal the bot can still lift (a proficiency its class learns later, a skill rank,
    // a spell, a reputation, a holiday). EQUIP_ERR_NONE is a recipe whose learn effects are all known: it blocks nothing.
    struct EquipRefusalFacts
    {
        bool permanent = false;
        bool recoverable = false;
    };

    inline EquipRefusalFacts ClassifyEquipRefusal(bool refusalOk, bool refusalNone, bool refusalPermanent,
        std::uint32_t itemSkill, std::uint32_t botSkillValue, bool skillNeverLearned)
    {
        bool const lacks = LacksItemProficiency(itemSkill, botSkillValue);
        EquipRefusalFacts facts;
        facts.permanent = refusalPermanent || (lacks && skillNeverLearned);
        facts.recoverable = !facts.permanent && ((!refusalOk && !refusalNone) || lacks);
        return facts;
    }

    inline RunGearReliefReason RunGearReliefReasonFor(WonLootReliefCandidate const& c)
    {
        // A permanent refusal first, even when the piece is also level-gated; a level gate is the second tier.
        // A refusal the bot can still lift keeps the piece: it may be usable after training or progression.
        if (c.cannotUse)
            return RunGearReliefReason::Unusable;
        if (c.requiresHigherLevel)
            return RunGearReliefReason::TooHighLevel;
        if (c.recoverableBlock)
            return RunGearReliefReason::None;
        if (c.duplicateOfWorn)
            return RunGearReliefReason::DuplicateOfWorn;
        return RunGearReliefReason::None;
    }

    inline char const* RunGearReliefReasonText(RunGearReliefReason reason)
    {
        switch (reason)
        {
        case RunGearReliefReason::TooHighLevel: return "required level above the bot";
        case RunGearReliefReason::Unusable: return "the bot cannot use it";
        case RunGearReliefReason::DuplicateOfWorn: return "duplicate of an item it wears";
        default: return "none";
        }
    }

    inline int RunGearReliefTier(RunGearReliefReason reason)
    {
        switch (reason)
        {
        case RunGearReliefReason::Unusable: return 1;
        case RunGearReliefReason::TooHighLevel: return 2;
        case RunGearReliefReason::DuplicateOfWorn: return 3;
        default: return 0;
        }
    }

    // Usage values a spare piece of gear may carry: NONE 0, BAD_EQUIP 2, AH 9, BROKEN_AH 10, VENDOR 12.
    // Anything else (equip, quest, skill, use, guild task, disenchant, keep, ammo, forced) keeps it.
    inline bool IsRunGearDisposableUsage(std::uint8_t usage)
    {
        return usage == 0 || usage == 2 || usage == 9 || usage == 10 || usage == 12;
    }

    inline bool IsRunGearReliefEligible(WonLootReliefCandidate const& c,
        bool isAutonomousAlt, std::uint32_t const* protectedIds, std::size_t protectedCount)
    {
        if (isAutonomousAlt || !c.onTestOrPoolAccount || c.itemId == 0)
            return false;
        if (c.quality != 2 && c.quality != 3)             // green or blue only
            return false;
        if (!c.isEquippable || c.isEquipped || c.isSoulbound || c.isNoUserDestroy)
            return false;
        if (c.hasForceUsage || c.isGuildOrderStock || c.isQuestItem || c.isBag || c.isAmmo ||
            c.isReagentOrConsumableUsed || c.isProfessionTool || c.isHearthstone || c.isKey)
            return false;
        if (!IsRunGearDisposableUsage(c.usage))
            return false;
        if (RunGearReliefReasonFor(c) == RunGearReliefReason::None)
            return false;
        for (std::size_t i = 0; i < protectedCount; ++i)
            if (protectedIds && protectedIds[i] == c.itemId)
                return false;
        return true;
    }

    // The next spare gear slot to destroy, or -1: lowest tier, then cheapest vendor value, then the
    // lower quality, then the earlier slot.
    inline int SelectRunGearReliefIndex(WonLootReliefCandidate const* candidates, std::size_t count,
        bool isAutonomousAlt, std::uint32_t const* protectedIds, std::size_t protectedCount)
    {
        int best = -1;
        for (std::size_t i = 0; i < count; ++i)
        {
            WonLootReliefCandidate const& cur = candidates[i];
            if (!IsRunGearReliefEligible(cur, isAutonomousAlt, protectedIds, protectedCount))
                continue;
            if (best < 0)
            {
                best = static_cast<int>(i);
                continue;
            }
            WonLootReliefCandidate const& prev = candidates[best];
            int const curTier = RunGearReliefTier(RunGearReliefReasonFor(cur));
            int const prevTier = RunGearReliefTier(RunGearReliefReasonFor(prev));
            if (curTier != prevTier)
            {
                if (curTier < prevTier)
                    best = static_cast<int>(i);
                continue;
            }
            if (cur.stackSellValue != prev.stackSellValue)
            {
                if (cur.stackSellValue < prev.stackSellValue)
                    best = static_cast<int>(i);
                continue;
            }
            if (cur.quality < prev.quality)
                best = static_cast<int>(i);
        }
        return best;
    }

    enum class WonLootPickupStatus
    {
        SlotInvalid,
        FullBags,
        StoreFailed,
        Taken
    };

    // Won-loot recovery sequence inside StoreLootAction: every slot/right check
    // (`slotValid`) must pass before `makeRoom` may destroy any inventory,
    // `autostore` runs only if room exists, and `slotConsumed` confirms the slot
    // actually left the source before the caller clears the pending entry.
    template <class MakeRoomFn, class AutostoreFn, class SlotConsumedFn>
    inline WonLootPickupStatus AttemptWonLootSlotPickup(bool slotValid,
        MakeRoomFn&& makeRoom, AutostoreFn&& autostore, SlotConsumedFn&& slotConsumed)
    {
        if (!slotValid)
            return WonLootPickupStatus::SlotInvalid;
        if (!makeRoom())
            return WonLootPickupStatus::FullBags;
        autostore();
        if (!slotConsumed())
            return WonLootPickupStatus::StoreFailed;
        return WonLootPickupStatus::Taken;
    }
}
