#pragma once

// Hired companions' bags (#1314): the bag upkeep gives a hire its bags ONCE, when it is hired, and never again. It
// only fills EMPTY bag slots; it never replaces, empties, swaps out or destroys a bag, whoever gave it. The hire's
// record keeps a count of the bags given, so taking bags off, selling, giving, relogging or destroying one can never
// produce more than one bag per bag slot. The size is the level's size at the moment of giving (PoolBagPolicy.h).

#include <cstdint>

namespace TortoiseBots
{
namespace hirebags
{

inline constexpr std::uint32_t kMaxHireBags = 4;   // the character's bag slots

// A bag is given into an empty slot while the hire's count of given bags is below the slot count.
inline bool MayGiveHireBag(std::uint32_t given, bool slotEmpty)
{
    return slotEmpty && given < kMaxHireBags;
}

// A hunter's last bag slot is kept for the quiver or pouch: the first pass (before the gear gives him his ranged weapon)
// fills three slots, the second pass (after the gear) fills the fourth with the ammo bag dev's own choice names, or a
// normal bag when his weapon uses none. Every other class fills all four in the first pass.
inline std::uint32_t HireBagsThisPass(bool hunter, bool afterGear)
{
    return (hunter && !afterGear) ? kMaxHireBags - 1 : kMaxHireBags;
}

// The upkeep runs for a hire only while the hire is being provisioned (`why` is "hire") and only with the key on.
inline bool HireUpkeepRuns(bool keyOn, bool hired, bool provisioning, std::uint32_t given)
{
    return keyOn && hired && provisioning && given < kMaxHireBags;
}

} // namespace hirebags
} // namespace TortoiseBots
