#pragma once

// TortoiseBots.Dashboard.PathCapture, as the movement code sees it: while true, MovementAction::MoveTo2 notes in the
// movement memory the destination it was asked for (LastMovement::requestedEnd). The dashboard reads it; no movement
// logic does.

#include <atomic>

namespace TortoiseBots::PathCapture
{
inline std::atomic<bool> noteRequests{false};
}
