// Standalone test of the won-roll pickup policy (ai/playerbot/policy/loot/LootRollPolicy.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_loot_won_pickup_policy.cpp -o /tmp/test_loot_won_pickup_policy && /tmp/test_loot_won_pickup_policy
//
// What it pins:
// - a won item left on the corpse is chased for the same 180 s the loot stack keeps a corpse, and an entry
//   without a start time is already expired (never chased, never resurrected);
// - only grey/white junk whose usage is vendor-like may be thrown out for a won item, and never an item that
//   does not even fit the bag slot holding it, a quest item, a tool, ammo, a reagent in use, a key, a bag or
//   the guild's order stock;
// - grey beats white, the cheapest stack goes first, and an autonomous alt may throw out nothing at all;
// - spare gear (the run start's second tier): a piece the bot cannot use (class, skill, or a proficiency it lacks)
//   goes before a level-gated one, then duplicates of worn gear, cheapest first inside each tier.
#include "ai/playerbot/policy/loot/LootRollPolicy.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
    // Raw ItemUsage values (ItemUsageValue.h): 0 NONE, 9 AH, 10 BROKEN_AH, 12 VENDOR are vendor-like.
    constexpr std::uint8_t kUsageNone = 0;
    constexpr std::uint8_t kUsageEquip = 1;
    constexpr std::uint8_t kUsageQuest = 4;
    constexpr std::uint8_t kUsageSkill = 5;
    constexpr std::uint8_t kUsageKeep = 11;
    constexpr std::uint8_t kUsageVendor = 12;

    ai::WonLootReliefCandidate Junk(std::uint32_t itemId, std::uint32_t quality, std::uint32_t sellValue,
        std::uint8_t usage = kUsageVendor)
    {
        ai::WonLootReliefCandidate c;
        c.itemId = itemId;
        c.quality = quality;
        c.stackSellValue = sellValue;
        c.usage = usage;
        return c;
    }

    int Pick(std::vector<ai::WonLootReliefCandidate> const& candidates, bool autonomousAlt = false)
    {
        return ai::SelectWonLootReliefIndex(candidates.data(), candidates.size(), autonomousAlt);
    }
}

static void pending_window_is_the_loot_stack_window()
{
    CHECK(ai::kWonLootPendingTimeoutSec == 180);
    constexpr std::int64_t now = 1000000;
    CHECK(!ai::WonLootPendingExpired(now, now));
    CHECK(!ai::WonLootPendingExpired(now - 179, now));
    CHECK(ai::WonLootPendingExpired(now - 180, now));
    CHECK(ai::WonLootPendingExpired(now - 5000, now));
    // The fetch mark lives the same 180 s as the pending entry: the last 60 s are not nobody's.
    CHECK(ai::WonLootFetchMarkFresh(now, now));
    CHECK(ai::WonLootFetchMarkFresh(now - 179, now));
    CHECK(ai::WonLootFetchMarkFresh(now - 180, now));
    CHECK(!ai::WonLootFetchMarkFresh(now - 181, now));
    CHECK(!ai::WonLootFetchMarkFresh(now - 5000, now));
    // No start time (0 or negative) is never a live pending entry.
    CHECK(ai::WonLootPendingExpired(0, now));
    CHECK(ai::WonLootPendingExpired(-5, now));
}

static void vendor_like_usage_is_disposable()
{
    CHECK(ai::IsWonLootDisposableUsage(kUsageNone));
    CHECK(ai::IsWonLootDisposableUsage(9));   // AH
    CHECK(ai::IsWonLootDisposableUsage(10));  // BROKEN_AH
    CHECK(ai::IsWonLootDisposableUsage(kUsageVendor));
    CHECK(!ai::IsWonLootDisposableUsage(kUsageEquip));
    CHECK(!ai::IsWonLootDisposableUsage(kUsageQuest));
    CHECK(!ai::IsWonLootDisposableUsage(kUsageSkill));
    CHECK(!ai::IsWonLootDisposableUsage(kUsageKeep));
}

