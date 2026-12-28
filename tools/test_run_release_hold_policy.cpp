// A dead bot whose dungeon run is active stays at its body (runtime/RunReleaseHold.h;
// SM-REVIVE-PATH-2026-10-23 fix 3). Scarlet Monastery r21-19z40e slot 7: the lead bot,
// a hired bot on the PlayerMaster lease, auto-released 9 s after it died while two
// party members still fought, and the core raised it at the Graveyard wing's door.
// The wiring into AutoReleaseSpiritAction::isUseful is pinned in
// tools/test_run_release_hold_wiring.py.
#include "../runtime/RunReleaseHold.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;
using namespace TortoiseBots::RunReleaseHold;

static bool s_answer = false;
static Player* s_asked = nullptr;
static bool FakeQuery(Player* bot)
{
    s_asked = bot;
    return s_answer;
}

// A bot that was raised and dies again later in the dungeon lies as long as at its first death. The rule runs only while he
// is dead: before, the clock of the first death ran on, and 305 s after it the second body released at once.
static void TestASecondDeathStartsItsOwnClock()
{
    DeathClock death;
    WipeClock wipe;
    CHECK(death.Observe(1000, 1));
    CHECK(!death.Observe(3000, 1));
    CHECK(death.DeadMs(13000) == 12000);
    wipe.Tick(13000, true, false, false, false);   // the wipe latched in the first death
    // Raised at 13 s, dead again at 400 s: nothing ran in between.
    CHECK(death.Observe(400000, 2));
    wipe.Reset();                                  // what the action does on a new death
    CHECK(death.DeadMs(400000) == 0);
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, death.DeadMs(402000), false,
        false, wipe.Tick(402000, false, false, true, false), wipe.Complete(), false, false) == AutoRelease::Wait);
    // The same death released at 300 s with nobody on the way, as before.
    CHECK(!death.Observe(700000, 2));
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, death.DeadMs(700000), false,
        false, 0, false, false, false) == AutoRelease::Release);
    // Seen alive (Reset) and dead again under the same number: the clock starts anew too.
    death.Reset();
    CHECK(!death.Observe(900000, 2));
    CHECK(death.DeadMs(900500) == 500);
}

// A raise cast seen when the bot would release holds it at most 15 s from the first held tick.
static void TestRaiseCastWaitIsBounded()
{
    RaiseCastHold hold;
    CHECK(!hold.Hold(false, 1000));
    CHECK(hold.Hold(true, 2000));
    CHECK(hold.Hold(true, 16999));
    CHECK(!hold.Hold(true, 17000));
    CHECK(!hold.Hold(false, 18000));
    hold.Reset();
    CHECK(hold.Hold(true, 19000));
    CHECK(!hold.Hold(true, 34000));
}

static void TestCrewReleaseOutsideInstances()
{
    CHECK(Decide(BotActivity::Dungeon, false, true, false, false) == AutoRelease::Stock);
    CHECK(Decide(BotActivity::Dungeon, false, false, true, false) == AutoRelease::Stock);
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::PlayerMaster, true, false, false, false) == AutoRelease::Wait); // a bound run bot is unchanged
}

// Recorded Zul'Farrak wipe: the healer released first at the entrance, the player dies at 9 s
// (complete wipe), releases at 29 s (the crew releases then), and is back inside at 81 s; the
// 60 s after the wipe is the fallback when the player has not released yet.
static void TestRecordedWipeReleasesWhenThePlayerReturns()
{
    WipeClock wipe;
    CHECK(wipe.Tick(9000, true, false, false, false) == 0);
    CHECK(wipe.Complete());
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, false, 20000,
        true, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, false, 20000,
        true, true, false) == AutoRelease::Release);
}

