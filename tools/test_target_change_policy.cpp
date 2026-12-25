#include "../ai/playerbot/policy/combat/TargetChangePolicy.h"

#include <cstdlib>
#include <string>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::targetchange::EventDue;
using ai::targetchange::RuleName;
using ai::targetchange::TargetPick;

int main()
{
    std::cout << "Starting TortoiseBots target-change rule tests...\n";

    // The rule comes from the branch of the pick that decided it.
    CHECK(std::string(RuleName(TargetPick::FankrissDps)) == "fankriss");
    CHECK(std::string(RuleName(TargetPick::FankrissSpawn)) == "fankriss");
    CHECK(std::string(RuleName(TargetPick::Viscidus)) == "viscidus");
    CHECK(std::string(RuleName(TargetPick::Plan)) == "plan");
    CHECK(std::string(RuleName(TargetPick::Explicit)) == "explicit");
    CHECK(std::string(RuleName(TargetPick::Guide)) == "guide");
    CHECK(std::string(RuleName(TargetPick::CharmedAlly)) == "charmed-ally");
    CHECK(std::string(RuleName(TargetPick::Horsemen)) == "horsemen");
    CHECK(std::string(RuleName(TargetPick::Skull)) == "skull");
    CHECK(std::string(RuleName(TargetPick::Focus)) == "focus");
    CHECK(std::string(RuleName(TargetPick::Runner)) == "runner");
    CHECK(std::string(RuleName(TargetPick::LinkedDeath)) == "linked-death");
    CHECK(std::string(RuleName(TargetPick::Tank)) == "tank");
    CHECK(std::string(RuleName(TargetPick::SkullYields)) == "skull-yields");
    CHECK(std::string(RuleName(TargetPick::Tournament)) == "tournament");
    CHECK(std::string(RuleName(TargetPick::LastCc)) == "last-cc");
    CHECK(std::string(RuleName(TargetPick::TankFankriss)) == "fankriss");
    CHECK(std::string(RuleName(TargetPick::TankPatchwerk)) == "patchwerk");
    CHECK(std::string(RuleName(TargetPick::TankBoss)) == "boss");
    CHECK(std::string(RuleName(TargetPick::TankPick)) == "tank-pick");
    CHECK(std::string(RuleName(TargetPick::HealPatchwerk)) == "heal-patchwerk");
    CHECK(std::string(RuleName(TargetPick::HealTankPost)) == "tank-post");
    CHECK(std::string(RuleName(TargetPick::Healer)) == "healer");
    std::cout << "  [PASS] every pick path has its rule name\n";

    // The event is bounded at one per bot per second.
    CHECK(EventDue(false, 0, 5000));
    CHECK(!EventDue(true, 5000, 5499));
    CHECK(EventDue(true, 5000, 6000));
    CHECK(!EventDue(true, 0xFFFFFF00u, 0x00000000u)); // wrapped clock reads 256 ms; not due
    CHECK(!EventDue(true, 0xFFFFFF00u, 0x00000100u)); // 512 ms; still not due
    CHECK(EventDue(true, 0xFFFFFC00u, 0x00000100u)); // 1280 ms; due
    std::cout << "  [PASS] target-change throttle is one per bot per second\n";

    std::cout << "All target-change rule checks PASSED!\n";
    return 0;
}
