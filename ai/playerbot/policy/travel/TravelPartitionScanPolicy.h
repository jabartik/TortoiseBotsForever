#pragma once

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "TravelRoutePolicy.h"

// Resumable destination walk for TravelMgr::GetPartitions.
//
// GetPartitions walks every destination of a purpose (and every point of its
// closest partition) to keep the nearest valid point per destination, then
// hands the partitioned list to the sliced pick. That walk ran whole inside
// one choose_travel_target turn (the deferred future's get()): on a full quest
// table it held the world thread for hundreds of milliseconds, and reading
// each point's area can load cold terrain on that thread.
//
// This scan keeps the exact synchronous order and choices:
//  1. filter the destinations in GetDestinationsLocked order (distance,
//     onlyPossible),
//  2. shuffle the kept destinations with the same stable selection seed,
//  3. for each kept destination take its closest partition, shuffle those
//     points with MixTravelRouteSeed(seed ^ partition), keep the nearest
//     allowed point with distance > 0, and emit it to that partition.
// The only difference is where a deadline stops the scan: it resumes at the
// saved destination/point on the next visit. A budget of 0 (or an always-false
// OverBudget) runs the whole walk, which is the old synchronous path.
//
// Hooks:
//   using Destination = ...; using Point = ...;
//   bool KeepDestination(Destination const&) const;
//   std::uint32_t ClosestPartition(Destination const&, std::vector<Point>& points) const;
//       // returns the partition key (0 = none) and fills points in source order
//   float PointDistance(Point const&) const;
//   bool PointAllowed(Point const&, float distance) const;
//   void Emit(Destination const&, Point const&, float distance, std::uint32_t partition);
//   void DestinationFinished(Destination const&, bool emitted);
//   std::uint32_t SelectionSeed() const;
namespace ai
{
    template <class Hooks>
    class TravelPartitionScan
    {
    public:
        using Destination = typename Hooks::Destination;
        using Point = typename Hooks::Point;

        explicit TravelPartitionScan(Hooks hooks)
            : hooks_(std::move(hooks)), seed_(hooks_.SelectionSeed())
        {
        }

        void SetDestinations(std::vector<Destination> destinations)
        {
            source_ = std::move(destinations);
            listIndex_ = 0;
            kept_.clear();
            destinationIndex_ = 0;
            pointIndex_ = 0;
            inDestination_ = false;
            hasBest_ = false;
            currentPoints_.clear();
            phase_ = Phase::Filter;
        }

        // Runs until the deadline or the end. Returns true when done.
        template <class OverBudget>
        bool Step(OverBudget&& overBudget)
        {
            if (phase_ == Phase::Done)
                return true;

            if (phase_ == Phase::Filter)
            {
                while (listIndex_ < source_.size())
                {
                    if (overBudget())
                        return false;
                    size_t const index = listIndex_++;
                    if (hooks_.KeepDestination(source_[index]))
                        kept_.push_back(index);
                }
                std::shuffle(kept_.begin(), kept_.end(), std::default_random_engine(seed_));
                phase_ = Phase::Walk;
            }

            while (phase_ == Phase::Walk)
            {
                if (!inDestination_)
                {
                    if (destinationIndex_ >= kept_.size())
                    {
                        phase_ = Phase::Done;
                        return true;
                    }
                    if (overBudget())
                        return false;

                    Destination const& destination = source_[kept_[destinationIndex_]];
                    std::vector<Point> points;
                    std::uint32_t const partition = hooks_.ClosestPartition(destination, points);
                    if (!partition || points.empty())
                    {
                        hooks_.DestinationFinished(destination, false);
                        ++destinationIndex_;
                        continue;
                    }

                    std::shuffle(points.begin(), points.end(),
                        std::default_random_engine(MixTravelRouteSeed(seed_ ^ partition)));
                    currentPoints_ = std::move(points);
                    currentPartition_ = partition;
                    pointIndex_ = 0;
                    bestDistance_ = FLT_MAX;
                    hasBest_ = false;
                    inDestination_ = true;
                }

                while (pointIndex_ < currentPoints_.size())
                {
                    if (overBudget())
                        return false;
                    Point const& point = currentPoints_[pointIndex_++];
                    float const distance = hooks_.PointDistance(point);
                    if (!hooks_.PointAllowed(point, distance))
                        continue;
                    if (distance < bestDistance_)
                    {
                        bestDistance_ = distance;
                        bestPoint_ = point;
                        hasBest_ = true;
                    }
                }

                bool const emitted = hasBest_ && bestDistance_ > 0.0f;
                if (emitted)
                    hooks_.Emit(source_[kept_[destinationIndex_]], bestPoint_, bestDistance_, currentPartition_);
                hooks_.DestinationFinished(source_[kept_[destinationIndex_]], emitted);
                currentPoints_.clear();
                inDestination_ = false;
                ++destinationIndex_;
            }

            return phase_ == Phase::Done;
        }

        bool Done() const { return phase_ == Phase::Done; }
        Hooks const& HooksRef() const { return hooks_; }

    private:
        enum class Phase : std::uint8_t { Filter, Walk, Done };

        Hooks hooks_;
        std::uint32_t seed_ = 0;
        std::vector<Destination> source_;
        std::vector<size_t> kept_;
        size_t listIndex_ = 0;
        size_t destinationIndex_ = 0;
        size_t pointIndex_ = 0;
        Phase phase_ = Phase::Filter;
        bool inDestination_ = false;
        bool hasBest_ = false;
        std::uint32_t currentPartition_ = 0;
        float bestDistance_ = FLT_MAX;
        Point bestPoint_{};
        std::vector<Point> currentPoints_;
    };
}
