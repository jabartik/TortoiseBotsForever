// `.tb camp`: the GameMaster's camp spots and the camp test hook. Slice-only (the TbHost name keeps it out of the
// option-OFF build, whose `.tb camp` answers that the engine is not built in), world thread only.
//
//   .tb camp add [name]            save a camp spot where the caller stands (checked as a bot checks it)
//   .tb camp show [range|all]      the spots within range (default 60 yd) or every loaded spot
//   .tb camp remove <id>           delete a spot
//   .tb camp check                 check every loaded spot's ground now (loads its grid) and set aside the bad ones
//   .tb camp now <bot> [spotId|join]  start a camp at once: no chance roll, no cooldown (tests)
//   .tb camp status [bot]          one bot's camp, or the active camps and the fire kinds
//   .tb camp party <player>        the party `campfire` order for that player's group (tests)
#pragma once

#include <string>
#include <vector>

class ChatHandler;
class Player;

namespace tbhost
{
namespace camp
{
bool HandleCommand(ChatHandler* handler, std::string const& args);
// The party `campfire` order (the addon's Campfire button, `.bot campfire`): false with a refusal code and text.
bool StartPartyOrder(Player* master, std::vector<Player*> const& bots, std::vector<std::string> const& wanted, std::string& code, std::string& detail);
// Moves the running orders on; the world tick calls it.
void TickPartyOrders();
// AiPlayerbot.CampEnabled: the addon's `campfire` capability and its Server features row.
bool Enabled();
std::string FeatureLine();
}
}
