// Standalone test of the bot-only battleground seeder's decision (ai/playerbot/policy/bg/BgQueuePolicy.h, BgPlanAutonomousSeed)
// and the invitation exception it needs (BgHumanEntryInviteAnswer's botOnlySeeded).
//
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -pedantic -I. tools/test_autonomous_bg_seed_policy.cpp -o /tmp/test_autonomous_bg_seed_policy
//   /tmp/test_autonomous_bg_seed_policy
//
// The ticket's cases: no human waiting and the switch on seeds both teams, the switch off seeds nothing, and a commanded bot is
// never a candidate (it is refused before the seeder counts it). Plus the bracket floor, the per-side top-up, the caps and the
// no-human acceptance of a bot-only match.
#include "ai/playerbot/policy/bg/BgJoinLeavePolicy.h"
#include "ai/playerbot/policy/bg/BgQueuePolicy.h"

#include <cstdio>

namespace bg = TortoiseBots::bg;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bg::BgAutonomousSeedFacts Wsg()
{
    bg::BgAutonomousSeedFacts facts;
    facts.autonomous = true;
    facts.mapPlayed = true;
    facts.minimum = 5;                  // Bg.MinPlayersPerTeam, before the one-bot margin
    facts.target = 6;                   // HumanBgSideTarget(5, 10)
    return facts;
}

static bg::BgQueueFacts FreeBot()
{
    bg::BgQueueFacts facts;
    facts.pool = true;
    facts.free = true;
    facts.alive = true;
    facts.inBracket = true;
    facts.caps.maxInstances = 2;
    facts.caps.maxBots = 50;
    return facts;
}

