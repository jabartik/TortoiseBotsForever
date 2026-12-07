// Standalone test for the guild bank's item leg: the craft-order reagent
// decision picks a bank withdrawal before the other acquisition legs, the
// startup pass plans only the guild_bank_right write it needs, and a refused
// tab keeps the lane off long enough not to probe every tick.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -pedantic -I. tools/test_guild_order_bank_source.cpp
//       -o /tmp/test_guild_order_bank_source && /tmp/test_guild_order_bank_source

#include "ai/playerbot/policy/profession/CraftForSelfPolicy.h"
#include "forever/src/host/TbHostCraftOrderPure.h"
#include "forever/src/host/TbHostGuildOrderAccessPure.h"
#include "runtime/GuildOrderBankPolicy.h"
#include "runtime/GuildOrderWorkPolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace craft = tbhost::craft_order;
namespace access = tbhost::guild_order_access;
namespace guild = TortoiseBots::GuildOrders;
namespace prof = TortoiseBots::prof;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static void TestBankBeforeTheOtherLegs()
{
    // The bank holds the missing reagent: take it before a sub-craft, an
    // auction purchase or a node.
    {
        std::vector<craft::ReagentRequirement> reqs = {
            { 2770, 2, 0, true, true, true, true },
        };
        craft::CraftReagentDecision const d = craft::DecideCraftReagentStep(reqs);
        CHECK(d.action == craft::CraftReagentAction::WithdrawBank);
        CHECK(d.reagentItemId == 2770);
        CHECK(d.missingCount == 2);
    }
    // A denied bank lane (or the setting off) falls back to the normal legs.
    {
        std::vector<craft::ReagentRequirement> reqs = {
            { 2770, 2, 0, true, true, true, false },
        };
        craft::CraftReagentDecision const d = craft::DecideCraftReagentStep(reqs);
        CHECK(d.action == craft::CraftReagentAction::CraftSub);
    }
    // Nothing missing means the target craft runs, bank stocked or not.
    {
        std::vector<craft::ReagentRequirement> reqs = {
            { 2770, 2, 2, false, false, false, true },
        };
        craft::CraftReagentDecision const d = craft::DecideCraftReagentStep(reqs);
        CHECK(d.action == craft::CraftReagentAction::CraftTarget);
    }
    // The first missing reagent decides: a later reagent's bank stock does
    // not jump ahead of it.
    {
        std::vector<craft::ReagentRequirement> reqs = {
            { 2320, 1, 0, false, false, false, false },
            { 2770, 2, 0, false, false, false, true },
        };
        craft::CraftReagentDecision const d = craft::DecideCraftReagentStep(reqs);
        CHECK(d.action == craft::CraftReagentAction::MissingReagents);
        CHECK(d.reagentItemId == 2320);
        CHECK(d.missingCount == 1);
    }
}

static void TestCraftLegNeedsTheRecipeNotStock()
{
    // A tailoring order whose cloth is not in the bags yet: the cast gate says
    // no (that is correct), but the recipe gate must say yes, or the leg that
    // fetches the cloth never runs and the order dies on its first tick.
    prof::CraftFacts facts;
    facts.spellId = 2963;
    facts.known = true;
    facts.skillId = 197;
    facts.reqSkill = 1;
    facts.botSkill = 299;
    facts.freeBagSlots = 4;
    facts.reagents.push_back({ 2589, 2, 0 });
    CHECK(!prof::EvaluateCraftForSelf(facts).allow);
    CHECK(std::strcmp(prof::EvaluateCraftForSelf(facts).code, "reagents") == 0);
    CHECK(prof::EvaluateCraftRecipe(facts).allow);

    // Skill and knowledge still gate the recipe itself.
    {
        prof::CraftFacts lowSkill = facts;
        lowSkill.botSkill = 0;
        lowSkill.reqSkill = 250;
        CHECK(!prof::EvaluateCraftRecipe(lowSkill).allow);
        CHECK(std::strcmp(prof::EvaluateCraftRecipe(lowSkill).code, "skill") == 0);
    }
    {
        prof::CraftFacts unknown = facts;
        unknown.known = false;
        CHECK(!prof::EvaluateCraftRecipe(unknown).allow);
        CHECK(std::strcmp(prof::EvaluateCraftRecipe(unknown).code, "unknown-recipe") == 0);
    }
    {
        prof::CraftFacts noTool = facts;
        noTool.hasRequiredTool = false;
        CHECK(!prof::EvaluateCraftRecipe(noTool).allow);
        CHECK(std::strcmp(prof::EvaluateCraftRecipe(noTool).code, "tool") == 0);
    }

    // The plan: a castable-now gate hides the craft leg and ends the order
    // "cannot: travel" with no bank probe; the recipe gate picks the craft leg,
    // whose reagent ladder takes the bank stock first.
    guild::OrderStepInput in;
    in.type = guild::OrderType::Craft;
    in.want = 1;
    in.canCraft = prof::EvaluateCraftForSelf(facts).allow;
    CHECK(guild::DecideOrderStep(in).action == guild::OrderStepAction::CannotTravel);
    in.canCraft = prof::EvaluateCraftRecipe(facts).allow;
    CHECK(guild::DecideOrderStep(in).action == guild::OrderStepAction::Craft);
    std::vector<craft::ReagentRequirement> reqs = {
        { 2589, 2, 0, false, false, false, true },
    };
    CHECK(craft::DecideCraftReagentStep(reqs).action == craft::CraftReagentAction::WithdrawBank);
}

