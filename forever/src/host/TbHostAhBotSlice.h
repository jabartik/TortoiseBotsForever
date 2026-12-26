#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace tbhost::ahbot
{

using AuctionIndex = std::map<std::uint32_t, std::set<std::uint32_t>>;

class AuctionWalk
{
public:
    bool Active() const { return !houses.empty(); }

    void Begin(AuctionIndex const& index, std::vector<std::uint32_t> const& houseIds)
    {
        if (Active())
            return;
        for (std::uint32_t houseId : houseIds)
        {
            auto const found = index.find(houseId);
            if (found != index.end() && !found->second.empty())
                houses.push_back({ houseId, 0, *found->second.rbegin() });
        }
    }

    std::optional<std::pair<std::uint32_t, std::uint32_t>> Next(AuctionIndex const& index)
    {
        while (Active())
        {
            Range& range = houses.front();
            auto const house = index.find(range.house);
            if (house != index.end())
            {
                auto const next = house->second.upper_bound(range.after);
                if (next != house->second.end() && *next <= range.last)
                {
                    range.after = *next;
                    return std::pair{ range.house, range.after };
                }
            }
            houses.pop_front();
        }
        return std::nullopt;
    }

private:
    struct Range
    {
        std::uint32_t house;
        std::uint32_t after;
        std::uint32_t last;
    };
    std::deque<Range> houses;
};

template <typename Spent, typename Step>
void RunAuctionWalk(Spent spent, Step step)
{
    while (!spent() && step())
    {
    }
}

} // namespace tbhost::ahbot
