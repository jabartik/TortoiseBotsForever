// The run a bot belongs to, as the bot's own AI reads it. The small bridges,
// kept out of TbRun.h so an engine file does not pull the whole run record and
// the Turtle run policy into its build.
//
// The run table is only changed by the world thread: a command, or the run
// tick in OnBeforeMapsUpdate/OnAfterMapsUpdate while every map is idle. A
// bot's AI update runs inside Map::Update between those two calls, so a read
// here cannot overlap a run-tick write. The event a kick appends is queued by
// the map side and written by the next run tick, so no map thread ever writes
// a run record.
#pragma once

#include <cstdint>
#include <vector>

#include "ai/playerbot/policy/combat/RunnerFinishPolicy.h"

class Player;
class Unit;

namespace ai
{
struct DungeonPlan;
}

namespace TortoiseBots
{
namespace run
{
// The plan of the running or paused run this player leads or is bound to, or
// null when the player is not in a run. The plan pointer stays valid for the
// run's lifetime (a plan reload keeps a replaced table alive while a run holds
// one of its plans).
ai::DungeonPlan const* PlanOfMember(Player* member);

// Where the active run's current step started its fights (Run::fightAnchor*): the runner chase's leash centre, as
// the bot's own AI reads it (DpsTargetValue's FinishRunnerTarget and RunChaseLetGo). Kept for the whole step,
// so a chase that re-enters combat never re-anchors. False: the player is in no running run, or its step has not
// started a fight yet.
bool FightAnchorOfMember(Player* member, float& x, float& y, float& z);

// The live packs around a runner a run member's own AI is chasing (the same read as the run's flee scan,
// TbRunFacts.cpp ReadRunnerPacks), each with its position and the aggro reach it holds the runner within
// (ai::RunnerPackReach). The run's own pulled pack (Run::joinerPack) is already left out. False when the member is in
// no running run or the read could not answer (the lead gone, an unloaded grid, a cut list): the bot then treats the
// runner as it did before, with no pack proven by it. Cached briefly per runner, so the bots of one party share one
// scan instead of one each per tick.
bool RunnerPacksOfMember(Player* member, Unit* runner, std::vector<ai::RunnerPackReach>& out);

// One interrupt of a listed cast by a party bot, queued for the next run tick
// and appended to its run's event ring as kind "interrupt" (`.tb run events`).
// Safe to call from a map thread: it only appends to the queue, and the world
// tick writes the record. Does nothing when the caster is not in a run.
void NoteInterrupt(Player* caster, std::uint32_t spellId, std::uint32_t targetEntry, int rank);
}
}
