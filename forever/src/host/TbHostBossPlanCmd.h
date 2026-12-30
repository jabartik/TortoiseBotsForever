// `.bot tactics` and the addon verb `bossplan`: a player reads and sets the boss plans of their own account. Slice-only; world thread.
// The words are TbBossPlanWirePure.h, the bosses TbHostBossPlanCatalog.h, the storage TbBossPlanStore.h.
#pragma once

#include <string_view>

class Player;

namespace TortoiseBots
{
namespace bossplan
{
// The words after `tactics`. Always claims the command.
bool HandleTactics(Player* player, std::string_view args);
// The `bossplan` addon verb. The `boss-plans` capability is dynamic (AppendDynamicVerbCaps): it follows the switch.
void RegisterAddonVerbsBossPlan();
}
}
