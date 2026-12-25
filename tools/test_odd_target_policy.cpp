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
    // Nobody of ours is involved and nobody ordered him: blocked. This is also the human tank who only
    // selects him (no member holds him as his own victim) and the target after the fight ends (evade).
    vincent.friendlyOrNeutral = true;
    CHECK(FriendlyQuestGiverOffLimits(vincent));

    // (a) he hits the healer: his victim is a member of the group, so the tank and the damage dealers take him.
    FriendlyQuestGiverFacts heHitsHealer = vincent;
    heHitsHealer.victimIsGroupMemberOrPet = true;
    CHECK(!FriendlyQuestGiverOffLimits(heHitsHealer));

    // (a) he hits the player's pet: a pet of a group member, same.
    FriendlyQuestGiverFacts heHitsPet = vincent;
    heHitsPet.victimIsGroupMemberOrPet = true;
    CHECK(!FriendlyQuestGiverOffLimits(heHitsPet));

    // (b) the tank (or the player) really fights him: that member's own victim. The damage dealers take him
    // and keep him over 20 ticks (the rule is stateless, so the assist cannot flap).
    FriendlyQuestGiverFacts tankFights = vincent;
    tankFights.playerOrTankFightsHim = true;
    for (int tick = 0; tick < 20; ++tick)
        CHECK(!FriendlyQuestGiverOffLimits(tankFights));

    // The fight ends (evade): no group member is his victim and nobody of ours fights him -> nobody starts again.
    CHECK(FriendlyQuestGiverOffLimits(vincent));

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

    // The one rule asked by every path (IsValid, InvalidTarget, DpsTarget/TankAssist, CheckPull, PullActions):
    // a hostile quest giver is an ordinary enemy and a friendly or neutral non-quest-giver is untouched.
    FriendlyQuestGiverFacts mob = vincent;
    mob.questGiver = false;
    CHECK(!FriendlyQuestGiverOffLimits(mob));
    FriendlyQuestGiverFacts hostile = vincent;
    hostile.friendlyOrNeutral = false;
    CHECK(!FriendlyQuestGiverOffLimits(hostile));

    // H1: self-defence stays: the SelfDefenceTarget walk gate and the self-defence trigger still answer a
    // non-player attacker that holds the bot as victim (the quest-giver rule is not part of that path).
    CHECK(ai::SelfDefenceTargetAllowed(true, true, true));
    CHECK(ai::SelfDefenceOrderDue(true, false, false, false));

    std::printf("%s: %d friendly quest-giver checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}
