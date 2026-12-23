// TortoiseBots.Player.ReturnBotsMinutes: a player who lost his connection gets his own `.bot add` bots added again when he logs back
// in (host/TbOwnedReturn.h). No game types (test: forever/tools/test_owned_return.cpp).
#pragma once

#include <cstddef>
#include <cstdint>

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

// Said once when the bots that could be added are all in his party. Nothing about a run is remembered.
inline constexpr char const* kBackLine =
    "TortoiseBots: your bots are back. If you were in a dungeon run, go back in and use .bot run start.";
}
}
}
