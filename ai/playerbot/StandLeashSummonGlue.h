#pragma once

class Creature;
class Player;

namespace ai
{
    // Whether the creature was made (summoner or creator) by a living unit that is fighting the member's group: it is then
    // part of that fight and never a sleeping pack. Two lookups by guid, no scan of its own.
    bool StandLeashSummonInFight(Player* member, Creature const* creature);
}
