#include "../ai/playerbot/policy/combat/ChannelCastDurationPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::SpellChannelDurationMs;

int main()
{
    // A shortened channel (Missile Barrage) wins over the unmodified spell info duration.
    CHECK(SpellChannelDurationMs(4500, 5000) == 4500);
    CHECK(SpellChannelDurationMs(2500, 5000) == 2500);
    CHECK(SpellChannelDurationMs(3000, 5000) == 3000);
    // No instance duration yet (cast-time channel before it starts): fall back to the spell info duration.
    CHECK(SpellChannelDurationMs(0, 5000) == 5000);
    CHECK(SpellChannelDurationMs(-1, 5000) == 5000);

    std::cout << "channel cast duration policy tests passed\n";
    return 0;
}
