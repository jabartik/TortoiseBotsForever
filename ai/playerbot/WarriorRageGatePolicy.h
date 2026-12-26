#pragma once

#include <algorithm>
#include <cstdint>

// Rage/cooldown gates for the warrior trigger rows, so an ability the bot
// cannot pay for is never armed and the rotation never stalls on it.

namespace ai
{
    // Vanilla 1.12 rage costs / thresholds.
    constexpr uint32_t WARRIOR_DISARM_RAGE_COST = 20;
    constexpr uint32_t WARRIOR_BATTLE_SHOUT_RAGE_COST = 10;
    constexpr uint32_t WARRIOR_MOCKING_BLOW_RAGE_COST = 10;
    // Bloodrage only tops up below this rage; its 60 s cooldown bounds the
    // repeat.
    constexpr uint32_t WARRIOR_BLOODRAGE_RAGE_FLOOR = 30;
    // Bloodrage pays health for its rage, so it is held once the hurt stops
    // being affordable (medium health parked the tank at a thin bar).
    constexpr uint32_t WARRIOR_BLOODRAGE_HEALTH_FLOOR = 50;

    // Tactical Mastery: rage kept across a stance swap, counted in steps of 5
    // (StanceSwapRank below says where the count comes from). The core
    // truncates the bar on entering Battle, Defensive or Berserker Stance.
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_RANK_1 = 12295;
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_RANK_2 = 12676;
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_RANK_3 = 12677;
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_RANK_4 = 12678;
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_RANK_5 = 12679;
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_KEPT_PER_RANK = 5;

    // Highest learned Tactical Mastery rank; highest-wins covers both
    // spellbook shapes (lower ranks kept or replaced on train).
    inline unsigned TacticalMasteryRank(bool hasRank1, bool hasRank2, bool hasRank3,
                                        bool hasRank4 = false, bool hasRank5 = false)
    {
        return hasRank5 ? 5 : hasRank4 ? 4 : hasRank3 ? 3 : hasRank2 ? 2 : hasRank1 ? 1 : 0;
    }

    // Forever's stance script keeps the amount of the baseline aura 1310185
    // (trained at 14: 10 rage) plus the Improved Tactical Mastery talent aura
    // 12295 (5 / 10 / 15). A trait talent is one spell id for every rank, so
    // the rank spells above never show more than rank 1 and miss the baseline.
    constexpr uint32_t WARRIOR_TACTICAL_MASTERY_BASELINE = 1310185;

    // The rank the stance rows count with. bookRank: from the rank spells;
    // keptRage: the two aura amounts added. A tank dancing more gives up rage
    // and Defensive Stance, so it keeps bookRank unless the key is on.
    inline unsigned StanceSwapRank(unsigned bookRank, int keptRage, bool isTank, bool tankCountsAuras)
    {
        if (isTank && !tankCountsAuras)
            return bookRank;
        return keptRage <= 0 ? 0u
            : std::min(5u, static_cast<unsigned>(keptRage) / WARRIOR_TACTICAL_MASTERY_KEPT_PER_RANK);
    }

    // Rage the bot holds after the swap: already in the destination stance
    // it keeps everything, otherwise only what Tactical Mastery lets
    // through. Holds for Battle, Defensive and Berserker alike: the core
    // truncates on entering any of them.
    inline uint32_t RageAfterStanceSwap(bool inTargetStance, uint32_t rage, unsigned tmRank)
    {
        return inTargetStance ? rage : std::min(rage, WARRIOR_TACTICAL_MASTERY_KEPT_PER_RANK * tmRank);
    }

    // Disarm is only worth casting on a target that carries a weapon;
    // without one the disarm aura does nothing and the rage is wasted.
    inline bool ShouldDisarm(bool targetHasWeapon, uint32_t rage)
    {
        return targetHasWeapon && rage >= WARRIOR_DISARM_RAGE_COST;
    }

    // Bloodrage costs health, so it only fires inside a fight, while the
    // health cost is affordable and the bar is still thin. The opening cast
    // is the fight's first tick (full health, empty bar).
    inline bool ShouldBloodrage(bool spellReady, bool inCombat, uint8_t healthPercent, uint32_t rage)
    {
        return spellReady && inCombat && healthPercent > WARRIOR_BLOODRAGE_HEALTH_FLOOR &&
            rage < WARRIOR_BLOODRAGE_RAGE_FLOOR;
    }

    // Battle Shout is only affordable at 10+ rage; the buff-missing and
    // Blessing-of-Might comparisons live in BattleShoutPolicy.h.
    inline bool ShouldBattleShout(uint32_t rage)
    {
        return rage >= WARRIOR_BATTLE_SHOUT_RAGE_COST;
    }