static void eligibility_protects_what_the_bot_needs()
{
    CHECK(ai::IsWonLootReliefEligible(Junk(100, 0, 10), false));

    ai::WonLootReliefCandidate c = Junk(100, 0, 10);
    c.bagFitsWonItem = false;
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // the slot could not take the won item anyway

    c = Junk(0, 0, 10);
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // no item id

    c = Junk(100, 1, 10);
    c.isQuestItem = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));

    c = Junk(100, 0, 10);
    c.isProfessionTool = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));

    c = Junk(100, 0, 10);
    c.isGuildOrderStock = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));

    c = Junk(100, 0, 10);
    c.hasForceUsage = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));

    c = Junk(100, 0, 10);
    c.isSoulbound = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // never destroy soulbound items (even grey)

    c = Junk(100, 1, 10);
    c.isSoulbound = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // never destroy soulbound white items

    c = Junk(100, 1, 10);
    c.isEquippable = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // never destroy equippable white+ gear

    c = Junk(100, 0, 10);
    c.isEquippable = true;
    CHECK(ai::IsWonLootReliefEligible(c, false));   // grey equippable trash may still go

    c = Junk(100, 1, 10);
    c.isNonTrashWhite = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // white non-trash or profession/class-used items stay

    c = Junk(100, 2, 10);
    CHECK(!ai::IsWonLootReliefEligible(c, false));  // green and better never go

    c = Junk(100, 0, 10);
    c.isNoUserDestroy = true;
    CHECK(!ai::IsWonLootReliefEligible(c, false));

    CHECK(!ai::IsWonLootReliefEligible(Junk(100, 0, 10), true));  // an autonomous alt throws out nothing
}

static void grey_goes_first_then_the_cheapest()
{
    // White, green and blue are never candidates by their own quality, but a cheap white loses to a grey.
    std::vector<ai::WonLootReliefCandidate> list = {
        Junk(1, 2, 1),        // green, 1 copper
        Junk(2, 0, 900),      // grey, 9 silver
        Junk(3, 1, 5),        // white, 5 copper
        Junk(4, 0, 100),      // grey, 1 silver
    };
    CHECK(Pick(list) == 3);  // cheapest grey

    list[3].stackSellValue = 1000;
    CHECK(Pick(list) == 1);  // the other grey

    list[1].stackSellValue = 0;
    CHECK(Pick(list) == 1);  // a free grey still beats every white

    std::vector<ai::WonLootReliefCandidate> whites = {
        Junk(10, 1, 400),
        Junk(11, 1, 4),
    };
    CHECK(Pick(whites) == 1);
    CHECK(Pick(whites, true) == -1);  // nothing may go for an autonomous alt
    CHECK(ai::SelectWonLootReliefIndex(nullptr, 0, false) == -1);
}

static void read_only_capacity_respects_eligibility_and_autonomous_alts()
{
    std::vector<ai::WonLootReliefCandidate> list = {
        Junk(1, 0, 10, kUsageKeep),   // protected
        Junk(2, 0, 20, kUsageVendor), // disposable
        Junk(3, 1, 30, kUsageVendor), // disposable
    };
    CHECK(ai::HasWonLootReliefCapacity(nullptr, 0, 0, true));
    CHECK(!ai::HasWonLootReliefCapacity(list.data(), list.size(), 1, true));
    CHECK(ai::HasWonLootReliefCapacity(list.data(), list.size(), 1, false));
    CHECK(ai::HasWonLootReliefCapacity(list.data(), list.size(), 2, false));
    CHECK(!ai::HasWonLootReliefCapacity(list.data(), list.size(), 3, false));
}

