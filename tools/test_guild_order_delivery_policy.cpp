// Standalone test for runtime/GuildOrderDeliveryPolicy.h (guild order delivery)
// and runtime/GuildOrderDeliveryQueue.h (world-thread handoff).
// No core, no DB: feeds ClassifyDelivery plain counters.
#include "../runtime/GuildOrderDeliveryPolicy.h"
#include "../runtime/GuildOrderWorkPolicy.h"
#include "../runtime/GuildOrderDeliveryQueue.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace TortoiseBots::GuildOrders;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main()
{
    // ForeverCore numbers bank tabs from 0 and allows 8: a guild with its
    // first tab bought stores deposits in tab 0.
    CHECK(kDeliveryFirstTab == 0);
    CHECK(kDeliveryTabCount == 8);
    CHECK(kDeliveryBankRetries == 3);

    // Tabs are tried in order, 0 through 7.
    CHECK(DeliveryTabAt(0) == 0);
    CHECK(DeliveryTabAt(7) == 7);
    for (size_t i = 1; i < kDeliveryTabCount; ++i)
        CHECK(DeliveryTabAt(i) == DeliveryTabAt(i - 1) + 1);

    // Bank refusal needs consecutive empty passes.
    CHECK(!BankRefused(0));
    CHECK(!BankRefused(2));
    CHECK(BankRefused(3));
    CHECK(BankRefused(9));

    // Amount reached without mail: done; with any mailed stack: mailed.
    CHECK(ClassifyDelivery(10, 10, false, true) == DeliveryOutcome::Done);
    CHECK(ClassifyDelivery(12, 10, false, true) == DeliveryOutcome::Done);
    CHECK(ClassifyDelivery(10, 10, true, true) == DeliveryOutcome::Mailed);
    CHECK(ClassifyDelivery(12, 10, true, true) == DeliveryOutcome::Mailed);
    CHECK(ClassifyDelivery(0, 5, false, true) == DeliveryOutcome::BackToWork);
    CHECK(ClassifyDelivery(9, 10, true, true) == DeliveryOutcome::BackToWork);
    CHECK(ClassifyDelivery(9, 10, false, true) == DeliveryOutcome::BackToWork);

    // Nothing moved at all: stuck, never back to work.
    CHECK(ClassifyDelivery(0, 5, false, false) == DeliveryOutcome::Stuck);
    CHECK(ClassifyDelivery(9, 10, true, false) == DeliveryOutcome::Stuck);
    CHECK(ClassifyDelivery(0, 1, false, false) == DeliveryOutcome::Stuck);

    // The delivery ends when the quota is reached, when the bank refused
    // after retries, or when the bot holds no more of the order item.
    CHECK(DeliveryFinished(0, 5, 10, 10));
    CHECK(DeliveryFinished(0, 5, 12, 10));
    CHECK(!DeliveryFinished(0, 5, 9, 10));
    CHECK(!DeliveryFinished(2, 5, 9, 10));
    CHECK(DeliveryFinished(3, 5, 9, 10));
    CHECK(DeliveryFinished(3, 5, 0, 10));

    // Partial delivery over several passes: the last stack banked in an
    // earlier pass, so this pass moves nothing, yet the bank accepted
    // items during the delivery. Empty bags end the delivery at once and
    // the order goes back to work for the missing remainder.
    CHECK(DeliveryFinished(1, 0, 80, 100));
    CHECK(ClassifyDelivery(80, 100, false, true) == DeliveryOutcome::BackToWork);
    // Same shape when the pass moved the last carried stack itself.
    CHECK(DeliveryFinished(0, 0, 80, 100));

    // A bank that took nothing over the retries still mails or ends
    // stuck: held items mean more passes (or the mail leg), never work.
    CHECK(ClassifyDelivery(0, 10, false, false) == DeliveryOutcome::Stuck);
    CHECK(ClassifyDelivery(0, 10, true, false) == DeliveryOutcome::Stuck);

    // A timed-out delivery never goes back to work.
    CHECK(DeliveryTimeoutEnds(OrderReason::Timeout, DeliveryOutcome::BackToWork));
    CHECK(DeliveryTimeoutEnds(OrderReason::Timeout, DeliveryOutcome::Stuck));
    CHECK(!DeliveryTimeoutEnds(OrderReason::Timeout, DeliveryOutcome::Done));
    CHECK(!DeliveryTimeoutEnds(OrderReason::Timeout, DeliveryOutcome::Mailed));
    CHECK(!DeliveryTimeoutEnds(OrderReason::BagsFull, DeliveryOutcome::BackToWork));
    CHECK(!DeliveryTimeoutEnds(OrderReason::None, DeliveryOutcome::BackToWork));

    // The drain never touches more than the order still needs.
    CHECK(DeliveryNeeded(0, 10) == 10);
    CHECK(DeliveryNeeded(7, 10) == 3);
    CHECK(DeliveryNeeded(10, 10) == 0);
    CHECK(DeliveryNeeded(12, 10) == 0);

    // Whole stacks move only while the quota is unmet.
    CHECK(DeliveryMovesOn(0, 10));
    CHECK(DeliveryMovesOn(9, 10));
    CHECK(!DeliveryMovesOn(10, 10));
    CHECK(!DeliveryMovesOn(12, 10));

    // Smallest stack first, first wins ties, empty means none.
    {
        uint32_t counts[] = { 20, 5, 12 };
        CHECK(SmallestStackAt(counts, 3) == 1);
        uint32_t tied[] = { 5, 5 };
        CHECK(SmallestStackAt(tied, 2) == 0);
        CHECK(SmallestStackAt(nullptr, 0) == 0);
    }

    // One stack per mail.
    CHECK(DeliveryMailCount(0) == 0);
    CHECK(DeliveryMailCount(1) == 1);
    CHECK(DeliveryMailCount(7) == 7);

    // The giver-surplus split: the giver's remaining share still in the bags
    // mails home, the rest keeps the bank path. The giver's share was spent
    // first, so the row only names what the bot did not already use.
    {
        GiverSurplusSplit none = SplitGiverSurplus(500, 8, 0);
        CHECK(none.giverReturn == 0 && none.bankRemainder == 8);
        GiverSurplusSplit full = SplitGiverSurplus(500, 8, 20);
        CHECK(full.giverReturn == 8 && full.bankRemainder == 0);
        GiverSurplusSplit part = SplitGiverSurplus(500, 8, 5);
        CHECK(part.giverReturn == 5 && part.bankRemainder == 3);
        GiverSurplusSplit empty = SplitGiverSurplus(500, 0, 5);
        CHECK(empty.giverReturn == 0 && empty.bankRemainder == 0);
        CHECK(empty.itemId == 500);
    }
    // Spending consumes the giver's share first: the row only names what the
    // bot did not already use at the end, so consumption narrows both legs.
    {
        GiverSpendShare all = SplitGiverSpend(6, 10, 10);
        CHECK(all.giverSpent == 6 && all.gainSpent == 0);
        GiverSpendShare over = SplitGiverSpend(12, 10, 10);
        CHECK(over.giverSpent == 10 && over.gainSpent == 2);
        GiverSpendShare gainOnly = SplitGiverSpend(4, 0, 10);
        CHECK(gainOnly.giverSpent == 0 && gainOnly.gainSpent == 4);
        GiverSpendShare capped = SplitGiverSpend(12, 3, 4);
        CHECK(capped.giverSpent == 3 && capped.gainSpent == 4);
        GiverSpendShare none = SplitGiverSpend(0, 3, 4);
        CHECK(none.giverSpent == 0 && none.gainSpent == 0);
    }

    // Three banker searches in a row that offer nothing flip the delivery
    // to the mail leg; anything offered resets the count.
    CHECK(kDeliveryNoBankerMails == 3);
    CHECK(!DeliveryMailsAfterNoBanker(0));
    CHECK(!DeliveryMailsAfterNoBanker(2));
    CHECK(DeliveryMailsAfterNoBanker(3));
    CHECK(DeliveryMailsAfterNoBanker(9));

    // A guild with no bank tabs at all skips the banker search: the
    // delivery walks straight to a mailbox instead of hunting a banker
    // whose bank has nowhere to put the items.
    CHECK(DeliverySkipsBanker(0));
    CHECK(!DeliverySkipsBanker(1));
    CHECK(!DeliverySkipsBanker(5));

    // The order turns to delivery on the first tick the held amount reaches
    // the quota: equality is the switch, not one item later. The w12 reports
    // read late switches, but the log shows the deliver-walk on the tick the
    // bags crossed (Dinkla 9 -> 11 between 01:38:53 and 01:40:36, delivering
    // at 01:40:36); the lateness was the farm filling after the deadline.
    {
        OrderStepInput in;
        in.type = OrderType::Farm;
        in.want = 10;
        in.delivered = 1;
        in.inBags = 9;             // exactly reached, split across a partial
        in.canDeliverBank = true;  // hand-off in reach
        in.canGather = true;       // a node is still in sight: delivery wins
        OrderStepDecision const d = DecideOrderStep(in);
        CHECK(d.action == OrderStepAction::DeliverBank);
        CHECK(d.have == 10);
        CHECK(d.remaining == 0);
        CHECK(std::string(d.reason) == "deliver-bank");
    }
    {
        OrderStepInput in;
        in.type = OrderType::Farm;
        in.want = 10;
        in.inBags = 10;            // all in the bags
        in.canDeliverMail = true;  // only a mailbox in reach
        in.canGather = true;
        OrderStepDecision const d = DecideOrderStep(in);
        CHECK(d.action == OrderStepAction::DeliverMail);
        CHECK(d.have == 10 && d.remaining == 0);
        CHECK(std::string(d.reason) == "deliver-mail");
    }
    {
        OrderStepInput in;
        in.type = OrderType::Farm;
        in.want = 10;
        in.inBags = 10;            // neither carrier in reach: walk
        in.canGather = true;
        OrderStepDecision const d = DecideOrderStep(in);
        CHECK(d.action == OrderStepAction::DeliverBags);
        CHECK(std::string(d.reason) == "deliver-away");
    }
    {
        OrderStepInput in;
        in.type = OrderType::Farm;
        in.want = 10;
        in.inBags = 9;             // one short: keep gathering, never deliver
        in.canGather = true;
        OrderStepDecision const d = DecideOrderStep(in);
        CHECK(d.action == OrderStepAction::Gather);
        CHECK(d.remaining == 1);
    }
    {
        OrderStepInput in;
        in.type = OrderType::Farm;
        in.want = 10;
        in.delivered = 10;         // already handed over, bags empty
        in.inBags = 0;
        in.canGather = true;
        OrderStepDecision const d = DecideOrderStep(in);
        CHECK(d.action == OrderStepAction::Complete);
    }

    // The delivery walk keeps its own point: the engine's travel clock expires
    // on fights, deaths and the flight staging, and taking another candidate
    // there sends the bot to a farther mailbox.
    CHECK(DeliveryTripStep(true, true, false) == DeliveryTripAction::Keep);
    // Our clock ran out (a stop for a fight, a death) or the engine parked the
    // destination in cooldown: re-arm the same point.
    CHECK(DeliveryTripStep(true, false, false) == DeliveryTripAction::ReArm);
    // Another purpose's pick holds the engine target: take ours back.
    CHECK(DeliveryTripStep(false, true, false) == DeliveryTripAction::ReArm);
    CHECK(DeliveryTripStep(false, false, false) == DeliveryTripAction::ReArm);
    // The engine cleared the point after repeated failed moves: spend it,
    // never walk into the same wall again.
    CHECK(DeliveryTripStep(false, false, true) == DeliveryTripAction::Spend);

    // A walk that stops getting closer spends its budget and hands the stock
    // over from where the bot stands; a tick that closes the gap restarts it.
    CHECK(kDeliveryWalkStallSeconds == 8 * 60);
    CHECK(!DeliveryWalkStalled(0));
    CHECK(!DeliveryWalkStalled(7 * 60));
    CHECK(DeliveryWalkStalled(8 * 60));
    CHECK(DeliveryWalkStalled(9 * 60 + 59));
    {
        float best = -1.0f;
        CHECK(DeliveryWalkProgressed(best, 500.0f));      // first measurement
        CHECK(best == 500.0f);
        CHECK(!DeliveryWalkProgressed(best, 495.0f));     // less than the step
        CHECK(best == 500.0f);
        CHECK(DeliveryWalkProgressed(best, 489.0f));      // closes more than a step
        CHECK(best == 489.0f);
        CHECK(!DeliveryWalkProgressed(best, 520.0f));     // retreating does not count
        CHECK(best == 489.0f);
        CHECK(DeliveryWalkProgressed(best, 478.0f));
    }

    // The whole walk is bounded even while each stretch keeps closing the gap,
    // and the row heartbeat runs once a minute.
    CHECK(!DeliveryWalkExpired(0));
    CHECK(!DeliveryWalkExpired(kDeliveryWalkCapSeconds - 1));
    CHECK(DeliveryWalkExpired(kDeliveryWalkCapSeconds));
    CHECK(kDeliveryWalkCapSeconds > kDeliveryWalkStallSeconds);
    CHECK(DeliveryRowWriteDue(0, 1000));
    CHECK(!DeliveryRowWriteDue(1000, 1000 + kDeliveryRowWriteSeconds * 1000 - 1));
    CHECK(DeliveryRowWriteDue(1000, 1000 + kDeliveryRowWriteSeconds * 1000));
    CHECK(DeliveryRowWriteDue(1000, 1000 + kDeliveryRowWriteSeconds * 1000 + 5));

    // The first road death changes the delivery walk to a flight; the next
    // death after that flight stops the walk and hands the stock over from
    // where the bot stands. Sylvaril died three times in forty minutes before
    // the old three-then-three cap spoke.
    CHECK(kDeliveryDeathRerouteDeaths == 1);
    CHECK(kDeliveryDeathHandOverDeaths == 2);
    CHECK(DeliveryDeathMoveFor(0, false) == DeliveryDeathMove::None);
    CHECK(DeliveryDeathMoveFor(1, false) == DeliveryDeathMove::Reroute);
    CHECK(DeliveryDeathMoveFor(2, false) == DeliveryDeathMove::HandOver);
    CHECK(DeliveryDeathMoveFor(99, false) == DeliveryDeathMove::HandOver);
    CHECK(DeliveryDeathMoveFor(0, true) == DeliveryDeathMove::None);
    CHECK(DeliveryDeathMoveFor(1, true) == DeliveryDeathMove::HandOver);
    CHECK(DeliveryDeathMoveFor(99, true) == DeliveryDeathMove::HandOver);

    // The guild bank is the planned hand-off; a mailbox wins only when the
    // bank is unusable, absent, or much farther.
    CHECK(DeliveryPrefersMail(false, 100.0f, 900.0f));     // no usable bank
    CHECK(DeliveryPrefersMail(true, 100.0f, 40.0f));      // mail 40 * 2 < bank 100
    CHECK(DeliveryPrefersMail(true, 100.0f, 49.0f));      // mail 49 * 2 < bank 100
    CHECK(!DeliveryPrefersMail(true, 100.0f, 50.0f));     // exactly half is not much closer
    CHECK(!DeliveryPrefersMail(true, 60.0f, 40.0f));      // 40 is nearer but not half of 60
    CHECK(!DeliveryPrefersMail(true, 100.0f, -1.0f));     // no mailbox known
    CHECK(DeliveryPrefersMail(true, -1.0f, 600.0f));      // no banker point

    // One request per bot pending; the drain takes all in arrival order.
    DeliveryQueue queue;
    CHECK(queue.PendingCount() == 0);
    CHECK(queue.Enqueue(7, 100));
    CHECK(!queue.Enqueue(7, 200));
    CHECK(queue.Enqueue(8, 300));
    CHECK(queue.PendingCount() == 2);
    {
        std::vector<PendingDelivery> batch = queue.TakeAll();
        CHECK(batch.size() == 2);
        CHECK(batch[0].botGuidLow == 7 && batch[0].itemId == 100);
        CHECK(batch[1].botGuidLow == 8 && batch[1].itemId == 300);
    }
    CHECK(queue.PendingCount() == 0);
    CHECK(queue.TakeAll().empty());
    CHECK(queue.Enqueue(7, 200));
    queue.Clear();
    CHECK(queue.PendingCount() == 0);
    if (failures == 0)
        std::printf("test_guild_order_delivery_policy ok\n");
    return failures ? 1 : 0;
}
