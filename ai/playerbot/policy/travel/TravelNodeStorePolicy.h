#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <tuple>
#include <unordered_map>

#include "TravelGraphPolicy.h"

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

    // The database's text query returns FLOAT values with six significant digits.
    inline float TravelStoreFloat(float value)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.6g", value);
        return std::strtof(text, nullptr);
    }

    inline bool TravelStoreFloatsMatch(float saved, float current)
    {
        return saved == current || TravelStoreFloat(saved) == TravelStoreFloat(current);
    }

    inline bool TravelStoreRowsMatch(TravelStoreRows::Node const& saved, TravelStoreRows::Node const& current)
    {
        return saved == current;
    }

    inline bool TravelStoreRowsMatch(TravelStoreRows::Link const& saved, TravelStoreRows::Link const& current)
    {
        if (saved == current)
            return true;
        if (std::get<0>(saved) != travel_graph::kFlightPath || std::get<0>(current) != travel_graph::kFlightPath)
            return false;

        auto sameCost = current;
        std::get<4>(sameCost) = std::get<4>(saved);
        return saved == sameCost && TravelStoreFloatsMatch(std::get<4>(saved), std::get<4>(current));
    }

    inline bool TravelStoreRowsMatch(TravelStoreRows::Point const& saved, TravelStoreRows::Point const& current)
    {
        auto const& [savedMap, savedX, savedY, savedZ] = saved;
        auto const& [map, x, y, z] = current;
        return savedMap == map && TravelStoreFloatsMatch(savedX, x) &&
            TravelStoreFloatsMatch(savedY, y) && TravelStoreFloatsMatch(savedZ, z);
    }

    template <typename Table, typename Erase, typename Write>
    std::size_t VisitChangedTravelRows(Table const& saved, Table& current, Erase erase, Write write)
    {
        std::size_t changed = 0;
        for (auto const& entry : saved)
        {
            if (current.count(entry.first))
                continue;
            erase(entry.first);
            ++changed;
        }
        for (auto& [key, row] : current)
        {
            auto previous = saved.find(key);
            if (previous != saved.end() && TravelStoreRowsMatch(previous->second, row))
            {
                // Keep the value that was actually written so skipped moves cannot accumulate unnoticed.
                row = previous->second;
                continue;
            }
            write(key, row);
            ++changed;
        }
        return changed;
    }
}
