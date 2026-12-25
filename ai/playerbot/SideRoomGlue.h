#pragma once
// The Gandling side-room gate glue (SideRoomPolicy.h; TortoiseBots.Run.SideRoomGates, default off): defined in
// strategy/actions/ReachTargetActions.cpp. Declarations only, so the engine, target and trigger files do not pull the
// reach actions in.
#include <cstdint>
#include <vector>

namespace G3D { class Vector3; }

class Player;
class PlayerbotAI;
class Unit;

namespace ai
{
    // Whether this map is in a bot-only dungeon run whose boss has an active side-room fight now: the key on, a non-raid
    // dungeon, a bot-led run with every group member a bot, and a living boss creature in combat and not evading within
    // 150 yd whose entry is the boss_entry of a TankIgnore row on this map. roomAdd gets that row's target entry.
    bool SideRoomFight(Player* bot, std::uint32_t* roomAdd = nullptr);

    // SideRoomFight and the route from the bot to that boss crosses a shut published door. Answer and boss guid are cached
    // per bot for kSideRoomCacheMs. Also logs the change in a `side-room` run event.
    bool SideRoomCutOff(PlayerbotAI* ai, Player* bot);

    // SideRoomFight and the given route, walked from the bot's own spot, crosses a shut door. No exemption, hazard steps too.
    bool SideRoomRouteRefused(PlayerbotAI* ai, Player* bot, std::vector<G3D::Vector3> const& path);

    // The same for a walk to one point: the PathGenerator route from the bot's own spot, the straight line when there is none.
    bool SideRoomWalkRefused(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The net over the bot's live spline (with z: the lower and upper gates lie above each other): a spline that crosses a
    // shut door is stopped at once, as LedgeHoldNet stops a hold's. Not for falling, charging or effect motions; pets untouched.
    void SideRoomNet(PlayerbotAI* ai, Player* bot);

    // The one predicate of the target gates (the possible-target value and the kill-first pick): whether the side-room
    // fight refuses `unit`: !SideRoomTargetAllowed(SideRoomFight, SideRoomCutOff, unit entry is the row's add, in sight,
    // unit's victim is the bot or its pet).
    bool SideRoomRefusesTarget(PlayerbotAI* ai, Player* bot, Unit* unit);
}
