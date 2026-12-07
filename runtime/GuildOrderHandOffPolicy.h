#pragma once

// Interim-material hand-off for guild sub-orders: the child that gathered or
// made a parent's reagent picks the fastest way to the crafting bot. The guild
// bank is the primary path; a trade window at arm's length wins because it is
// instant, and mail wins only when a mailbox is sooner than the bank. Header-
// only and free of core types on purpose: forever/tools/test_guild_order_handoff.cpp
// exercises it standalone.
#include <cstdint>
#include <limits>

namespace TortoiseBots
{
namespace GuildOrders
{

enum class ReagentHandOff : uint8_t
{
    Trade = 0, // the crafting bot is in trade range: hand it over now
    Mail = 1,  // a mailbox is reachable sooner than a guild banker
    Bank = 2,  // deposit into the guild bank; the crafter withdraws it
};

inline constexpr float kNoHandOffDistance = std::numeric_limits<float>::max();

struct ReagentHandOffInput
{
    // A bought guild tab the child may deposit into and the crafting bot may
    // withdraw from again.
    bool bankUsable = false;
    // A mailbox exists on the child's map (the delivery leg can walk there).
    bool mailReachable = false;
    // The crafting bot is online and inside the trade window's reach.
    bool tradeReachable = false;
    // Straight-line yards on the child's map; kNoHandOffDistance when absent.
    float bankYd = kNoHandOffDistance;
    float mailYd = kNoHandOffDistance;
    float tradeYd = kNoHandOffDistance;
};

inline ReagentHandOff ChooseReagentHandOff(ReagentHandOffInput const& in)
{
    // An open window at arm's length is instant: no walk beats it, and it is
    // the only path that needs neither a banker nor a mailbox.
    if (in.tradeReachable && in.tradeYd <= in.bankYd && in.tradeYd <= in.mailYd)
        return ReagentHandOff::Trade;
    // The guild bank is the primary path; mail wins only when it is sooner.
    if (in.mailReachable && (!in.bankUsable || in.mailYd < in.bankYd))
        return ReagentHandOff::Mail;
    if (in.bankUsable)
        return ReagentHandOff::Bank;
    if (in.mailReachable)
        return ReagentHandOff::Mail;
    if (in.tradeReachable)
        return ReagentHandOff::Trade;
    // Nothing is reachable: keep the bank as the nominal path so the caller's
    // own fallback (mail from where the bot stands) still runs.
    return ReagentHandOff::Bank;
}

} // namespace GuildOrders
} // namespace TortoiseBots
