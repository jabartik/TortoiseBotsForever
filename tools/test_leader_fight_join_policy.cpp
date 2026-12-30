#include "../ai/playerbot/policy/combat/LeaderFightJoinPolicy.h"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::CountsEscortAttacker;
using ai::GroupMemberAttackersInRange;
using ai::GroupMemberAttackersRange;
using ai::HealTargetPickRange;
using ai::kFeignStandHoldMs;
using ai::LeaderFightAnchorEligible;
using ai::LeaderFightApproachWanted;
using ai::LeaderFightFeignStandHolds;
using ai::LeaderFightJoinAllowed;

int main()
{
    std::cout << "Starting TortoiseBots leader fight join policy tests...\n";

    // Player orders: stay / hold / passive always win over joining a fight.
    CHECK(LeaderFightJoinAllowed(false, false));
    CHECK(!LeaderFightJoinAllowed(true, false));
    CHECK(!LeaderFightJoinAllowed(false, true));
    CHECK(!LeaderFightJoinAllowed(true, true));
    std::cout << "  [PASS] stay and passive orders forbid joining\n";

    auto const escort = [](bool dungeonCreature, std::optional<float> distance, bool botLed)
    {
        return CountsEscortAttacker(dungeonCreature, [=] { return distance; }, [=] { return botLed; });
    };
    CHECK(escort(true, 2.0f, false));            // active friendly escort on map 43
    CHECK(escort(true, 25.0f, false));           // active friendly escort on map 47 at the limit
    CHECK(!escort(true, 26.0f, false));
    CHECK(!escort(true, 40.0f, false));
    CHECK(!escort(true, std::nullopt, false));   // inactive escort or another NPC
    CHECK(!escort(true, 2.0f, true));             // bot-led run
    CHECK(!CountsEscortAttacker(false, []() -> std::optional<float> { std::abort(); }, [] { return false; }));
    CHECK(!CountsEscortAttacker(true, [] { return std::optional<float>{26.0f}; }, []() -> bool { std::abort(); }));

    // Leader/master/tank in combat: attackers count out to ReactDistance,
    // not only SightDistance, on the same map and instance.
    const float sight = 60.0f, react = 150.0f;
    CHECK(GroupMemberAttackersRange(true, true, true, true, sight, react) == react);
    CHECK(GroupMemberAttackersInRange(true, 80.0f, true, true, true, sight, react));
    CHECK(GroupMemberAttackersInRange(true, 150.0f, true, true, true, sight, react));
    CHECK(!GroupMemberAttackersInRange(true, 150.1f, true, true, true, sight, react));
    // A regular member, or a leader not in combat, keeps the sight gate.
    CHECK(!GroupMemberAttackersInRange(true, 80.0f, false, true, true, sight, react));
    CHECK(!GroupMemberAttackersInRange(true, 80.0f, true, false, true, sight, react));
    // Another map or instance never counts.
    CHECK(!GroupMemberAttackersInRange(false, 10.0f, true, true, true, sight, react));
    CHECK(GroupMemberAttackersRange(false, true, true, true, sight, react) == 0.0f);
    // Stay/passive order: no extended range, base sight still works.
    CHECK(!GroupMemberAttackersInRange(true, 80.0f, true, true, false, sight, react));
    CHECK(GroupMemberAttackersInRange(true, 50.0f, true, true, false, sight, react));
    // A lower configured ReactDistance never shrinks the sight gate.
    CHECK(GroupMemberAttackersRange(true, true, true, true, sight, 30.0f) == sight);
    std::cout << "  [PASS] attackers range: ReactDistance for a fighting leader/master/tank\n";

    // Healer target pick: the tank in combat may be picked out to
    // ReactDistance so "reach party member to heal" can close the gap.
    CHECK(HealTargetPickRange(60.0f, react, true, true, true, true) == react);
    CHECK(HealTargetPickRange(60.0f, react, true, true, true, false) == 60.0f);   // stay/passive
    CHECK(HealTargetPickRange(60.0f, react, true, true, false, true) == 60.0f);   // not in combat
    CHECK(HealTargetPickRange(60.0f, react, true, false, true, true) == 60.0f);   // not leader/tank
    CHECK(HealTargetPickRange(60.0f, react, false, true, true, true) == 60.0f);   // other instance
    CHECK(HealTargetPickRange(60.0f, 50.0f, true, true, true, true) == 60.0f);    // never narrows the envelope
    std::cout << "  [PASS] heal target pick: tank in combat up to ReactDistance\n";

    // In-combat approach: a targetless party bot walks toward a fighting
    // master/leader/tank within ReactDistance, but never under stay/passive.
    CHECK(LeaderFightAnchorEligible(true, false, true, true, false, true, true));
    CHECK(!LeaderFightAnchorEligible(false, false, true, true, false, true, true));   // not leader/master/tank
    CHECK(!LeaderFightAnchorEligible(true, true, true, true, false, true, true));     // self
    CHECK(!LeaderFightAnchorEligible(true, false, false, true, false, true, true));   // dead
    CHECK(!LeaderFightAnchorEligible(true, false, true, false, false, true, true));   // not in world
    CHECK(!LeaderFightAnchorEligible(true, false, true, true, true, true, true));     // teleporting
    CHECK(!LeaderFightAnchorEligible(true, false, true, true, false, false, true));   // not fighting
    CHECK(!LeaderFightAnchorEligible(true, false, true, true, false, true, false));   // other map/instance
    std::cout << "  [PASS] approach anchor eligibility\n";

    CHECK(LeaderFightApproachWanted(true, true, false, true, true, true, 50.0f, react));
    CHECK(LeaderFightApproachWanted(true, true, false, true, true, true, 150.0f, react));
    CHECK(!LeaderFightApproachWanted(true, true, false, true, true, true, 5.0f, react));      // at stop distance
    CHECK(!LeaderFightApproachWanted(true, true, false, true, true, true, 150.1f, react));    // beyond ReactDistance
    CHECK(!LeaderFightApproachWanted(true, true, true, true, true, true, 50.0f, react));      // has target
    CHECK(!LeaderFightApproachWanted(true, true, false, false, true, true, 50.0f, react));    // stay/passive
    CHECK(!LeaderFightApproachWanted(false, true, false, true, true, true, 50.0f, react));    // non-combat state
    CHECK(!LeaderFightApproachWanted(true, false, false, true, true, true, 50.0f, react));    // dead
    CHECK(!LeaderFightApproachWanted(true, true, false, true, false, true, 50.0f, react));    // anchor not fighting
    CHECK(!LeaderFightApproachWanted(true, true, false, true, true, false, 50.0f, react));    // other map/instance
    CHECK(!LeaderFightApproachWanted(true, true, false, true, true, true, -1.0f, react));     // invalid distance
    std::cout << "  [PASS] in-combat approach wanted only for a targetless bot joining a nearby fight\n";

    // A ranged hunter who stood up from his own Feign Death keeps his place for a moment: the approach does not walk
    // him while the anchor is within Auto Shot's maximum range (35 yd here) and in sight.
    int rangeReads = 0, sightReads = 0;
    auto holds = [&](bool playerLed, bool rangedHunter, std::optional<std::uint32_t> standMs, std::uint32_t nowMs,
        float distance, bool sight)
    {
        return LeaderFightFeignStandHolds(playerLed, rangedHunter, standMs, nowMs, distance,
            [&] { ++rangeReads; return 35.0f; }, [&] { ++sightReads; return sight; });
    };
    std::uint32_t const stood = 100000u;
    CHECK(kFeignStandHoldMs == 4000u);
    CHECK(holds(true, true, stood, stood + 1000u, 14.0f, true));                  // up for 1 s: no walk
    CHECK(holds(true, true, stood, stood + 3999u, 35.0f, true));                  // at maximum range: no walk
    CHECK(!holds(true, true, stood, stood + 5000u, 14.0f, true));                 // up for 5 s: walk
    CHECK(!holds(true, true, stood, stood + kFeignStandHoldMs, 14.0f, true));     // the hold is over at 4 s
    CHECK(!holds(true, true, stood, stood + 1000u, 45.0f, true));                 // anchor out of range: walk
    CHECK(!holds(true, true, stood, stood + 1000u, 14.0f, false));                // no sight: walk
    CHECK(rangeReads == 4);
    CHECK(sightReads == 3);
    rangeReads = sightReads = 0;
    CHECK(!holds(false, true, stood, stood + 1000u, 14.0f, true));                // not player-led: walk
    CHECK(!holds(true, false, stood, stood + 1000u, 14.0f, true));                // other class or melee hunter: walk
    CHECK(!holds(true, true, std::nullopt, stood + 1000u, 14.0f, true));          // never stood up from a feign
    CHECK(!holds(true, true, stood, stood + 5000u, 14.0f, true));                 // too long ago
    CHECK(rangeReads == 0);                                                       // range and sight are not read then
    CHECK(sightReads == 0);
    // The 32 bit millisecond clock wraps.
    CHECK(holds(true, true, 0xFFFFFF00u, 0x00000300u, 14.0f, true));              // 1024 ms later
    CHECK(!holds(true, true, 0xFFFFFF00u, 0x00001300u, 14.0f, true));             // 5120 ms later
    CHECK(!LeaderFightFeignStandHolds(true, true, stood, stood + 1000u, 14.0f,    // no Auto Shot: walk
        [] { return 0.0f; }, [] { return true; }));
    std::cout << "  [PASS] a hunter who just stood up from Feign Death keeps his place in shot range and sight\n";

    std::cout << "All leader fight join policy tests passed.\n";
    return 0;
}
