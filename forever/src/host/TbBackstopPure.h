#pragma once

// #1265: the bounded wait for a dead bot in a real player's own party (test: forever/tools/test_run_stop_policy.cpp). A bot whose
// commander stands outside the party keeps its own rule (BotMgr::IsCommandedHere); here the bot's master is a real player in its
// group and instance: after the wait, with nothing raising it and nobody of the party fighting, it releases and comes back at the
// entrance. Not during a boss encounter.

#include <cstdint>

namespace TortoiseBots
{
namespace tbhost
{
struct PartyBackstopFacts
{
    std::uint32_t deadMs = 0, limitMs = 0;
    bool masterInGroup = false;
    bool masterIsBot = false;   // a bot-only run's members follow the lead bot
    bool sameInstance = false;
    bool encounter = false;
    bool partyFights = false;   // a living member of the party fights in this instance
    bool raisePending = false;
};

inline bool PlayerPartyReleaseDue(PartyBackstopFacts const& f)
{
    return f.deadMs >= f.limitMs && f.masterInGroup && !f.masterIsBot && f.sameInstance && !f.encounter && !f.partyFights &&
        !f.raisePending;
}
} // namespace tbhost
} // namespace TortoiseBots
