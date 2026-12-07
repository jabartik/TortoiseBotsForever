#include "../ai/playerbot/policy/move/FleeLandingPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using ai::FleeLandingWalkable;

int main()
{
    std::cout << "Starting TortoiseBots flee landing policy tests...\n";

    // A landing with a navmesh polygon under it is walkable.
    CHECK(FleeLandingWalkable(true, true));

    // No polygon where the flee point landed (a cliff face, a roof, inside a
    // model): the pathfinder answers NOPATH and MoveTo drops the move, so the
    // candidate must not win the pick.
    CHECK(!FleeLandingWalkable(true, false));

    // A map without a navmesh query has nothing to probe and the move is a
    // plain walk: never filter every landing away and strand the bot.
    CHECK(FleeLandingWalkable(false, false));
    CHECK(FleeLandingWalkable(false, true));

    std::cout << "PASS: 4 checks\n";
    return 0;
}
