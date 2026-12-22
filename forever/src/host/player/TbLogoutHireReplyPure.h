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
    NotQueuedStays,  // the hire's ledger row could not be read: nothing changed, the hire stays and may be dismissed again
    NotQueuedEnded,  // the hire ended but the deletion mark could not be written: the next server start finishes it
};

inline std::string HireLogoutReply(std::string const& botName, HireLogoutOutcome outcome)
{
    std::string const head = "TortoiseBots: logout " + botName + ": ";
    switch (outcome)
    {
        case HireLogoutOutcome::Queued:
            return head + "ok dismissed the hire (its character is deleted, no fee is returned)";
        case HireLogoutOutcome::NotQueuedStays:
            return head + "not dismissed: the hire could not be ended right now (the database did not answer); "
                "it stays with you, try again in a moment";
        case HireLogoutOutcome::NotQueuedEnded:
            return head + "the hire is over, but its deletion could not be recorded yet; "
                "the server finishes it at its next start";
    }
    return head + "not dismissed";
}
} // namespace playercmd
} // namespace TortoiseBots
