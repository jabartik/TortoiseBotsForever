#pragma once

// TortoiseBots.Run.StockPotions: the healing and mana potions a dungeon run gives its own bots (hired companions carry
// their own from the hire): who gets how many of which, when the run takes them back, and the health line a run's tank
// drinks a healing potion at. The potion per level is the field kit's ladder. Plain data and std only; the world-facing
// glue is forever/src/host/run/TbRunPotions.cpp.

#include "policy/fieldkit/FieldKitPolicy.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace TortoiseBots
{
namespace RunPotions
{

inline constexpr std::uint32_t kGiveCount = 5;          // one stack of this many per kind
inline constexpr std::uint32_t kRestBelow = 2;          // at a rest: again only with fewer than this left
inline constexpr std::uint32_t kKeepFreeSlots = 4;      // a potion stack never takes one of the last 4 free bag slots
inline constexpr std::uint8_t kTankPotionHealthPct = 30;

// One party member as the glue reads it. `healingHeld` / `manaHeld` count the potion of its level the run would give.
struct Member
{
    bool hostBot = false;       // a bot of this server, never a player's character
    bool hired = false;         // a hired companion
    bool playersOwn = false;    // a player's own character added as a bot
    bool onRoster = false;      // the run's leader or a member it bound
    std::uint8_t level = 1;
    bool manaUser = false;
    bool tank = false;          // a tank gets no mana potions, whatever its class
    std::uint32_t healingHeld = 0;
    std::uint32_t manaHeld = 0;
};

struct Order
{
    std::size_t member = 0;     // index into the party given to PlanStock
    std::uint32_t item = 0;
    std::uint32_t count = 0;
};

// The stacks to give now. At the start every bot below a full set gets one; at a rest only one below kRestBelow. A real
// player in the party means none.
inline std::vector<Order> PlanStock(bool keyOn, bool realPlayer, bool atStart, std::vector<Member> const& party)
{
    std::vector<Order> orders;
    if (!keyOn || realPlayer)
        return orders;
    std::uint32_t const below = atStart ? kGiveCount : kRestBelow;
    for (std::size_t i = 0; i < party.size(); ++i)
    {
        Member const& member = party[i];
        if (!member.hostBot || member.hired || member.playersOwn || !member.onRoster)
            continue;
        std::uint32_t const healing = fieldkit::HealingPotionForLevel(member.level);
        if (healing && member.healingHeld < below)
            orders.push_back(Order{ i, healing, kGiveCount });
        std::uint32_t const mana = member.manaUser && !member.tank ? fieldkit::ManaPotionForLevel(member.level) : 0;
        if (mana && member.manaHeld < below)
            orders.push_back(Order{ i, mana, kGiveCount });
    }
    return orders;
}

// Whether a bot with this many free plain bag slots takes another stack.
inline bool BagsTakeAStack(std::uint32_t freePlainSlots)
{
    return freePlainSlots > kKeepFreeSlots;
}

// A bot's stacks go back when a real player is in the party or the bot is no longer of the run's party.
inline bool TakesBack(bool realPlayer, bool inRunParty)
{
    return realPlayer || !inRunParty;
}

// The healing potion of the tank of a run the server leads (not one a player leads). The healer needs no line of its own: the "high mana" row already drinks a mana potion
// below 65 % mana (ai::HealerRestStartManaPct), above what a run asks for.
inline bool TankPotionDue(bool keyOn, bool serverLedRun, bool tank, std::uint8_t healthPct)
{
    return keyOn && serverLedRun && tank && healthPct < kTankPotionHealthPct;
}

} // namespace RunPotions
} // namespace TortoiseBots
