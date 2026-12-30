// `.tb spellcheck <bot> [spell] [casts=5]` and `.tb spellcheck all [casts=5]` (#1277): a level 60 bot casts its key spells
// at the arena's boss dummy (healing classes heal themselves), one `[SPELLCHECK]` line each; `all` walks one free level 60
// bot per class. PASS needs the core's spell data to be the reference file's AND what lands to be that data's sum. `export`
// writes the reference rows. TbArena.cpp owns the slot, the dummy and the way home.
#pragma once

#include "Define.h"
#include "ObjectGuid.h"
#include "host/cmd/TbSpellCheckPure.h"

#include <memory>
#include <string>

class Creature;
class Player;

namespace TortoiseBots
{
namespace spellcheck
{
struct Session;

// nullptr when the bot knows nothing that fits `args`.
std::shared_ptr<Session> Open(Player* bot, Args const& args, ObjectGuid requester);
// Logs the reference rows of what `args` picks as `[SPELLREF]` lines.
std::string Export(Player* bot, Args const& args);
// From the world tick while the dummy stands on the bot's map; true when every spell has its line.
bool Step(Session& session, Player* bot, Creature* dummy, uint32 diff);
// The hit roll and the damage of the bot's own spells on the dummy (the arena's hooks).
void OnHit(Session& session, uint32 spellId, uint8 outcome);
void OnDamage(Session& session, Player* bot, uint32 spellId, uint32 damage);
void OnHeal(Session& session, uint32 spellId, uint32 raw);
// Drops the auras the checked spells left on the bot, so nothing it cast stays on it.
void Cleanup(Session& session, Player* bot);
void Close(Session& session, char const* ended);
// What the session has printed so far, for the sum of `all`.
AllTotals CountsOf(Session const& session);
}
}
