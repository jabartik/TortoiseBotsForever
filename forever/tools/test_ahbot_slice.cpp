#include "../src/host/TbHostAhBotSlice.h"
#include "../src/host/TbHostAhBotSellerPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string_view>

using namespace tbhost::ahbot;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using Listing = std::pair<std::uint32_t, std::uint32_t>;

void CheckSellerStatus()
{
    using Status = SellerState;
    char const* const readFailure = "could not read seller data, retrying in 60 seconds";
    struct Case
    {
        SellerFacts facts;
        Status state;
        char const* reason;
    };
    Case const cases[] = {
        {{true, false, nullptr, true, false, true, false}, Status::On, nullptr},
        {{false, false, nullptr, true, false, true, false}, Status::Off, "disabled by configuration"},
        {{true, true, nullptr, true, false, true, false}, Status::Off, "the core auction house bot is enabled"},
        {{true, false, readFailure, true, false, true, false}, Status::Stopped, readFailure},
        {{true, false, "sell round table missing, apply the characters migrations", true, false, false, false},
            Status::Stopped, "sell round table missing, apply the characters migrations"},
        {{true, false, "a write was not confirmed, checking listings in 60 seconds", true, false, false, false},
            Status::Stopped, "a write was not confirmed, checking listings in 60 seconds"},
        {{true, false, nullptr, false, false, true, false}, Status::Stopped, "seller characters are not ready"},
        {{true, false, nullptr, true, true, true, false}, Status::Busy, "waiting for a seller write to finish"},
        {{true, false, nullptr, true, false, false, false}, Status::Busy, "reading the sell round"},
        {{true, false, nullptr, true, false, true, true}, Status::Busy, "settling earlier listings"},
        {{false, false, nullptr, true, true, true, false}, Status::Off, "disabled by configuration"},
        {{true, false, readFailure, true, false, false, false}, Status::Stopped, readFailure},
        {{true, false, nullptr, false, true, true, false}, Status::Stopped, "seller characters are not ready"}
    };
    for (Case const& test : cases)
    {
        auto const status = ClassifySeller(test.facts);
        CHECK(status.state == test.state);
        CHECK((status.reason == nullptr) == (test.reason == nullptr));
        if (test.reason)
            CHECK(std::string_view(status.reason) == test.reason);
    }
}

