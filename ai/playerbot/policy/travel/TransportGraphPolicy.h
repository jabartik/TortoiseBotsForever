#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ai
{
    constexpr std::uint32_t kTransportPathTeleport = 0x01;
    constexpr std::uint32_t kTransportPathStop = 0x02;

    inline std::uint32_t TransportStopDelay(std::uint32_t flags, std::uint32_t delay)
    {
        return (flags & kTransportPathStop) ? delay : 0;
    }

    struct TransportPathPoint
    {
        std::uint32_t delaySeconds = 0;
        float distanceFromPrevious = 0.0f;
        bool hasDock = false;
        std::optional<std::uint32_t> departureMs = std::nullopt;
        std::optional<std::uint32_t> arrivalMs = std::nullopt;

        bool IsStop() const { return delaySeconds > 0 && hasDock; }
    };

    struct TransportRide
    {
        std::size_t from;
        std::size_t to;
        float distance;
        float seconds;
    };

    struct LegacyTransportHop
    {
        std::uint64_t entry = 0;
        std::string from;
        std::string to;
    };

    struct LegacyRideEnd
    {
        std::size_t stop;
        std::size_t last;
    };

    template <class ReadHop>
    LegacyRideEnd FindLegacyRideEnd(std::size_t first, std::size_t count, std::uint64_t entry, ReadHop readHop)
    {
        for (std::size_t to = first + 1; to < count; ++to)
        {
            LegacyTransportHop const hop = readHop(to);
            if (hop.entry != entry)
                return {to - 1, to - 1};
            // Old graphs named the shore node after the stop. Only the stop matches the ship's position.
            if (hop.to == hop.from + "dock")
                return {to - 1, to};
        }
        return {count - 1, count - 1};
    }

    template <class AddRide>
    void ForEachTransportRide(std::vector<TransportPathPoint> const& path, float speed, std::uint32_t lapMs,
        AddRide addRide)
    {
        if (speed <= 0.0f)
            return;

        for (std::size_t from = 0; from < path.size(); ++from)
        {
            if (!path[from].IsStop())
                continue;

            float distance = 0.0f;
            float wait = 0.0f;
            for (std::size_t offset = 1; offset < path.size(); ++offset)
            {
                std::size_t const to = (from + offset) % path.size();
                TransportPathPoint const& point = path[to];
                distance += point.distanceFromPrevious;
                if (point.IsStop())
                {
                    float seconds = distance / speed + wait;
                    if (lapMs && path[from].departureMs && point.arrivalMs)
                    {
                        auto const departure = *path[from].departureMs % lapMs;
                        auto const arrival = *point.arrivalMs % lapMs;
                        auto const elapsed = arrival >= departure ? arrival - departure : lapMs - departure + arrival;
                        seconds = elapsed / 1000.0f;
                    }
                    addRide(TransportRide{from, to, distance, seconds});
                }
                // Passengers already aboard also wait through a pause without a dock.
                wait += point.delaySeconds;
            }
        }
    }
}
