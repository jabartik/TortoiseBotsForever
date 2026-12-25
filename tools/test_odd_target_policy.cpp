#include "../ai/playerbot/policy/combat/OddTargetPolicy.h"
#include "../ai/playerbot/SurvivePolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

static int checks = 0;
static int failures = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

int main()
{
    using namespace ai;

    // Deathstalker Vincent (4444), from ForeverCore 1.60 data:
    //   creature_template: npcflag = 2 (UNIT_NPC_FLAG_QUESTGIVER), faction = 714
    //   FactionTemplate 714: Faction = 66 (Horde Generic, no reputation), Flags = 33,
    //                        FactionGroup = 4 (Horde), FriendGroup = 4, EnemyGroup = 0
    // He is friendly to a Horde player and neutral to an Alliance player; the live party is Alliance.
    // The reaction itself is the core's Unit::GetReactionTo, which this pure test cannot call; the live check is the
    // Shadowfang Keep step 5 fight beside Deathstalker Vincent (4444): the party kills the pack and leaves him be.
    FriendlyQuestGiverFacts vincent;
    vincent.questGiver = true;
    // Vincent in combat with a bot as his victim: combat and victim do not matter.
    vincent.friendlyOrNeutral = true;
    CHECK(FriendlyQuestGiverOffLimits(vincent));
    CHECK(FriendlyQuestGiverOffLimits(vincent)); // a pet uses AttackersValue::IsValid and the same facts

    // The faction decides: a hostile quest giver is an ordinary enemy.
    vincent.friendlyOrNeutral = false;
    CHECK(!FriendlyQuestGiverOffLimits(vincent));
    vincent.friendlyOrNeutral = true;

    // A friendly or neutral non-quest-giver is not protected by this rule.
    vincent.questGiver = false;
    CHECK(!FriendlyQuestGiverOffLimits(vincent));
    vincent.questGiver = true;

    // Exemptions: the player's attack or pull order, a target the run marks (automated attack target or run icon),
    // PvP and training dummies.
    FriendlyQuestGiverFacts exempt = vincent;
    exempt.playerOrdered = true;
    CHECK(!FriendlyQuestGiverOffLimits(exempt));
    exempt = vincent;
    exempt.runNamed = true;
    CHECK(!FriendlyQuestGiverOffLimits(exempt));
    exempt = vincent;
    exempt.playerVersusPlayer = true;
    CHECK(!FriendlyQuestGiverOffLimits(exempt));
    exempt = vincent;
    exempt.trainingDummy = true;
    CHECK(!FriendlyQuestGiverOffLimits(exempt));

    // N1: a real player's order counts when that player has the unit as their own victim, never for mere threat.
    CHECK(RealPlayerAttackCountsAsOrder(true, true));
    CHECK(!RealPlayerAttackCountsAsOrder(true, false));  // threat from a heal or an AoE touch is no order
    CHECK(!RealPlayerAttackCountsAsOrder(false, true)); // a bot's victim is no real player's order

    // N2: a player's pull names the target explicitly only when the friendly quest-giver rule would block it.
    CHECK(PlayerPullNeedsExplicitAttackTarget(true, vincent));
    FriendlyQuestGiverFacts mob = vincent;
    mob.questGiver = false;
    CHECK(!PlayerPullNeedsExplicitAttackTarget(true, mob));
    FriendlyQuestGiverFacts hostile = vincent;
    hostile.friendlyOrNeutral = false;
    CHECK(!PlayerPullNeedsExplicitAttackTarget(true, hostile));
    FriendlyQuestGiverFacts runNamed = vincent;
    runNamed.runNamed = true;
    CHECK(!PlayerPullNeedsExplicitAttackTarget(true, runNamed));
    CHECK(!PlayerPullNeedsExplicitAttackTarget(false, vincent));

    // M1: GetGroupTankTarget (AttackersValue::FriendlyQuestGiverBlocksAssist -> TankAssistQuestGiverBlocked): a
    // human tank's mere selection of the neutral quest giver is no assist target; the tank really fighting him
    // (his victim, or he is its victim) or an order naming him does bring the damage dealers in. Every other
    // creature is as in dev.
    CHECK(TankAssistQuestGiverBlocked(vincent, false));
    CHECK(!TankAssistQuestGiverBlocked(vincent, true));
    exempt = vincent;
    exempt.playerOrdered = true;
    CHECK(!TankAssistQuestGiverBlocked(exempt, false));
    exempt = vincent;
    exempt.runNamed = true;
    CHECK(!TankAssistQuestGiverBlocked(exempt, false));
    exempt = vincent;
    exempt.questGiver = false;
    CHECK(!TankAssistQuestGiverBlocked(exempt, false));

    // M2: CheckPullUnit -> PullPreflightPassesQuestGiver: a player's explicit order (addon pull/pullback, .bot
    // action pull, .bot cmd pull, .tb cmd pull) passes on a neutral quest giver when the rule is the only reason
    // the attack check refused it; a run order and any other refusal do not.
    CHECK(PullPreflightPassesQuestGiver(false, false, true));
    CHECK(PullPreflightPassesQuestGiver(false, true, true));
    CHECK(PullPreflightPassesQuestGiver(false, true, false));
    CHECK(!PullPreflightPassesQuestGiver(true, false, true));
    CHECK(!PullPreflightPassesQuestGiver(false, false, false));

    // H1: self-defence stays: the SelfDefenceTarget walk gate and the self-defence trigger still answer a
    // non-player attacker that holds the bot as victim (the quest-giver rule is not part of that path).
    CHECK(ai::SelfDefenceTargetAllowed(true, true, true));
    CHECK(ai::SelfDefenceOrderDue(true, false, false, false));

    std::printf("%s: %d friendly quest-giver checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
