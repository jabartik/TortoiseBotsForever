// Standalone test of who may `.bot summon` which bot, and with which of the owner dials (#842):
// forever/src/host/player/TbPlayerAuthPure.h (InCallersOwnParty, DecideSummon, SummonStampCaller) and
// behavior/SummonConditionPolicy.h (SummonDialsFor, PlanSummon), composed the way HandleSummon (TbPlayerCmd.cpp) composes them.
//   g++ -std=c++17 -O1 -Wall -Wextra -pthread -I forever/src -I . forever/tools/test_summon_authority.cpp -o /tmp/tsa && /tmp/tsa
// Run by forever/tools/test_summon_party_wiring.py (also against mutants of both headers).
#include "host/player/TbPlayerAuthPure.h"
#include "behavior/SummonConditionPolicy.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <utility>

namespace p = TortoiseBots::player;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
constexpr p::Caller Bob{false, 42, 100};          // owns an alt, hired a companion
constexpr p::Caller BobOtherChar{false, 42, 101}; // another character of Bob's Battle.net account
constexpr p::Caller Alice{false, 43, 200};        // a pickup player in Bob's party
constexpr p::Caller Gm{true, 44, 300};

p::BotFacts BobsAlt()        { p::BotFacts f; f.isBot = true; f.account = 0; f.master = 100; return f; }   // as Alice reads it
p::BotFacts BobsHire()       { p::BotFacts f; f.isBot = true; f.master = 100; f.hirer = 100; return f; }
p::BotFacts PoolBot()        { p::BotFacts f; f.isBot = true; f.master = 0; f.poolUnowned = true; return f; }   // no master
p::BotFacts BobsPoolBot()    { p::BotFacts f = PoolBot(); f.master = 100; return f; }                         // a pool bot Bob invited

// HandleSummon's wait: one stamp per caller and bot (SummonStamps, TbPlayerCmd.cpp).
std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint64_t> g_stamps;
constexpr std::uint32_t kCooldownS = 300;

// HandleSummon's gate in its order: the right, then the caller's own wait; stamps a summon that goes ahead.
std::string Summon(p::Caller const& caller, p::BotFacts const& bot, std::uint64_t botGuid, bool inParty, std::uint64_t nowMs)
{
    p::SummonRight const right = p::DecideSummon(caller, bot, inParty);
    if (right.verdict != p::Verdict::Allowed)
        return p::CodeOf(right.verdict);
    auto const it = g_stamps.find({ p::SummonStampCaller(caller), botGuid });
    std::uint32_t left = 0;
    if (p::SummonCooldownLeft(nowMs, it == g_stamps.end() ? 0 : it->second, kCooldownS, caller.gm, left))
        return "on-cooldown";
    g_stamps[{ p::SummonStampCaller(caller), botGuid }] = nowMs;
    return "";
}
} // namespace

