// `.tb spellcheck <bot> [class|spell] [casts=5] [level=63]` (#1277): the bot casts each of its damage spells at the arena's boss
// dummy, and what lands is held against the server's spell data: one `[SPELLCHECK]` PASS / FAIL / SKIP line per spell. A FAIL is a
// finding about the core's or the module's numbers, not about the bot. TbArena.cpp owns the slot, the dummy and the way home; this
// is the casting and the measuring.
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
// From the world tick while the dummy stands; true when every spell has its line.
bool Step(Session& session, Player* bot, Creature* dummy, uint32 diff);
// The hit roll and the damage of the bot's own spells on the dummy (the arena's hooks).
void OnHit(Session& session, uint32 spellId, uint8 outcome);
void OnDamage(Session& session, uint32 spellId, uint32 damage);
void Close(Session& session);
}
}