int main()
{
    // The switch: off seeds nothing even with a full pool; on seeds the empty bracket on both sides to the target.
    bg::BgAutonomousSeedFacts facts = Wsg();
    facts.available[0] = 6;
    facts.available[1] = 6;
    facts.autonomous = false;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);
    facts.autonomous = true;
    bg::BgAutonomousSeedPlan plan = bg::BgPlanAutonomousSeed(facts);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 6 && plan.side[1] == 6);      // one WSG match: six a side at the default minimum

    // A human waiting owns the queue: the human fill runs, not the seeder. With the switch off nothing is seeded even then;
    // the human fill's own path is unchanged (the plan reads no state the human fill does).
    facts.humanWaiting = true;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);
    facts.autonomous = false;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);
    facts.autonomous = true;
    facts.humanWaiting = false;

    // The per-side target caps the seed: a pool far larger than one match queues one match's worth a side, never the pool.
    facts.available[0] = 20;
    facts.available[1] = 20;
    plan = bg::BgPlanAutonomousSeed(facts);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 6 && plan.side[1] == 6);
    facts.available[0] = 6;
    facts.available[1] = 6;

    // A map the round does not play (AV not in Bg.Maps, arena, random) is not seeded.
    facts.mapPlayed = false;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);
    facts.mapPlayed = true;

    // Both sides must be able to reach the module's own floor: a bracket with four Horde bots would otherwise hold six Alliance
    // bots for a match that cannot start.
    facts.available[0] = 6;
    facts.available[1] = 4;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);
    facts.available[1] = 5;
    plan = bg::BgPlanAutonomousSeed(facts);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 6 && plan.side[1] == 5);      // the pool's limit per side is not exceeded

    // A bracket already at its target wants nothing; a running match is topped up when a bot leaves.
    bg::BgAutonomousSeedFacts held = Wsg();
    held.held[0] = 6;
    held.held[1] = 6;
    CHECK(!bg::BgPlanAutonomousSeed(held).seed);
    held.held[0] = 5;
    held.held[1] = 5;
    held.available[0] = 1;
    held.available[1] = 1;
    plan = bg::BgPlanAutonomousSeed(held);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 1 && plan.side[1] == 1);
    // No free bot to replace a lost one: nothing to queue, and no half plan either.
    bg::BgAutonomousSeedFacts dry = held;
    dry.available[0] = 0;
    dry.available[1] = 0;
    CHECK(!bg::BgPlanAutonomousSeed(dry).seed);
    dry.available[0] = 0;
    dry.available[1] = 2;
    plan = bg::BgPlanAutonomousSeed(dry);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 0 && plan.side[1] == 1);      // Horde still has five held, so its floor is met

    // One bot left a full match: exactly that side is replaced, the full side is left alone.
    bg::BgAutonomousSeedFacts leaver = Wsg();
    leaver.held[0] = 5;
    leaver.held[1] = 6;
    leaver.available[0] = 3;
    leaver.available[1] = 3;
    plan = bg::BgPlanAutonomousSeed(leaver);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 1 && plan.side[1] == 0);

    // AV's floor is the core's ten a side, and its target eleven: ten available a side seeds ten, not a failed plan. Nine a
    // side cannot start an AV and seeds nothing.
    bg::BgAutonomousSeedFacts av = Wsg();
    av.minimum = 10;
    av.target = 11;
    av.available[0] = 10;
    av.available[1] = 10;
    plan = bg::BgPlanAutonomousSeed(av);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 10 && plan.side[1] == 10);
    av.available[1] = 9;
    CHECK(!bg::BgPlanAutonomousSeed(av).seed);

    // No core template / no template minimum: no bracket to seed.
    facts = Wsg();
    facts.available[0] = 6;
    facts.available[1] = 6;
    facts.minimum = 0;
    CHECK(!bg::BgPlanAutonomousSeed(facts).seed);

    // The seeder has an instance budget of its own (Bg.AutonomousMaxInstances), never the fill's last slot. With the shipped
    // MaxInstancesWithBots 2 the seeder runs one match, so a second map cannot take the slot a human's queue needs.
    CHECK(bg::BgSeedInstances(2, 1) == 1);
    CHECK(bg::BgSeedInstances(5, 2) == 2);
    CHECK(bg::BgSeedInstances(2, 5) == 1);              // clamped below the fill's cap
    CHECK(bg::BgSeedInstances(1, 1) == 0);              // the last slot is never the seeder's
    CHECK(bg::BgSeedInstances(0, 1) == 0);
    CHECK(bg::BgSeedInstances(5, 0) == 0);              // the operator turned the seeder's matches off

    // One WSG seed (a queued reservation) spends the seeder's only instance: an AB bracket finds every candidate refused. The
    // human fill still sees a free second slot on the same tracks.
    std::vector<bg::BgTrackFact> reserved;
    bg::BgTrackFact wsgReservation;
    wsgReservation.listId = 2;
    wsgReservation.bracket = 0;
    wsgReservation.state = bg::BgTrackState::Queued;
    reserved.push_back(wsgReservation);
    bg::BgQueueFacts secondMap = FreeBot();
    secondMap.caps = bg::BgCapsOfTracks(reserved, bg::BgSeedInstances(2, 1), 50, 3, 0);
    CHECK(bg::BgQueueRefusalOf(secondMap) == bg::BgRefusal::MaxInstances);
    bg::BgQueueFacts humanFillBot = FreeBot();
    humanFillBot.caps = bg::BgCapsOfTracks(reserved, 2, 50, 3, 0);
    CHECK(bg::BgQueueEligible(humanFillBot));

    // A seeded queue entry with no invitation yet gives its slot back the moment a real player waits anywhere; an invited or
    // inside bot stays, and with no human the entry keeps waiting for its bot-only match.
    CHECK(bg::BgSeededQueueYields(true, true, false, false, true));
    CHECK(!bg::BgSeededQueueYields(true, true, true, false, true));     // invited: the match counts it
    CHECK(!bg::BgSeededQueueYields(true, true, false, true, true));     // inside: the match counts it
    CHECK(!bg::BgSeededQueueYields(true, true, false, false, false));   // nobody waits: keep the seed
    CHECK(!bg::BgSeededQueueYields(true, false, false, false, true));   // switch off: the orphan rule takes it
    CHECK(!bg::BgSeededQueueYields(false, true, false, false, true));   // a human-fill bot follows its human

    // A new match is seeded only when both teams' combined floor fits what Bg.MaxBots leaves: one seat short of ten a side (AV)
    // seeds nothing, and the plan names the reason so the caller can release what is already waiting.
    bg::BgAutonomousSeedFacts avBudget = Wsg();
    avBudget.minimum = 10;
    avBudget.target = 11;
    avBudget.available[0] = 20;
    avBudget.available[1] = 20;
    avBudget.opening = true;
    avBudget.budget = 19;
    plan = bg::BgPlanAutonomousSeed(avBudget);
    CHECK(!plan.seed);
    CHECK(plan.budgetShort);
    avBudget.budget = 20;
    plan = bg::BgPlanAutonomousSeed(avBudget);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 10 && plan.side[1] == 10);
    CHECK(!plan.budgetShort);

    // The floor is paid on both sides before any margin: eleven seats seed six and five, not six and six with a missing horde bot.
    bg::BgAutonomousSeedFacts tight = Wsg();
    tight.available[0] = 20;
    tight.available[1] = 20;
    tight.opening = true;
    tight.budget = 11;
    plan = bg::BgPlanAutonomousSeed(tight);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 6 && plan.side[1] == 5);
    tight.budget = 10;
    plan = bg::BgPlanAutonomousSeed(tight);
    CHECK(plan.side[0] == 5 && plan.side[1] == 5);
    CHECK(!plan.budgetShort);

    // A running mixed match takes top-ups only up to the room its own instance has per faction: everyone inside and every
    // outstanding invitation counts, so a full side wants no bot even though the module holds only one there.
    bg::BgAutonomousSeedFacts mixed = Wsg();
    mixed.held[0] = 1;
    mixed.held[1] = 1;
    mixed.available[0] = 20;
    mixed.available[1] = 20;
    mixed.freeSeats[0] = 0;
    mixed.freeSeats[1] = 0;
    CHECK(!bg::BgPlanAutonomousSeed(mixed).seed);
    mixed.freeSeats[0] = 2;
    mixed.freeSeats[1] = 4;
    plan = bg::BgPlanAutonomousSeed(mixed);
    CHECK(plan.seed);
    CHECK(plan.side[0] == 2 && plan.side[1] == 4);

    // Seeds already waiting cannot start when the cap no longer pays even their remaining floor: the plan says so, so the caller
    // releases them; with no held bots the same cap pays both minimums again.
    bg::BgAutonomousSeedFacts waiting = Wsg();
    waiting.minimum = 10;
    waiting.target = 11;
    waiting.held[0] = 4;
    waiting.held[1] = 4;
    waiting.available[0] = 20;
    waiting.available[1] = 20;
    waiting.opening = true;
    waiting.budget = 11;
    plan = bg::BgPlanAutonomousSeed(waiting);
    CHECK(!plan.seed);
    CHECK(plan.budgetShort);
    waiting.held[0] = 0;
    waiting.held[1] = 0;
    waiting.budget = 20;
    plan = bg::BgPlanAutonomousSeed(waiting);
    CHECK(plan.seed && plan.side[0] == 10 && plan.side[1] == 10);

    // A queued seed opens a new bot-only match only while the seeder's own budget has room for one more.
    CHECK(bg::BgSeedMayOpen(0, 0, 1));
    CHECK(!bg::BgSeedMayOpen(1, 0, 1));
    CHECK(!bg::BgSeedMayOpen(0, 1, 1));
    CHECK(bg::BgSeedMayOpen(1, 0, 2));
    CHECK(bg::BgSeedMayOpen(0, 1, 2));
    CHECK(!bg::BgSeedMayOpen(1, 1, 2));
    CHECK(!bg::BgSeedMayOpen(2, 0, 2));

    // A commanded bot is never picked: its facts refuse it (Bound), and a queued, inside, run-bound, out-of-bracket or capped bot
    // is refused the same way before the seeder's available count sees it.
    bg::BgQueueFacts bot = FreeBot();
    CHECK(bg::BgQueueEligible(bot));
    bot.free = false;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::Bound);
    CHECK(!bg::BgQueueEligible(bot));
    // A hired companion has no pool record at all, and a hire is bound to its master: both refusals keep it out.
    bot = FreeBot();
    bot.pool = false;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::NotPool);
    CHECK(!bg::BgQueueEligible(bot));
    bot = FreeBot();
    bot.inQueue = true;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::InQueue);
    bot = FreeBot();
    bot.inBattleground = true;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::InBattleground);
    bot = FreeBot();
    bot.inRun = true;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::InRun);
    bot = FreeBot();
    bot.inBracket = false;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::OutOfBracket);
    bot = FreeBot();
    bot.deserter = true;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::Deserter);
    bot = FreeBot();
    bot.caps.instancesWithBots = 2;
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::MaxInstances);
    bot.caps.ownBucketRunning = true;                   // the seeder's running match: a top-up creates no instance
    CHECK(bg::BgQueueEligible(bot));
    bot.caps.botsInBattlegrounds = 51;                  // the shared bot cap still applies
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::MaxBots);
    bot = FreeBot();
    bot.caps.instancesWithBots = 2;
    bot.caps.ownBucketCounted = true;                   // the bucket's own queued reservation (the human fill's bucket)
    CHECK(bg::BgQueueEligible(bot));
    bot.caps.botsInBattlegrounds = 50;                  // at the cap, not over it
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::MaxBots);
    bot = FreeBot();
    bot.caps.maxInstances = 0;                          // Bg.MaxInstancesWithBots 0 turns the fill off
    CHECK(bg::BgQueueRefusalOf(bot) == bg::BgRefusal::MaxInstances);

    // A bot the seeder queued accepts its own bot-only match without a human; a human-fill bot still waits for one and declines
    // at the window. An unusable bot declines either way.
    CHECK(bg::BgHumanEntryInviteAnswer(true, false, true, false, true) == bg::BgInviteReply::Accept);
    CHECK(bg::BgHumanEntryInviteAnswer(true, false, true, true, true) == bg::BgInviteReply::Accept);
    CHECK(bg::BgHumanEntryInviteAnswer(true, false, false, false, true) == bg::BgInviteReply::Wait);
    CHECK(bg::BgHumanEntryInviteAnswer(true, false, true, false, false) == bg::BgInviteReply::Wait);
    CHECK(bg::BgHumanEntryInviteAnswer(true, false, true, true, false) == bg::BgInviteReply::Decline);
    CHECK(bg::BgHumanEntryInviteAnswer(false, false, true, false, true) == bg::BgInviteReply::Decline);
    CHECK(bg::BgHumanEntryInviteAnswer(false, true, true, false, true) == bg::BgInviteReply::Decline);

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