static void run_relief_never_covers_a_needed_item()
{
    std::vector<ai::WonLootReliefCandidate> list = {
        Junk(1, 0, 10),  // grey, the cheapest pick
        Junk(2, 0, 20),  // grey, the plan still needs this id
        Junk(3, 1, 30),  // white
    };
    std::uint32_t const needed[] = { 2 };
    CHECK(ai::IsRunBagReliefEligible(list[0], false, needed, 1));
    CHECK(!ai::IsRunBagReliefEligible(list[1], false, needed, 1));
    CHECK(ai::IsRunBagReliefEligible(list[2], false, needed, 1));
    CHECK(!ai::IsRunBagReliefEligible(list[0], true, needed, 1));   // an autonomous alt throws out nothing
    CHECK(ai::IsRunBagReliefEligible(list[0], false, nullptr, 0));
    CHECK(ai::IsRunBagReliefEligible(list[1], false, nullptr, 0));  // no protection list: the item may go

    ai::WonLootReliefCandidate protectedByCore = Junk(4, 0, 5);
    protectedByCore.isNoUserDestroy = true;                          // the core refuses a player's own destroy
    CHECK(!ai::IsRunBagReliefEligible(protectedByCore, false, nullptr, 0));

    ai::WonLootReliefCandidate spareWhiteGear = Junk(5, 1, 5);
    spareWhiteGear.isEquippable = true;
    CHECK(!ai::IsRunBagReliefEligible(spareWhiteGear, false, nullptr, 0));

    ai::WonLootReliefCandidate soulboundJunk = Junk(6, 0, 5);
    soulboundJunk.isSoulbound = true;
    CHECK(!ai::IsRunBagReliefEligible(soulboundJunk, false, nullptr, 0));

    ai::WonLootReliefCandidate profCloth = Junk(7, 1, 5);
    profCloth.isNonTrashWhite = true;
    CHECK(!ai::IsRunBagReliefEligible(profCloth, false, nullptr, 0));
}

namespace
{
    // A green (2) or blue (3) piece of gear in a bag; `reason` picks the fact that makes it spare.
    ai::WonLootReliefCandidate Gear(std::uint32_t itemId, std::uint32_t quality, std::uint32_t sellValue,
        ai::RunGearReliefReason reason, std::uint8_t usage = kUsageVendor)
    {
        ai::WonLootReliefCandidate c = Junk(itemId, quality, sellValue, usage);
        c.isEquippable = true;
        c.onTestOrPoolAccount = true;
        c.requiresHigherLevel = reason == ai::RunGearReliefReason::TooHighLevel;
        c.cannotUse = reason == ai::RunGearReliefReason::Unusable;
        c.duplicateOfWorn = reason == ai::RunGearReliefReason::DuplicateOfWorn;
        return c;
    }

    int PickGear(std::vector<ai::WonLootReliefCandidate> const& list, std::vector<std::uint32_t> const& needed = {}, bool alt = false)
    {
        return ai::SelectRunGearReliefIndex(list.data(), list.size(), alt, needed.data(), needed.size());
    }
    bool GearOk(ai::WonLootReliefCandidate const& c)
    {
        return ai::IsRunGearReliefEligible(c, false, nullptr, 0);
    }
}

static void run_gear_relief_order_is_unusable_then_level_then_duplicates_cheapest_first()
{
    using R = ai::RunGearReliefReason;
    std::vector<ai::WonLootReliefCandidate> list = {
        Gear(1, 2, 5, R::DuplicateOfWorn),   // cheapest of all, but a duplicate: third tier
        Gear(2, 3, 900, R::Unusable),
        Gear(3, 2, 300, R::TooHighLevel),    // level-gated: second tier
        Gear(4, 2, 300, R::Unusable),        // ties with 3 on value, but the unusable tier goes first
    };
    CHECK(PickGear(list) == 3);              // tier 1, cheapest value
    list.erase(list.begin() + 3);
    CHECK(PickGear(list) == 1);              // 2 (900) is still unusable: before the level-gated 3 (300)
    list.erase(list.begin() + 1);
    CHECK(PickGear(list) == 1);              // the level-gated piece before the duplicate
    list.erase(list.begin() + 1);
    CHECK(PickGear(list) == 0);              // only the duplicate left: it goes
    CHECK(PickGear({}) == -1);

    // a level-gated piece costing 1 copper still goes after an unusable one costing 900
    std::vector<ai::WonLootReliefCandidate> levelFirst = { Gear(5, 2, 1, R::TooHighLevel), Gear(6, 2, 900, R::Unusable) };
    CHECK(PickGear(levelFirst) == 1);

    // equal tier and value: the lower quality goes first
    std::vector<ai::WonLootReliefCandidate> tie = { Gear(1, 3, 100, R::Unusable), Gear(2, 2, 100, R::Unusable) };
    CHECK(PickGear(tie) == 1);
}