    inline bool CanSpendRageWithShieldBash(bool canStopCast, uint32_t rage, uint32_t spenderCost, uint32_t bashCost)
    {
        return !canStopCast || (rage >= spenderCost && rage - spenderCost >= bashCost);
    }

    // Battle Shout as the Protection tank's threat shout: a self cast that adds flat threat on every enemy near the
    // warrior, so it is held for a real pack (3+ enemies within 10 yd), a bar that still pays the builders (40+ rage),
    // and not more often than every 10 s - the spell has no cooldown of its own, so without the gap the row would
    // repeat on every free global cooldown. It sits below Shield Slam, Revenge, Thunder Clap and Taunt in the row order.
    constexpr uint32_t WARRIOR_BATTLE_SHOUT_THREAT_ENEMIES = 3;
    constexpr float WARRIOR_BATTLE_SHOUT_THREAT_RANGE_YD = 10.0f;
    constexpr uint32_t WARRIOR_BATTLE_SHOUT_THREAT_RAGE = 40;
    constexpr uint32_t WARRIOR_BATTLE_SHOUT_THREAT_GAP_MS = 10000;

    // `lastCastMs` is the WorldTimer ms of the last threat cast, 0 for never; the difference is wrap-safe.
    inline bool BattleShoutThreatGapElapsed(uint32_t lastCastMs, uint32_t nowMs)
    {
        return lastCastMs == 0 || uint32_t(nowMs - lastCastMs) >= WARRIOR_BATTLE_SHOUT_THREAT_GAP_MS;
    }

    inline bool ShouldBattleShoutForThreat(bool protection, bool inCombat, uint32_t enemiesNear, uint32_t rage,
                                           bool gapElapsed)
    {
        return protection && inCombat && enemiesNear >= WARRIOR_BATTLE_SHOUT_THREAT_ENEMIES &&
            rage >= WARRIOR_BATTLE_SHOUT_THREAT_RAGE && gapElapsed;
    }

    constexpr uint32_t WARRIOR_REND_RAGE_COST = 10;
    constexpr uint32_t WARRIOR_MAIN_STRIKE_RAGE_COST = 30; // Mortal Strike / Bloodthirst

    // Heroic Strike (15 rage) is a next-swing dump, so it waits while the bar
    // is needed for the best builder the warrior has. That builder's cost is
    // level-bound: below 20 the dearest other ability is Thunder Clap (20) and
    // low-level rage income hardly fills a 40 bar inside a trash pull; from 20
    // to 39 Whirlwind (36) costs 25; from 40 Bloodthirst, Mortal Strike and
    // Shield Slam cost 30. A flat 40 left a level 13-18 tank without Heroic
    // Strike for a whole dungeon run.
    constexpr uint32_t WARRIOR_HEROIC_STRIKE_RAGE_COST = 15;
    constexpr uint32_t WARRIOR_HEROIC_STRIKE_FLOOR_LOW = 25;   // below 20: clap (20) stays affordable
    constexpr uint32_t WARRIOR_HEROIC_STRIKE_FLOOR_MID = 30;   // 20-39: Whirlwind (25) stays affordable
    constexpr uint32_t WARRIOR_HEROIC_STRIKE_FLOOR_HIGH = 40;  // 40+: the 30-rage main strikes fire first

    inline uint32_t HeroicStrikeRageFloor(uint8_t level)
    {
        return level < 20 ? WARRIOR_HEROIC_STRIKE_FLOOR_LOW
            : level < 40 ? WARRIOR_HEROIC_STRIKE_FLOOR_MID
            : WARRIOR_HEROIC_STRIKE_FLOOR_HIGH;
    }

    inline bool ShouldHeroicStrike(uint8_t level, uint32_t rage)
    {
        return rage >= HeroicStrikeRageFloor(level);
    }

    constexpr uint32_t WARRIOR_FURY_HEROIC_STRIKE_FLOOR_HIGH = 50;

    inline bool ShouldHeroicStrikeForFury(uint8_t level, uint32_t rage)
    {
        return level < 20 ? ShouldHeroicStrike(level, rage)
            : rage > (level < 40 ? WARRIOR_HEROIC_STRIKE_FLOOR_MID : WARRIOR_FURY_HEROIC_STRIKE_FLOOR_HIGH);
    }

