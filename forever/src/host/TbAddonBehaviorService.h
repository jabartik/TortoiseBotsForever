// The `behavior` and `service` addon verbs (TBF #133 piece c-behsvc).
// Registered at startup from TbScripts.cpp after addon::AddScripts().
#pragma once

#include <string>

class Player;
class PlayerbotAI;

namespace TortoiseBots
{
namespace player { struct BotFacts; struct Caller; }

namespace behsvc
{
std::string RosterBotStateLine(Player* requester, Player* bot, PlayerbotAI* ai, player::Caller const& caller,
    player::BotFacts const& facts);
void RegisterAddonVerbsBehaviorService();
} // namespace behsvc
} // namespace TortoiseBots
