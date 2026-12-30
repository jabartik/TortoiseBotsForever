#pragma once
// The follow-shut-door wait glue (TortoiseBots.Run.FollowShutDoorWaitSec, default 30): defined in
// strategy/actions/ReachTargetActions.cpp. The rules are runtime/FollowShutDoorWaitPolicy.h; here the game is read and the
// bot is stopped or walked. Each wait is one `gate-wait` run event at its end.
#include "../../runtime/OwnStepDoorVetoPolicy.h"
#include "MotionMaster.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class ObjectGuid;
class Player;
class PlayerbotAI;
class Unit;
namespace G3D { class Vector3; }

namespace ai
{
    class WorldPosition;
    enum class FormationSlotRead : std::uint8_t;

    bool RunWalkDoorGate(PlayerbotAI* ai, Player* bot);
    bool RunWalkDoorGate(PlayerbotAI* ai, Player* bot, char const* action);
    bool RunWalkDoorVetoed(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
        char const* action, bool recover = true, std::vector<G3D::Vector3>* approach = nullptr);
    bool RunFollowTrailCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route);
    bool RunTargetWalkCrossesShutDoor(PlayerbotAI* ai, Player* bot, float x, float y, float z, char const* action);
    void RunWalkDoorNet(Player* bot);
    bool WalkHeldGate(Player* bot, TortoiseBots::DoorWatch::Spot const& point,
        TortoiseBots::DoorWatch::DoorBox const& box, ObjectGuid gate, bool crossing);
    bool RunDoorPoint(PlayerbotAI* ai, Player* bot, uint32_t id, float x, float y, float z, bool generatePath,
        char const* action, MovementWalkRunSpeedSelectionMode mode = MovementWalkRunSpeedSelectionMode::Default,
        bool meshHoleChecked = false, std::optional<float> swimSpeed = std::nullopt);

    TortoiseBots::DoorVeto::FollowWalk RunFollowDoorWalk(PlayerbotAI* ai, Player* bot,
        std::vector<WorldPosition> path, char const* action, std::vector<WorldPosition>& track);

    bool RouteCrossesShutDoor(Player* bot, std::vector<WorldPosition> const& route, WorldPosition const& to);
    // The real player of this bot's five-man group in this copy of the map: its master, else the group's leader;
    // nullptr when neither is a real player here. Alive or dead. The door rules and the tank's rescue ask this one.
    Player* PlayerDungeonRealPlayer(PlayerbotAI* ai, Player* bot, bool leaderOnly = false);
    bool PlayerDungeonHasShutDoor(PlayerbotAI* ai, Player* bot, std::uint32_t* revision = nullptr, Unit* followed = nullptr);
    // A player's dungeon group: whether these points cross a shut door. False without a shut door near.
    bool PlayerDungeonShutDoorOnWay(PlayerbotAI* ai, Player* bot, std::vector<WorldPosition> const& route,
        Unit* followed = nullptr);
    // A player's dungeon group: whether the straight line of a leap to this unit crosses a shut door.
    bool PlayerDungeonLeapShut(PlayerbotAI* ai, Player* bot, Unit* target);
    // Whether the way to this enemy goes through a shut door: then it is not walked to. `notedOnly`, for the target list:
    // only an enemy whose way was already found shut, and only while the bot cannot hit or cast on it from where it stands.
    // `reach` is the asking walk's range: for a bot that fights from range the way counts only up to where that walk ends.
    // 0 (a melee reach) takes the whole way.
    bool PlayerDungeonEnemyBehindDoor(PlayerbotAI* ai, Player* bot, Unit* enemy, bool notedOnly = false,
        float reach = 0.0f);
    FormationSlotRead PlayerDungeonFollowSpot(PlayerbotAI* ai, Player* bot, WorldPosition& goal, bool station);
    bool PlayerDungeonFollowRouteBlocked(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& points,
        WorldPosition const& goal);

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
    bool FollowShutDoorRoundHasPriority(PlayerbotAI* ai, Player* bot);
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

    // The fight tether's walk was not made or was stopped at a shut door: it is asked again soon.
    void FightTetherWalkHeld(Player* bot);

    // True while this member waits at a shut door now (the door's cached spot in `spot` when given): the host facts glue.
    bool FollowShutDoorWaitOf(Player* bot, TortoiseBots::DoorWatch::NearDoor* spot = nullptr);

    // True while this member is shut out of a gate (FollowDoorWait::ShutOutOfGate): his wait there is over and the shut gate
    // (`spot`) still stands between him and the lead bot with OwnStepsShutDoors on: the host facts glue.
    bool FollowShutDoorShutOutOf(Player* bot, TortoiseBots::DoorWatch::NearDoor* spot = nullptr);

    // True when the run's gate of this entry at this place reads open now (unknown: false).
    bool FollowShutDoorReadsOpen(Player* bot, std::uint32_t entry, float x, float y, float z);

    // The point of the lead bot's recorded way it may walk back to for this waiting member (MemberFact::doorWaitBack), only
    // where that way went through the door (FollowDoorWait::LeadBackPoint).
    bool FollowShutDoorLeadBack(Player* bot, TortoiseBots::DoorWatch::NearDoor const& spot, float maxYd, float& x, float& y,
        float& z);

    // The run ended: return the ending trace lines before the run releases the party.
    std::vector<std::string> FollowShutDoorEndRun(Player* bot);
}