static void TestTabGrant()
{
    CHECK(!access::PlanBotRankTabGrant(false, true, 0, 0).write);
    CHECK(!access::PlanBotRankTabGrant(true, false, 0, 0).write);

    // Absent row: view, deposit and an unlimited slot budget.
    {
        access::BankTabGrant const g = access::PlanBotRankTabGrant(true, true, 0, 0);
        CHECK(g.write);
        CHECK(g.rights == access::kBankRightDepositItem);
        CHECK(g.slots == access::kBotRankTabSlots);
    }
    // View-only row: raise the rights, fill the missing slot budget.
    {
        access::BankTabGrant const g = access::PlanBotRankTabGrant(true, true, access::kBankRightViewTab, 0);
        CHECK(g.write);
        CHECK(g.rights == access::kBankRightDepositItem);
        CHECK(g.slots == access::kBotRankTabSlots);
    }
    // Deposit rights with a positive daily budget are already enough.
    CHECK(!access::PlanBotRankTabGrant(true, true, access::kBankRightDepositItem, 10).write);
    // A zero or negative budget is raised to unlimited.
    {
        access::BankTabGrant const g = access::PlanBotRankTabGrant(true, true, access::kBankRightDepositItem, 0);
        CHECK(g.write);
        CHECK(g.rights == access::kBankRightDepositItem);
        CHECK(g.slots == access::kBotRankTabSlots);
    }
    // Never lower: extra rights and a master-set positive limit stay.
    CHECK(!access::PlanBotRankTabGrant(true, true, 0x07, 20).write);
    {
        access::BankTabGrant const g = access::PlanBotRankTabGrant(true, true, access::kBankRightViewTab | 0x04, 20);
        CHECK(g.write);
        CHECK(g.rights == 0x07);
        CHECK(g.slots == 20);
    }
    // The core's full mask is the signed -1; a missing slot budget must not
    // write it back as 255 into the signed tinyint.
    {
        access::BankTabGrant const g = access::PlanBotRankTabGrant(true, true, 0xFF, 0);
        CHECK(g.write);
        CHECK(g.rights == -1);
        CHECK(g.slots == access::kBotRankTabSlots);
    }
}

static void TestOrderTravelBlockedByMaster()
{
    using namespace TortoiseBots::GuildOrders;
    // A free bot or a normal companion travels for the order.
    CHECK(!OrderTravelBlockedByMaster(false, true));
    CHECK(!OrderTravelBlockedByMaster(false, false));
    CHECK(!OrderTravelBlockedByMaster(true, true));
    // A bot bound to a real player whose kit will not leave cannot: refuse.
    CHECK(OrderTravelBlockedByMaster(true, false));
}

static void TestBankLaneTiming()
{
    using namespace TortoiseBots::GuildOrders;
    CHECK(!BankLaneBlocked(false, 1000, 900));
    CHECK(!BankLaneBlocked(true, 1000, 0));
    CHECK(BankLaneBlocked(true, 1000, 900));
    CHECK(!BankLaneBlocked(true, 900 + kBankLaneRetryMs, 900));
    CHECK(BankCountFresh(500, 0) == false);
    CHECK(BankCountFresh(500, 400));
    CHECK(!BankCountFresh(400 + kBankCountCacheMs, 400));
}

