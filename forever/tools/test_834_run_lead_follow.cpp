// Standalone check of host/run/TbRunFollowPure.h: a commander binding never moves any member of a live bot-led run
// toward itself, and the party follows the lead, never the commander.
//   cd <worktree> && g++ -std=c++20 -I forever/src forever/tools/test_834_run_lead_follow.cpp -o /tmp/test_834_run_lead_follow && /tmp/test_834_run_lead_follow
#include "host/run/TbRunFollowPure.h"

#include <cstdio>

using TortoiseBots::run::ChooseLeadFallback;
using TortoiseBots::run::ChooseMasterTarget;
using TortoiseBots::run::LeadFallbackChoice;
using TortoiseBots::run::MasterMoveAllowed;
using TortoiseBots::run::MasterTarget;

namespace
{
int checks = 0;
int failures = 0;

void Check(bool ok, char const* what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL: %s\n", what);
    }
}
}

int main()
{
    // The two acceptance cases: a commander bound during an active run keeps the lead on its plan position, and a
    // commander on another map never becomes its follow or teleport target.
    Check(ChooseMasterTarget(true, true, true) == MasterTarget::Nobody, "run active, lead bound to a commander: the lead follows nobody");
    Check(ChooseMasterTarget(true, true, true) != MasterTarget::GroupMaster, "run active, lead: the binding's master target is not taken at all");
    Check(!MasterMoveAllowed(true), "run active, lead: no catch-up move to its commander on another map");

    // A run member follows the lead it was bound to, even when the binding names the commander (the same map or not).
    Check(ChooseMasterTarget(true, false, true) == MasterTarget::RunLead, "run active, member: the run's lead, never the commander");
    // A commander that leaves the dungeon while the party is still inside never pulls a member out with the catch-up
    // teleport (an armed instanceExit included): cross-map regrouping is the run's.
    Check(!MasterMoveAllowed(true), "run active, member: no catch-up teleport to its commander, not even out of the instance");

    // A member whose lead cannot be read (another map, a ghost at the graveyard, logged out) takes the fallback, never
    // the commanded branch that would walk it after the commander.
    Check(ChooseMasterTarget(true, false, false) == MasterTarget::LeadUnreadable, "run active, member, lead unreadable: the fallback, never the commander's branch");
    Check(ChooseMasterTarget(true, false, false) != MasterTarget::GroupMaster, "run active, member, lead unreadable: not the binding's rule");
    Check(ChooseLeadFallback(true, false) == LeadFallbackChoice::GroupMaster, "unreadable lead: the group master when it is not the commander");
    Check(ChooseLeadFallback(true, true) == LeadFallbackChoice::StandStill, "unreadable lead, group master is the commander: the bot stands still");
    Check(ChooseLeadFallback(false, false) == LeadFallbackChoice::StandStill, "unreadable lead, no group master: the bot stands still");
    Check(ChooseLeadFallback(false, true) == LeadFallbackChoice::StandStill, "unreadable lead, no group master but the commander: the bot stands still");

    // No live bot-led run (none, a player-led one the player drives, or a run that ended): the binding's rule is
    // unchanged and the catch-up teleport works again.
    Check(ChooseMasterTarget(false, false, true) == MasterTarget::GroupMaster, "no bot-led run: the group master");
    Check(ChooseMasterTarget(false, true, true) == MasterTarget::GroupMaster, "no bot-led run: a party leader keeps the group master");
    Check(ChooseMasterTarget(false, false, false) == MasterTarget::GroupMaster, "no bot-led run, lead unreadable: the group master");
    Check(MasterMoveAllowed(false), "no live bot-led run (ended): the catch-up teleport works again for the lead");
    Check(MasterMoveAllowed(false), "no live bot-led run (ended): the catch-up teleport works again for a member");

    if (failures)
    {
        std::printf("RESULT: FAIL (%d of %d checks)\n", failures, checks);
        return 1;
    }
    std::printf("RESULT: PASS (%d checks)\n", checks);
    return 0;
}
