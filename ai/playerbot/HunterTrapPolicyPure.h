#pragma once

#include <cstdint>

namespace ai
{
    constexpr bool IsExplosiveTrapRank(std::uint32_t spellId)
    {
        return spellId == 13813 || spellId == 14316 || spellId == 14317;
    }

    constexpr bool ExplosiveTrapHeld(std::uint32_t spellId, bool grouped, bool dungeon, bool raid)
    {
        // The blast cast by the trap itself can hit allies.
        return IsExplosiveTrapRank(spellId) && grouped && (dungeon || raid);
    }

    constexpr char const* kExplosiveTrapHeldText =
        "Explosive Trap can also hurt the group right now, so I skip it when grouped in a dungeon or raid.";
}