    // Rend (10 rage) re-applied on every new target kept the bar below the
    // main strike's 30 for the whole fight (walk 15: Mortal Strike 0-3
    // casts a run while Rend fired 41 times). A dps warrior that knows the
    // main strike only re-applies Rend when the strike stays affordable
    // after it. No cooldown-remaining read exists here, so the pool is the
    // only gate.
    inline bool ShouldRendForDps(bool knowsMainStrike, uint32_t rage)
    {
        return !knowsMainStrike || rage >= WARRIOR_MAIN_STRIKE_RAGE_COST + WARRIOR_REND_RAGE_COST;
    }
    // Taunt is on cooldown (or resisted) and the current target left the tank:
    // Mocking Blow (Battle Stance, 2 min) is the second taunt. `rage` is the
    // rage paid in Battle Stance (RageAfterStanceSwap): the swap keeps only
    // what Tactical Mastery allows, so the pre-swap bar would arm a cast the
    // bot arrives too poor to fire.
    inline bool ShouldMockingBlow(bool known, bool lostAggro, bool tauntReady, bool mockingReady,
                                  bool inMelee, uint32_t rage)
    {
        return known && lostAggro && !tauntReady && mockingReady && inMelee &&
            rage >= WARRIOR_MOCKING_BLOW_RAGE_COST;
    }
    // Thunder Clap is a rage trap in the Arms swing cycle (Mortal
    // Strike/Overpower/Sweeping Strikes out-damage it), so grouped PvE Arms
    // DPS leaves it to the tank. Solo Arms has no tank covering it, PvP/BG
    // Arms wants the snare, and tanks and non-Arms keep the row. Grouped is
    // the bot's real group, not an online master: an ungrouped bot with a
    // master online still has no tank beside it.
    inline bool ShouldSkipThunderClapForArms(bool isTank, bool isArms, bool grouped, bool pvpOrBg)
    {
        return !isTank && isArms && grouped && !pvpOrBg;
    }
    // The protection tank's Shield Wall and Last Stand. Low health spends Shield Wall only while Last Stand is not learned
    // (else it is kept for critical health), and neither follows the other within a few seconds.
    constexpr std::uint32_t WARRIOR_DEFENSIVE_GAP_MS = 5000;
    inline bool TankDefensiveAllowed(bool lowRowShieldWall, bool knowsLastStand, bool otherRunning, std::uint32_t otherAgeMs)
    {
        if (lowRowShieldWall && knowsLastStand)
            return false;
        return !otherRunning || otherAgeMs >= WARRIOR_DEFENSIVE_GAP_MS;
    }

    // Arms Slam is a cast: only standing, at 20 % target health or more (below it Execute spends the rage), over (cast or
    // global cooldown, `busyMs`) before Mortal Strike is ready again, and, once the strike is known, with its 30 rage left
    // over Slam's 15.
    constexpr std::uint8_t WARRIOR_SLAM_RAGE_WITH_MORTAL_STRIKE = 45;
    inline bool ShouldSlam(bool moving, std::uint8_t targetHealth, bool knowsMortalStrike, std::uint32_t mortalStrikeLeftMs,
                           std::uint32_t busyMs, std::uint8_t rage)
    {
        if (moving || targetHealth < 20)
            return false;
        return !knowsMortalStrike || (mortalStrikeLeftMs >= busyMs && rage >= WARRIOR_SLAM_RAGE_WITH_MORTAL_STRIKE);
    }

    // Protection's Thunder Clap on a pack: with 3 or more enemies inside its radius it is cast whenever it is ready and paid,
    // also on a target that still has the debuff - it is the tank's threat on all of them, and the "lost the debuff" rule
    // alone leaves it unused for as long as the debuff lasts. Below 3 that rule stays the only one. Five-man parties only:
    // raids, battlegrounds and lone bots keep the old behaviour. Beside a second tank only the one who holds the pack
    // (most of those enemies attack him) uses it.
    constexpr float WARRIOR_THUNDER_CLAP_RADIUS_YD = 8.0f;
    constexpr std::uint32_t WARRIOR_THUNDER_CLAP_PACK = 3;
    inline bool ShouldThunderClapPack(std::uint32_t enemiesInRadius, std::uint32_t onThisTank, bool fiveManParty,
        bool secondTank)
    {
        return fiveManParty && enemiesInRadius >= WARRIOR_THUNDER_CLAP_PACK &&
            (!secondTank || onThisTank * 2 > enemiesInRadius);
    }

    // Protection's Shield Block goes before Sunder Armor and Shield Slam only while something hits him in melee and he is
    // hurt (under 80 % health) or two or more do. Otherwise its row stays below them, so that threat does not fall.
    // Five-man parties only, like the rule above.
    constexpr std::uint8_t WARRIOR_URGENT_BLOCK_HEALTH_PCT = 80;
    inline bool ShouldShieldBlockFirst(std::uint32_t meleeAttackers, std::uint8_t healthPct, bool fiveManParty)
    {
        return fiveManParty && meleeAttackers >= 1 &&
            (healthPct < WARRIOR_URGENT_BLOCK_HEALTH_PCT || meleeAttackers >= 2);
    }

} // namespace ai
