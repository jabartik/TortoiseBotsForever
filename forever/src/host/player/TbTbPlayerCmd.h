// The PlayerScript hook routes player-level `.tb` commands. Order and role check the resolved targets in their handlers.
#pragma once

#include <string_view>

class ChatHandler;
class Player;

namespace TortoiseBots
{
namespace h3 { struct Address; }
namespace player { enum class Tier; }
namespace tbplayer
{
void AddScripts();
bool ScopeOrderTargets(Player* sender, ChatHandler& handler, std::string_view word, h3::Address& who, player::Tier tier);
}
}
