// Pure tests for the guild-order access control (TbHostGuildOrderAccessPure.h).
// Build & run:
//   g++ -std=c++17 -I. -Iforever/src forever/tools/test_guild_order_access_policy.cpp -o /tmp/test_guild_order_access_policy && /tmp/test_guild_order_access_policy
#include "host/TbHostGuildOrderAccessPure.h"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace tbhost::guild_order_access;

int main()
{
    // A member counts as an order bot only when the module owns it; a player's
    // own character never does.
    assert(IsGuildOrderBot(true, false));
    assert(!IsGuildOrderBot(false, false));
    assert(!IsGuildOrderBot(true, true));
    assert(!IsGuildOrderBot(false, true));

    // Default is the lowest rank; a master-only guild keeps rank 0.
    assert(DefaultBotRank(5) == 4);
    assert(DefaultBotRank(2) == 1);
    assert(DefaultBotRank(1) == 0);
    assert(DefaultBotRank(0) == 0);

    // The chosen rank is clamped into the guild's ranks, never the master.
    assert(ClampBotRank(1, 5) == 1);
    assert(ClampBotRank(3, 5) == 3);
    assert(ClampBotRank(0, 5) == 1);
    assert(ClampBotRank(4, 5) == 4);
    assert(ClampBotRank(9, 5) == 4);
    assert(ClampBotRank(0, 1) == 0);

    // The guild master is never moved.
    assert(!BotRankMayMoveMember(0));
    assert(BotRankMayMoveMember(1));
    assert(BotRankMayMoveMember(4));

    // The bot rank applies only in guilds with a real player member, and never
    // when the feature is off.
    assert(BotRankAppliesInGuild(true, 1));
    assert(!BotRankAppliesInGuild(false, 1));
    assert(!BotRankAppliesInGuild(true, 0));
    assert(!BotRankAppliesInGuild(false, 0));

    // Deposit needs both the view and the put-item bit; 0xff is FULL.
    std::vector<uint32_t> ok, denied;
    SplitBankTabs({ kBankRightDepositItem, kBankRightViewTab, 0x00, 0xff, kBankRightPutItem }, kBankRightDepositItem, ok, denied);
    assert(ok.size() == 2 && ok[0] == 1 && ok[1] == 4);
    assert(denied.size() == 3 && denied[0] == 2 && denied[1] == 3 && denied[2] == 5);
    SplitBankTabs({}, kBankRightDepositItem, ok, denied);
    assert(ok.empty() && denied.empty());

    assert(FormatTabList(ok) == "-");
    ok = { 1, 3, 4 };
    assert(FormatTabList(ok) == "1,3,4");

    // Rank ids come from the guild's ranks in order.
    uint32_t rankId = 0;
    assert(RankIdAtOrder({ 0, 2, 7 }, 1, rankId) && rankId == 2);
    assert(!RankIdAtOrder({ 0, 2, 7 }, 3, rankId));

    // Orders: a real player of the bot's guild who may edit officer notes.
    assert(MayGiveOrders(true, true, true));
    assert(!MayGiveOrders(false, true, true));   // a bot session
    assert(!MayGiveOrders(true, false, true));   // another guild
    assert(!MayGiveOrders(true, true, false));   // rank without the note right

    // Rank changes: a real player whose rank may promote and demote.
    assert(MayChangeBotRank(true, true, true));
    assert(!MayChangeBotRank(false, true, true));
    assert(!MayChangeBotRank(true, false, true));
    assert(!MayChangeBotRank(true, true, false));

    // Reassign: the checks run in a fixed order.
    assert(CheckReassign(true, false, true, true, false, true) == ReassignVerdict::Allowed);
    assert(CheckReassign(false, false, true, true, false, true) == ReassignVerdict::NoOrder);
    assert(CheckReassign(true, true, true, true, false, true) == ReassignVerdict::SameBot);
    assert(CheckReassign(true, false, false, true, false, true) == ReassignVerdict::NoGuild);
    assert(CheckReassign(true, false, true, false, false, true) == ReassignVerdict::TargetElsewhere);
    assert(CheckReassign(true, false, true, true, true, true) == ReassignVerdict::TargetBusy);
    assert(CheckReassign(true, false, true, true, false, false) == ReassignVerdict::TargetNotOrderBot);

    // Only running rows and stocked keep orders block a target.
    assert(OrderKeepsBotBusy(true, false, false, false));   // working
    assert(OrderKeepsBotBusy(true, false, false, true));    // stocked
    assert(!OrderKeepsBotBusy(true, false, true, false));   // done/cant
    assert(!OrderKeepsBotBusy(true, true, false, false));   // parked refund stub
    assert(!OrderKeepsBotBusy(false, false, false, false)); // no row

    // A bought tab serves deposits with VIEW|PUT, withdrawals with VIEW and a
    // positive daily budget; the master passes as long as a tab exists.
    assert(TabServesGuildBankOp({ 0, kBankRightDepositItem, 0 }, GuildBankOp::Deposit));
    assert(!TabServesGuildBankOp({ 0, kBankRightViewTab, 10 }, GuildBankOp::Deposit));
    assert(TabServesGuildBankOp({ 0, kBankRightViewTab, 1 }, GuildBankOp::Withdraw));
    assert(!TabServesGuildBankOp({ 0, kBankRightViewTab, 0 }, GuildBankOp::Withdraw));
    assert(!TabServesGuildBankOp({ 0, kBankRightPutItem, 10 }, GuildBankOp::Withdraw));
    assert(AnyTabServesGuildBankOp({ { 0, kBankRightDepositItem, 0 } }, GuildBankOp::Deposit, false));
    assert(!AnyTabServesGuildBankOp({ { 0, kBankRightDepositItem, 0 } }, GuildBankOp::Withdraw, false));
    assert(!AnyTabServesGuildBankOp({}, GuildBankOp::Deposit, true));   // no tab at all
    assert(AnyTabServesGuildBankOp({ { 0, 0, 0 } }, GuildBankOp::Withdraw, true)); // master bypass

    // A bot-led guild with no tab buys tab 1 and deposits the shortfall; a
    // player-led guild and a guild that already has a tab are never bought for.
    {
        BotGuildBankSetup const plan = PlanBotGuildBankSetup(true, false, 0);
        assert(plan.buyFirstTab);
        assert(plan.depositCopper == kFirstGuildBankTabCopper);
    }
    {
        BotGuildBankSetup const plan = PlanBotGuildBankSetup(true, false, 600000);
        assert(plan.buyFirstTab);
        assert(plan.depositCopper == 400000);
    }
    {
        BotGuildBankSetup const plan = PlanBotGuildBankSetup(true, false, kFirstGuildBankTabCopper);
        assert(plan.buyFirstTab);
        assert(plan.depositCopper == 0);
    }
    assert(!PlanBotGuildBankSetup(false, false, 0).buyFirstTab);
    assert(!PlanBotGuildBankSetup(true, true, 0).buyFirstTab);

    // A tab the core bought is authoritative before its characters row lands:
    // the next pass must not deposit the price again.
    assert(GuildBankTabExists(0, true));
    assert(GuildBankTabExists(1, false));
    assert(!GuildBankTabExists(0, false));
    // A readable read with no rows is the normal no-tab case and still buys;
    // only the column guard refusing the query is unreadable (the pool's null
    // QueryResult means zero rows, not a failure).
    assert(ClassifyBankTabRead(true, 0) == BankTabRead::NoTab);
    assert(ClassifyBankTabRead(true, 1) == BankTabRead::Tabs);
    assert(ClassifyBankTabRead(false, 0) == BankTabRead::Unreadable);
    {
        BankTabRead const read = ClassifyBankTabRead(true, 0);
        assert(read == BankTabRead::NoTab);
        BotGuildBankSetup const plan = PlanBotGuildBankSetup(true, GuildBankTabExists(0, false), 0);
        assert(plan.buyFirstTab);
        assert(plan.depositCopper == kFirstGuildBankTabCopper);
    }
    assert(!PlanBotGuildBankSetup(true, GuildBankTabExists(0, true), 0).buyFirstTab);
    assert(PlanBotGuildBankSetup(true, GuildBankTabExists(0, true), 0).depositCopper == 0);

    // Every bought tab is granted the same raise-only deposit/withdraw rows.
    {
        std::vector<BankTabGrantWrite> const writes = PlanBotRankTabGrants(
            { { 0, kBankRightDepositItem, 10 }, { 1, kBankRightViewTab, 0 }, { 2, 0, 0 } }, true);
        assert(writes.size() == 2);
        assert(writes[0].tabId == 1 && writes[0].rights == kBankRightDepositItem && writes[0].slots == kBotRankTabSlots);
        assert(writes[1].tabId == 2 && writes[1].rights == kBankRightDepositItem && writes[1].slots == kBotRankTabSlots);
    }
    assert(PlanBotRankTabGrants({ { 0, kBankRightDepositItem, 10 } }, false).empty());
    assert(PlanBotRankTabGrants({ { 0, kBankRightDepositItem, 10 } }, true).empty());

    using std::chrono::seconds;
    auto const boughtAt = std::chrono::steady_clock::time_point{};
    auto const checks = BankTabPurchaseChecks(boughtAt);
    assert(checks[0] == boughtAt + seconds(2));
    assert(checks[1] == boughtAt + seconds(6));
    assert(checks[2] == boughtAt + seconds(20));
    for (uint8_t purchased : { 1, 2, 6 })
        for (auto const commitDelay : { seconds(1), seconds(5) })
        {
            std::vector<BankTabState> rows;
            uint8_t const newTab = purchased - 1;
            for (uint8_t tab = 0; tab < newTab; ++tab)
                rows.push_back({ tab, kBankRightDepositItem, 12 });
            bool committed = false;
            int grants = 0;
            for (auto const due : checks)
            {
                if (!committed && due >= boughtAt + commitDelay)
                {
                    rows.push_back({ newTab, 0, 0 });
                    committed = true;
                }
                auto const writes = PlanBotRankTabGrants(rows, true);
                if (writes.empty())
                    continue;
                assert(writes.size() == 1 && writes.front().tabId == newTab);
                assert(due == checks[commitDelay == seconds(1) ? 0 : 1]);
                rows.back().rights = static_cast<uint8_t>(writes.front().rights);
                rows.back().slots = writes.front().slots;
                ++grants;
            }
            assert(grants == 1);
        }

    return 0;
}
