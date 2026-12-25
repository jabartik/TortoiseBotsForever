#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

// The travel strategy's request rows ask a "need" value on every turn (bag walks, auction stock, repair costs). While a
// trip runs RequestTravelTargetAction::isUseful refuses the request anyway, so most rows ask about the trip first and
// leave the need alone. A row keeps asking when its request can replace a running trip, or when the question itself keeps
// something warm that a later turn reads.
namespace ai
{
    // ai::TravelDestinationPurpose bits (TravelStrategy.cpp pins them).
    inline constexpr std::uint32_t kRowVendor = 1u << 9;        // replaces the trip of a parked bot with full bags
    inline constexpr std::uint32_t kRowMail = 1u << 11;         // "should get mail" keeps its answer for 60 s
    inline constexpr std::uint32_t kRowGatherMining = 1u << 15; // the question runs the node search
    inline constexpr std::uint32_t kRowGatherHerbalism = 1u << 16;
    inline constexpr std::uint32_t kRowGatherFishing = 1u << 17;

    inline bool TravelRowAsksDuringTrip(std::string_view action)
    {
        constexpr std::string_view purposeRow = "request travel target::";
        constexpr std::string_view namedRow = "request named travel target::";
        if (action.substr(0, 8) != "request ")
            return true;    // not a request row
        if (action.substr(0, purposeRow.size()) == purposeRow)
        {
            std::uint32_t const purpose = static_cast<std::uint32_t>(
                std::strtoul(std::string(action.substr(purposeRow.size())).c_str(), nullptr, 10));
            return (purpose & (kRowVendor | kRowMail | kRowGatherMining | kRowGatherHerbalism | kRowGatherFishing)) != 0;
        }
        if (action.substr(0, namedRow.size()) == namedRow)
        {
            std::string_view const name = action.substr(namedRow.size());
            // Orders and meetings pass the travel multiplier during a trip. A trainer question runs the trainer reach
            // probe, kept for 30 s from the place it was asked.
            return name == "guild meeting" || name == "order vendor" || name == "order focus" || name == "guild order" ||
                name.substr(0, 8) == "trainer ";
        }
        return false;   // the quest request
    }

    // The trigger of a request row: "val::<need>" becomes "travel request::<need>" for a row that does not ask during a trip.
    inline std::string TravelRowTrigger(std::string_view trigger, std::string_view action)
    {
        if (TravelRowAsksDuringTrip(action) || trigger.substr(0, 5) != "val::")
            return std::string(trigger);
        return "travel request::" + std::string(trigger.substr(5));
    }

    // The `travel request` trigger: the need is read only while no trip runs.
    template <class TripRunning, class Need>
    bool TravelRequestWanted(TripRunning&& tripRunning, Need&& need)
    {
        return !tripRunning() && need();
    }
}
