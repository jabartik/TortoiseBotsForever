#pragma once
// The follow-shut-door wait glue (runtime/FollowShutDoorWaitPolicy.h; TortoiseBots.Run.FollowShutDoorWaitSec, default 0):
// defined in strategy/actions/ReachTargetActions.cpp. A bot-led five-man dungeon run's member (never its lead bot) whose
// follow would cross a shut DOOR from the door watch's cache stops in front of it and waits up to the key's seconds.
// The periodic check reads the next 8 yd of the running way's spline and never queries a path; the before-follow check
// asks the route once. Waits are reported to the run through the host facts and one `door-wait` event at their end.
#include <cstdint>
#include <string>
#include <vector>

class Player;
class PlayerbotAI;

namespace ai
{
    // Before a follow starts (FollowAction / Follow()): with the route it would take, true when the member must wait at
    // a shut door (the caller stops the follow); false otherwise. Key 0 returns false first.
    bool FollowShutDoorWaitBeforeFollow(PlayerbotAI* ai, Player* bot, float x, float y, float z);

    // The periodic check (BeforeEngineTick, once per AI tick; 250 ms per bot at most): while a core follow or a follow
    // walk runs, a shut door from the cache within 12 yd, whose next 8 yd of the running spline it crosses, stops the
    // walk and waits. Also ends a wait whose door opened, whose seconds ran out, or because the member died or the run
    // ended. No path query.
    void FollowShutDoorWaitNet(PlayerbotAI* ai, Player* bot);

    // True while this member waits at a shut door now (and its entry in door when given): read by the host facts glue.
    bool FollowShutDoorWaitOf(Player* bot, std::uint32_t* door = nullptr);

    // The run ended: every active wait of this member ends (`run ended`) and its state is cleared; one item per wait.
    struct FollowShutDoorEndedWait
    {
        std::uint32_t door = 0;
        std::uint32_t waitedMs = 0;
        std::string why;
    };
    std::vector<FollowShutDoorEndedWait> FollowShutDoorEndRun(Player* bot, std::uint32_t nowMs);
}
