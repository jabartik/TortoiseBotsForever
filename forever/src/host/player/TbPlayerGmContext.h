#pragma once

#include "Player.h"
#include "RBAC.h"
#include "WorldSession.h"

namespace TortoiseBots
{
namespace player
{
// The caller's GameMaster right, read from the same RBAC row the command table checks (not the session's cached security
// level, which a demotion does not update).
inline bool CallerIsGameMaster(Player* player)
{
    return player && player->GetSession() && player->GetSession()->HasPermission(rbac::RBAC_PERM_COMMAND_GM);
}
}
}
