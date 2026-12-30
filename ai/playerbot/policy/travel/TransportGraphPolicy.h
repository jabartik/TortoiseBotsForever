#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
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

    struct MapPoint
    {
        std::uint32_t mapId = 0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // A ride order ends when the stopped ship is closer than this to the point where the rider gets off (3D).
    constexpr float kShipArriveReach = 5.0f;

    inline bool IsShipAtArrival(MapPoint const& ship, MapPoint const& arrival)
    {
        float const dx = ship.x - arrival.x, dy = ship.y - arrival.y, dz = ship.z - arrival.z;
        return ship.mapId == arrival.mapId && dx * dx + dy * dy + dz * dz < kShipArriveReach * kShipArriveReach;
    }

    // A rider boards at the first point of a saved ride and gets off where the second one says. No other point is read.
    template <class Route, class At>
    bool RideReachesShipStop(Route const& route, MapPoint const& shipStop, At at)
    {
        return route.size() > 1 && IsShipAtArrival(shipStop, at(route[1]));
    }

    // Walk links in one direction: the nodes one link away from each node.
    template <class Node>
    using WalkMap = std::unordered_map<Node, std::vector<Node>>;

    // Whether walk links lead from this dock to land, in the direction of the map. Land is any node that is no ship
    // dock. The way may lead over other docks, but docks that are joined only to each other are an island.
    template <class Node, class IsDock>
    bool WalkReachesLand(WalkMap<Node> const& walks, Node dock, IsDock isDock)
    {
        std::vector<Node> seen{dock};
        for (std::size_t i = 0; i < seen.size(); ++i)
        {
            auto const links = walks.find(seen[i]);
            if (links == walks.end())
                continue;
            for (Node const& next : links->second)
            {
                if (!isDock(next))
                    return true;
                if (std::find(seen.begin(), seen.end(), next) == seen.end())
                    seen.push_back(next);
            }
        }
        return false;
    }

    // The walks of one dock: in from land, and out to land.
    struct DockWays
    {
        bool in = false;
        bool out = false;
    };

    // A rider walks to the dock where they board, and walks away from the dock where they land.
    inline bool CanRide(DockWays const& boarding, DockWays const& landing)
    {
        return boarding.in && landing.out;
    }

    // Saved ship links of an older map, and which of them a rebuild of the ship routes may replace.
    constexpr float kShipStopReach = 100.0f;

    // A stop of one ship, at the ship's own path point.
    struct ShipStop
    {
        std::uint32_t mapId = 0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        bool hasDock = false;
    };

    // The stop an end of a saved link belongs to: the nearest one on its map, or none beyond kShipStopReach.
    inline std::optional<std::size_t> FindShipStop(std::vector<ShipStop> const& stops, std::uint32_t mapId,
        float x, float y, float z)
    {
        std::optional<std::size_t> found;
        float best = kShipStopReach * kShipStopReach;
        for (std::size_t i = 0; i < stops.size(); ++i)
        {
            if (stops[i].mapId != mapId)
                continue;
            float const dx = stops[i].x - x, dy = stops[i].y - y, dz = stops[i].z - z;
            float const distance = dx * dx + dy * dy + dz * dz;
            if (distance <= best)
            {
                best = distance;
                found = i;
            }
        }
        return found;
    }

    struct SavedShipLink
    {
        std::uint32_t from = 0;     // node numbers
        std::uint32_t to = 0;
        std::uint64_t ship = 0;
        std::optional<std::size_t> fromStop = std::nullopt;
        std::optional<std::size_t> toStop = std::nullopt;
        bool dockRide = false;      // a ride from dock to dock; false for a link of an older map
        bool whole = true;          // a dock ride: a rider who follows its saved route gets from the one dock to the other
    };

    struct NewShipRide
    {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::uint64_t ship = 0;
        std::size_t fromStop = 0;
        std::size_t toStop = 0;
        bool usable = true;         // false: a dock misses a needed walk, or another kind of link is in its place
    };

    struct ShipUpgradePlan
    {
        std::vector<bool> replace;  // per saved link
        std::vector<bool> write;    // per new ride
        bool rideSaved = false;     // at least one ride of the new map is saved already
        std::size_t kept = 0;       // saved links that stay as they are and are no ride of the new map
        std::size_t keptOld = 0;    // the links of an older map among them
        std::size_t replacedRides = 0;  // saved dock rides that are taken out, to be written again
    };

    inline ShipUpgradePlan PlanShipUpgrade(std::vector<SavedShipLink> const& saved, std::vector<NewShipRide> const& rides)
    {
        ShipUpgradePlan plan;
        plan.replace.assign(saved.size(), false);
        plan.write.assign(rides.size(), false);
        std::vector<bool> isRide(saved.size(), false);
        std::vector<bool> present(rides.size(), false);
        for (std::size_t r = 0; r < rides.size(); ++r)
        {
            for (std::size_t k = 0; k < saved.size(); ++k)
            {
                // A saved ride that bots cannot take is no ride: it must not take the old links away.
                if (saved[k].dockRide && saved[k].whole && rides[r].usable && saved[k].ship == rides[r].ship &&
                    saved[k].from == rides[r].from && saved[k].to == rides[r].to)
                    isRide[k] = present[r] = plan.rideSaved = true;
            }
            plan.write[r] = rides[r].usable && !present[r];
        }

        auto const hasRide = [&](auto const& match)
        {
            for (std::size_t r = 0; r < rides.size(); ++r)
                if ((present[r] || plan.write[r]) && match(rides[r]))
                    return true;
            return false;
        };
        // A link between a ship and the shore of one stop, not a ride between two stops.
        auto const boards = [](SavedShipLink const& link)
        {
            return !link.dockRide && link.fromStop && link.toStop && *link.fromStop == *link.toStop;
        };

        // Leaving out a ride can keep an old link, which can keep more. Each pass only takes rides away.
        for (bool again = true; again;)
        {
            again = false;
            for (std::size_t k = 0; k < saved.size(); ++k)
            {
                SavedShipLink const& link = saved[k];
                plan.replace[k] = !isRide[k] && link.fromStop && link.toStop && *link.fromStop != *link.toStop &&
                    hasRide([&](NewShipRide const& ride)
                    {
                        return ride.ship == link.ship && ride.fromStop == *link.fromStop && ride.toStop == *link.toStop;
                    });
            }
            // A boarding link goes with the last old ride that used it.
            for (std::size_t k = 0; k < saved.size(); ++k)
            {
                SavedShipLink const& link = saved[k];
                if (isRide[k] || !boards(link))
                    continue;
                std::size_t const stop = *link.fromStop;
                bool used = false;
                for (std::size_t j = 0; j < saved.size() && !used; ++j)
                    used = !saved[j].dockRide && saved[j].ship == link.ship && !boards(saved[j]) && !plan.replace[j] &&
                        ((saved[j].fromStop && *saved[j].fromStop == stop) ||
                            (saved[j].toStop && *saved[j].toStop == stop));
                plan.replace[k] = !used && hasRide([&](NewShipRide const& ride)
                {
                    return ride.ship == link.ship && (ride.fromStop == stop || ride.toStop == stop);
                });
            }
            // A new ride never takes the place of a link that stays.
            for (std::size_t r = 0; r < rides.size(); ++r)
            {
                if (!plan.write[r])
                    continue;
                for (std::size_t k = 0; k < saved.size(); ++k)
                {
                    if (!plan.replace[k] && saved[k].from == rides[r].from && saved[k].to == rides[r].to)
                    {
                        plan.write[r] = false;
                        again = true;
                        break;
                    }
                }
            }
        }

        for (std::size_t k = 0; k < saved.size(); ++k)
        {
            if (plan.replace[k])
                plan.replacedRides += saved[k].dockRide;
            else if (!isRide[k])
            {
                ++plan.kept;
                plan.keptOld += !saved[k].dockRide;
            }
        }
        return plan;
    }
}
