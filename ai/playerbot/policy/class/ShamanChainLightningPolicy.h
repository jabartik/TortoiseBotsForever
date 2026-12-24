#pragma once

#include <cstdint>

// Chain Lightning from an elemental shaman against a single enemy: a stronger,
// dearer nuke than Lightning Bolt on a 6 s cooldown, so only above half mana.
// With a second enemy the area row decides instead; its cast is held back by
// the party's area threat hold, which this single-target one does not read.

namespace ai
{
    inline bool ShamanSingleChainLightningAllows(uint8_t attackers, uint8_t manaPercent)
    {
        return attackers <= 1 && manaPercent > 50;
    }
}
