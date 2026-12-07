// #830: what the run's controls read as a fight. A combat flag alone is not one: a unit can hold a bot on its threat
// list with nobody's victim and nothing attacking for minutes after the pull that drew it failed, and a `skip` must
// not be refused on it. Plain data in, plain data out: forever/tools/test_run_combat_policy.cpp runs it standalone.
#pragma once

#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace combat
{
// One unit as the host read it: the member bot or its pet, or the player leading a player-led run.
struct FightRead
{
    bool alive = false;
    bool hasVictim = false;     // it has an attack target
    bool hasAttackers = false;  // something is attacking it
    bool petAlive = false;      // a member's pet, alive and in the world
    bool petHasVictim = false;
    bool petHasAttackers = false;
};

// A unit in a fight: it has a victim, or something is attacking it, or its live pet has either. A combat flag with
// neither is a unit holding the bot on a threat list.
inline bool InFight(FightRead const& read)
{
    if (!read.alive)
        return false;
    if (read.hasVictim || read.hasAttackers)
        return true;
    return read.petAlive && (read.petHasVictim || read.petHasAttackers);
}

// A skip is refused while the run still counts a fight (runFighting: a boss or event phase holds it with no victim),
// while a member (the run's leader or a bound bot) is in a fight, and on a player-led run while the player who leads
// it is: the skipped step's fight is not cut under either. A real player is never read for a bot-led run (playerLed
// false), so a bystander's fight does not hold the bots.
inline bool PartyFighting(std::vector<FightRead> const& members, bool playerLed, FightRead const& player, bool runFighting)
{
    if (runFighting)
        return true;
    for (FightRead const& member : members)
        if (InFight(member))
            return true;
    return playerLed && InFight(player);
}
}
}
}
