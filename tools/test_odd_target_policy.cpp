#include "../ai/playerbot/policy/combat/OddTargetPolicy.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ai;

    // Deathstalker Vincent (4444), from ForeverCore 1.60 data:
    //   creature_template: npcflag = 2 (UNIT_NPC_FLAG_QUESTGIVER), faction = 714
    //   FactionTemplate 714: Faction = 66 (Horde Generic, no reputation), Flags = 33,
    //                        FactionGroup = 4 (Horde), FriendGroup = 4, EnemyGroup = 0
    // He is friendly to a Horde player and neutral to an Alliance player; the live party is Alliance.
    constexpr std::uint32_t kNpcFlag = 2;
    constexpr std::uint32_t kQuestGiverFlag = 2;
    constexpr std::uint8_t kAllianceGroup = 2;
    constexpr std::uint8_t kHordeGroup = 4;
    constexpr std::uint8_t kVincentFriendGroup = 4;
    constexpr std::uint8_t kVincentEnemyGroup = 0;
    constexpr std::uint32_t kVincentFlags = 33;
    constexpr std::uint32_t kHostileByDefaultFlag = 0x2000;

    auto friendlyOrNeutral = [](std::uint8_t friendGroup, std::uint8_t enemyGroup, std::uint32_t flags, std::uint8_t playerGroup)
    {
        if (enemyGroup & playerGroup)
            return false;
        if (friendGroup & playerGroup)
            return true;
        return (flags & kHostileByDefaultFlag) == 0;
    };

    CHECK((kNpcFlag & kQuestGiverFlag) != 0);
    CHECK(friendlyOrNeutral(kVincentFriendGroup, kVincentEnemyGroup, kVincentFlags, kAllianceGroup));
    CHECK(friendlyOrNeutral(kVincentFriendGroup, kVincentEnemyGroup, kVincentFlags, kHordeGroup));

    FriendlyQuestGiverFacts vincent;
    vincent.questGiver = (kNpcFlag & kQuestGiverFlag) != 0;
    // Vincent in combat with a bot as his victim: combat and victim do not matter.
    vincent.friendlyOrNeutral = friendlyOrNeutral(kVincentFriendGroup, kVincentEnemyGroup, kVincentFlags, kAllianceGroup);
    CHECK(FriendlyQuestGiverOffLimits(vincent));
    CHECK(FriendlyQuestGiverOffLimits(vincent)); // a pet uses AttackersValue::IsValid and the same facts

    // The faction decides: a hostile quest giver is an ordinary enemy.
    vincent.friendlyOrNeutral = !friendlyOrNeutral(kVincentFriendGroup, kVincentEnemyGroup, kVincentFlags, kHordeGroup);
    CHECK(!FriendlyQuestGiverOffLimits(vincent));
    vincent.friendlyOrNeutral = true;

    // A friendly or neutral non-quest-giver is not protected by this rule.
    vincent.questGiver = false;
    CHECK(!FriendlyQuestGiverOffLimits(vincent));
    vincent.questGiver = true;

    // Exemptions: the player's attack or pull order, a run-named target, PvP and training dummies.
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

    std::printf("PASS: %d friendly quest-giver checks\n", checks);
    return 0;
}
