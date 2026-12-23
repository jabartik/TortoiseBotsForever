// A bot never swaps its ranged weapon by itself for one it cannot shoot (ai/playerbot/RangedUpgradePolicy.h).
#include "ai/playerbot/RangedUpgradePolicy.h"

#include <cstdio>

using namespace ai;

static int g_failed = 0;
#define CHECK(name, cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, name); ++g_failed; } } while (0)

static RangedFacts Facts(uint32_t worn, uint32_t candidate, uint32_t arrows, uint32_t bullets)
{
    RangedFacts f;
    f.wornSubClass = worn;
    f.newSubClass = candidate;
    f.arrows = arrows;
    f.bullets = bullets;
    return f;
}

int main()
{
    uint32_t const bow = kRangedSubBow, gun = kRangedSubGun, xbow = kRangedSubCrossbow, thrown = kRangedSubThrown;
    uint32_t const none = kRangedSubNone, wand = 19;

    CHECK("a gun with only arrows in the bags is no upgrade over a bow", !ShootsAfterRangedSwap(Facts(bow, gun, 400, 0)));
    CHECK("a gun with bullets is", ShootsAfterRangedSwap(Facts(bow, gun, 400, 200)));
    CHECK("exactly the low-ammo line is enough", ShootsAfterRangedSwap(Facts(bow, gun, 400, kRangedAmmoEnough)));
    CHECK("a handful of bullets is not", !ShootsAfterRangedSwap(Facts(bow, gun, 400, 30)));
    CHECK("a bow with only bullets is no upgrade over a gun", !ShootsAfterRangedSwap(Facts(gun, bow, 0, 400)));
    CHECK("a better bow is one, whatever is left", ShootsAfterRangedSwap(Facts(bow, bow, 40, 0)));
    CHECK("a crossbow takes the bow's arrows", ShootsAfterRangedSwap(Facts(bow, xbow, 40, 0)));
    CHECK("a worn gun without bullets gives way to a bow with a few arrows", ShootsAfterRangedSwap(Facts(gun, bow, 50, 0)));
    CHECK("but not to a bow with none", !ShootsAfterRangedSwap(Facts(gun, bow, 0, 0)));
    CHECK("an empty slot does not take a gun when the bags hold arrows", !ShootsAfterRangedSwap(Facts(none, gun, 400, 0)));
    CHECK("an empty slot of a bot with no ammunition at all takes any", ShootsAfterRangedSwap(Facts(none, gun, 0, 0)));

    CHECK("thrown is its own ammunition", ShootsAfterRangedSwap(Facts(bow, thrown, 0, 0)));
    CHECK("a wand has none", ShootsAfterRangedSwap(Facts(none, wand, 400, 0)));

    RangedFacts untrained = Facts(bow, gun, 400, 400);
    untrained.trained = false;
    CHECK("no weapon skill, no upgrade", !ShootsAfterRangedSwap(untrained));
    RangedFacts noSpell = Facts(bow, thrown, 400, 0);
    noSpell.canShoot = false;
    CHECK("no shoot ability, no upgrade", !ShootsAfterRangedSwap(noSpell));
    RangedFacts sameNoSpell = Facts(bow, bow, 400, 0);
    sameNoSpell.canShoot = false;
    CHECK("the same kind of weapon changes nothing", ShootsAfterRangedSwap(sameNoSpell));

    // Ammunition the server refills after the swap (the item cheat outside a dungeon run) need not lie in the bags first.
    RangedFacts supplied = Facts(bow, gun, 400, 0);
    supplied.ammoSupplied = true;
    CHECK("refilled ammunition lets a bow give way to a gun", ShootsAfterRangedSwap(supplied));
    CHECK("and the gun still cannot shoot this moment", !RangedShootsNow(supplied));
    RangedFacts suppliedThrown = Facts(thrown, bow, 0, 0);
    CHECK("without the refill a thrown weapon keeps the slot from a bow with no arrows", !ShootsAfterRangedSwap(suppliedThrown));
    suppliedThrown.ammoSupplied = true;
    CHECK("with it the bow takes the slot", ShootsAfterRangedSwap(suppliedThrown));
    suppliedThrown.trained = false;
    CHECK("the refill teaches no weapon skill", !ShootsAfterRangedSwap(suppliedThrown));

    CHECK("with no arrows at all a crossbow is no 'same ammunition' upgrade", !ShootsAfterRangedSwap(Facts(bow, xbow, 0, 0)));
    CHECK("nor a bow over a crossbow", !ShootsAfterRangedSwap(Facts(xbow, bow, 0, 400)));

    CHECK("a bow with arrows shoots now", RangedShootsNow(Facts(none, bow, 1, 0)));
    CHECK("a gun with only arrows does not", !RangedShootsNow(Facts(none, gun, 400, 0)));
    CHECK("a thrown weapon does", RangedShootsNow(Facts(none, thrown, 0, 0)));
    CHECK("a wand is not the pull's weapon", !RangedShootsNow(Facts(none, wand, 400, 400)));
    CHECK("an untrained gun does not", !RangedShootsNow(untrained));

    std::printf("test_ranged_upgrade_policy: %d failed\n", g_failed);
    return g_failed ? 1 : 0;
}
