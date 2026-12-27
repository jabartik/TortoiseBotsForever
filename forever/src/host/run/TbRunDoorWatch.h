// The dungeon run door watch: see TbRunDoorWatch.cpp and runtime/RunDoorWatchPolicy.h.
#pragma once

#include "Define.h"
#include "runtime/RunDoorWatchPolicy.h"

class GameObject;
class Player;

namespace TortoiseBots
{
namespace DungeonRun
{
struct Facts;
}

namespace run
{
struct RunRec;

bool GuardPausedRunDoors(RunRec const& rec);
void ResetBlockedRunPositions(RunRec& rec, uint32 nowMs);

// One world-thread sample on pause and every 250 ms from run::Update.
// Reports a run `door-walked-through` event for every shut door a bot of the run walked through; it changes
// no run decision and no order.
void DoorWatchTick(RunRec& rec, uint32 nowMs);
DoorWatch::DoorBox ReadBossDoorBox(GameObject const& door);      // the door's own frame (boss gathers, the open walk)

// TortoiseBots.Run.ReturnMindsGates: gives the facts the door watch's reader for a straight piece anywhere in the
// lead's instance (Facts::shutDoorsOnPiece): the entries of the doors shut now that the piece crosses.
void SetReturnGateReader(Player* lead, DungeonRun::Facts& f);
}
}
