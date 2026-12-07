// Standalone test for runtime/GuildOrderCancelDepositPolicy.h (a cancelled
// order with stock in the bags still hands it over).
// No core, no DB: feeds the policy plain row facts.
#include "../runtime/GuildOrderCancelDepositPolicy.h"

#include <cstdio>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    // Live case: a working parent order holding part of its quota (3 of 10)
    // hands those items over instead of ending with them in its bags.
    CHECK(CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 3, 0, 10));
    // A working child holding its full quota deposits on cancel.
    CHECK(CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 4, 0, 4));
    // Already delivering stays delivering.
    CHECK(CancelledChildDeposits(OrderState::Delivering, OrderReason::None, 0, 4, 0, 4));
    // Delivering with an empty bag still owns the row: the drain re-checks it.
    CHECK(CancelledChildDeposits(OrderState::Delivering, OrderReason::None, 0, 0, 0, 4));
    // Empty bags: nothing to deposit.
    CHECK(!CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 0, 0, 4));
    // Mailbox-only stock still needs the pickup leg the cancelled row no
    // longer runs, so it does not count for the deposit.
    CHECK(!CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 0, 4, 4));
    // Mailbox items on top of a full bag quota do not block the deposit.
    CHECK(CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 4, 2, 4));
    // Partially delivered plus the rest in bags reaches the quota.
    CHECK(CancelledChildDeposits(OrderState::Working, OrderReason::None, 1, 3, 0, 4));
    // Extra stock over a delivered quota hands over too: the cancel ends the
    // order, and what it carries is still the guild's.
    CHECK(CancelledChildDeposits(OrderState::Working, OrderReason::None, 4, 1, 0, 4));
    // No bag stock, nothing to mail whatever was delivered before.
    CHECK(!CancelledChildDeposits(OrderState::Working, OrderReason::None, 4, 0, 0, 4));
    // Finished rows are not working children: they never reach the branch.
    CHECK(!CancelledChildDeposits(OrderState::Cant, OrderReason::NoProgress, 0, 4, 0, 4));
    CHECK(!CancelledChildDeposits(OrderState::Done, OrderReason::None, 4, 0, 0, 4));
    // A grouped child waits on the group, it never handled items.
    CHECK(!CancelledChildDeposits(OrderState::Working, OrderReason::Grouped, 0, 4, 0, 4));
    // Zero quota or non-order rows deposit nothing.
    CHECK(!CancelledChildDeposits(OrderState::Working, OrderReason::None, 0, 4, 0, 0));
    CHECK(!CancelledChildDeposits(OrderState::Waiting, OrderReason::NeedItems, 0, 4, 0, 4));

    // A cancelled delivery keeps running after a second cancel, and it owns
    // the bot until the bags are empty.
    CHECK(CancelledDeliveryRuns(true, OrderState::Delivering));
    CHECK(!CancelledDeliveryRuns(false, OrderState::Delivering));
    CHECK(!CancelledDeliveryRuns(true, OrderState::Working));
    CHECK(!CancelledDeliveryRuns(true, OrderState::Cant));
    // The hand-over ends on empty bags, not on reaching the cancelled quota.
    CHECK(CancelledDeliveryDone(0));
    CHECK(!CancelledDeliveryDone(1));
    CHECK(!CancelledDeliveryDone(10));

    // A refused give drops last round's terminal row, but never a row that
    // still carries value.
    CHECK(RefusedGiveForgetsRow(false, 0, OrderState::Cant));
    CHECK(RefusedGiveForgetsRow(false, 0, OrderState::Done));
    CHECK(RefusedGiveForgetsRow(false, 0, OrderState::Mailed));
    CHECK(!RefusedGiveForgetsRow(false, 0, OrderState::Stocked));
    CHECK(!RefusedGiveForgetsRow(false, 0, OrderState::Working));
    CHECK(!RefusedGiveForgetsRow(false, 0, OrderState::Delivering));
    CHECK(!RefusedGiveForgetsRow(false, 7, OrderState::Cant));
    CHECK(!RefusedGiveForgetsRow(true, 0, OrderState::Cant));

    if (failures == 0)
        std::printf("test_guild_order_cancel_deposit_policy ok\n");
    return failures ? 1 : 0;
}
