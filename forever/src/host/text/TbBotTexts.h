// The bot text table on ForeverCore: `ai_playerbot_texts`, the rows the engine asks for by name and the module's
// party chat lines. World thread only (one load when the engine reads its configuration, then a lookup per whisper
// or command). TortoiseBots.BotTexts.Enable gates the engine's reply lines; TortoiseBots.PartyChat.Enable (off by
// default) also reads the table for the party chat lines. The switches are read at that load, so a change takes a
// restart.
#pragma once

#include <map>
#include <string>

namespace TortoiseBots
{
namespace bottexts
{

bool Enabled();
void Load();

// The one-argument lookup (TB PlayerbotTextMgr::GetBotText(name)): the empty text with the switch off or no row.
std::string Get(std::string const& name);

// TB's placeholder form: a missing text answers the name itself, then the placeholders are replaced. With the switch off it
// answers empty like the one-argument lookup, so no internal key is ever whispered.
std::string Get(std::string const& name, std::map<std::string, std::string> const& placeholders);

// The module's own party chat lines: the row's text with the placeholders filled, the empty string when the table
// is not loaded or the row is absent (never the key itself).
std::string GetModule(std::string const& name, std::map<std::string, std::string> const& placeholders);

} // namespace bottexts
} // namespace TortoiseBots