int main()
{
    // case: party_member_never_reaches_another_players_alt_or_hire (review point 1)
    {
        CHECK(p::DecideSummon(Alice, BobsAlt(), true).verdict == p::Verdict::NotYours);
        CHECK(p::DecideSummon(Alice, BobsHire(), true).verdict == p::Verdict::NotYours);
        // The same bots with no master recorded: the party still never reaches them.
        p::BotFacts altNoMaster = BobsAlt();
        altNoMaster.master = 0;
        CHECK(p::DecideSummon(Alice, altNoMaster, true).verdict == p::Verdict::NotYours);
        p::BotFacts hireNoMaster = BobsHire();
        hireNoMaster.master = 0;
        hireNoMaster.poolUnowned = true;
        CHECK(p::DecideSummon(Alice, hireNoMaster, true).verdict == p::Verdict::NotYours);
        // A hire flagged unowned by mistake still has a hirer: the party never reaches it.
        p::BotFacts hire = BobsHire();
        hire.poolUnowned = true;
        CHECK(p::DecideSummon(Alice, hire, true).verdict == p::Verdict::NotYours);
        // The owner, the hirer and a GM keep their way in, in the party or not.
        p::BotFacts own = BobsAlt();
        own.account = 42;
        CHECK(p::DecideSummon(Bob, own, false).verdict == p::Verdict::Allowed);
        CHECK(p::DecideSummon(Bob, BobsHire(), false).verdict == p::Verdict::Allowed);
        CHECK(p::DecideSummon(Gm, BobsAlt(), false).verdict == p::Verdict::Allowed);
    }

    // case: party_member_reaches_a_world_bot_nobody_owns
    {
        p::SummonRight const right = p::DecideSummon(Alice, PoolBot(), true);
        CHECK(right.verdict == p::Verdict::Allowed);
        CHECK(!right.ownRights);
        CHECK(p::DecideSummon(Alice, PoolBot(), false).verdict == p::Verdict::NotYours);   // outside her party: no
        // A pool bot another player invited (bound to Bob) is Bob's companion: Alice's party membership never reaches it; Bob still does.
        CHECK(p::DecideSummon(Alice, BobsPoolBot(), true).verdict == p::Verdict::NotYours);
        CHECK(p::DecideSummon(Bob, BobsPoolBot(), true).verdict == p::Verdict::Allowed);
        p::BotFacts alices = PoolBot();
        alices.master = 200;
        CHECK(p::DecideSummon(Alice, alices, true).verdict == p::Verdict::Allowed);
        p::BotFacts inRun = PoolBot();
        inRun.inRun = true;
        CHECK(p::DecideSummon(Alice, inRun, true).verdict == p::Verdict::InRun);            // a running run refuses everyone
        p::BotFacts notBot;
        CHECK(p::DecideSummon(Alice, notBot, true).verdict == p::Verdict::NotABot);
    }

    // case: your_party_in_a_raid_is_your_subgroup (review point 1: a raid is not "your party")
    {
        CHECK(p::InCallersOwnParty(true, false, false));    // a party: every member
        CHECK(p::InCallersOwnParty(true, true, true));      // a raid: your own subgroup
        CHECK(!p::InCallersOwnParty(true, true, false));    // another subgroup of the raid: not your party
        CHECK(!p::InCallersOwnParty(false, false, true));
        CHECK(p::DecideSummon(Alice, PoolBot(), p::InCallersOwnParty(true, true, false)).verdict == p::Verdict::NotYours);
    }

    // case: one_callers_summon_never_spends_anothers_wait (review point 2)
    {
        g_stamps.clear();
        p::BotFacts own = BobsAlt();
        own.account = 42;
        CHECK(Summon(Alice, PoolBot(), 700, true, 1000).empty());
        CHECK(Summon(Bob, PoolBot(), 700, true, 11000).empty());           // Alice's summon left Bob's wait alone
        CHECK(Summon(Alice, PoolBot(), 700, true, 21000) == "on-cooldown"); // her own wait holds
        CHECK(Summon(Bob, own, 500, false, 1000).empty());
        CHECK(Summon(BobOtherChar, own, 500, false, 2000) == "on-cooldown"); // one Battle.net account shares one wait
        CHECK(Summon(Gm, own, 500, false, 3000).empty());                    // a GM is not held
        CHECK(Summon(Bob, own, 500, false, 1000 + kCooldownS * 1000).empty());
        // An account-less caller is keyed by its guid, and never collides with an account key.
        p::Caller const guidOnly{false, 0, 42};
        CHECK(p::SummonStampCaller(guidOnly) != p::SummonStampCaller(Bob));
        CHECK(p::SummonStampCaller(Bob) == p::SummonStampCaller(BobOtherChar));
        CHECK(p::SummonStampCaller(Bob) != p::SummonStampCaller(Alice));
    }

    // case: owner_dials_follow_the_callers_own_rights (review point 3)
    {
        TortoiseBots::SummonConditions dials;
        dials.allowInCombat = true;
        dials.allowBotDead = true;
        dials.revive = true;
        dials.repair = true;
        dials.allowMasterDead = true;
        TortoiseBots::SummonConditionFacts dead;
        dead.botAlive = false;
        TortoiseBots::SummonConditionFacts fight;
        fight.botInCombat = true;

        // Alice summons the pool bot in her party: no raise, no fight, no repair; her own side (a dead caller) is the command's.
        p::SummonRight const party = p::DecideSummon(Alice, PoolBot(), true);
        TortoiseBots::SummonConditions const forAlice = TortoiseBots::SummonDialsFor(dials, party.ownRights);
        CHECK(!TortoiseBots::PlanSummon(dead, forAlice).revive);
        CHECK(TortoiseBots::PlanSummon(dead, forAlice).gate == TortoiseBots::SummonGate::BotDead);
        CHECK(TortoiseBots::PlanSummon(fight, forAlice).gate == TortoiseBots::SummonGate::InCombat);
        CHECK(!TortoiseBots::PlanSummon(TortoiseBots::SummonConditionFacts(), forAlice).repair);
        CHECK(!forAlice.revive && !forAlice.allowBotDead && !forAlice.allowInCombat && !forAlice.repair);
        CHECK(forAlice.allowMasterDead);
        // `.bot revive` refuses her the same bot: the two answers agree.
        CHECK(p::DecideOwnerOrHirer(Alice, PoolBot()) != p::Verdict::Allowed);

        // Bob summons his own hire: the dials stand.
        p::SummonRight const own = p::DecideSummon(Bob, BobsHire(), false);
        CHECK(own.ownRights);
        TortoiseBots::SummonConditions const forBob = TortoiseBots::SummonDialsFor(dials, own.ownRights);
        CHECK(TortoiseBots::PlanSummon(dead, forBob).revive);
        CHECK(TortoiseBots::PlanSummon(fight, forBob).allowed());
        CHECK(TortoiseBots::PlanSummon(TortoiseBots::SummonConditionFacts(), forBob).repair);
        CHECK(p::SummonRight{}.verdict == p::Verdict::NotYours && !p::SummonRight{}.ownRights);   // fail closed
    }

    // A bot fighting alone far from its owner comes on a second ask a minute later, and never out of a real fight.
    // The minute counts from the first ask of this player for this bot in this fight, whatever its foes do; it ends
    // when the bot leaves combat or 3 minutes pass without an ask.
    {
        CHECK(p::kLoneFightFarYd == 60.0f);
        p::LoneFight lone;
        lone.ownRights = lone.botInCombat = lone.farOff = true;
        p::LoneFightMinute minute;
        std::uint32_t left = 0;
        CHECK(p::DecideLoneFight(lone, 1000, minute, left) == p::LoneFightVerdict::Wait && left == 60);
        CHECK(minute.sinceMs == 1000 && minute.lastAskMs == 1000);
        CHECK(p::DecideLoneFight(lone, 31000, minute, left) == p::LoneFightVerdict::Wait && left == 30);
        CHECK(minute.sinceMs == 1000 && minute.lastAskMs == 31000);
        CHECK(p::DecideLoneFight(lone, 61000, minute, left) == p::LoneFightVerdict::Come &&
            minute.sinceMs == 1000 && minute.lastAskMs == 61000);
        // A come that did not start a summon leaves the minute for the next ask.
        CHECK(p::DecideLoneFight(lone, 120000, minute, left) == p::LoneFightVerdict::Come);

        // Three minutes with no ask end the minute: the next ask starts a new one.
        minute = { 1000, 1000 };
        CHECK(p::DecideLoneFight(lone, 400000, minute, left) == p::LoneFightVerdict::Wait && left == 60 && minute.sinceMs == 400000);

        // A 200 s gap with no ask forgets the minute: the gap is measured from the last ask.
        minute = { 1000, 1000 };
        CHECK(p::DecideLoneFight(lone, 201000, minute, left) == p::LoneFightVerdict::Wait && left == 60 && minute.sinceMs == 201000);

        // Asks every 60 s for five minutes stay the same minute, even when a protection refuses them.
        {
            p::LoneFight held = lone;
            held.callerInCombat = true;
            minute = {};
            for (std::uint64_t t = 0; t <= 300000; t += 60000)
                CHECK(p::DecideLoneFight(held, 1000 + t, minute, left) == p::LoneFightVerdict::No);
            CHECK(minute.sinceMs == 1000 && minute.lastAskMs == 301000);
            CHECK(p::DecideLoneFight(lone, 331000, minute, left) == p::LoneFightVerdict::Come &&
                minute.sinceMs == 1000 && minute.lastAskMs == 331000);
        }

        // The bot leaving combat ends the minute even on an ask inside the old minute.
        minute = { 1000, 1000 };
        p::LoneFight out = lone;
        out.botInCombat = false;
        CHECK(p::DecideLoneFight(out, 31000, minute, left) == p::LoneFightVerdict::No &&
            minute.sinceMs == 0 && minute.lastAskMs == 0);
        CHECK(p::DecideLoneFight(lone, 32000, minute, left) == p::LoneFightVerdict::Wait && left == 60);

        // Present protections still refuse, and they do not restart the minute.
        for (bool p::LoneFight::*held : { &p::LoneFight::callerInCombat, &p::LoneFight::otherInCombat, &p::LoneFight::bossOrPlayer,
                                         &p::LoneFight::inDuel, &p::LoneFight::inInstance })
        {
            p::LoneFight real = lone;
            real.*held = true;
            minute = { 1000, 1000 };
            CHECK(p::DecideLoneFight(real, 31000, minute, left) == p::LoneFightVerdict::No && minute.sinceMs == 1000);
            real.*held = false;
            CHECK(p::DecideLoneFight(real, 61000, minute, left) == p::LoneFightVerdict::Come);
        }
        for (bool p::LoneFight::*needed : { &p::LoneFight::ownRights, &p::LoneFight::farOff })
        {
            p::LoneFight other = lone;
            other.*needed = false;
            minute = { 1000, 1000 };
            CHECK(p::DecideLoneFight(other, 31000, minute, left) == p::LoneFightVerdict::No && minute.sinceMs == 1000);
        }
    }

    // The ask table: leaving combat erases the bot's ask, so the next fight starts its own minute without an id.
    {
        p::LoneFight lone;
        lone.ownRights = lone.botInCombat = lone.farOff = true;
        p::LoneAskTable table;
        p::LoneAskTable::Key const key{ 42, 7 };
        std::uint32_t left = 0;
        CHECK(table.Empty());
        p::LoneAsk ask;
        ask.botGuid = 7;
        CHECK(p::DecideLoneFight(lone, 1000, ask.minute, left) == p::LoneFightVerdict::Wait && left == 60);
        table.Put(key, ask);
        CHECK(!table.Empty());
        CHECK(table.Get(key).minute.sinceMs == 1000 && table.Get(key).minute.lastAskMs == 1000);

        // Leaving combat erases the ask: the next fight starts a new minute, not the old one.
        table.EraseBot(7);
        CHECK(table.Empty());
        p::LoneAsk fresh = table.Get(key);
        CHECK(fresh.botGuid == 0 && fresh.minute.sinceMs == 0 && fresh.minute.lastAskMs == 0);
        fresh.botGuid = 7;
        CHECK(p::DecideLoneFight(lone, 61000, fresh.minute, left) == p::LoneFightVerdict::Wait && left == 60 &&
            fresh.minute.sinceMs == 61000 && fresh.minute.lastAskMs == 61000);

        // Another bot's ask stays when one bot leaves combat; a caller's key is its own.
        table.Put(key, fresh);
        p::LoneAskTable::Key const other{ 42, 8 };
        p::LoneAsk otherAsk;
        otherAsk.botGuid = 8;
        otherAsk.minute = { 2000, 2000 };
        table.Put(other, otherAsk);
        table.EraseBot(7);
        CHECK(table.Get(key).minute.sinceMs == 0 && table.Get(other).minute.sinceMs == 2000);
        table.Erase(other);
        CHECK(table.Empty());

        // A tick's snapshot erases only the minute it saw; an ask restarted meanwhile stays.
        table.Put(key, fresh);
        p::LoneAsk const seen = table.Get(key);
        p::LoneAsk newer = seen;
        newer.minute = { 9000, 9000 };
        table.Put(key, newer);
        table.EraseIf(key, seen.minute);
        CHECK(table.Get(key).minute.sinceMs == 9000);
        table.EraseIf(key, newer.minute);
        CHECK(table.Empty());
    }

    // Asks from two threads (the command and the map-thread hooks run concurrently in the server):
    // the table's one mutex makes every read, write, snapshot and erase whole.
    {
        p::LoneAskTable table;
        std::atomic<int> errors{ 0 };
        auto work = [&table, &errors](std::uint64_t caller, int rounds)
        {
            for (int i = 0; i < rounds; ++i)
            {
                std::uint64_t const bot = 100 + static_cast<std::uint64_t>(i % 4);
                p::LoneAskTable::Key const key{ caller, bot };
                p::LoneAsk ask;
                ask.botGuid = bot;
                ask.minute.sinceMs = static_cast<std::uint64_t>(i + 1);
                ask.minute.lastAskMs = ask.minute.sinceMs;
                table.Put(key, ask);
                p::LoneAsk const got = table.Get(key);
                if (got.botGuid != 0 && got.botGuid != bot)
                    ++errors;
                if (i % 5 == 0)
                    table.EraseBot(bot);
                for (auto const& [snapKey, snapAsk] : table.Snapshot())
                    if (snapAsk.botGuid != snapKey.second)
                        ++errors;
                if (i % 7 == 0)
                    table.Erase(key);
            }
        };
        std::thread first(work, 42, 2000);
        std::thread second(work, 43, 2000);
        first.join();
        second.join();
        table.EraseBot(100);
        table.EraseBot(101);
        table.EraseBot(102);
        table.EraseBot(103);
        CHECK(table.Empty());
        CHECK(errors.load() == 0);
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
