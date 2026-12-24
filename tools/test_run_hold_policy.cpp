// Standalone regression test for #846: the run's own holds never root a bot in a fight.
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra tools/test_run_hold_policy.cpp -o /tmp/test_run_hold_policy
//   /tmp/test_run_hold_policy

#include "../forever/src/host/run/TbRunHoldPure.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using TortoiseBots::run::HoldFate;
using TortoiseBots::run::HoldFateNote;
using TortoiseBots::run::RetreatHoldFate;
using TortoiseBots::run::RunHoldFate;
using TortoiseBots::run::RunHoldLifted;
using TortoiseBots::run::RunHoldLiftedForLead;
using TortoiseBots::run::RunHoldLiftedInFight;
using TortoiseBots::run::RunHoldLiftedInFightForLead;
using TortoiseBots::run::RunHoldKeptForRetreat;
using TortoiseBots::run::RunHoldRestoresDefault;
using TortoiseBots::run::RunHoldRunLive;
using TortoiseBots::run::RunHoldRetreatExcluded;
using TortoiseBots::run::RunLeadEngageLiftMatches;
using TortoiseBots::run::RunLeadEngageRetryAllowed;
using TortoiseBots::run::PartyMemberOnSameInstance;
using TortoiseBots::run::SuperviseRetreatHold;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // The run's hold lifts the moment the bot fights a mob on a party member.
    CHECK(RunHoldLifted(true, true, true));

    // A stay the PLAYER gave the bot is not a run hold: a fight never lifts it.
    CHECK(!RunHoldLifted(false, true, true));

    // Out of the fight the run's hold stands (the lead's stand between pulls).
    CHECK(!RunHoldLifted(true, false, true));

    // A fight with no mob on a party member is not the case the hold steps
    // aside for (a duel on the bot alone, an evading mob).
    CHECK(!RunHoldLifted(true, true, false));

    // #1016: a hold the run keeps in the fight (the tank held on a stand-pull row's stand) is not lifted; the rest of the rule is the same.
    CHECK(!RunHoldLiftedInFight(true, true, true, true));
    CHECK(RunHoldLiftedInFight(true, true, true, false));
    CHECK(!RunHoldLiftedInFight(true, false, true, false));
    CHECK(!RunHoldLiftedInFight(false, true, true, false));
    // A fight-back member retreat still owing the fight point keeps its combat `stay` through the lift as well.
    CHECK(!RunHoldLiftedInFight(true, true, true, false, true));
    CHECK(RunHoldLiftedInFight(true, true, true, false, false));
    CHECK(!RunHoldLiftedInFight(true, false, true, false, true));

    // A run lead answers a pack on its party even while a mob has not put it on its threat list yet: its hold lifts out of the fight
    // (a paused run counts as live for this rule).
    CHECK(RunHoldLiftedForLead(true, true, true, false, true));
    // A plain member out of the fight still holds, as RunHoldLifted says.
    CHECK(!RunHoldLiftedForLead(true, false, true, false, true));
    // No mob on a party member, or not the run's hold: no lift.
    CHECK(!RunHoldLiftedForLead(true, true, true, false, false));
    CHECK(!RunHoldLiftedForLead(false, true, true, false, true));
    // A stopped or ended run's former lead out of the fight is not sent at a mob; its in-combat release is as before.
    CHECK(!RunHoldLiftedForLead(true, true, false, false, true));
    CHECK(RunHoldLiftedForLead(true, true, false, true, true));
    // The stand-pull tank hold still outranks the lead's lift, and the in-fight lift is unchanged for the lead.
    CHECK(!RunHoldLiftedInFightForLead(true, true, true, false, true, true));
    CHECK(RunHoldLiftedInFightForLead(true, true, true, false, true, false));
    CHECK(!RunHoldLiftedInFightForLead(true, false, true, false, true, false));
    CHECK(!RunHoldLiftedInFightForLead(false, true, true, true, true, false));

    // The retreat at two dead keeps the out-of-fight lead's hold on its move back and on the resend (the same facts).
    CHECK(RunHoldKeptForRetreat(true, true));
    CHECK(!RunHoldKeptForRetreat(true, false));
    CHECK(!RunHoldKeptForRetreat(false, true));

    // The lead's engagement belongs to the run and step it lifted on, not the hold's earlier placement step.
    CHECK(RunLeadEngageLiftMatches(7, 7, 3, 3));
    CHECK(!RunLeadEngageLiftMatches(7, 7, 3, 4));
    CHECK(!RunLeadEngageLiftMatches(7, 8, 3, 3));

    // The lead's autonomous engagement retries while its live run's party fights and the lead stays idle. Fact shapes:
    // leadInCombat implies anyInCombat (never true/false).
    CHECK(RunLeadEngageRetryAllowed(true, false, true, true, true, false, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, true, true, true, true, false, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, false, true, true, false, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, false, true, false, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, true, false, false, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, true, true, false, false, true, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, true, true, false, false, false, 60, 60));
    CHECK(!RunLeadEngageRetryAllowed(false, false, true, true, true, false, false, false, 0, 60));
    // A retreat under way or a fight the run let go holds the retry off.
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, true, true, true, false, false, 0, 60));
    CHECK(!RunLeadEngageRetryAllowed(true, false, true, true, true, false, true, false, 0, 60));
    // An impossible fact shape (lead in combat with no one in combat) is refused even with the other inputs set.
    CHECK(!RunLeadEngageRetryAllowed(true, true, false, true, true, false, false, false, 0, 60));

    // The lead's fight scans count only a living, in-world member on the same Map object and instance (not another dungeon copy).
    CHECK(PartyMemberOnSameInstance(true, true, true, true));
    CHECK(!PartyMemberOnSameInstance(true, true, false, true));
    CHECK(!PartyMemberOnSameInstance(true, true, true, false));
    CHECK(!PartyMemberOnSameInstance(false, true, true, true));
    CHECK(!PartyMemberOnSameInstance(true, false, true, true));

    // The lift never puts the default movement back while a run is still going: `follow` lives in the reaction engine,
    // which runs in a fight, and would walk the lead to its commander mid-pull.
    CHECK(!RunHoldRestoresDefault(true, true));
    // A run that has ended (its final stay, a stop) hands the bot back to the default once the fight is over.
    CHECK(RunHoldRestoresDefault(false, true));
    // Out of a fight the default is safe.
    CHECK(RunHoldRestoresDefault(true, false));

    // A run that ended while something still attacks the party (its end-fight) still owns that fight: a held tank is freed for it and
    // gets no `follow` to a far commander. Args: ended, stopped, done, endFight.
    CHECK(RunHoldRunLive(false, false, false, false));
    CHECK(!RunHoldRunLive(true, false, true, false));
    CHECK(!RunHoldRunLive(true, true, false, false));
    CHECK(!RunHoldRunLive(false, false, true, false));
    CHECK(RunHoldRunLive(true, false, true, true));
    CHECK(!RunHoldRestoresDefault(RunHoldRunLive(true, false, true, true), true));

    // A lifted hold goes back only while the same run is still running on the step that placed it.
    CHECK(RunHoldFate(true, 7, 7, true, 3, 3) == HoldFate::PutBack);
    // A step that moved on drops it: the order names a point the run has left.
    CHECK(RunHoldFate(true, 7, 7, true, 3, 4) == HoldFate::StepMoved);
    // An ended run has nothing to put the hold back for; the party release owns the bots again.
    CHECK(RunHoldFate(false, 7, 7, true, 3, 3) == HoldFate::NoRun);
    // A restarted run is a new record, even at the same step number.
    CHECK(RunHoldFate(true, 7, 8, true, 3, 3) == HoldFate::Restarted);
    // A pause or a stop cancels the run's work; its hold is not revived behind its back.
    CHECK(RunHoldFate(true, 7, 7, false, 3, 3) == HoldFate::NotRunning);
    // The reasons rank: a missing run outranks a restart and a moved step, a restart outranks a pause.
    CHECK(RunHoldFate(false, 7, 8, false, 3, 4) == HoldFate::NoRun);
    CHECK(RunHoldFate(true, 7, 8, false, 3, 4) == HoldFate::Restarted);
    CHECK(RunHoldFate(true, 7, 7, false, 3, 4) == HoldFate::NotRunning);
    // Every answer has a note for the log.
    CHECK(HoldFateNote(HoldFate::PutBack) != nullptr);
    CHECK(HoldFateNote(HoldFate::NoRun) != nullptr);
    CHECK(HoldFateNote(HoldFate::Restarted) != nullptr);
    CHECK(HoldFateNote(HoldFate::NotRunning) != nullptr);
    CHECK(HoldFateNote(HoldFate::StepMoved) != nullptr);
    CHECK(HoldFateNote(HoldFate::TakenOver) != nullptr);

    // Completed fight-back member retreats are excluded from generic combat-end hold restoration even on the same step.
    CHECK(RunHoldRetreatExcluded(true, 1));
    CHECK(RunHoldRetreatExcluded(true, 0));
    CHECK(RunHoldRetreatExcluded(false, 1));
    CHECK(!RunHoldRetreatExcluded(false, 0));

    // Installed fight-back retreat holds are supervised regardless of combat: once the pull token expires, out-of-combat
    // members release their owned stay and restore default movement immediately; in-combat members on a live run defer
    // restoration until combat ends; holds taken over by a newer order only drop the stale host record.
    CHECK(SuperviseRetreatHold(true, false, true, false, true, true, false) == RetreatHoldFate::ReleaseNow);
    CHECK(SuperviseRetreatHold(true, false, true, false, true, false, true) == RetreatHoldFate::ReleaseNow);
    CHECK(SuperviseRetreatHold(true, false, true, false, true, true, true) == RetreatHoldFate::DeferToCombatEnd);
    CHECK(SuperviseRetreatHold(true, false, true, false, false, true, false) == RetreatHoldFate::DropRecord);
    CHECK(SuperviseRetreatHold(true, false, true, true, true, true, false) == RetreatHoldFate::Ignore);
    CHECK(SuperviseRetreatHold(true, true, true, false, true, true, false) == RetreatHoldFate::Ignore);
    CHECK(SuperviseRetreatHold(true, false, false, false, true, true, false) == RetreatHoldFate::Ignore);
    CHECK(SuperviseRetreatHold(false, false, true, false, true, true, false) == RetreatHoldFate::Ignore);

    // Round 5 (review, finding 1): a vetoed firing-stand return walk keeps its claim while the bot fights (the core's combat flag
    // may say "fighting" while the policy's fight is over), and the claim goes only with the stay that replaces the walk (or
    // when no hold stands). A live walk is never touched.
    using TortoiseBots::run::StandReturnHoldFate;
    using TortoiseBots::run::SuperviseStandReturnHold;
    CHECK(SuperviseStandReturnHold(true, true, true, false) == StandReturnHoldFate::Ignore);
    CHECK(SuperviseStandReturnHold(true, true, true, true) == StandReturnHoldFate::Ignore);
    CHECK(SuperviseStandReturnHold(false, true, true, true) == StandReturnHoldFate::KeepForCombat);
    CHECK(SuperviseStandReturnHold(false, true, true, false) == StandReturnHoldFate::ReplaceStay);
    CHECK(SuperviseStandReturnHold(false, true, false, false) == StandReturnHoldFate::Release);
    CHECK(SuperviseStandReturnHold(false, true, false, true) == StandReturnHoldFate::Release);
    // Rows without the body-pull flag: exactly the release they had before the round (in combat: released, no stay).
    CHECK(SuperviseStandReturnHold(false, false, true, true) == StandReturnHoldFate::Release);
    CHECK(SuperviseStandReturnHold(false, false, true, false) == StandReturnHoldFate::ReplaceStay);
    CHECK(SuperviseStandReturnHold(false, false, false, false) == StandReturnHoldFate::Release);
    CHECK(SuperviseStandReturnHold(false, false, false, true) == StandReturnHoldFate::Release);

    // Round 6 (review, finding 1): a lifted hold replays its stand-return token only on a body-pull row; any other row replays without it.
    using TortoiseBots::run::LiftedHoldReplayToken;
    CHECK(LiftedHoldReplayToken(true, 7) == 7);
    CHECK(LiftedHoldReplayToken(true, 0) == 0);
    CHECK(LiftedHoldReplayToken(false, 7) == 0);

    // Review r6 (point 2): a replayed hold is a plain stay where the follower stands; the landing check is the first order's.
    using TortoiseBots::run::LiftedHoldReplayDirectHold;
    CHECK(!LiftedHoldReplayDirectHold(true));
    CHECK(!LiftedHoldReplayDirectHold(false));

    // TortoiseBots.Run.StandHoldOwnsTank: the run's `attack` chase left the lead on his walk back, then a pack by the runner's
    // way withdraws it with a party-wide `follow`. For the lead that is a `stay` at his present spot, over his return point:
    // he is left out; the followers still withdraw.
    using TortoiseBots::run::RunFollowVerb;
    CHECK(std::strcmp(RunFollowVerb(true, true, true), "") == 0);
    CHECK(std::strcmp(RunFollowVerb(true, false, true), "follow") == 0);
    CHECK(std::strcmp(RunFollowVerb(true, true, false), "stay") == 0);
    CHECK(std::strcmp(RunFollowVerb(true, false, false), "follow") == 0);
    // A player-led run and a player's own order: everybody follows.
    CHECK(std::strcmp(RunFollowVerb(false, true, true), "follow") == 0);

    std::printf("ok: %d checks\n", checks);
    return 0;
}
