// Standalone test for the `.bot` answers of TbLogoutHireReplyPure.h: the hire logout reply names what really happened to the
// hire, and a player is told no `.tb` command.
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

    // A player who is no GameMaster is never told to type a .tb command.
    std::string const other = PlayerJoinWords("the bot is already in another party (use .tb ungroup first)", "Aria");
    CHECK(!Has(other, ".tb"));
    CHECK(Has(other, ".bot logout Aria"));
    CHECK(Has(other, ".bot add Aria"));
    CHECK(Has(PlayerJoinWords("X could not join the party of Y: the bot is already in another party (use .tb ungroup first)", "X"),
        ".bot logout X"));
    // A hire is told no command that ends it: logout, remove, and an invite (it takes the bot out of its party first).
    std::string const hired = PlayerJoinWords("the bot is already in another party (use .tb ungroup first)", "Aria", true);
    CHECK(!Has(hired, ".bot logout"));
    CHECK(!Has(hired, ".bot remove"));
    CHECK(!Has(hired, ".tb"));
    CHECK(!Has(hired, ".bot invite"));
    CHECK(Has(hired, "Aria is already in another party"));
    CHECK(Has(hired, "dismissed if it leaves a party"));
    CHECK(PlayerJoinWords("the master has a pending party invite", "Aria", true) == "the master has a pending party invite");
    CHECK(PlayerJoinWords("the master leads a raid and this login keeps 5-man parties (.tb login <bot> <master> joins a raid)", "Aria")
        == "the master leads a raid and this login keeps 5-man parties");
    CHECK(PlayerJoinWords("the party of that master is full (5 members at most; this login keeps 5-man parties: .tb login <bot> <master> makes a raid)", "Aria")
        == "the party of that master is full (5 members at most; this login keeps 5-man parties)");
    CHECK(PlayerJoinWords("the master leads a raid and this join keeps 5-man parties (.tb group or .tb party add to a raid)", "Aria")
        == "the master leads a raid and this join keeps 5-man parties");
    CHECK(PlayerJoinWords("the party is full (5 members at most; this join keeps 5-man parties: .tb group or .tb party make it a raid)", "Aria")
        == "the party is full (5 members at most; this join keeps 5-man parties)");
    CHECK(PlayerJoinWords("the master has a pending party invite", "Aria") == "the master has a pending party invite");
    CHECK(PlayerUngroupWords("(left by an old group keeps the run from starting: `.tb ungroup Aria` it once it is online, then form the party again)")
        == "(left by an old group keeps the run from starting: `/uninvite Aria`, then form the party again)");
    CHECK(PlayerUngroupWords("`.tb ungroup Aria` first") == "`/uninvite Aria` first");
    CHECK(PlayerUngroupWords("no such run") == "no such run");

    std::printf("test_logout_hire_reply: %d checks passed\n", checks);
    return 0;
}
