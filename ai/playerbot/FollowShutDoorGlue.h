#pragma once
// The follow-shut-door wait glue (TortoiseBots.Run.FollowShutDoorWaitSec, default 30): defined in
// strategy/actions/ReachTargetActions.cpp. The rules are runtime/FollowShutDoorWaitPolicy.h; here the game is read and the
// bot is stopped or walked. Each wait is one `gate-wait` run event at its end.
#include "../../runtime/RunDoorWatchPolicy.h"

#include <cstdint>
#include <string>
#include <vector>

class Player;
class PlayerbotAI;
namespace G3D { class Vector3; }

namespace ai
{
    class WorldPosition;

    bool RouteCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route, WorldPosition const& to);

    bool FollowShutDoorHoldsPositionReturn(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& vertices,
        std::string const& action, std::int32_t waitSec);

    // Before a follow or a formation station walk toward this point: true when the caller sends nothing (the member waits
    // at a shut door, or was sent to the point short of it). Key 0 returns false first.
    bool FollowShutDoorWaitBeforeFollow(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The periodic check (BeforeEngineTick; 250 ms per bot at most): ends waits and stops a running follow walk that would
    // cross a shut door.
    void FollowShutDoorWaitNet(PlayerbotAI* ai, Player* bot);
    // After ordinary actions, retry a round that could not launch or was interrupted.
    void FollowShutDoorRetryRound(PlayerbotAI* ai, Player* bot);
    bool FollowShutDoorKeepsFacing(Player* bot);
// Held over a follow: a point walk it starts, whatever its call, is a follow walk for the periodic check.
struct FollowShutDoorWalkScope
{
    FollowShutDoorWalkScope(PlayerbotAI* ai, Player* bot);
    ~FollowShutDoorWalkScope();
    FollowShutDoorWalkScope(FollowShutDoorWalkScope const&) = delete;
    FollowShutDoorWalkScope& operator=(FollowShutDoorWalkScope const&) = delete;
    PlayerbotAI* ai;
    Player* bot;
    bool on = false;
    unsigned int before = 0;
};

    // TortoiseBots.Run.OwnStepsShutDoors, the run's own walk back (the fight tether, the stand-pull leash): true when the
    // way to this point crosses a shut door the member still waits for; the caller sends nothing. Never with the key off or
    // with FollowShutDoorWaitSec 0. False notes the walk, so the periodic check knows it. Where the lead's own track goes
    // round the door it returns true too and queues that route until the member can walk it.
    bool FollowShutDoorHoldsWalkBack(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The fight tether's walk was not made or was stopped at a shut door: it is asked again soon.
    void FightTetherWalkHeld(Player* bot);

    // True while this member waits at a shut door now (the door's cached spot in `spot` when given): the host facts glue.
    bool FollowShutDoorWaitOf(Player* bot, TortoiseBots::DoorWatch::NearDoor* spot = nullptr);

    // A reach of this member was refused at this door in a fight: true when the door stands between him and the lead bot
    // and the lead's recorded way goes round it. The periodic check hands it to the retry (FollowDoorWait::VetoSendsRound).
    bool FollowShutDoorVetoRound(Player* bot, TortoiseBots::DoorWatch::NearDoor const& spot, std::uint32_t nowMs,
        bool lastTry = false);

    // The point of the lead bot's recorded way it may walk back to for this waiting member (MemberFact::doorWaitBack), only
    // where that way went through the door (FollowDoorWait::LeadBackPoint).
    bool FollowShutDoorLeadBack(Player* bot, TortoiseBots::DoorWatch::NearDoor const& spot, float maxYd, float& x, float& y,
        float& z);

    // The run ended: return the ending trace lines before the run releases the party.
    std::vector<std::string> FollowShutDoorEndRun(Player* bot, std::uint32_t nowMs);
}
