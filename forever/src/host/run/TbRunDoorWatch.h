// The dungeon run door watch: see TbRunDoorWatch.cpp and runtime/RunDoorWatchPolicy.h.
#pragma once

#include "Define.h"
#include "ObjectGuid.h"
#include "runtime/RunDoorWatchPolicy.h"

#include <map>
#include <optional>
#include <utility>

class GameObject;
class Player;
class WorldPacket;
class WorldSession;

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

struct ClickGateMember
{
    int side = 0;
    float lane = 0.0f;
    bool crossNow = false;
};

struct ClickGate
{
    DoorWatch::NearDoor spot;
    std::optional<uint32> lastClick;
    std::optional<uint32> fightSince;
    std::optional<std::pair<ObjectGuid, uint32>> fightWalk;
    std::map<ObjectGuid, ClickGateMember> held;
    std::optional<uint32> firstReady;
    std::optional<uint32> planeBlocked;
    std::optional<uint32> lastHoldSample;
    std::optional<uint32> holdMs;
    ObjectGuid opener;
    uint32 openedMs = 0;
    uint8 leg = 0;
    bool wasOpen = false;
};

struct RouteKeyGate
{
    DoorWatch::NearDoor spot;
    std::size_t row;
    int exitSide;
    uint32 startedMs;
};

void NoteRunGateOpened(RunRec& rec, Player* opener, GameObject* door);
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
bool PlainClickGate(GameObject* door);
void NoteClickGateVeto(Player* bot, DoorWatch::NearDoor const& spot, bool routeWalk = false);
void NotePlayerGateShut(ObjectGuid player, DoorWatch::NearDoor const& spot);
#else
inline bool PlainClickGate(GameObject*) { return false; }
inline void NoteClickGateVeto(Player*, DoorWatch::NearDoor const&, bool = false) { }
inline void NotePlayerGateShut(ObjectGuid, DoorWatch::NearDoor const&) { }
#endif
void OnPlayerGateClick(WorldSession* session, WorldPacket& packet);
void TickPlayerClickGates(uint32 nowMs);
void TickRunClickGates(RunRec& rec, uint32 nowMs);
void ReadClickGateHold(RunRec& rec, Player* lead, DungeonRun::Facts& f, uint32 nowMs);

// One world-thread sample on pause and every 250 ms from run::Update.
// Reports a run `door-walked-through` event for every shut door a bot of the run walked through; it changes
// no run decision and no order.
void DoorWatchTick(RunRec& rec, uint32 nowMs);
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
DoorWatch::DoorBox ReadBossDoorBox(GameObject const& door);
#else
inline DoorWatch::DoorBox ReadBossDoorBox(GameObject const&) { return {}; }
#endif

// TortoiseBots.Run.ReturnMindsGates: gives the facts the door watch's reader for a straight piece anywhere in the
// lead's instance (Facts::shutDoorsOnPiece): the entries of the doors shut now that the piece crosses.
void SetReturnGateReader(Player* lead, DungeonRun::Facts& f);
}
}
