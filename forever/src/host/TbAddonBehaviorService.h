// The `behavior` and `service` addon verbs (TBF #133 piece c-behsvc).
// Registered at startup from TbScripts.cpp after addon::AddScripts().
#pragma once

#include <string>

class Player;
class PlayerbotAI;

namespace TortoiseBots
{
namespace behsvc
{
std::string BotStateLine(Player* requester, Player* bot, PlayerbotAI* ai);
void RegisterAddonVerbsBehaviorService();
} // namespace behsvc
} // namespace TortoiseBots
