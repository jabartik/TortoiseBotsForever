// `.tb spellcheck <bot> [spell] [casts=5] [level=63]` (#1277): the bot casts its damage spells at the arena's boss dummy, one
// `[SPELLCHECK]` line each. PASS needs the core's spell data to be the reference file's AND what lands to be that data's sum.
// `export` writes the reference rows. TbArena.cpp owns the slot, the dummy and the way home.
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
// Writes the reference rows of what `args` picks to <LogsDir>/spell-reference-<class>.tsv and the server log; says where.
std::string Export(Player* bot, Args const& args);
// From the world tick while the dummy stands on the bot's map; true when every spell has its line.
bool Step(Session& session, Player* bot, Creature* dummy, uint32 diff);
// The hit roll and the damage of the bot's own spells on the dummy (the arena's hooks).
void OnHit(Session& session, uint32 spellId, uint8 outcome);
void OnDamage(Session& session, uint32 spellId, uint32 damage);
void Close(Session& session, char const* ended);
}
}
