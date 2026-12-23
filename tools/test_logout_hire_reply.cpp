// Standalone test for the `.bot logout <hire>` reply: it names what really happened to the hire.
//
//   g++ -std=c++17 -Wall -Wextra -I. tools/test_logout_hire_reply.cpp -o /tmp/test_logout_hire_reply

#include "forever/src/host/player/TbLogoutHireReplyPure.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace TortoiseBots::playercmd;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static bool Has(std::string const& text, char const* part)
{
    return text.find(part) != std::string::npos;
}

int main()
{
    std::string const done = HireLogoutReply("Aria", HireLogoutOutcome::Queued);
    CHECK(Has(done, "logout Aria: ok dismissed the hire"));
    CHECK(Has(done, "is deleted"));

    // A hire that never joined says so, and still states that no fee comes back.
    std::string const early = HireLogoutReply("Aria", HireLogoutOutcome::QueuedBeforeJoin);
    CHECK(Has(early, "before it joined your group"));
    CHECK(Has(early, "is deleted"));
    CHECK(Has(early, "no fee is returned"));

    // A failed lookup never claims a deletion, and tells the player the hire is still there and may be dismissed again.
    std::string const stays = HireLogoutReply("Aria", HireLogoutOutcome::NotQueuedStays);
    CHECK(!Has(stays, "is deleted"));
    CHECK(!Has(stays, "ok dismissed"));
    CHECK(Has(stays, "not dismissed"));
    CHECK(Has(stays, "try again"));

    // The hire is over but the mark is missing: no claim of a deletion, no invitation to retry.
    std::string const ended = HireLogoutReply("Aria", HireLogoutOutcome::NotQueuedEnded);
    CHECK(!Has(ended, "is deleted"));
    CHECK(!Has(ended, "ok dismissed"));
    CHECK(!Has(ended, "try again"));
    CHECK(Has(ended, "next start"));

    // No ledger row: no claim of a deletion, no invitation to retry, and the player is told the character stays.
    std::string const none = HireLogoutReply("Aria", HireLogoutOutcome::NoRecord);
    CHECK(Has(none, "no hire record"));
    CHECK(Has(none, "character is kept"));
    CHECK(!Has(none, "is deleted"));
    CHECK(!Has(none, "try again"));

    std::printf("test_logout_hire_reply: %d checks passed\n", checks);
    return 0;
}
