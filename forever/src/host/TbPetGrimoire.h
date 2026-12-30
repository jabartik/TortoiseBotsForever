// Grimoires for a warlock's demon. The core teaches a demon only its default spell as it levels; every other rank and
// ability is a Grimoire the demon trainers sell and the warlock uses on the pet (the item's spell teaches the pet).
// A free pool bot with a live demon buys the book its demon is missing with its own gold, walks to a demon trainer for
// it when none is near ("mount" trip, host/TbHostTravelPurposes.cpp) and uses it at once. Nothing is granted.
//
// The pick is pure (runtime/policy/pet/PetGrimoirePolicy.h). Without the engine build every call answers "nothing".
#pragma once

#include "ObjectGuid.h"

#include <cstdint>
#include <string>
#include <vector>

class Player;

namespace tbhost
{
namespace petgrimoire
{

enum class Step : uint8_t
{
    None = 0,
    BuyGrimoire = 1,   // pay the demon trainer for the book
    UseItem = 2        // use a wanted book the bot already carries
};

char const* StepToken(Step step);

struct Plan
{
    Step step = Step::None;
    ObjectGuid npc;              // the vendor; empty for UseItem
    uint32_t vendorSlot = 0;
    uint32_t itemId = 0;
    uint32_t spellId = 0;        // the pet spell the book teaches
    uint32_t cost = 0;           // discounted copper
    std::string reason;          // why this step, or why there is none
};

// The bot's demon is missing a spell whose book it can pay for (and a vendor sells), and no wanted book is in its bags.
bool NeedsAffordableGrimoire(Player* bot);

// The creature entries that sell the book NeedsAffordableGrimoire would buy; empty when there is no need.
std::vector<int32_t> VendorEntries(Player* bot);

// Builds the item -> vendor index at boot instead of on the first bot's tick.
void WarmIndex();

// The next step within rangeYd (same map, zone and phase): use a wanted book already carried, or buy the best one a
// nearby vendor stocks.
Plan FindPlan(Player* bot, float rangeYd);

// Carries out `plan`. Returns false and sets `refusal` (a token) when the core or the vendor refused. `spentCopper` is
// what left the bot's purse.
bool ExecutePlan(Player* bot, Plan const& plan, uint32_t* spentCopper = nullptr, std::string* refusal = nullptr);

} // namespace petgrimoire
} // namespace tbhost
