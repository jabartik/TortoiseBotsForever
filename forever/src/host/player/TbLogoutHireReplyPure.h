// The answer to `.bot logout <hire>`, without the core: what the player is told depends on what really happened to the
// hire (ended and queued for deletion, or not), so the reply never says a character was deleted when nothing was queued.
// Tested standalone by tools/test_logout_hire_reply.cpp; the live half is HandleLogout in host/player/TbPlayerCmd.cpp.
#pragma once

#include <string>

namespace TortoiseBots
{
namespace playercmd
{
enum class HireLogoutOutcome
{
    Queued,          // the hire ended and its character's deletion is recorded
    QueuedBeforeJoin,// the same, for a hire that had not joined its master's group yet
    NotQueuedStays,  // the hire's ledger row could not be read: nothing changed, the hire stays and may be dismissed again
    NotQueuedEnded,  // the hire ended but the deletion mark could not be written: the next server start finishes it
    NoRecord,        // the hire has no ledger row: it is no hire any more, and the ordinary logout follows
};

inline std::string HireLogoutReply(std::string const& botName, HireLogoutOutcome outcome)
{
    std::string const head = "TortoiseBots: logout " + botName + ": ";
    switch (outcome)
    {
        case HireLogoutOutcome::Queued:
            return head + "ok dismissed the hire (its character is deleted, no fee is returned)";
        case HireLogoutOutcome::QueuedBeforeJoin:
            // The fee is paid when the character is made and is only returned when the hire cannot be set up (the
            // provisioning step). A hire the owner sends away is not that: the fee stays spent.
            return head + "ok dismissed the hire before it joined your group (its character is deleted, no fee is returned)";
        case HireLogoutOutcome::NotQueuedStays:
            return head + "not dismissed: the hire could not be ended right now (the database did not answer); "
                "it stays with you, try again in a moment";
        case HireLogoutOutcome::NotQueuedEnded:
            return head + "the hire is over, but its deletion could not be recorded yet; "
                "the server finishes it at its next start";
        case HireLogoutOutcome::NoRecord:
            return head + "it has no hire record any more, so it is logged out like any bot and its character is kept";
    }
    return head + "not dismissed";
}
} // namespace playercmd
} // namespace TortoiseBots
