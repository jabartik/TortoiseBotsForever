#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <unordered_map>

namespace ai
{
    using TravelStoreKey = std::array<std::uint32_t, 3>;

    struct TravelStoreKeyHash
    {
        std::size_t operator()(TravelStoreKey const& key) const
        {
            std::size_t hash = 0;
            for (auto part : key)
                hash ^= std::hash<std::uint32_t>{}(part) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
            return hash;
        }
    };

    struct TravelStoreRows
    {
        using Node = std::tuple<std::string, std::uint32_t, float, float, float, bool>;
        using Link = std::tuple<std::uint8_t, std::uint64_t, float, float, float, bool,
            std::uint8_t, std::uint8_t, std::uint8_t>;
        using Point = std::tuple<std::uint32_t, float, float, float>;

        template <typename Row>
        using Table = std::unordered_map<TravelStoreKey, Row, TravelStoreKeyHash>;

        Table<Node> nodes;
        Table<Link> links;
        Table<Point> points;
    };

    template <typename Table, typename Erase, typename Write>
    std::size_t VisitChangedTravelRows(Table const& saved, Table const& current, Erase erase, Write write)
    {
        std::size_t changed = 0;
        for (auto const& entry : saved)
        {
            if (current.count(entry.first))
                continue;
            erase(entry.first);
            ++changed;
        }
        for (auto const& [key, row] : current)
        {
            auto previous = saved.find(key);
            if (previous != saved.end() && previous->second == row)
                continue;
            write(key, row);
            ++changed;
        }
        return changed;
    }
}
