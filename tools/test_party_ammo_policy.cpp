// Standalone test for the party-led hired/pool ammo rule (runtime/PartyAmmoPolicy.h).
//
//   g++ -std=c++17 -Wall -Wextra -I. -Iruntime tools/test_party_ammo_policy.cpp -o /tmp/test_party_ammo_policy && /tmp/test_party_ammo_policy

#include "runtime/PartyAmmoPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots::partyammo;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static BotFacts Eligible( bool hired = true, bool pool = false, bool owned = false)
{
    BotFacts f;
    f.bot = true;
    f.hired = hired;
    f.pool = pool;
    f.owned = owned;
    f.masterIsRealPlayer = true;
    f.alive = true;
    f.inWorld = true;
    f.kind = AmmoKind::Arrow;
    f.ammoCount = 0;
    return f;
}

int main()
{
    // The trigger is under 200 rounds: 199 refills, 200 is the limit.
    BotFacts f = Eligible();
    f.ammoCount = 199;
    CHECK(Decide(f) == Action::Refill);
    CHECK(BelowThreshold(AmmoKind::Arrow, 199));
    CHECK(!BelowThreshold(AmmoKind::Arrow, 200));
    f.ammoCount = 200;
    CHECK(Decide(f) == Action::None);
    f.ammoCount = 400;
    CHECK(!BelowThreshold(AmmoKind::Bullet, 200));
    CHECK(BelowThreshold(AmmoKind::Bullet, 199));

    // Not in combat (nor while the party's real player or a pet fights).
    f = Eligible();
    f.ammoCount = 0;
    f.inCombat = true;
    CHECK(Decide(f) == Action::None);

    // Only a hired or pool bot under a real player; not a free bot, not a bot with no real player.
    f = Eligible();
    CHECK(Decide(f) == Action::Refill);
    f.hired = false;
    f.pool = true;
    CHECK(Decide(f) == Action::Refill);
    f.pool = false;
    f.hired = false;
    CHECK(Decide(f) == Action::None);
    f = Eligible();
    f.masterIsRealPlayer = false;
    f.groupHasRealPlayer = false;
    CHECK(Decide(f) == Action::None);
    f.groupHasRealPlayer = true;
    CHECK(Decide(f) == Action::Refill);

    // A player's own character gets no free ammunition and says the one line instead.
    f = Eligible(false, false, true);
    f.ammoCount = 0;
    CHECK(Decide(f) == Action::Notice);
    CHECK(!MayHoldFreeAmmo(f));
    f.inLiveRun = true;     // the run gives an own character nothing: it says so there too
    CHECK(Decide(f) == Action::Notice);
    f.inLiveRun = false;
    f.ammoCount = 200;
    CHECK(Decide(f) == Action::None);
    f.owned = false;
    f.hired = true;
    CHECK(MayHoldFreeAmmo(f));
    f.masterIsRealPlayer = false;
    f.groupHasRealPlayer = false;
    CHECK(!MayHoldFreeAmmo(f));
    f = Eligible(false, false, true);
    f.masterIsRealPlayer = false;
    f.groupHasRealPlayer = false;
    CHECK(Decide(f) == Action::None);

    // A run owns its own refill: this rule stays out of a live run.
    f = Eligible();
    f.ammoCount = 0;
    f.inLiveRun = true;
    CHECK(Decide(f) == Action::None);
    CHECK(MayHoldFreeAmmo(f));
    f.hired = false;
    f.pool = true;
    f.inLiveRun = false;
    CHECK(Decide(f) == Action::Refill);

    // Weapon kinds: bow/crossbow shoot arrows, gun shoots bullets, thrown is a warrior's or rogue's own pull weapon.
    CHECK(NeededKind(kClassHunter, kSubBow, false) == AmmoKind::Arrow);
    CHECK(NeededKind(kClassHunter, kSubCrossbow, false) == AmmoKind::Arrow);
    CHECK(NeededKind(kClassHunter, kSubGun, false) == AmmoKind::Bullet);
    CHECK(NeededKind(kClassHunter, kSubThrown, true) == AmmoKind::None);
    CHECK(NeededKind(kClassHunter, kSubNone, false) == AmmoKind::None);
    CHECK(NeededKind(kClassWarrior, kSubGun, false) == AmmoKind::Bullet);
    CHECK(NeededKind(kClassWarrior, kSubBow, false) == AmmoKind::Arrow);
    CHECK(NeededKind(kClassWarrior, kSubThrown, true) == AmmoKind::Thrown);
    CHECK(NeededKind(kClassWarrior, kSubNone, false) == AmmoKind::Thrown);
    CHECK(NeededKind(kClassWarrior, kSubNone, true) == AmmoKind::None);
    CHECK(NeededKind(kClassRogue, kSubThrown, true) == AmmoKind::Thrown);
    CHECK(NeededKind(kClassRogue, kSubGun, false) == AmmoKind::Bullet);
    CHECK(NeededKind(kClassMage, kSubBow, false) == AmmoKind::None);
    CHECK(BelowThreshold(AmmoKind::Thrown, 0));
    CHECK(!BelowThreshold(AmmoKind::Thrown, 1));
    CHECK(!BelowThreshold(AmmoKind::None, 0));

    // Level and weapon selection: best vendor/crafted projectile at the level, the Forever crafted tier only when asked.
    CHECK(BestItemFor(AmmoKind::Arrow, 1, false) == 2512);
    CHECK(BestItemFor(AmmoKind::Arrow, 10, false) == 2515);
    CHECK(BestItemFor(AmmoKind::Arrow, 40, false) == 11285);
    CHECK(BestItemFor(AmmoKind::Arrow, 60, false) == 18042);
    CHECK(BestItemFor(AmmoKind::Arrow, 60, true) == 274387);
    CHECK(BestItemFor(AmmoKind::Bullet, 1, false) == 2516);
    CHECK(BestItemFor(AmmoKind::Bullet, 25, false) == 3033);
    CHECK(BestItemFor(AmmoKind::Bullet, 60, false) == 15997);
    CHECK(BestItemFor(AmmoKind::Bullet, 60, true) == 274388);
    CHECK(BestItemFor(AmmoKind::Thrown, 1, false) == 2947);
    CHECK(BestItemFor(AmmoKind::Thrown, 22, false) == 3108);
    CHECK(BestItemFor(AmmoKind::Thrown, 60, false) == 20814);
    CHECK(BestItemFor(AmmoKind::None, 60, false) == 0);

    // The own character says once per 10 minutes.
    CHECK(kRealPlayerGraceMs == 120 * 1000);
    CHECK(!RealPlayerWithinGrace(0, 1000));
    CHECK(RealPlayerWithinGrace(1000, 1000));
    CHECK(RealPlayerWithinGrace(1000, 1000 + 119999));
    CHECK(!RealPlayerWithinGrace(1000, 1000 + 120000));
    CHECK(!RealPlayerWithinGrace(2000, 1000));
    CHECK(NoticeDue(0, 1000));
    CHECK(!NoticeDue(1000, 1000));
    CHECK(!NoticeDue(1000, 1000 + 10 * 60 * 1000 - 1));
    CHECK(NoticeDue(1000, 1000 + 10 * 60 * 1000));
    CHECK(NoticeDue(5000, 100));  // clock reset backwards: due
    CHECK(RefillDue(0, 1000));
    CHECK(!RefillDue(1000, 1000 + 60 * 1000 - 1));
    CHECK(RefillDue(1000, 1000 + 60 * 1000));
    // The sentence names what the weapon fires; a thrown weapon needs none, so an own character short of one is silent.
    CHECK(std::string_view(NoticeText(AmmoKind::Arrow)) == "I am low on arrows");
    CHECK(std::string_view(NoticeText(AmmoKind::Bullet)) == "I am low on bullets");
    CHECK(NoticeText(AmmoKind::Thrown) == nullptr);
    CHECK(NoticeText(AmmoKind::None) == nullptr);
    BotFacts own = Eligible(false, false, true);
    own.kind = AmmoKind::Bullet;
    CHECK(Decide(own) == Action::Notice);
    own.kind = AmmoKind::Thrown;
    CHECK(Decide(own) == Action::None);

    // Bag budget: four fallback stacks; a full bag takes no new stack, existing stacks can still be topped up.
    CHECK(StackBudget(AmmoKind::Arrow) == 4 * 200);
    CHECK(StackBudget(AmmoKind::Bullet) == 4 * 200);
    CHECK(StacksAllowed(0, 0, 4) == 4);
    CHECK(StacksAllowed(0, 4, 4) == 0);
    CHECK(StacksAllowed(4, 4, 4) == 0);
    CHECK(StacksAllowed(6, 4, 4) == 2);
    CHECK(StacksAllowed(10, 4, 4) == 4);

    std::printf("party ammo policy: %d checks passed\n", checks);
    return 0;
}