void CheckSellerWrites()
{
    using Change = SellerListingChange;
    using Evidence = SellerWriteEvidence;
    using ListingAction = SellerListingAction;
    using Counter = SellerCounter;
    using Removal = SellerRemoval;

    struct BidCase
    {
        bool hasBidder;
        bool canRefund;
        Removal expected;
    };
    BidCase const bids[] = {
        {false, false, Removal::Remove},
        {false, true, Removal::Remove},
        {true, false, Removal::Keep},
        {true, true, Removal::RefundAndRemove}
    };
    for (auto const& bid : bids)
        CHECK(PlanSellerRemoval(bid.hasBidder, bid.canRefund) == bid.expected);

    struct WriteCase
    {
        Evidence evidence;
        ListingAction added;
        ListingAction removed;
        bool additionCommitted;
        bool removalCommitted;
    };
    WriteCase const writes[] = {
        {Evidence::Confirmed, ListingAction::Restore, ListingAction::Discard, true, true},
        {Evidence::Failed, ListingAction::Hold, ListingAction::Hold, false, false},
        {Evidence::Unknown, ListingAction::Hold, ListingAction::Hold, false, false},
        {Evidence::RowPresent, ListingAction::Restore, ListingAction::Restore, true, false},
        {Evidence::RowGone, ListingAction::Discard, ListingAction::Discard, false, true}
    };
    std::pair<Change, Counter> const removals[] = {
        {Change::Expired, Counter::Expired},
        {Change::Retired, Counter::RetiredRemoved},
        {Change::Emptied, Counter::None}
    };
    for (auto const& write : writes)
    {
        CHECK(SellerWriteNeedsRead(write.evidence) == (write.added == ListingAction::Hold));
        auto const added = SettleSellerListing(Change::Added, write.evidence);
        CHECK(added.listing == write.added);
        CHECK(added.counter == (write.additionCommitted ? Counter::Listed : Counter::None));
        for (auto const& [change, counter] : removals)
        {
            auto const removed = SettleSellerListing(change, write.evidence);
            CHECK(removed.listing == write.removed);
            CHECK(removed.counter == (write.removalCommitted ? counter : Counter::None));
        }
    }

    struct RecoveryCase
    {
        Evidence commit;
        Evidence read;
        bool committed;
    };
    RecoveryCase const recoveries[] = {
        {Evidence::Failed, Evidence::RowPresent, false},
        {Evidence::Unknown, Evidence::RowPresent, false},
        {Evidence::Unknown, Evidence::RowGone, true}
    };
    for (auto const& bid : bids)
    {
        auto const removal = PlanSellerRemoval(bid.hasBidder, bid.canRefund);
        if (removal == Removal::Keep)
            continue;
        unsigned const refund = removal == Removal::RefundAndRemove ? 1 : 0;
        for (auto const& recovery : recoveries)
        {
            // A missing commit answer means the cancellation and mail may have committed together.
            auto const waiting = SettleSellerListing(Change::Emptied, recovery.commit);
            CHECK(waiting.listing == ListingAction::Hold);
            unsigned refunds = recovery.committed ? refund : 0;
            auto const settled = SettleSellerListing(Change::Emptied, recovery.read);
            CHECK(refunds == (settled.listing == ListingAction::Discard && bid.hasBidder ? 1 : 0));
            if (settled.listing == ListingAction::Restore)
                refunds += refund;  // a later explicit cancellation succeeds
            CHECK(refunds == (bid.hasBidder ? 1 : 0));
        }
    }
}

int main()
{
    CheckSellerStatus();
    CheckSellerWrites();
    struct Case
    {
        AuctionIndex index;
        std::vector<unsigned> budgets;
        std::vector<std::vector<Listing>> expected;
        bool anotherRoundIsDue = false;
        bool removeBetweenTicks = false;
    };
    unsigned const all = std::numeric_limits<unsigned>::max();
    Case const cases[] = {
        { {{2, {1, 4, 7}}, {6, {8}}}, {0, 2, all}, {{}, {{2, 1}, {2, 4}}, {{2, 7}, {6, 8}}} },
        { {{2, {1, 4}}, {6, {8}}}, {1, all}, {{{2, 1}}, {{2, 4}, {6, 8}}}, true },
        { {{2, {}}, {6, {8}}}, {all}, {{{6, 8}}} },
        { {}, {all}, {{}} },
        { {{2, {1, 4, 7}}}, {1, all}, {{{2, 1}}, {{2, 7}}}, false, true },
        { {{2, {1, 4}}}, {1}, {{{2, 1}}} }
    };
    for (Case const& test : cases)
    {
        AuctionIndex index = test.index;
        AuctionWalk walk;
        walk.Begin(index, {2, 6, 1});
        for (std::size_t tick = 0; tick < test.budgets.size(); ++tick)
        {
            if (tick == 1 && test.anotherRoundIsDue)
            {
                index[2].insert(9);
                walk.Begin(index, {2, 6, 1});
            }
            if (tick == 1 && test.removeBetweenTicks)
            {
                index[2].erase(1);
                index[2].erase(4);
            }

            std::vector<Listing> done;
            RunAuctionWalk([&] { return done.size() >= test.budgets[tick]; }, [&]
            {
                auto const next = walk.Next(index);
                if (!next)
                    return false;
                done.push_back(*next);
                return true;
            });
            CHECK(done == test.expected[tick]);
        }
        CHECK(walk.Active() == (test.budgets.back() != all));
    }
    std::puts("Auction walk cases passed");
}
