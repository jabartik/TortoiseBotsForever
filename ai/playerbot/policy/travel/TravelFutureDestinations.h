#pragma once
#include "TravelPickSlicePolicy.h"

#include <chrono>
#include <cstdint>
#include <future>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

// The travel search future and its reload state, core-free so the reload sequence can be tested
// standalone (tools/test_travel_future_reload.cpp). TravelValues.h includes this header.

namespace ai
{
    class TravelDestination;
    class WorldPosition;

    //TravelPoint[point, destination, distance]
    using TravelPoint = std::tuple<TravelDestination*, WorldPosition*, float>;
    using TravelPointList = std::vector<TravelPoint>;
    using PartitionedTravelList = std::map<std::uint32_t, TravelPointList>;

    // A pending or completed travel search tagged with the destination
    // generation it was requested at. A quest destination reload advances the
    // generation before reclaiming the old destinations, so a ready or pending
    // result from an older generation is stale and must not be used.
    class FutureDestinations
    {
    public:
        FutureDestinations() = default;
        FutureDestinations(FutureDestinations&&) = default;
        FutureDestinations& operator=(FutureDestinations&&) = default;
        FutureDestinations(FutureDestinations const&) = delete;
        FutureDestinations& operator=(FutureDestinations const&) = delete;

        FutureDestinations& operator=(std::future<PartitionedTravelList>&& future)
        {
            future_ = std::move(future);
            generation_ = TravelDestinationGeneration();
            reloaded_ = false;
            return *this;
        }

        // The reload retired the pending destinations: discard the future and mark the search reloaded.
        void InvalidateForReload()
        {
            future_ = std::future<PartitionedTravelList>();
            generation_ = 0;
            reloaded_ = true;
        }

        bool valid() const { return future_.valid() && generation_ == TravelDestinationGeneration(); }
        // A direct invalidation, or a held future from before a generation-only reload (one that retired
        // no quest entry, so InvalidateForReload never ran), both mean the reload discarded this search.
        bool reloaded() const
        {
            return reloaded_ || (future_.valid() && generation_ != TravelDestinationGeneration());
        }
        std::future_status wait_for(std::chrono::seconds const& timeout) const { return future_.wait_for(timeout); }
        PartitionedTravelList get() { return future_.get(); }
        std::uint64_t generation() const { return generation_; }
        // Release the future without destroying it: callers moving a still-running
        // search to a retired list avoid the destructor's wait on the world thread.
        std::future<PartitionedTravelList> TakeFuture()
        {
            return std::exchange(future_, std::future<PartitionedTravelList>());
        }

    private:
        std::future<PartitionedTravelList> future_;
        std::uint64_t generation_ = 0;
        bool reloaded_ = false;
    };
}