static void proficiency_is_lacking_only_when_the_item_needs_a_skill_the_bot_lacks()
{
    using R = ai::RunGearReliefReason;
    // ForeverCore SkillType values: SKILL_MAIL 413, SKILL_PLATE_MAIL 293.
    constexpr std::uint32_t kSkillMail = 413;
    constexpr std::uint32_t kSkillPlateMail = 293;
    CHECK(ai::LacksItemProficiency(kSkillMail, 0));          // a mail chest on a mage: unusable
    CHECK(!ai::LacksItemProficiency(kSkillPlateMail, 300));  // plate on a warrior with the plate skill: usable
    CHECK(!ai::LacksItemProficiency(0, 0));                  // no skill needed: never lacking

    // a level-gated mail chest on that mage is unusable as well, and is reported as such, not as a level problem
    ai::WonLootReliefCandidate levelGatedMail = Gear(60, 2, 10, R::None);
    levelGatedMail.requiresHigherLevel = true;
    levelGatedMail.cannotUse = ai::LacksItemProficiency(kSkillMail, 0);
    CHECK(ai::RunGearReliefReasonFor(levelGatedMail) == R::Unusable);
    CHECK(GearOk(levelGatedMail));

    ai::WonLootReliefCandidate levelOnly = Gear(61, 2, 10, R::None);
    levelOnly.requiresHigherLevel = true;
    CHECK(ai::RunGearReliefReasonFor(levelOnly) == R::TooHighLevel);
}

static void recoverable_refusals_keep_the_piece_unless_it_is_level_gated()
{
    using R = ai::RunGearReliefReason;
    // a hunter's mail chest before the mail skill (learned at 40): refused for now, so it is kept
    ai::WonLootReliefCandidate hunterMail = Gear(70, 2, 10, R::None);
    hunterMail.recoverableBlock = true;
    CHECK(ai::RunGearReliefReasonFor(hunterMail) == R::None);
    CHECK(!GearOk(hunterMail));

    // the same piece, also level-gated: the level gate is the second tier, so it may be relieved after the permanent ones
    ai::WonLootReliefCandidate levelGated = hunterMail;
    levelGated.requiresHigherLevel = true;
    CHECK(ai::RunGearReliefReasonFor(levelGated) == R::TooHighLevel);
    CHECK(GearOk(levelGated));

    // a permanent refusal outranks the recoverable flag
    ai::WonLootReliefCandidate permanent = hunterMail;
    permanent.cannotUse = true;
    CHECK(ai::RunGearReliefReasonFor(permanent) == R::Unusable);

    // a duplicate of worn gear that the bot can still lift a refusal on is kept as well
    ai::WonLootReliefCandidate duplicate = hunterMail;
    duplicate.duplicateOfWorn = true;
    CHECK(ai::RunGearReliefReasonFor(duplicate) == R::None);
}

