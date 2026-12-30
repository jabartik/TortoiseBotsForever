#pragma once

// Hired companions' bags (#1314): the bag upkeep gives a hire its bags ONCE, when it is hired, and never again. It
// only fills EMPTY bag slots; it never replaces, empties, swaps out or destroys a bag, whoever gave it. The hire's
// record keeps a count of the bags given, so taking bags off, selling, giving, relogging or destroying one can never
// produce more than one bag per bag slot. The size is the level's size at the moment of giving (PoolBagPolicy.h).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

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

// Default deny at the exit (#1314): nothing leaves a hire (sale, trade, mail, auction, bank) unless it was RECEIVED, that
// is handed to him by a player's trade or looted by himself (its item guid is in the hire's `received` set). What we
// stock for him (ammunition, food, water, potions, reagents, runes, totems) never leaves, since stacks merge and a handed-
// over stack cannot be told from ours; what he conjures himself may. Pool bots and alts are never asked.
inline bool HireItemMayLeave(bool hired, bool received, bool stockEntry, bool conjured)
{
    return !hired || conjured || (received && !stockEntry);
}

// An item the master looter hands a hire is stored by the core without a loot hook, so the host watches the hand-over:
// the item guids of that entry the hire held before the packets, and after them. When exactly as many NEW guids of the
// entry appeared as loot slots of it were taken for him (two equal drops in one world update: two and two), all of them
// count as received. Fewer (a stack merged into a held one) or more (something else arrived too) cannot be told apart:
// none counts. Never for a stock entry (those never leave a hire).
inline std::vector<std::uint64_t> NewItemGuids(std::vector<std::uint64_t> const& before, std::vector<std::uint64_t> const& after)
{
    std::vector<std::uint64_t> fresh;
    for (std::uint64_t guid : after)
        if (std::find(before.begin(), before.end(), guid) == before.end())
            fresh.push_back(guid);
    return fresh;
}

// One held stack of an item entry.
struct HeldStack
{
    std::uint64_t guid = 0;
    std::uint32_t count = 0;
};

// The stacks that hold more than before (a stack not held before grew from nothing): where a bought-back stack went.
inline std::vector<std::uint64_t> GrownStacks(std::vector<HeldStack> const& before, std::vector<HeldStack> const& after)
{
    std::vector<std::uint64_t> grown;
    for (HeldStack const& now : after)
    {
        auto const was = std::find_if(before.begin(), before.end(), [&](HeldStack const& held) { return held.guid == now.guid; });
        if (was == before.end() || now.count > was->count)
            grown.push_back(now.guid);
    }
    return grown;
}

inline bool MasterGivesAreReceived(bool stockEntry, std::size_t slotsTaken, std::size_t newGuids)
{
    return !stockEntry && slotsTaken > 0 && newGuids == slotsTaken;
}

// An item a hire takes out of its mail counts as received only when a PLAYER sent it: not the system, not an
// auction, not the hire's own mailbox. What a hire crafts itself counts as its own (creator is the hire).
inline bool MailItemReceived(bool normalMail, bool gmStationery, bool auctionStationery, bool fromSelf)
{
    return normalMail && !gmStationery && !auctionStationery && !fromSelf;
}

// The upkeep runs for a hire only while the hire is being provisioned (`why` is "hire") and only with the key on.
inline bool HireUpkeepRuns(bool keyOn, bool hired, bool provisioning, std::uint32_t given)
{
    return keyOn && hired && provisioning && given < kMaxHireBags;
}

} // namespace hirebags
} // namespace TortoiseBots
