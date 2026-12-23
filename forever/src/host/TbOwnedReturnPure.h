// TortoiseBots.Player.ReturnBotsMinutes: a player who lost his connection gets his own `.bot add` bots added again when he logs back
// in (host/TbOwnedReturn.h). No game types (test: forever/tools/test_owned_return.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace ownedreturn
{
// Remembered only after a lost connection of a real player (a bot has no socket and always reads lost), never after a `/logout`.
inline bool Remembers(std::uint32_t minutes, bool leaverIsBot, bool connectionLost, std::size_t ownBots)
{
    return minutes && !leaverIsBot && connectionLost && ownBots;
}

// Still within the limit `goneMs` after the connection was lost.
inline bool StillDue(std::uint32_t minutes, std::uint32_t goneMs)
{
    return minutes && goneMs <= std::uint64_t(minutes) * 60000u;
}

// Without MidBindResume a bare start begins at step 1, so the line names the step (from 1, as `from step` takes it).
inline std::string GoOnLine(std::string const& plan, std::uint32_t step, bool midBind)
{
    return "TortoiseBots: your bots are back. The run can go on: .bot run start " + plan +
        (midBind ? std::string() : " from step " + std::to_string(step));
}
}
}
