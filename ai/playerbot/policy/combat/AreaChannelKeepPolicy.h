#pragma once

// An own area channel (Blizzard, Volley, Rain of Fire, Hurricane) is not cut by the bot's own harmful spell while
// enough enemies stand in its area. What still ends it: saving the bot's own life, a threat drop, an interrupt or
// enemy dispel, a root, stun, fear or sheep, a player's order, a unit under breakable crowd control in the area, or too few enemies
// left. Std-only: the
// callers translate game state into these facts. One bot's own rule, so group size does not matter.

namespace ai
{
    inline constexpr unsigned kAreaChannelKeepEnemies = 2;

    struct AreaChannelCastFacts
    {
        bool areaChannel = false;    // the bot channels a spell with an enemy area
        bool breaksChannel = false;  // the core ends that channel when this spell starts
        bool harmful = false;        // not positive, aimed at an enemy or an enemy area
        bool ownMana = false, repeatsArea = false; // a self mana use, or the same area spell again
        bool interrupt = false;      // or a dispel on the enemy (Tranquilizing Shot, Purge)
        bool control = false;        // roots, stuns, fears or sheeps
        bool threatDrop = false;     // sheds the bot's own threat on its target (Disengage)
        bool playerOrder = false;
        bool lowHealth = false;
        bool ccInArea = false;       // a unit under breakable crowd control is in the area's reach
        bool orderedChannel = false; // a player's channel whose damage may not have pulled the pack yet
        unsigned enemiesInside = 0;
    };

    // The cast is held back so that the channel runs on.
    inline bool AreaChannelHoldsCast(AreaChannelCastFacts const& facts)
    {
        if (!facts.areaChannel || !facts.breaksChannel || !(facts.harmful || facts.ownMana || facts.repeatsArea))
            return false;
        if (facts.interrupt || facts.control || facts.threatDrop || facts.playerOrder || facts.lowHealth || facts.ccInArea)
            return false;
        return facts.orderedChannel || facts.enemiesInside >= kAreaChannelKeepEnemies;
    }
}
