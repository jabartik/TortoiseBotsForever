#include "../src/host/TbHostAhBotSlice.h"

#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace tbhost::ahbot;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using Listing = std::pair<std::uint32_t, std::uint32_t>;

int main()
{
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
