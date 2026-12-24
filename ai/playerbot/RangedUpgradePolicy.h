// The one judgement on a ranged weapon a bot would put on by itself (equip upgrades, loot roll, vendor buy, quest
// reward, autogear, pool gear top-up, milestone gear): a bot that opens its pulls with a shot never swaps the ranged
// slot for a weapon it cannot shoot right now. The hosts read the facts (ai::ItemUsageValue::ShootsAfterRangedSwap);
// a player's own equip order never asks. No core includes: tools/test_ranged_upgrade_policy.cpp.
#pragma once

#include <cstdint>

namespace ai
{
    // Rounds of a weapon's own ammunition that count as supplied: under it a grouped hunter says "low ammo".
    constexpr uint32_t kRangedAmmoEnough = 100;

    // Core weapon sub classes (static_asserted where the host reads the facts).
    constexpr uint32_t kRangedSubBow = 2;
    constexpr uint32_t kRangedSubGun = 3;
    constexpr uint32_t kRangedSubThrown = 16;
    constexpr uint32_t kRangedSubCrossbow = 18;
    constexpr uint32_t kRangedSubNone = 0xFFFFFFFFu;    // an empty slot, or no weapon in it

    struct RangedFacts
    {
        uint32_t wornSubClass = kRangedSubNone;    // the weapon in the ranged slot
        uint32_t newSubClass = kRangedSubNone;     // the weapon asked about
        bool trained = true;                       // the weapon skill of the new one
        bool canShoot = true;                      // its shoot spell (a hunter has Auto Shot)
        uint32_t arrows = 0;                       // usable rounds in the bags
        uint32_t bullets = 0;
        bool ammoSupplied = false;                 // the server hands the new weapon's ammunition out after the swap
    };

    inline bool RangedSubUsesArrows(uint32_t sub) { return sub == kRangedSubBow || sub == kRangedSubCrossbow; }
    inline bool RangedSubUsesBullets(uint32_t sub) { return sub == kRangedSubGun; }

    inline bool IsShotWeaponSub(uint32_t sub)
    {
        return RangedSubUsesArrows(sub) || RangedSubUsesBullets(sub) || sub == kRangedSubThrown;
    }

    // The rounds in the bags the weapon fires; a thrown weapon is its own ammunition.
    inline uint32_t RangedRounds(RangedFacts const& f, uint32_t sub)
    {
        if (RangedSubUsesArrows(sub))
            return f.arrows;
        if (RangedSubUsesBullets(sub))
            return f.bullets;
        return sub == kRangedSubThrown ? kRangedAmmoEnough : 0;
    }

    // May the bot swap its ranged slot to the new weapon by itself? Only the pull's weapons are judged (a wand or a
    // relic always passes), and the same kind as the worn one changes nothing; a bow and a crossbow share their arrows
    // while there are some in the bags. Another kind needs the skill, the shoot
    // spell and its ammunition: refilled by the server after the swap, or a supply already in the bags; where the worn
    // weapon cannot shoot either, a few rounds are enough, and a bot with an empty slot and no ammunition at all has
    // nothing to lose (a new bot before its ammunition).
    inline bool ShootsAfterRangedSwap(RangedFacts const& f)
    {
        if (!IsShotWeaponSub(f.newSubClass) || f.newSubClass == f.wornSubClass)
            return true;
        if (!f.trained || !f.canShoot)
            return false;
        if (f.ammoSupplied)
            return true;
        bool const sameAmmunition = RangedSubUsesArrows(f.newSubClass) && RangedSubUsesArrows(f.wornSubClass) && f.arrows > 0;
        uint32_t const rounds = RangedRounds(f, f.newSubClass);
        if (sameAmmunition || rounds >= kRangedAmmoEnough)
            return true;
        if (IsShotWeaponSub(f.wornSubClass))
            return !RangedRounds(f, f.wornSubClass) && rounds > 0;
        return !f.arrows && !f.bullets;
    }

    // Could the new weapon (here: one the bot holds) open a pull this moment?
    inline bool RangedShootsNow(RangedFacts const& f)
    {
        return IsShotWeaponSub(f.newSubClass) && f.trained && f.canShoot && RangedRounds(f, f.newSubClass) > 0;
    }
}
