#pragma once

// Party chat lines: a bot tells the real players of its party what it is doing (drinking, ready, a death and who can
// raise, a quest or key item taken for a later .bot use). The rules are in TbPartyChatPure.h; this file is the host
// seam TbScripts.cpp and the engine actions call.
//
// Compiled in the slice build only (the TbHost* filter in CMakeLists.txt): the lines need the engine's facts. The
// WorldScript tick walks the groups that have a real player in the world; the loot and release actions also call the
// stateless helpers and Text/SayPartyLine. The tick's own state maps are touched only by the tick.
//
// The texts are rows of the world table `ai_playerbot_texts` (keyed by name), read through host/text/TbBotTexts.*; the
// baked-in English fallback keeps the lines working on a server whose table has not been migrated yet. With
// TortoiseBots.PartyChat.Enable = 0 every party chat text answers empty; the item-leaving loot rule is not a text.

#include <cstdint>
#include <map>
#include <string>

#include "host/TbPartyChatPure.h"

class Group;
class Player;

namespace TortoiseBots
{
namespace partychat
{

// Reads TortoiseBots.PartyChat.Enable (off by default). Called on the config load and at world start.
void LoadConfig();

// TortoiseBots.PartyChat.LeaveQuestItems (off by default): a bot leaves a quest or key item to a real player for a while.
bool LeavesQuestItems();

// The world tick. Called once, from AddSC_tortoisebots.
void AddScripts();

// The audience facts of a group: a real player in the world, a raid flag and the member count.
pure::GroupFacts GroupFactsOf(Group* group);

bool MemberKnowsRaiseSpell(Player* member);

// A text row from ai_playerbot_texts (`%name` placeholders), or the fallback when the table or row is missing.
std::string Text(char const* key, char const* fallback, std::map<std::string, std::string> const& args = {});

// One party-chat line from a bot to the real players of its party, only when the group and the line kind allow it.
// Returns true when a line was sent.
bool SayPartyLine(Player* speaker, pure::LineKind kind, char const* key, char const* fallback,
    std::map<std::string, std::string> const& args = {});

} // namespace partychat
} // namespace TortoiseBots
