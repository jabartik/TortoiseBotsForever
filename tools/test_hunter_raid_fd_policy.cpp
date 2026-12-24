// Standalone check for the raid rule in runtime/policy/class/HunterFeignDeathPolicy.h:
//   g++ -std=c++17 -Wall -Wextra tools/test_hunter_raid_fd_policy.cpp -o /tmp/test_hunter_raid_fd && /tmp/test_hunter_raid_fd
#include "../runtime/policy/class/HunterFeignDeathPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;

int main()
{
    std::cout << "Starting TortoiseBots hunter raid feign death policy tests...\n";

    // Outside a raid group the raid gate holds nothing back.
    CHECK(HunterFeignDeathRaidAllowed(false, false, 60));
    CHECK(HunterFeignDeathRaidAllowed(false, true, 60));
    // Raid group: needs a mob on the hunter or near-max threat.
    CHECK(HunterFeignDeathRaidAllowed(true, true, 60));
    CHECK(HunterFeignDeathRaidAllowed(true, false, 90));
    CHECK(HunterFeignDeathRaidAllowed(true, false, 95));
    CHECK(!HunterFeignDeathRaidAllowed(true, false, 60));
    CHECK(!HunterFeignDeathRaidAllowed(true, false, 89));
    std::cout << "  [PASS] raid feigns only on attackers or near-max threat\n";

    std::cout << "All TortoiseBots hunter raid feign death policy tests passed.\n";
    return 0;
}
