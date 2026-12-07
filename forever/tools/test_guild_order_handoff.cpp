// Pure unit tests for the interim-material hand-off policy
// (runtime/GuildOrderHandOffPolicy.h): a sub-order's reagent goes to the
// crafting bot by the fastest of a trade window, a mailbox or the guild bank.
// Build & run from repo root:
//   g++ -std=c++20 -O1 -Wall -Wextra -I. forever/tools/test_guild_order_handoff.cpp
//       -o /tmp/test_guild_order_handoff && /tmp/test_guild_order_handoff

#include "runtime/GuildOrderHandOffPolicy.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace TortoiseBots::GuildOrders;
    int passed = 0;

    // 1. The bank is the primary path: usable and nearer than the mailbox.
    {
        ReagentHandOffInput in;
        in.bankUsable = true;
        in.mailReachable = true;
        in.bankYd = 120.0f;
        in.mailYd = 400.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Bank);
        ++passed;
    }

    // 2. A mailbox sooner than the bank takes the reagent.
    {
        ReagentHandOffInput in;
        in.bankUsable = true;
        in.mailReachable = true;
        in.bankYd = 900.0f;
        in.mailYd = 40.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Mail);
        ++passed;
    }

    // 3. An open trade window at arm's length is instant and outranks both,
    //    even when the bank is usable and close.
    {
        ReagentHandOffInput in;
        in.bankUsable = true;
        in.mailReachable = true;
        in.tradeReachable = true;
        in.bankYd = 50.0f;
        in.mailYd = 20.0f;
        in.tradeYd = 6.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Trade);
        ++passed;
    }

    // 4. No usable bank: the mailbox is the fallback.
    {
        ReagentHandOffInput in;
        in.mailReachable = true;
        in.mailYd = 250.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Mail);
        ++passed;
    }

    // 5. No usable bank and no mailbox: the crafting bot's window still
    //    reaches it, so trade rather than park in a bank that refuses.
    {
        ReagentHandOffInput in;
        in.tradeReachable = true;
        in.tradeYd = 8.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Trade);
        ++passed;
    }

    // 6. A meaningless trade distance (crafter out of range) never wins over
    //    a usable bank.
    {
        ReagentHandOffInput in;
        in.bankUsable = true;
        in.bankYd = 30.0f;
        in.tradeReachable = false;
        in.tradeYd = 1.0f;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Bank);
        ++passed;
    }

    // 7. A usable bank beats a mailbox on another map (no reachable point).
    {
        ReagentHandOffInput in;
        in.bankUsable = true;
        in.bankYd = 600.0f;
        in.mailReachable = false;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Bank);
        ++passed;
    }

    // 8. Nothing is usable: keep the bank as the nominal path so the provider's
    //    own instant-mail fallback still runs from where the bot stands.
    {
        ReagentHandOffInput in;
        assert(ChooseReagentHandOff(in) == ReagentHandOff::Bank);
        ++passed;
    }

    std::cout << "PASS: test_guild_order_handoff (" << passed << " checks, 0 failed)\n";
    return 0;
}
