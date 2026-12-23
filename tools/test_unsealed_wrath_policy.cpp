// Standalone test for runtime/policy/class/UnsealedWrathPolicy.h: spend three
// Echoes of Command with Seal of Righteousness, then go back to Command.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_unsealed_wrath_policy.cpp -o /tmp/test_uw && /tmp/test_uw

#include "../runtime/policy/class/UnsealedWrathPolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static UnsealedWrathInputs Full()
{
    UnsealedWrathInputs in;
    in.talent = true;
    in.knowsCommand = true;
    in.commandUp = true;
    in.commandEchoes = 3;
    in.targetInMelee = true;
    return in;
}

int main()
{
    CHECK(UnsealedWrathSpends(Full()));
    CHECK(!UnsealedWrathGoesBack(Full()));

    UnsealedWrathInputs in = Full();
    in.commandEchoes = 2;
    CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.talent = false;         CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.knowsCommand = false;   CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.commandUp = false;      CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.targetInMelee = false;  CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.judgementReady = true;  CHECK(!UnsealedWrathSpends(in));
    in = Full(); in.lowMana = true;         CHECK(!UnsealedWrathSpends(in));

    // Righteousness is up, the swing has not landed yet: hold.
    in = Full();
    in.commandUp = false;
    in.righteousnessUp = true;
    CHECK(!UnsealedWrathGoesBack(in));
    in.commandEchoes = 0;                   // spent
    CHECK(UnsealedWrathGoesBack(in));
    in.talent = false;
    CHECK(!UnsealedWrathGoesBack(in));
    in.talent = true;
    in.knowsCommand = false;                // Righteousness is its own seal
    CHECK(!UnsealedWrathGoesBack(in));

    std::printf("All %d unsealed wrath checks PASSED!\n", checks);
    return 0;
}