static void TestBankSetupAndSharedGate()
{
    // A bot-led guild with no tab buys tab 1; the master deposits the shortfall.
    {
        access::BotGuildBankSetup const plan = access::PlanBotGuildBankSetup(true, false, 0);
        CHECK(plan.buyFirstTab);
        CHECK(plan.depositCopper == access::kFirstGuildBankTabCopper);
    }
    {
        access::BotGuildBankSetup const plan = access::PlanBotGuildBankSetup(true, false, 750000);
        CHECK(plan.buyFirstTab);
        CHECK(plan.depositCopper == 250000);
    }
    CHECK(!access::PlanBotGuildBankSetup(false, false, 0).buyFirstTab);
    CHECK(!access::PlanBotGuildBankSetup(true, true, 0).buyFirstTab);

    // A purchase the characters read cannot see yet (the core commits the row
    // asynchronously) counts as a tab: no second deposit, and tab 0 is planned
    // for the grant from the core's in-memory list.
    CHECK(access::GuildBankTabExists(0, true));
    CHECK(access::GuildBankTabExists(1, false));
    CHECK(!access::GuildBankTabExists(0, false));
    // A readable read with no rows is the normal no-tab case and still buys;
    // only the column guard refusing the query is unreadable (the pool's null
    // QueryResult means zero rows, not a failure).
    CHECK(access::ClassifyBankTabRead(true, 0) == access::BankTabRead::NoTab);
    CHECK(access::ClassifyBankTabRead(true, 1) == access::BankTabRead::Tabs);
    CHECK(access::ClassifyBankTabRead(false, 0) == access::BankTabRead::Unreadable);
    {
        CHECK(access::ClassifyBankTabRead(true, 0) == access::BankTabRead::NoTab);
        access::BotGuildBankSetup const plan =
            access::PlanBotGuildBankSetup(true, access::GuildBankTabExists(0, false), 0);
        CHECK(plan.buyFirstTab);
        CHECK(plan.depositCopper == access::kFirstGuildBankTabCopper);
    }
    CHECK(!access::PlanBotGuildBankSetup(true, access::GuildBankTabExists(0, true), 0).buyFirstTab);
    CHECK(access::PlanBotGuildBankSetup(true, access::GuildBankTabExists(0, true), 0).depositCopper == 0);
    {
        std::vector<access::BankTabState> const tabs = access::BankTabsToGrant({}, true);
        CHECK(tabs.size() == 1);
        CHECK(tabs[0].tabId == 0 && tabs[0].rights == 0 && tabs[0].slots == 0);
    }
    CHECK(access::BankTabsToGrant({}, false).empty());
    {
        std::vector<access::BankTabState> const tabs =
            access::BankTabsToGrant({ { 0, access::kBankRightDepositItem, 5 } }, true);
        CHECK(tabs.size() == 1 && tabs[0].rights == access::kBankRightDepositItem && tabs[0].slots == 5);
    }

    // The shared delivery/craft gate: deposit needs VIEW|PUT, withdrawal VIEW
    // and a positive budget, and the master passes on a bought tab alone.
    CHECK(access::TabServesGuildBankOp({ 0, access::kBankRightDepositItem, 0 }, access::GuildBankOp::Deposit));
    CHECK(!access::TabServesGuildBankOp({ 0, access::kBankRightViewTab, 5 }, access::GuildBankOp::Deposit));
    CHECK(access::TabServesGuildBankOp({ 0, access::kBankRightViewTab, 5 }, access::GuildBankOp::Withdraw));
    CHECK(!access::TabServesGuildBankOp({ 0, access::kBankRightViewTab, 0 }, access::GuildBankOp::Withdraw));
    CHECK(!access::AnyTabServesGuildBankOp({}, access::GuildBankOp::Deposit, true));
    CHECK(access::AnyTabServesGuildBankOp({ { 0, 0, 0 } }, access::GuildBankOp::Withdraw, true));

    // Every bought tab gets the grant; already sufficient rows stay untouched.
    std::vector<access::BankTabGrantWrite> const writes = access::PlanBotRankTabGrants(
        { { 0, access::kBankRightDepositItem, 10 }, { 1, access::kBankRightViewTab, 0 } }, true);
    CHECK(writes.size() == 1);
    CHECK(writes[0].tabId == 1);
    CHECK(writes[0].rights == access::kBankRightDepositItem);
    CHECK(writes[0].slots == access::kBotRankTabSlots);
    CHECK(access::PlanBotRankTabGrants({ { 0, 0, 0 } }, false).empty());
}

int main()
{
    TestBankBeforeTheOtherLegs();
    TestCraftLegNeedsTheRecipeNotStock();
    TestOrderTravelBlockedByMaster();
    TestTabGrant();
    TestBankLaneTiming();
    TestBankSetupAndSharedGate();
    std::printf("PASS: test_guild_order_bank_source (%d checks, 0 failed)\n", checks);
    return 0;
}
