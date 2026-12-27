#include "../ai/playerbot/WarriorRageGatePolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

int main()
{
    std::cout << "Starting TortoiseBots warrior rage gate policy tests...\n";

    // Use tenths of a rage point, as the core does. Shield Bash costs 100 in these examples.
    CHECK(CanSpendRageWithShieldBash(false, 90, 90, 100));
    CHECK(!CanSpendRageWithShieldBash(true, 90, 90, 100));
    CHECK(!CanSpendRageWithShieldBash(true, 100, 100, 100));
    CHECK(CanSpendRageWithShieldBash(true, 200, 100, 100));
    CHECK(!CanSpendRageWithShieldBash(true, 199, 100, 100));
    CHECK(!CanSpendRageWithShieldBash(true, 90, 100, 100));
    CHECK(!CanSpendRageWithShieldBash(true, 200, 150, 100));
    CHECK(CanSpendRageWithShieldBash(true, 250, 150, 100));
    std::cout << "  [PASS] rage spenders leave enough for Shield Bash while it can stop a cast\n";

    // Disarm: 20 rage and a target that carries a weapon.
    CHECK(ShouldDisarm(true, 20));
    CHECK(ShouldDisarm(true, 100));
    CHECK(!ShouldDisarm(true, 19));   // below the rage cost
    CHECK(!ShouldDisarm(true, 0));
    CHECK(!ShouldDisarm(false, 100)); // weaponless mob: rage would be wasted
    CHECK(!ShouldDisarm(false, 0));
    std::cout << "  [PASS] disarm gates on rage and weapon\n";

    // Bloodrage: off cooldown, in combat, above 50% health, under 30 rage.
    CHECK(ShouldBloodrage(true, true, 100, 0));   // the fight's opening cast
    CHECK(ShouldBloodrage(true, true, 51, 29));
    CHECK(!ShouldBloodrage(false, true, 100, 0)); // 60 s cooldown running
    CHECK(!ShouldBloodrage(true, false, 100, 0)); // between fights
    CHECK(!ShouldBloodrage(true, true, 50, 0));   // too hurt to pay the health cost
    CHECK(!ShouldBloodrage(true, true, 30, 0));
    CHECK(!ShouldBloodrage(true, true, 100, 30)); // already enough rage
    CHECK(!ShouldBloodrage(true, true, 100, 50));
    CHECK(WARRIOR_BLOODRAGE_HEALTH_FLOOR == 50);
    std::cout << "  [PASS] bloodrage gates on cooldown, combat, health and rage\n";

    // Battle Shout: only at 10+ rage; buff/might logic is BattleShoutPolicy.
    CHECK(ShouldBattleShout(10));
    CHECK(ShouldBattleShout(15));
    CHECK(!ShouldBattleShout(9));    // below the rage cost
    CHECK(!ShouldBattleShout(0));
    std::cout << "  [PASS] battle shout gates on rage\n";
    // Battle Shout for threat (Protection): 3+ enemies within 10 yd, 40+ rage, in combat, once per 10 s.
    CHECK(ShouldBattleShoutForThreat(true, true, 3, 40, true));
    CHECK(ShouldBattleShoutForThreat(true, true, 8, 100, true));
    CHECK(!ShouldBattleShoutForThreat(false, true, 3, 40, true));  // not Protection
    CHECK(!ShouldBattleShoutForThreat(true, false, 3, 40, true));  // out of combat
    CHECK(!ShouldBattleShoutForThreat(true, true, 2, 40, true));   // two enemies
    CHECK(!ShouldBattleShoutForThreat(true, true, 0, 100, true));
    CHECK(!ShouldBattleShoutForThreat(true, true, 3, 39, true));   // below 40 rage
    CHECK(!ShouldBattleShoutForThreat(true, true, 3, 40, false));  // 10 s gap running
    CHECK(WARRIOR_BATTLE_SHOUT_THREAT_RANGE_YD == 10.0f);
    CHECK(BattleShoutThreatGapElapsed(0, 5));                      // never cast
    CHECK(!BattleShoutThreatGapElapsed(1000, 10999));
    CHECK(BattleShoutThreatGapElapsed(1000, 11000));
    CHECK(BattleShoutThreatGapElapsed(0xFFFFFF00u, 0xFFFFFF00u + 10000u)); // wraps past the 32-bit clock
    CHECK(!BattleShoutThreatGapElapsed(0xFFFFFF00u, 0xFFFFFF00u + 9999u));
    std::cout << "  [PASS] battle shout threat gates on spec, combat, pack, rage and the 10 s gap\n";
    // Rend is a 10-rage builder that must not eat the main strike's bar:
    // with Mortal Strike/Bloodthirst learned, only re-apply Rend when the
    // 30-rage main strike stays affordable afterwards.
    CHECK(!ShouldRendForDps(true, 39));
    CHECK(ShouldRendForDps(true, 40));
    CHECK(ShouldRendForDps(true, 100));
    CHECK(!ShouldRendForDps(true, 0));
    // Without a main strike the old unconditional row stands.
    CHECK(ShouldRendForDps(false, 0));
    CHECK(ShouldRendForDps(false, 10));
    CHECK(WARRIOR_REND_RAGE_COST == 10);
    CHECK(WARRIOR_MAIN_STRIKE_RAGE_COST == 30);
    std::cout << "  [PASS] rend holds the main strike's rage pool\n";
    // Heroic Strike: the dump floor stays above the best builder the level
    // has, so a level 13-18 warrior finally dumps at all.
    CHECK(HeroicStrikeRageFloor(1) == 25);
    CHECK(HeroicStrikeRageFloor(19) == 25);
    CHECK(HeroicStrikeRageFloor(20) == 30);
    CHECK(HeroicStrikeRageFloor(39) == 30);
    CHECK(HeroicStrikeRageFloor(40) == 40);
    CHECK(HeroicStrikeRageFloor(60) == 40);
    CHECK(!ShouldHeroicStrike(19, 24));
    CHECK(ShouldHeroicStrike(19, 25));
    CHECK(!ShouldHeroicStrike(20, 25));   // the 25-rage tier (Whirlwind at 36) stays affordable
    CHECK(ShouldHeroicStrike(20, 30));
    CHECK(!ShouldHeroicStrike(40, 39));
    CHECK(ShouldHeroicStrike(40, 40));
    CHECK(!ShouldHeroicStrikeForFury(19, 24));
    CHECK(ShouldHeroicStrikeForFury(19, 25));
    CHECK(!ShouldHeroicStrikeForFury(20, 30));
    CHECK(ShouldHeroicStrikeForFury(39, 31));
    CHECK(!ShouldHeroicStrikeForFury(40, 50));
    CHECK(ShouldHeroicStrikeForFury(40, 51));
    CHECK(WARRIOR_HEROIC_STRIKE_RAGE_COST == 15);
    std::cout << "  [PASS] heroic strike floor steps with the level's builder\n";
    // Mocking Blow: the second taunt when Taunt is down and the mob left.
    CHECK(ShouldMockingBlow(true, true, false, true, true, 10));
    CHECK(ShouldMockingBlow(true, true, false, true, true, 100));
    CHECK(!ShouldMockingBlow(true, true, true, true, true, 10));  // taunt ready: taunt first
    CHECK(!ShouldMockingBlow(false, true, false, true, true, 10)); // unknown spell
    CHECK(!ShouldMockingBlow(true, false, false, true, true, 10)); // aggro held
    CHECK(!ShouldMockingBlow(true, true, false, false, true, 10)); // mocking on cooldown
    CHECK(!ShouldMockingBlow(true, true, false, true, false, 10)); // out of melee
    CHECK(!ShouldMockingBlow(true, true, false, true, true, 9));  // below the 10 rage cost
    CHECK(!ShouldMockingBlow(true, true, false, true, true, 0));
    std::cout << "  [PASS] mocking blow gates on taunt cooldown, aggro, melee and rage\n";

    // The rage paid in Battle Stance is the rage AFTER the swap: only what
    // Tactical Mastery keeps (5 per rank) survives the dance.
    CHECK(RageAfterStanceSwap(true, 30, 0) == 30);
    CHECK(RageAfterStanceSwap(false, 30, 0) == 0);   // no TM: nothing survives
    CHECK(RageAfterStanceSwap(false, 30, 1) == 5);
    CHECK(RageAfterStanceSwap(false, 30, 2) == 10);
    CHECK(RageAfterStanceSwap(false, 30, 3) == 15);
    CHECK(RageAfterStanceSwap(false, 30, 4) == 20);
    CHECK(RageAfterStanceSwap(false, 30, 5) == 25);
    CHECK(RageAfterStanceSwap(false, 4, 3) == 4);    // less than the cap: all kept
    CHECK(TacticalMasteryRank(false, false, false) == 0);
    CHECK(TacticalMasteryRank(true, false, false) == 1);
    CHECK(TacticalMasteryRank(false, true, false) == 2);
    CHECK(TacticalMasteryRank(false, false, true) == 3);
    CHECK(TacticalMasteryRank(true, true, true) == 3); // idempotent on train
    CHECK(TacticalMasteryRank(false, false, false, true, false) == 4);
    CHECK(TacticalMasteryRank(false, false, false, false, true) == 5);
    CHECK(TacticalMasteryRank(true, true, true, true, true) == 5);
    // End to end: rage 30 with no TM is 0 after the swap -> no Mocking Blow;
    // with TM 2 the 10 kept pay for it.
    CHECK(!ShouldMockingBlow(true, true, false, true, true, RageAfterStanceSwap(false, 30, 0)));
    CHECK(ShouldMockingBlow(true, true, false, true, true, RageAfterStanceSwap(false, 30, 2)));
    std::cout << "  [PASS] mocking blow gates on post-swap rage (Tactical Mastery)\n";
    // Thunder Clap: grouped PvE Arms DPS leaves it to the tank; solo, tank
    // and PvP/BG Arms keep it. An online master is not a group: ungrouped
    // Arms with a master online still casts.
    CHECK(!ShouldSkipThunderClapForArms(false, true, false, false)); // ungrouped Arms, master online: allowed
    CHECK(!ShouldSkipThunderClapForArms(false, false, false, false)); // ungrouped non-Arms: allowed
    CHECK(ShouldSkipThunderClapForArms(false, true, true, false)); // grouped PvE Arms DPS: refused
    CHECK(!ShouldSkipThunderClapForArms(false, false, true, false)); // grouped Fury: keeps the row
    CHECK(!ShouldSkipThunderClapForArms(true, true, true, false)); // tank: allowed
    CHECK(!ShouldSkipThunderClapForArms(false, true, true, true)); // PvP/BG: allowed
    CHECK(!ShouldSkipThunderClapForArms(false, true, false, true)); // solo PvP: allowed
    std::cout << "  [PASS] thunder clap skips grouped pve arms only\n";

    // Arms Slam: standing, target at 20 % or more, over before Mortal Strike is ready again, and with rage for both.
    CHECK(ShouldSlam(false, 100, true, 6000, 1500, 45));
    CHECK(ShouldSlam(false, 20, true, 1500, 1500, 100));
    CHECK(!ShouldSlam(true, 100, true, 6000, 1500, 100)); // moving
    CHECK(!ShouldSlam(false, 19, true, 6000, 1500, 100)); // Execute's range
    CHECK(!ShouldSlam(false, 100, true, 1499, 1500, 100)); // would delay Mortal Strike
    CHECK(!ShouldSlam(false, 100, true, 0, 1500, 100)); // Mortal Strike is ready
    CHECK(!ShouldSlam(false, 100, true, 6000, 1500, 44)); // 15 for Slam would starve the 30 rage strike
    CHECK(!ShouldSlam(false, 100, true, 2000, 1500, 20));
    CHECK(ShouldSlam(false, 100, false, 0, 1500, 15)); // no Mortal Strike yet: Slam's own cost is the limit
    std::cout << "  [PASS] slam fits between mortal strikes\n";

    // Tank defensives. 49 %, Last Stand just used, still low: the low row holds Shield Wall back, then and later.
    CHECK(!TankDefensiveAllowed(true, true, true, 1000));
    CHECK(!TankDefensiveAllowed(true, true, true, 6000));
    CHECK(!TankDefensiveAllowed(true, true, false, 0)); // Last Stand on cooldown: still kept for critical
    // then critical: the Wall, once the few seconds after Last Stand are over
    CHECK(!TankDefensiveAllowed(false, true, true, 4999));
    CHECK(TankDefensiveAllowed(false, true, true, 5000));
    CHECK(TankDefensiveAllowed(false, true, false, 0));
    // A tank without Last Stand: the low row uses the Wall.
    CHECK(TankDefensiveAllowed(true, false, false, 0));
    std::cout << "  [PASS] shield wall kept for critical health\n";

    // Vanilla cost constants are pinned so a tuning change cannot silently
    // desync the trigger gates from the spell data.
    CHECK(WARRIOR_DISARM_RAGE_COST == 20);
    CHECK(WARRIOR_BATTLE_SHOUT_RAGE_COST == 10);
    CHECK(WARRIOR_BLOODRAGE_RAGE_FLOOR == 30);
    CHECK(WARRIOR_MOCKING_BLOW_RAGE_COST == 10);
    // Talent.dbc talent 128, 5 ranks (12295 / 12676 / 12677 / 12678 / 12679).
    CHECK(WARRIOR_TACTICAL_MASTERY_RANK_1 == 12295);
    CHECK(WARRIOR_TACTICAL_MASTERY_RANK_2 == 12676);
    CHECK(WARRIOR_TACTICAL_MASTERY_RANK_3 == 12677);
    CHECK(WARRIOR_TACTICAL_MASTERY_RANK_4 == 12678);
    CHECK(WARRIOR_TACTICAL_MASTERY_RANK_5 == 12679);
    CHECK(WARRIOR_TACTICAL_MASTERY_KEPT_PER_RANK == 5);
    std::cout << "  [PASS] cost constants pinned\n";

    std::cout << "All TortoiseBots warrior rage gate policy tests passed.\n";
    // Protection's Thunder Clap on a pack: 3 or more in its radius, whatever the target's debuff; five-man party only.
    // Arguments: enemies in the radius, how many of them attack this tank, five-man party, a second tank in it.
    CHECK(ShouldThunderClapPack(3, 3, true, false));
    CHECK(ShouldThunderClapPack(12, 0, true, false));  // the only tank claps them back off the others
    CHECK(!ShouldThunderClapPack(2, 2, true, false));  // below it the "target lost the debuff" row is the only one
    CHECK(!ShouldThunderClapPack(1, 1, true, false));
    CHECK(!ShouldThunderClapPack(12, 12, false, true)); // 40 members, 4 tanks: a raid is as before
    CHECK(!ShouldThunderClapPack(3, 3, false, false));  // battleground, raid map or no party
    CHECK(ShouldThunderClapPack(3, 2, true, true));    // two tanks: the one most of them attack
    CHECK(!ShouldThunderClapPack(3, 1, true, true));
    CHECK(!ShouldThunderClapPack(4, 2, true, true));   // split evenly: neither holds the pack
    CHECK(!ShouldThunderClapPack(3, 0, true, true));
    std::cout << "  [PASS] thunder clap on a pack\n";

    // Protection's Shield Block above Sunder and Shield Slam: hit in melee and under 80 % health or two attackers on him.
    // Arguments: attackers in melee, his health, five-man party.
    CHECK(ShouldShieldBlockFirst(1, 79, true));
    CHECK(ShouldShieldBlockFirst(2, 100, true));
    CHECK(ShouldShieldBlockFirst(9, 100, true));
    CHECK(!ShouldShieldBlockFirst(1, 80, true));  // healthy against one: threat first
    CHECK(!ShouldShieldBlockFirst(1, 100, true));
    CHECK(!ShouldShieldBlockFirst(0, 10, true));  // nothing hits him: a block would block nothing
    CHECK(!ShouldShieldBlockFirst(2, 50, false)); // raid, battleground or no party: as before
    std::cout << "  [PASS] shield block before the threat builders\n";

    return 0;
}
