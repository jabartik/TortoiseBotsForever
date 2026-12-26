#pragma once

namespace tbhost::ahbot
{

enum class SellerState { Off, Stopped, Busy, On };

struct SellerFacts
{
    bool enabled;
    bool coreAhBot;
    char const* stopped;
    bool charactersReady;
    bool writePending;
    bool checkpointReady;
    bool settling;
};

struct SellerStatus
{
    SellerState state;
    char const* reason;
};

constexpr SellerStatus ClassifySeller(SellerFacts const& facts)
{
    if (!facts.enabled)
        return {SellerState::Off, "disabled by configuration"};
    if (facts.coreAhBot)
        return {SellerState::Off, "the core auction house bot is enabled"};
    if (facts.stopped)
        return {SellerState::Stopped, facts.stopped};
    if (!facts.charactersReady)
        return {SellerState::Stopped, "seller characters are not ready"};
    if (facts.writePending)
        return {SellerState::Busy, "waiting for a seller write to finish"};
    if (!facts.checkpointReady)
        return {SellerState::Busy, "reading the sell round"};
    if (facts.settling)
        return {SellerState::Busy, "settling earlier listings"};
    return {SellerState::On, nullptr};
}

enum class SellerRemoval { Keep, Remove, RefundAndRemove };

// A bid refund commits together with the removal, so settling a held listing cannot send a second refund.
constexpr SellerRemoval PlanSellerRemoval(bool hasBidder, bool canRefund)
{
    if (!hasBidder)
        return SellerRemoval::Remove;
    return canRefund ? SellerRemoval::RefundAndRemove : SellerRemoval::Keep;
}

enum class SellerListingChange { Added, Expired, Retired, Emptied };
enum class SellerWriteEvidence { Confirmed, Failed, Unknown, RowPresent, RowGone };
enum class SellerListingAction { Hold, Restore, Discard };
enum class SellerCounter { None, Listed, Expired, RetiredRemoved };

struct SellerSettlement
{
    SellerListingAction listing;
    SellerCounter counter;
};

constexpr bool SellerWriteNeedsRead(SellerWriteEvidence evidence)
{
    return evidence == SellerWriteEvidence::Failed || evidence == SellerWriteEvidence::Unknown;
}

constexpr SellerSettlement SettleSellerListing(SellerListingChange change, SellerWriteEvidence evidence)
{
    if (SellerWriteNeedsRead(evidence))
        return {SellerListingAction::Hold, SellerCounter::None};

    bool const added = change == SellerListingChange::Added;
    bool const present = evidence == SellerWriteEvidence::RowPresent ||
        (evidence == SellerWriteEvidence::Confirmed && added);
    if (present)
        return {SellerListingAction::Restore, added ? SellerCounter::Listed : SellerCounter::None};

    if (change == SellerListingChange::Expired)
        return {SellerListingAction::Discard, SellerCounter::Expired};
    if (change == SellerListingChange::Retired)
        return {SellerListingAction::Discard, SellerCounter::RetiredRemoved};
    return {SellerListingAction::Discard, SellerCounter::None};
}

} // namespace tbhost::ahbot
