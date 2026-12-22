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

// The gear audit (EquipUpgradesAction) swaps no bag or quiver of a hire on its own while the key is on; an explicit
// order of the player to equip a bag, pool bots and alts are not asked.
inline bool AuditMaySwapBag(bool keyOn, bool hired)
{
    return !(keyOn && hired);
}

// A freshly created hunter wears a starter quiver or pouch (#1314). In the initial provisioning only, after the gear
// gave him his final ranged weapon: replace it when it is the wrong kind for the weapon or smaller than the pick,
// but only when a suitable bag exists and the ammunition fits in the other bags; ammunition of the right kind is never
// destroyed. Ammunition the final weapon cannot use may go when it does not fit.
enum class StarterAmmo { Keep, Replace };

inline StarterAmmo DecideStarterAmmo(bool weaponKnown, bool suitableBagExists, bool wrongKindOrSmaller,
    bool ammoFits, bool bagIsRightKind)
{
    if (!weaponKnown || !suitableBagExists || !wrongKindOrSmaller)
        return StarterAmmo::Keep;
    if (!ammoFits && bagIsRightKind)
        return StarterAmmo::Keep;       // the ammunition of the right kind stays with its bag
    return StarterAmmo::Replace;
}

inline bool MayDropStarterAmmo(bool usableByFinalWeapon)
{
    return !usableByFinalWeapon;
}

// What a hire is given by us is bound to it when it is given, and a hire sells no bound item, by himself or by order.
// What he loots unbound (grey, green) sells as before. Pool bots and alts are asked nothing. Holds for every hire,
// whatever AiPlayerbot.HireBagsByLevel says (the key only decides how bags are given).
inline bool HireSaleRefused(bool hired, bool bound)
{
    return hired && bound;
}

// The upkeep runs for a hire only while the hire is being provisioned (`why` is "hire") and only with the key on.
inline bool HireUpkeepRuns(bool keyOn, bool hired, bool provisioning, std::uint32_t given)
{
    return keyOn && hired && provisioning && given < kMaxHireBags;
}

} // namespace hirebags
} // namespace TortoiseBots