static void equip_refusal_facts_classify_the_core_answer()
{
    // ok: nothing to lift
    ai::EquipRefusalFacts const ok = ai::ClassifyEquipRefusal(true, false, false, 0, 0, false);
    CHECK(!ok.permanent && !ok.recoverable);
    // a recipe already learned (EQUIP_ERR_NONE): blocks nothing, so the vendor may sell an extra copy
    ai::EquipRefusalFacts const known = ai::ClassifyEquipRefusal(false, true, false, 0, 0, false);
    CHECK(!known.permanent && !known.recoverable);
    // an unlearned recipe blocked by a trainable skill: recoverable, so it is kept
    ai::EquipRefusalFacts const trainable = ai::ClassifyEquipRefusal(false, false, false, 0, 0, false);
    CHECK(!trainable.permanent && trainable.recoverable);
    // class, race or faction: permanent
    ai::EquipRefusalFacts const classRace = ai::ClassifyEquipRefusal(false, false, true, 0, 0, false);
    CHECK(classRace.permanent && !classRace.recoverable);
    // a mage's mail (SKILL_MAIL 413, no value, a class that never learns it): permanent
    ai::EquipRefusalFacts const mageMail = ai::ClassifyEquipRefusal(true, false, false, 413, 0, true);
    CHECK(mageMail.permanent && !mageMail.recoverable);
    // a hunter's mail before 40: no value yet, but the class learns it: recoverable
    ai::EquipRefusalFacts const hunterMail = ai::ClassifyEquipRefusal(true, false, false, 413, 0, false);
    CHECK(!hunterMail.permanent && hunterMail.recoverable);
    // a warrior's plate (SKILL_PLATE_MAIL 293) with the skill: usable
    ai::EquipRefusalFacts const plate = ai::ClassifyEquipRefusal(true, false, false, 293, 300, false);
    CHECK(!plate.permanent && !plate.recoverable);
}

static void run_gear_relief_protections()
{
    using R = ai::RunGearReliefReason;
    ai::WonLootReliefCandidate const base = Gear(10, 2, 50, R::Unusable);
    CHECK(GearOk(base));
    CHECK(GearOk(Gear(11, 3, 50, R::DuplicateOfWorn)));
    CHECK(ai::RunGearReliefReasonFor(Gear(12, 2, 1, R::None)) == R::None);
    CHECK(!GearOk(Gear(12, 2, 1, R::None)));                  // a piece the bot can use and does not wear: kept
    CHECK(!ai::IsRunGearReliefEligible(base, true, nullptr, 0));   // autonomous alt

    CHECK(!GearOk(Gear(13, 1, 50, R::Unusable)));             // white gear is the junk tier's business
    CHECK(!GearOk(Gear(14, 4, 50, R::Unusable)));             // epic and better never
    CHECK(!GearOk(Gear(15, 0, 50, R::Unusable)));

    auto with = [&](void (*mutate)(ai::WonLootReliefCandidate&))
    {
        ai::WonLootReliefCandidate c = base;
        mutate(c);
        return c;
    };
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isSoulbound = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isEquipped = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isNoUserDestroy = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isQuestItem = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isKey = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isBag = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isHearthstone = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isProfessionTool = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isReagentOrConsumableUsed = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isAmmo = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isGuildOrderStock = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.hasForceUsage = true; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.isEquippable = false; })));
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.onTestOrPoolAccount = false; })));   // a real player's own alt: gear stays
    CHECK(GearOk(base));                                                                          // a test/pool-account bot: allowed (the master is not read)
    CHECK(!GearOk(with([](ai::WonLootReliefCandidate& c) { c.itemId = 0; })));

    // usage: only the vendor-like values (plus BAD_EQUIP) may go
    CHECK(GearOk(Gear(16, 2, 1, R::Unusable, 2)));
    CHECK(!GearOk(Gear(17, 2, 1, R::Unusable, kUsageEquip)));
    CHECK(!GearOk(Gear(18, 2, 1, R::Unusable, kUsageQuest)));
    CHECK(!GearOk(Gear(19, 2, 1, R::Unusable, kUsageSkill)));
    CHECK(!GearOk(Gear(20, 2, 1, R::Unusable, kUsageKeep)));
    CHECK(!GearOk(Gear(21, 2, 1, R::Unusable, 8)));           // disenchant: an enchanter keeps it

    // the plan's needs: a protected id is never picked, the next one is
    std::vector<ai::WonLootReliefCandidate> list = { Gear(30, 2, 10, R::Unusable), Gear(31, 2, 20, R::Unusable) };
    CHECK(PickGear(list, { 30 }) == 1);
    CHECK(PickGear(list, { 30, 31 }) == -1);
    CHECK(PickGear(list, {}, true) == -1);

    // the junk tier does not read the account: a grey on any non-autonomous bot still goes
    CHECK(ai::IsRunBagReliefEligible(Junk(40, 0, 5), false, nullptr, 0));

    CHECK(std::string(ai::RunGearReliefReasonText(R::TooHighLevel)).find("level") != std::string::npos);
    CHECK(std::string(ai::RunGearReliefReasonText(R::Unusable)).find("cannot use") != std::string::npos);
    CHECK(std::string(ai::RunGearReliefReasonText(R::DuplicateOfWorn)).find("duplicate") != std::string::npos);
}

