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

// A join or login refusal written for the `.tb` surface, said to a player who is no GameMaster: a `.tb` hint becomes what
// he can type, or goes. The phrases are BotMgr's own (forever/tools/test_alt_bots_wiring.py holds them together).
inline std::string PlayerJoinWords(std::string text, std::string const& botName, bool hired = false)
{
    auto swap = [&text](std::string const& from, std::string const& to)
    {
        std::size_t const pos = text.find(from);
        if (pos != std::string::npos)
            text.replace(pos, from.size(), to);
    };
    // A bot that logs out leaves its party, so the add after it finds it free. A hire that logs out, or leaves a party, is
    // dismissed and its character deleted: no command moves it, so none is named.
    swap("the bot is already in another party (use .tb ungroup first)", botName + " is already in another party: " +
        (hired ? "a hire is dismissed if it leaves a party, so it stays there"
            : ".bot logout " + botName + " frees it, then .bot add " + botName + " brings it to you"));
    swap(" (.tb login <bot> <master> joins a raid)", "");
    swap(": .tb login <bot> <master> makes a raid", "");
    swap(" (.tb group or .tb party add to a raid)", "");
    swap(": .tb group or .tb party make it a raid", "");
    return text;
}

// A run's words about an offline member an old group left in the party: the player takes it out with the game's own command.
inline std::string PlayerUngroupWords(std::string text)
{
    std::string const from = "`.tb ungroup ";
    std::size_t const pos = text.find(from);
    std::size_t const end = pos == std::string::npos ? std::string::npos : text.find('`', pos + from.size());
    if (end == std::string::npos)
        return text;
    std::string const name = text.substr(pos + from.size(), end - pos - from.size());
    std::string const once = "` it once it is online";
    std::size_t const length = (text.compare(end, once.size(), once) == 0 ? end + once.size() : end + 1) - pos;
    text.replace(pos, length, "`/uninvite " + name + "`");
    return text;
}
} // namespace playercmd
} // namespace TortoiseBots