int main()
{
    Player* const bot = reinterpret_cast<Player*>(0x1000); // never dereferenced

    // No run leader registered (the module without it, Sagiroth's dev): never held.
    CHECK(!HeldByRun(bot)); // the default, before anything registered
    Register(nullptr);
    CHECK(!HeldByRun(bot));
    CHECK(Decide(BotActivity::PlayerMaster, HeldByRun(bot), false, false, false) == AutoRelease::Stock);

    // The run leader answers: held while its run is active, not after.
    Register(&FakeQuery);
    s_answer = true;
    CHECK(HeldByRun(bot));
    CHECK(s_asked == bot);
    CHECK(!HeldByRun(nullptr)); // no bot: the query is not asked
    s_answer = false;           // the run ended, was stopped, unbound or hit its time limit
    CHECK(!HeldByRun(bot));

    // A hired run bot (PlayerMaster lease) of an active run waits, fight or not, rezzer or not:
    // the run leader's regroup (a resurrection in the party, then `revive party`) releases it.
    CHECK(Decide(BotActivity::PlayerMaster, true, false, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::PlayerMaster, true, true, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::PlayerMaster, true, false, true, false) == AutoRelease::Wait);
    // ... and once its run is over the stock rules decide again (the release works again).
    CHECK(Decide(BotActivity::PlayerMaster, false, false, false, false) == AutoRelease::Stock);
    CHECK(Decide(BotActivity::PlayerMaster, false, true, true, false) == AutoRelease::Stock);

    // The Dungeon lease keeps its own gate inside an instance: wait while a rezzer
    // lives or the crew fights. Outside an instance the stock rules decide.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, false, true, true) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true) == AutoRelease::Release);
    // #1265: a run that holds its dead keeps them on every dead-engine tick, with no rezzer and no fight left.
    for (int tick = 0; tick < 5; ++tick)
        CHECK(Decide(BotActivity::Dungeon, true, false, false, true) == AutoRelease::Wait);

    TestCrewReleaseOutsideInstances();
    TestASecondDeathStartsItsOwnClock();
    TestRecordedWipeReleasesWhenThePlayerReturns();
    TestRaiseCastWaitIsBounded();

    // Random bots and every other lease are not changed, even if a query said "held".
    for (BotActivity other : {BotActivity::Idle, BotActivity::Grinding, BotActivity::Trading,
                              BotActivity::LftQueued, BotActivity::BgQueued})
    {
        CHECK(Decide(other, true, false, false, false) == AutoRelease::Stock);
        CHECK(Decide(other, false, true, true, false) == AutoRelease::Stock);
    }

    // #1272: a bot whose living player master is on its dungeon/raid map waits only while someone alive there can
    // resurrect (player knows Redemption, or a healer bot); a player without one, or a wipe, lets it release.
    CHECK(PlayerMasterInstanceRelease(true) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(false) == AutoRelease::Release);
    // #1296: a fight still on holds the release (a release revives at once inside a dungeon)
    CHECK(PlayerMasterInstanceRelease(false, true) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(true, true) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(false, false) == AutoRelease::Release);

    // Player-led five-man party: the total time dead releases the body after 300 s,
    // whatever fights, unless the raiser is on the way.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 299999, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 300000, false) == AutoRelease::Release);
    CHECK(Decide(BotActivity::Dungeon, false, true, true, true, true, 300000, false) == AutoRelease::Release);
    CHECK(Decide(BotActivity::Dungeon, false, true, true, true, true, 300000, true) == AutoRelease::Wait);
    // Not a player-led party (bots alone, a raid or a run): unchanged, no bound.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, false, 300000, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::PlayerMaster, false, true, false, true, true, 300000, false) == AutoRelease::Release);
    // R2: with nobody able to raise and no fight, a dead player's body holds the crew 60 s
    // so everyone releases together; at 60 s, or as soon as he releases or is alive, they release.
    CHECK(PlayerMasterInstanceRelease(false, false, true, 0) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(false, false, true, 59000) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(false, false, true, 60000) == AutoRelease::Release);
    CHECK(PlayerMasterInstanceRelease(false, false, false, 0) == AutoRelease::Release);
    // A living member who knows the raise spell still counts as a raiser when the player is the
    // body and the 60 s wipe clock ends (the healer had no mana for 60 s and did not get any).
    CHECK(PlayerMasterInstanceRelease(true, false, true, 60000) == AutoRelease::Release);
    CHECK(PlayerMasterInstanceRelease(true, false, true, 59000) == AutoRelease::Wait);
    CHECK(PlayerMasterInstanceRelease(true, false, true, 60000, true) == AutoRelease::Wait); // the player said wait/stay
    // The same wipe wait reaches a Dungeon-lease crew through Decide; releasing together at 60 s.
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 59000, false, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 60000, false, false, false) == AutoRelease::Release);
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, false, 0, false, false, false) == AutoRelease::Release);

    // HIGH 1: a living raiser is a living member who KNOWS the spell (mana is asked only by the
    // wipe clock). Player alive, fight over, healer alive out of mana: each dead bot waits at its
    // body, one body or two in a row, and stays waiting after the drink until raised.
    for (int body = 0; body < 2; ++body)
    {
        WipeClock alive;
        for (std::uint32_t t : { 1000u, 61000u, 299000u })
        {
            // The bot passes crewCanCastNow false with the player alive, and the clock stays off.
            std::uint32_t const wipeMs = alive.Tick(t, false, false, false, false);
            CHECK(wipeMs == 0);
            CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, t - 1000, false,
                false, wipeMs, alive.Complete(), false, false) == AutoRelease::Wait);
            CHECK(PlayerMasterInstanceRelease(true, false, false, wipeMs) == AutoRelease::Wait);
        }
        // The healer drank and can cast now: still no release while the raise runs.
        CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false,
            false, 0, false, false, false) == AutoRelease::Wait);
    }
    // Player dead as the body, nobody fights, the only healer knows the spell but has no mana
    // (cannot cast now): the wipe clock runs and the dead release at 60 s.
    {
        WipeClock clock;
        std::uint32_t const startMs = 1000;
        CHECK(clock.Tick(startMs, false, true, false, false) == 0);
        CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, true, 0,
            clock.Complete(), false, false) == AutoRelease::Wait);
        CHECK(PlayerMasterInstanceRelease(true, false, true, 0) == AutoRelease::Wait);
        std::uint32_t const wipeMs = clock.Tick(startMs + 60000, false, true, false, false);
        CHECK(wipeMs == 60000);
        CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 61000, false, true, wipeMs,
            clock.Complete(), false, false) == AutoRelease::Release);
        CHECK(PlayerMasterInstanceRelease(true, false, true, wipeMs) == AutoRelease::Release);
        // The same healer with the mana keeps the player's body waiting past 60 s.
        WipeClock full;
        for (std::uint32_t t : { 1000u, 61000u, 299000u })
        {
            CHECK(full.Tick(t, false, true, true, false) == 0);
            CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, t - 1000, false, true, 0,
                full.Complete(), false, false) == AutoRelease::Wait);
        }
        // A fight during those 60 s keeps the clock at 0.
        WipeClock fight;
        CHECK(fight.Tick(1000, false, true, false, true) == 0);
        CHECK(fight.Tick(61000, false, true, false, true) == 0);
    }
    // The only healer is dead: the player's body also ends at 60 s.
    {
        WipeClock clock;
        CHECK(clock.Tick(1000, false, true, false, false) == 0);
        CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 0,
            clock.Complete(), false, false) == AutoRelease::Wait);
        std::uint32_t const wipeMs = clock.Tick(61000, false, true, false, false);
        CHECK(wipeMs == 60000);
        CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 61000, false, true, wipeMs,
            clock.Complete(), false, false) == AutoRelease::Release);
        CHECK(PlayerMasterInstanceRelease(false, false, true, wipeMs) == AutoRelease::Release);
    }

    // MEDIUM A: the player lies dead as the body and one living bot cannot raise (no complete wipe).
    // The clock runs, so the dead release at 60 s, not the 300 s bound.
    {
        WipeClock clock;
        std::uint32_t const startMs = 1000;
        std::uint32_t wipeMs = clock.Tick(startMs, false, true, false, false);
        CHECK(wipeMs == 0);
        CHECK(!clock.Complete());
        CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 60000, false, true, wipeMs,
            clock.Complete(), false, false) == AutoRelease::Wait);
        wipeMs = clock.Tick(startMs + 60000, false, true, false, false);
        CHECK(wipeMs == 60000);
        CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 60000, false, true, wipeMs,
            clock.Complete(), false, false) == AutoRelease::Release);
        CHECK(PlayerMasterInstanceRelease(false, false, true, wipeMs) == AutoRelease::Release);
        // A living raiser or a fight clears the partial clock; only a complete wipe latches past them.
        CHECK(clock.Tick(startMs + 61000, false, true, false, false) == 61000);
        CHECK(clock.Tick(startMs + 62000, false, true, true, false) == 0);
        CHECK(clock.Tick(startMs + 63000, false, true, false, true) == 0);
    }
    {
        WipeClock wipe;
        CHECK(wipe.Tick(1000, true, false, false, false) == 0);
        CHECK(wipe.Complete());
        CHECK(wipe.Tick(61000, true, false, false, false) == 60000);
        CHECK(wipe.Tick(62000, false, false, true, false) == 61000); // a released raiser stands alive
        CHECK(wipe.Complete());
        wipe.Reset();
        CHECK(!wipe.Complete());
    }

    // Complete wipe: nobody waits for a raiser any more. A priest player who released first
    // stands alive at the entrance (livingRezzer true), but the wiped crew releases at once.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, false, 1000,
        true, true, false) == AutoRelease::Release);
    // A priest bot who released first is the living raiser too: the rest wait for the player
    // or the 60 s after the wipe, never for the released bot.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, true, 59000,
        true, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, true, 60000,
        true, false, false) == AutoRelease::Release);
    // Druid, shaman and paladin players/bots are the same: a released raiser never holds a wiped crew.
    for (char const* raiser : { "druid", "shaman", "paladin" })
    {
        (void)raiser;
        CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, false, 1000,
            true, true, false) == AutoRelease::Release);
        CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, true, 60000,
            true, false, false) == AutoRelease::Release);
    }
    // The player stays dead: the crew waits 60 s after the complete wipe, then releases.
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 59999,
        true, false, false) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 60000,
        true, false, false) == AutoRelease::Release);
    // Only a player who types that he is coming to raise them keeps the wait.
    CHECK(Decide(BotActivity::Dungeon, false, true, false, true, true, 1000, false, false, 1000,
        true, true, true) == AutoRelease::Wait);
    CHECK(Decide(BotActivity::Dungeon, false, false, false, true, true, 1000, false, true, 60000,
        true, false, true) == AutoRelease::Wait);

    Register(nullptr);
    std::cout << "run release hold policy: ok\n";
    return 0;
}