static void pickup_checks_guard_inventory_and_two_pending_wins()
{
    // Unreachable / invalid slot: makeRoom and autostore are never called, bags stay intact.
    int destroyed = 0;
    int stored = 0;
    CHECK(ai::AttemptWonLootSlotPickup(
        false,
        [&]() { ++destroyed; return true; },
        [&]() { ++stored; },
        [&]() { return true; }) == ai::WonLootPickupStatus::SlotInvalid);
    CHECK(destroyed == 0);
    CHECK(stored == 0);

    // Full bags (no disposable junk): autostore is never called.
    CHECK(ai::AttemptWonLootSlotPickup(
        true,
        [&]() { return false; },
        [&]() { ++stored; },
        [&]() { return true; }) == ai::WonLootPickupStatus::FullBags);
    CHECK(stored == 0);

    // Autostore did not consume the slot: caller must not clear the pending entry.
    CHECK(ai::AttemptWonLootSlotPickup(
        true,
        [&]() { ++destroyed; return true; },
        [&]() { ++stored; },
        [&]() { return false; }) == ai::WonLootPickupStatus::StoreFailed);
    CHECK(destroyed == 1);
    CHECK(stored == 1);

    // Reachable source with two pending wins and only one disposable stack:
    // win 1 frees 1 stack and succeeds; win 2 stops at FullBags without freeing anything else.
    int junkStacks = 1;
    int freeSlots = 0;
    struct Pending { unsigned slot; bool looted; };
    std::vector<Pending> wins = { {0, false}, {1, false} };
    for (Pending& win : wins)
    {
        ai::WonLootPickupStatus const st = ai::AttemptWonLootSlotPickup(
            true,
            [&]()
            {
                if (freeSlots > 0)
                    return true;
                if (junkStacks <= 0)
                    return false;
                --junkStacks;
                ++freeSlots;
                return true;
            },
            [&]()
            {
                if (freeSlots > 0)
                {
                    --freeSlots;
                    win.looted = true;
                }
            },
            [&]() { return win.looted; });
        if (win.slot == 0)
            CHECK(st == ai::WonLootPickupStatus::Taken);
        else
            CHECK(st == ai::WonLootPickupStatus::FullBags);
    }
    CHECK(junkStacks == 0);
    CHECK(freeSlots == 0);
    CHECK(wins[0].looted);
    CHECK(!wins[1].looted);
}

int main()
{
    pending_window_is_the_loot_stack_window();
    vendor_like_usage_is_disposable();
    eligibility_protects_what_the_bot_needs();
    grey_goes_first_then_the_cheapest();
    read_only_capacity_respects_eligibility_and_autonomous_alts();
    run_relief_never_covers_a_needed_item();
    run_gear_relief_order_is_unusable_then_level_then_duplicates_cheapest_first();
    proficiency_is_lacking_only_when_the_item_needs_a_skill_the_bot_lacks();
    recoverable_refusals_keep_the_piece_unless_it_is_level_gated();
    equip_refusal_facts_classify_the_core_answer();
    run_gear_relief_protections();
    pickup_checks_guard_inventory_and_two_pending_wins();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
