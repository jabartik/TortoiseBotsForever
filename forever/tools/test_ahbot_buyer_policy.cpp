// Standalone policy test for the offline auction-house buyer's ForeverCore rules
// (forever/src/host/TbHostAhBotBuyerPure.h) and the TB verdict it acts on
// (runtime/policy/ah/AhBotServicePolicy.h).
// Build and run:
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_ahbot_buyer_policy.cpp -o /tmp/test_ahbot_buyer_policy && /tmp/test_ahbot_buyer_policy

#include "../src/host/TbHostAhBotBuyerPure.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace
{
int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using namespace tbhost::ahbot;

BuyCandidateFacts APlayerListing()
{
    BuyCandidateFacts facts;
    facts.ownerKind = OwnerKind::Player;
    facts.ageSeconds = 3600;
    facts.buyoutOrUnitPrice = 1000;
    return facts;
}

bool Accepted(BuyCandidateFacts const& facts, bool includeBotListings = false)
{
    return IsBuyCandidate(facts, includeBotListings, 300);
}
} // namespace

int main()
{
    // A listing the seller itself owns (a seller character, or the seller account) is not a market offer: buying
    // it would move gold from nowhere to the seller.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.ownerIsSeller = true;
        CHECK(!Accepted(facts));

        facts = APlayerListing();
        facts.ownerIsSellerAccount = true;
        CHECK(!Accepted(facts));

        facts = APlayerListing();
        facts.ownerEmpty = true;
        CHECK(!Accepted(facts));

        // The plain player listing is the baseline every other case departs from.
        CHECK(Accepted(APlayerListing()));
    }

    // A listing a seller character already bid on is left alone.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.bidderIsSeller = true;
        CHECK(!Accepted(facts));
    }

    // Pool bots' listings are skipped by default (conjured-gold loop); IncludeBotListings restores TB parity.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.ownerKind = OwnerKind::Pool;
        CHECK(!Accepted(facts));
        CHECK(Accepted(facts, true));
    }

    // An owner whose account could not be verified is not a player: paying it could turn conjured buyer gold
    // back into pool gold, so it is skipped even with IncludeBotListings on.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.ownerKind = OwnerKind::Unknown;
        CHECK(!Accepted(facts));
        CHECK(!Accepted(facts, true));
        CHECK(!IsBidOnlyListing(facts, true, 300));

        // The default construction is Unknown, not Player: a caller that forgets to classify cannot buy.
        BuyCandidateFacts unclassified;
        unclassified.ageSeconds = 3600;
        unclassified.buyoutOrUnitPrice = 1000;
        CHECK(!Accepted(unclassified));
    }

    // A listing posted 10 s ago is too fresh to judge; the threshold itself is old enough.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.ageSeconds = 10;
        CHECK(!Accepted(facts));

        facts.ageSeconds = 299;
        CHECK(!Accepted(facts));

        facts.ageSeconds = 300;
        CHECK(Accepted(facts));
    }

    // Expired and buyout-less listings are never candidates.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.expired = true;
        CHECK(!Accepted(facts));

        facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        CHECK(!Accepted(facts));
    }

    // The configuration decides whether a bid-only listing is a candidate; a buyout listing always is.
    {
        BuyCandidateFacts facts = APlayerListing();
        CHECK(IsBuyerCandidate(facts, false, 300, false));
        CHECK(IsBuyerCandidate(facts, false, 300, true));

        facts.buyoutOrUnitPrice = 0;
        CHECK(!IsBuyerCandidate(facts, false, 300, false));   // skipped and counted instead
        CHECK(IsBuyerCandidate(facts, false, 300, true));     // the bid switch makes it a candidate

        // The pool and offline rules still apply to a bid-only listing with bidding on.
        facts.ownerKind = OwnerKind::Pool;
        CHECK(!IsBuyerCandidate(facts, false, 300, true));
        CHECK(IsBuyerCandidate(facts, true, 300, true));

        // A poster who is still online may be bid on (the bid writes him no mail and notifies him at once), but a
        // connected bidder never: his refund would reach a live mailbox before the commit.
        facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        facts.ownerConnected = true;
        CHECK(IsBuyerCandidate(facts, true, 300, true));  // the bid switch admits an online poster
        CHECK(IsBidCandidate(facts, true, 300));
        CHECK(!IsBuyerCandidate(facts, true, 300, false));  // a buyout still waits for him to log off

        facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        facts.bidderConnected = true;
        CHECK(!IsBuyerCandidate(facts, true, 300, true));
        CHECK(!IsBidCandidate(facts, true, 300));
    }

    // A listing with no buyout only takes a bid: never a buyout candidate, but counted in skipped-bid when the
    // configuration excludes it.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        CHECK(!Accepted(facts));
        CHECK(IsBidOnlyListing(facts, false, 300));

        // The seller's own, a seller bid and a pool listing are not counted either.
        facts.ownerIsSeller = true;
        CHECK(!IsBidOnlyListing(facts, false, 300));

        facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        facts.ownerKind = OwnerKind::Pool;
        CHECK(!IsBidOnlyListing(facts, false, 300));
        CHECK(IsBidOnlyListing(facts, true, 300));

        facts = APlayerListing();
        facts.buyoutOrUnitPrice = 0;
        facts.ageSeconds = 10;
        CHECK(!IsBidOnlyListing(facts, false, 300));

        // A listing with a buyout is a candidate, not a skipped bid.
        CHECK(!IsBidOnlyListing(APlayerListing(), false, 300));
    }

    // A commodity costs unit price times every item; anything else costs its one price.
    {
        bool overflow = true;
        CHECK(BuyoutTotal(true, 25, 20, overflow) == 500);
        CHECK(!overflow);
        CHECK(BuyoutTotal(false, 500, 20, overflow) == 500);
        CHECK(!overflow);

        // A product that does not fit uint64 is refused, not wrapped.
        CHECK(BuyoutTotal(true, std::numeric_limits<std::uint64_t>::max(), 2, overflow) == 0);
        CHECK(overflow);
        CHECK(!BuyerAmountFits(0));

        // A price over the uint32 buyer rule is refused.
        CHECK(!BuyerAmountFits(kBuyerMaxCopper + 1));
        CHECK(BuyerAmountFits(kBuyerMaxCopper));
        CHECK(BuyerAmountFits(1));

        // A core value wider than the rule's uint32 is clamped to the cap, never wrapped to a lower price.
        CHECK(ClampBuyerCopper(500) == 500);
        CHECK(ClampBuyerCopper(kBuyerMaxCopper) == kBuyerMaxCopper);
        CHECK(ClampBuyerCopper(kBuyerMaxCopper + 1) == kBuyerMaxCopper);
        CHECK(ClampBuyerCopper(std::numeric_limits<std::uint64_t>::max()) == kBuyerMaxCopper);
    }

    // The TB rule answers Bid when there is no buyout (or when the bid stays under a buyout). With bidding on the
    // bid is acted on; with it off the verdict is a configuration skip. A buyout under the fair value is always acted
    // on, whatever the bid switch says.
    {
        ai::AhBotBuyEval const bid = ai::EvaluateAhBotBuyerCandidate(
            /*buyout*/ 0, /*currentBid*/ 0, /*startbid*/ 100, /*outbidIncrement*/ 5,
            /*fairPerUnit*/ 1000, /*stackCount*/ 1, /*vendorSellPrice*/ 0,
            /*alwaysBidMax*/ false, /*preventOverpay*/ true);
        CHECK(bid.action == ai::AhBotBuyDecision::Bid);
        CHECK(BuyerActFor(bid, true) == BuyerAct::Bid);
        CHECK(BuyerActFor(bid, false) == BuyerAct::None);
        CHECK(BidRefusedByConfig(bid, false));
        CHECK(!BidRefusedByConfig(bid, true));

        // `AlwaysBidMaxCalculatedPrice` bids the whole fair value, not the posting's minimum.
        ai::AhBotBuyEval const maxBid = ai::EvaluateAhBotBuyerCandidate(
            0, 0, 100, 5, 1000, 1, 0, /*alwaysBidMax*/ true, true);
        CHECK(maxBid.action == ai::AhBotBuyDecision::Bid);
        CHECK(maxBid.amount == 1000);

        ai::AhBotBuyEval const buyout = ai::EvaluateAhBotBuyerCandidate(
            500, 0, 100, 5, 1000, 1, 0, false, true);
        CHECK(buyout.action == ai::AhBotBuyDecision::Buyout);
        CHECK(BuyerActFor(buyout, true) == BuyerAct::Buyout);
        CHECK(BuyerActFor(buyout, false) == BuyerAct::Buyout);

        // A buyout above the fair value is refused, but the listing's own minimum bid is still a bid.
        ai::AhBotBuyEval const tooExpensive = ai::EvaluateAhBotBuyerCandidate(
            5000, 0, 100, 5, 1000, 1, 0, false, true);
        CHECK(tooExpensive.action == ai::AhBotBuyDecision::Bid);
        CHECK(BuyerActFor(tooExpensive, true) == BuyerAct::Bid);
        CHECK(BuyerActFor(tooExpensive, false) == BuyerAct::None);

        // A minimum bid above the fair value is a price skip, never a configuration skip.
        ai::AhBotBuyEval const minimumTooHigh = ai::EvaluateAhBotBuyerCandidate(
            0, 0, 5000, 5, 1000, 1, 0, false, true);
        CHECK(minimumTooHigh.action == ai::AhBotBuyDecision::Skip);
        CHECK(BuyerActFor(minimumTooHigh, true) == BuyerAct::None);
        CHECK(!BidRefusedByConfig(minimumTooHigh, true));
    }

    // The refusal names the status counts: the first rule a listing fails, none for a market listing.
    {
        BuyCandidateFacts facts = APlayerListing();
        CHECK(MarketListingRefusal(facts, false, 300) == nullptr);
        facts.ownerKind = OwnerKind::Unknown;
        CHECK(std::string(MarketListingRefusal(facts, false, 300)) == "owner-unknown");
        facts.ageSeconds = 10;
        CHECK(std::string(MarketListingRefusal(facts, false, 300)) == "too-young");
        facts = APlayerListing();
        facts.ownerConnected = true;
        CHECK(std::string(MarketListingRefusal(facts, false, 300)) == "owner-online");
        CHECK(MarketListingRefusal(facts, false, 300, /*ownerOnlineOk*/ true) == nullptr);
    }

    // A fresh player listing carries its minimum as the amount with no bidder: the first bid goes on top of it. The
    // amount is the outbid base, so the rule bids minimum + increment, as the core's own bid handler asks.
    {
        CHECK(BidStateBiddable(/*bidAmount*/ 100, /*minBid*/ 100, /*hasBidder*/ false));
        CHECK(BidStateBiddable(0, 100, false));
        CHECK(BidStateBiddable(150, 100, true));
        CHECK(!BidStateBiddable(150, 100, false));

        ai::AhBotBuyEval const firstBid = ai::EvaluateAhBotBuyerCandidate(
            0, /*currentBid*/ 100, /*startbid*/ 100, /*outbidIncrement*/ 5, 1000, 1, 0, false, true);
        CHECK(firstBid.action == ai::AhBotBuyDecision::Bid);
        CHECK(firstBid.amount == 105);
    }

    // The vendor guard: an item the pool's vendor set holds is not bought or bid above its vendor sell price.
    {
        ai::AhBotBuyEval const overVendor = ai::EvaluateAhBotBuyerCandidate(
            500, 0, 100, 5, 1000, 1, /*vendorSellPrice*/ 400, false, /*preventOverpay*/ true);
        CHECK(overVendor.action == ai::AhBotBuyDecision::Skip);
        CHECK(BuyerActFor(overVendor, true) == BuyerAct::None);

        ai::AhBotBuyEval const overVendorBid = ai::EvaluateAhBotBuyerCandidate(
            0, 0, 100, 5, 1000, 1, /*vendorSellPrice*/ 90, false, /*preventOverpay*/ true);
        CHECK(overVendorBid.action == ai::AhBotBuyDecision::Skip);
        CHECK(BuyerActFor(overVendorBid, true) == BuyerAct::None);

        ai::AhBotBuyEval const underVendor = ai::EvaluateAhBotBuyerCandidate(
            300, 0, 100, 5, 1000, 1, 400, false, true);
        CHECK(underVendor.action == ai::AhBotBuyDecision::Buyout);

        // With the guard off the same posting is bought.
        ai::AhBotBuyEval const guardOff = ai::EvaluateAhBotBuyerCandidate(
            500, 0, 100, 5, 1000, 1, 400, false, false);
        CHECK(guardOff.action == ai::AhBotBuyDecision::Buyout);
    }

    // The vendor guard compares the whole posting with what a vendor pays for the whole stack: the template's sell
    // price is per item. A 20-stack at 100 copper each is worth 2000, so a 1000-copper buyout is under it.
    {
        CHECK(VendorStackValue(100, 20) == 2000);
        CHECK(VendorStackValue(100, 1) == 100);
        CHECK(VendorStackValue(0, 20) == 0);
        CHECK(VendorStackValue(100, 0) == 0);
        CHECK(VendorStackValue(kBuyerMaxCopper, 2) == kBuyerMaxCopper);   // clamped, never wrapped

        std::uint32_t const stackValue = VendorStackValue(100, 20);
        ai::AhBotBuyEval const stackUnderVendor = ai::EvaluateAhBotBuyerCandidate(
            /*buyout*/ 1000, 0, 100, 5, /*fairPerUnit*/ 1000, /*stackCount*/ 20, stackValue, false, true);
        CHECK(stackUnderVendor.action == ai::AhBotBuyDecision::Buyout);

        // Above the stack's vendor value it is still refused: 2500 > 2000.
        ai::AhBotBuyEval const stackOverVendor = ai::EvaluateAhBotBuyerCandidate(
            2500, 0, 100, 5, 2000, 20, stackValue, false, true);
        CHECK(stackOverVendor.action == ai::AhBotBuyDecision::Skip);
        CHECK(BuyerActFor(stackOverVendor, true) == BuyerAct::None);
    }

    // The per-cycle candidate count comes from TB's "a-b" range.
    {
        CHECK(PickCount({ 1, 1 }, 0) == 1);
        CHECK(PickCount({ 3, 7 }, 0) == 3);
        CHECK(PickCount({ 3, 7 }, 4) == 7);
        CHECK(PickCount({ 3, 7 }, 5) == 3);
        CHECK(PickCount({ 5, 2 }, 9) == 5);   // ParseAhBotRange never yields this; the count still cannot exceed it
    }

    // A buyout waits for a connected poster and a connected bidder: its sold mail or refund would reach a live
    // mailbox before the database has the sale, and a rolled-back settlement would then pay gold out of nowhere.
    // A bid writes the poster nothing, so an online poster may be bid on; a connected bidder is still excluded.
    {
        BuyCandidateFacts facts = APlayerListing();
        facts.ownerConnected = true;
        CHECK(!Accepted(facts));
        CHECK(!Accepted(facts, true));
        CHECK(!IsBidOnlyListing(facts, true, 300));
        CHECK(IsBidCandidate(facts, true, 300));

        facts = APlayerListing();
        facts.bidderConnected = true;
        CHECK(!Accepted(facts));
        CHECK(!Accepted(facts, true));
        CHECK(!IsBidOnlyListing(facts, true, 300));
        CHECK(!IsBidCandidate(facts, true, 300));
    }

    // The scan cursor: a rotated start, one wrap so the ids before it are still examined, then a rebuild.
    {
        BuyScanCursor cursor;
        cursor.Begin(10, 0);
        CHECK(cursor.Index() == 0);
        for (std::size_t i = 0; i < 10; ++i)
        {
            CHECK(cursor.Index() == i);
            CHECK(!cursor.Complete());
            cursor.Step();
        }
        CHECK(cursor.Complete());
        CHECK(cursor.examined == 10);

        // The rotation is taken modulo the house size: 13 % 10 = 3, so the sweep starts at 3 and wraps to 0..2.
        cursor.Begin(10, 13);
        CHECK(cursor.Index() == 3);
        std::size_t const order[10] = { 3, 4, 5, 6, 7, 8, 9, 0, 1, 2 };
        for (std::size_t i = 0; i < 10; ++i)
        {
            CHECK(cursor.Index() == order[i]);
            CHECK(!cursor.Complete());
            cursor.Step();
        }
        CHECK(cursor.Complete());

        // An empty house is complete at once (the caller queues nothing and moves on).
        cursor.Begin(0, 5);
        CHECK(cursor.Complete());
        CHECK(cursor.examined == 0);
        cursor.Step();
        CHECK(cursor.examined == 0);

        // One id: the first step wraps back onto the start and completes the sweep.
        cursor.Begin(1, 0);
        CHECK(cursor.Index() == 0);
        CHECK(!cursor.Complete());
        cursor.Step();
        CHECK(cursor.Complete());
    }

    // The starvation regression: at the default target of one, an overpriced first listing fills the cycle's
    // candidates and the cursor stays on the listing after it, so the affordable second listing is examined by the
    // next cycle instead of waiting for the sweep to wrap (or never).
    {
        BuyScanCursor cursor;
        cursor.Begin(2, 0);
        std::vector<std::size_t> examined;
        std::size_t candidates = 0;
        std::size_t const target = 1;
        // Cycle one: examine the first listing, find a candidate, stop.
        while (!cursor.Complete() && candidates < target && cursor.examined < kBuyerScanCap)
        {
            examined.push_back(cursor.Index());
            cursor.Step();
            ++candidates;
        }
        CHECK(candidates == 1);
        CHECK(examined.size() == 1 && examined[0] == 0);
        // Cycle two starts where the first stopped: the second listing is reached, not skipped.
        cursor.examined = 0;
        candidates = 0;
        while (!cursor.Complete() && candidates < target && cursor.examined < kBuyerScanCap)
        {
            examined.push_back(cursor.Index());
            cursor.Step();
            ++candidates;
        }
        CHECK(examined.size() == 2 && examined[1] == 1);
        CHECK(cursor.Complete());

        // A house larger than the per-cycle cap: the sweep continues on the next cycle instead of restarting.
        cursor.Begin(5, 0);
        for (std::size_t i = 0; i < 2; ++i)   // cycle one, cap 2
            cursor.Step();
        CHECK(cursor.examined == 2);
        CHECK(cursor.Index() == 2 && !cursor.Complete());
        cursor.examined = 0;                  // cycle two
        CHECK(cursor.Index() == 2);
        for (std::size_t i = 0; i < 3; ++i)
            cursor.Step();
        CHECK(cursor.Complete());
    }

    // A finished house is finished before its index is read again (review: a completed sweep restarted the same
    // house indefinitely). One pass per house per cycle, and the next house is reached.
    {
        CHECK(NextBuyScanAction(false, true, 0) == BuyScanAction::Finish);
        CHECK(NextBuyScanAction(true, true, 5) == BuyScanAction::Finish);
        CHECK(NextBuyScanAction(false, false, 0) == BuyScanAction::Index);
        CHECK(NextBuyScanAction(true, false, 5) == BuyScanAction::Examine);
        // An index that holds no id is never examined: it is read again (and then finishes) instead.
        CHECK(NextBuyScanAction(true, false, 0) == BuyScanAction::Index);

        // The scan loop over two houses: the first has three listings and no candidate, the second one candidate.
        struct House { std::size_t size; std::size_t candidateAt; BuyScanCursor cursor; bool indexed = false;
                       bool done = false; std::size_t examined = 0; std::size_t candidates = 0; };
        std::vector<House> houses = { { 3, std::size_t(-1), {} }, { 2, 1, {} } };
        std::size_t houseIndex = 0;
        std::size_t steps = 0;
        std::size_t indexReads = 0;
        while (houseIndex < houses.size() && steps < 1000)
        {
            ++steps;
            House& h = houses[houseIndex];
            switch (NextBuyScanAction(h.indexed, h.done, h.cursor.size))
            {
                case BuyScanAction::Finish:
                    h.done = false;
                    ++houseIndex;
                    break;
                case BuyScanAction::Index:
                    ++indexReads;
                    h.cursor.Begin(h.size, 0);
                    {
                        BuyIndexRead const read = AfterIndexRead(h.cursor);
                        h.indexed = read.indexed;
                        h.done = read.doneThisCycle;
                    }
                    break;
                case BuyScanAction::Examine:
                {
                    std::size_t const id = h.cursor.Index();
                    h.cursor.Step();
                    ++h.examined;
                    if (h.cursor.Complete())
                    {
                        h.indexed = false;
                        h.done = true;
                    }
                    if (id == h.candidateAt)
                        ++h.candidates;
                    break;
                }
            }
        }
        CHECK(houseIndex == houses.size());          // the cycle ends: it reached the second house and finished
        CHECK(houses[0].examined == 3);              // one pass over the first house, not a second
        CHECK(houses[1].examined == 2 && houses[1].candidates == 1);
        CHECK(indexReads == 2);                      // each house's index read once this cycle
        CHECK(!houses[0].indexed && !houses[1].indexed);  // the next cycle reads them again
    }

    // An empty house never leaves a usable index behind (review: the next cycle examined an empty vector). Reading
    // its index marks it done without marking it indexed, and the resumed pass has no id to examine.
    {
        BuyScanCursor cursor;
        cursor.Begin(0, 0);
        BuyIndexRead const empty = AfterIndexRead(cursor);
        CHECK(!empty.indexed);
        CHECK(empty.doneThisCycle);
        CHECK(NextBuyScanAction(empty.indexed, empty.doneThisCycle, 0) == BuyScanAction::Finish);

        // A one-listing index is marked usable but not done, and its single id is examined once.
        cursor.Begin(1, 0);
        BuyIndexRead const one = AfterIndexRead(cursor);
        CHECK(one.indexed && !one.doneThisCycle);
        CHECK(NextBuyScanAction(one.indexed, one.doneThisCycle, 1) == BuyScanAction::Examine);
    }

    // The buyer bids where a player may bid: not on a stackable listing, and not on one without a minimum bid.
    {
        CHECK(!ListingTakesBids(/*commodity*/ true, /*minBid*/ 0));
        CHECK(!ListingTakesBids(true, 100));
        CHECK(!ListingTakesBids(false, 0));  // a single item posted with a buyout only, no bidder
        CHECK(ListingTakesBids(false, 100));

        // A buyout verdict is untouched, whatever the listing takes.
        ai::AhBotBuyEval const buyout = ai::EvaluateAhBotBuyerCandidate(
            /*buyout*/ 500, /*currentBid*/ 0, /*startbid*/ 0, 0, 1000, 1, 0, /*alwaysBidMax*/ true, true);
        CHECK(buyout.action == ai::AhBotBuyDecision::Buyout && buyout.amount == 500);
        CHECK(BuyerActFor(buyout, false) == BuyerAct::Buyout && BuyerActFor(buyout, true) == BuyerAct::Buyout);
    }

    // The buyer runs only where a purchase is one transaction that commits in order (#1385): a core that runs a
    // transaction whole after a lost connection, and one characters database worker.
    {
        CHECK(BuyerStartRefusal(true, 1) == nullptr);
        CHECK(BuyerStartRefusal(true, 0) == nullptr);  // the core itself refuses to open a pool with none
        CHECK(BuyerStartRefusal(true, 2) != nullptr);
        CHECK(BuyerStartRefusal(true, 32) != nullptr);
        CHECK(BuyerStartRefusal(false, 1) != nullptr);
        CHECK(std::string(BuyerStartRefusal(false, 1)).find("0.1.41") != std::string::npos);
        CHECK(std::string(BuyerStartRefusal(true, 2)).find("CharacterDatabase.WorkerThreads") != std::string::npos);
    }

    std::printf("PASS: %d checks\n", checks);
    return 0;
}
