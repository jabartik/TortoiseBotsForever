// `.tb camp`: the GameMaster's camp spots and the camp test hook. Slice-only (the TbHost name keeps it out of the
// option-OFF build, whose `.tb camp` answers that the engine is not built in), world thread only.
//
//   .tb camp add [name]            save a camp spot where the caller stands (checked as a bot checks it)
//   .tb camp show [range|all]      the spots within range (default 60 yd) or every loaded spot
//   .tb camp remove <id>           delete a spot
//   .tb camp check                 check every loaded spot's ground now (loads its grid) and set aside the bad ones
//   .tb camp now <bot> [spotId|join]  start a camp at once: no chance roll, no cooldown (tests)
//   .tb camp status [bot]          one bot's camp, or the active camps and the fire kinds
#pragma once

#include <string>

class ChatHandler;

namespace tbhost
{
namespace camp
{
bool HandleCommand(ChatHandler* handler, std::string const& args);
}
}
