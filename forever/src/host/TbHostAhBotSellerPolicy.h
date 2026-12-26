#pragma once

namespace tbhost::ahbot
{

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
