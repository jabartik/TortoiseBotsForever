// `.tb arena <bot> <creature entry> [count 1-5] [level=<n>]`: one pool bot fights temporary creatures on GM Island and the result is
// logged as the shared `[ARENA]` line (forever/src/host/cmd/TbArena.cpp, TbArenaPure.h). `.tb arena <bot> dummy [seconds=60] [level=63]`
// runs a damage-parity bench against an unkillable boss-armour dummy and logs `[BENCH] result` / `[BENCH] spell` lines (TbBenchPure.h).
// `.tb arena group <bot>[,<bot>...] dummy [seconds]` gives 2 to 10 free bots a shared dummy and individual bench reports.
// Bots are put on a free fight slot and sent home when the fight ends.
#pragma once

#include "ChatCommand.h"
#include "Define.h"
#include "ObjectGuid.h"

class ChatHandler;
class Player;
class SpellInfo;
class Unit;

namespace TortoiseBots
{
namespace arena
{
bool HandleArena(ChatHandler* handler, Trinity::ChatCommands::Tail args);
// `.tb spellcheck` (TbSpellCheck.h): the dummy bench's slot and boss dummy, with the bot's AI held while it casts.
bool HandleSpellCheck(ChatHandler* handler, Trinity::ChatCommands::Tail args);
// Spell checks and group benches waiting for every bot to arrive hold the normal AI.
bool HoldsAi(Player* bot);
// The server is stopping: close running checks and release the bots they hold.
void Shutdown();
// Our own free pool bot logged in standing on the training island with no master and no fight running for it: sent to its homebind once.
void OnBotLogin(Player* bot);
// The fights' own clock, run from the world tick (TbScripts.cpp OnBeforeMapsUpdate).
void Update(uint32 diff);
// A fight or dummy bench has this bot, from the teleport to the island until the fight ends: the master catch-up leaves it there.
bool Holds(ObjectGuid bot);
// A non-triggered cast of a player; only a bot that is in an arena fight or dummy bench is counted.
void OnSpellCast(Player* player, SpellInfo const* spellInfo);
// Damage hooks for the dummy parity bench (UnitScript::OnHitOutcome, OnDamageSpell and OnDamage in TbScripts.cpp).
// `outcome` is the core's HitOutcomeKind; spellId is 0 for a melee swing.
void OnHitOutcome(Unit* attacker, Unit* victim, uint32 spellId, uint8 outcome);
void OnDamageSpell(Unit* attacker, Unit* victim, uint32 damage, SpellInfo const* spellInfo);
void OnHealOutcome(Unit* healer, Unit* target, uint32 spellId, uint32 raw, uint32 effective);
void OnDamage(Unit* attacker, Unit* victim, uint32& damage);
}
}
