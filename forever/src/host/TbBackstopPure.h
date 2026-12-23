#pragma once

// #1265: the bounded wait for a dead bot in a real player's own party (test: forever/tools/test_run_stop_policy.cpp). A bot whose
// commander stands outside the party keeps its own rule (BotMgr::IsCommandedHere); here the bot's master is a real player in its
// group and instance: after the wait, with nothing raising it and kPartyQuietMs without a fight (the wait includes the fight; a
// raise gets its time after it), it releases and comes back at the entrance. Not during a boss encounter, not in a raid (only a
// non-raid release comes back inside).

#include <cstdint>

namespace TortoiseBots
{
namespace tbhost
{
constexpr std::uint32_t kPartyQuietMs = 60000;

struct PartyBackstopFacts
{
    std::uint32_t deadMs = 0, limitMs = 0;
    std::uint32_t quietMs = 0;  // how long nobody of the party fought in this instance
    bool masterInGroup = false;
    bool masterIsBot = false;   // a bot-only run's members follow the lead bot
    bool sameInstance = false;
    bool encounter = false;
    bool raid = false;
    bool raisePending = false;
};

inline bool PlayerPartyReleaseDue(PartyBackstopFacts const& f)
{
    return f.deadMs >= f.limitMs && f.quietMs >= kPartyQuietMs && f.masterInGroup && !f.masterIsBot && f.sameInstance &&
        !f.encounter && !f.raid && !f.raisePending;
}
} // namespace tbhost
} // namespace TortoiseBots
