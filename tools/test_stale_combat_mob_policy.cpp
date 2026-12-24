#include "../ai/playerbot/policy/combat/StaleCombatHitLog.h"
#include "../ai/playerbot/policy/combat/StaleCombatMobPolicy.h"

#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ai;
    StaleCombatMobFacts f;
    f.alive = true; f.inCombat = true; f.msWithoutVictim = kStaleCombatMobMs;
    CHECK(StaleCombatMobEvades(f));                 // the BFD Threshfin: in combat, no victim, 10 s
    f.msWithoutVictim = kStaleCombatMobMs - 1;
    CHECK(!StaleCombatMobEvades(f) && StaleCombatMobCandidate(f));
    f.msWithoutVictim = 60000;
    f.hasVictim = true;        CHECK(!StaleCombatMobEvades(f)); f.hasVictim = false;
    f.crowdControlled = true;  CHECK(!StaleCombatMobEvades(f)); f.crowdControlled = false;
    f.boss = true;             CHECK(!StaleCombatMobEvades(f)); f.boss = false;
    f.immuneToPc = true;       CHECK(!StaleCombatMobEvades(f)); f.immuneToPc = false;
    f.evading = true;          CHECK(!StaleCombatMobEvades(f)); f.evading = false;
    f.inCombat = false;        CHECK(!StaleCombatMobEvades(f)); f.inCombat = true;
    f.alive = false;           CHECK(!StaleCombatMobEvades(f)); f.alive = true;
    CHECK(StaleCombatMobEvades(f));

    // #1265, Razorfen Kraul step 119: a mob that runs for help has no victim on purpose. At 12 s it stays, and it is no
    // candidate, so the bot drops its clock and starts it again when the flight ends.
    f.msWithoutVictim = 12000; f.fleeing = true; f.passive = true; f.searchedAssistance = true;
    CHECK(!StaleCombatMobEvades(f));
    CHECK(!StaleCombatMobCandidate(f));
    f.fleeing = false;
    // Stranded (the flight was cut off, so nothing sets it aggressive again): it goes home, and aggressive.
    CHECK(StaleCombatMobEvades(f));
    CHECK(StaleCombatMobRestoresReact(f));
    f.searchedAssistance = false; CHECK(!StaleCombatMobRestoresReact(f));   // passive by its own nature or script
    f.searchedAssistance = true; f.passive = false; CHECK(!StaleCombatMobRestoresReact(f));

    // #1265, Blackmaw Hold step 297: the Unbound Spirit is passive by its script and never has a victim. Sent home, its
    // event starts over every 13 s and never ends.
    StaleCombatMobFacts s;
    s.alive = true; s.inCombat = true; s.msWithoutVictim = 60000;
    s.passive = true; s.scripted = true; s.partyNear = true;
    CHECK(!StaleCombatMobEvades(s));
    s.searchedAssistance = true;  CHECK(StaleCombatMobEvades(s)); s.searchedAssistance = false; // a stranded fleer
    s.scripted = false;           CHECK(StaleCombatMobEvades(s)); s.scripted = true;           // passive by nature
    s.passive = false;            CHECK(StaleCombatMobEvades(s)); s.passive = true;            // scripted, but it fights
    s.partyNear = false;          CHECK(StaleCombatMobEvades(s));                              // the party walked away
    s.partyNear = true;
    // Not for ever: when nothing else attacks the party for 90 s, it is sent home after all, so the party can rest.
    s.msWithoutVictim = kStaleScriptedQuietMs - 1;
    CHECK(StaleCombatMobCandidate(s) && !StaleCombatMobEvades(s));
    s.msWithoutVictim = kStaleScriptedQuietMs;
    CHECK(StaleCombatMobEvades(s));
    // Its waves attack the party: no clock runs, so Blackmaw Hold's ritual (under 4 minutes) always ends by itself.
    s.partyAttacked = true;
    CHECK(!StaleCombatMobCandidate(s) && !StaleCombatMobEvades(s));
    // Only for the scripted passive creature near the party: everything else is judged as before.
    s.scripted = false;           CHECK(StaleCombatMobEvades(s));

    // Something happened to it since the last look: the clock starts again. The bot's look as PlayerbotAI makes it, every 2 s,
    // with the hits the damage hook counted in between. Returns when the mob is sent home, 0 = it stays.
    auto const play = [](StaleCombatMobFacts m, std::uint32_t hitEveryMs, std::uint32_t hitUntilMs, std::uint32_t totalMs)
    {
        StaleHitLog log;
        StaleCombatLook look;
        for (std::uint32_t now = 1; now <= totalMs; ++now)
        {
            if (hitEveryMs && now % hitEveryMs == 0 && now <= hitUntilMs)
                log.Note(7, 42);
            if (now % kStaleCombatCheckMs)
                continue;
            m.hitSinceLastLook = false;
            m.msWithoutVictim = 0;
            StaleCombatLookAgain(m, look, log.Watch(7, 42, now), now);
            if (StaleCombatMobEvades(m))
                return now;
        }
        return std::uint32_t(0);
    };
    StaleCombatMobFacts rift;   // a quest rift, a pylon, an egg: scripted and passive, the party near
    rift.alive = true; rift.inCombat = true; rift.passive = true; rift.scripted = true; rift.partyNear = true;
    CHECK(play(rift, 100000, 0, 100000) == 92000);                  // nobody hits it: home 90 s after the first look
    CHECK(play(rift, 30000, 300000, 300000) == 0);                  // an instant spell between two looks, now and then: it stays
    std::uint32_t const stopped = play(rift, 3000, 100000, 300000); // hit for 100 s, then left alone
    CHECK(stopped >= 100000 + kStaleScriptedQuietMs && stopped <= 100000 + kStaleScriptedQuietMs + 2 * kStaleCombatCheckMs);
    // A training dummy in use: no script threshold needed, a cast or a tick every few seconds keeps it, 10 s after the last
    // one the party can rest again. Area damage BY a creature without a victim is a hit of its own the same way.
    StaleCombatMobFacts dummy;
    dummy.alive = true; dummy.inCombat = true; dummy.passive = true;
    CHECK(play(dummy, 3500, 120000, 120000) == 0);
    std::uint32_t const left = play(dummy, 3500, 60000, 200000);
    CHECK(left >= 59500 + kStaleCombatMobMs && left <= 60000 + kStaleCombatMobMs + 2 * kStaleCombatCheckMs);
    // The script's waves attack the party (not a hit on the creature): no clock either.
    StaleCombatMobFacts waves = rift;
    waves.partyAttacked = true;
    CHECK(play(waves, 100000, 0, 300000) == 0);

    // The log: hits of a creature nobody looks at are not kept, instances are apart, and the hook's gate closes by itself.
    StaleHitLog log;
    CHECK(!log.Watching(1000));
    log.Note(1, 5);
    CHECK(log.Watch(1, 5, 1000) == 1000); // a new entry counts from its birth
    CHECK(log.Watching(1000) && log.Watching(1000 + kStaleHitWatchMs - 1) && !log.Watching(1000 + kStaleHitWatchMs));
    log.Note(1, 5); log.Note(2, 5); log.Note(1, 6);
    CHECK(log.Watch(1, 5, 3000) == 1001);
    CHECK(log.Watch(2, 5, 3000) == 3000 && log.Watch(1, 6, 3000) == 3000);
    CHECK(log.Watch(1, 5, 3000 + kStaleHitWatchMs + 1) == 3000 + kStaleHitWatchMs + 1); // forgotten, counted anew
    // A stall longer than the watch: the fresh hit goes with the entry, and the clock starts again, not on.
    {
        StaleHitLog stalled;
        StaleCombatLook look;
        StaleCombatMobFacts m = rift;
        StaleCombatLookAgain(m, look, stalled.Watch(7, 42, 1000), 1000);
        stalled.Note(7, 42);
        std::uint32_t const later = 1000 + 3 * kStaleHitWatchMs;
        StaleCombatLookAgain(m, look, stalled.Watch(7, 42, later), later);
        CHECK(m.hitSinceLastLook && m.msWithoutVictim == 0);
    }
    std::printf("PASS: %d stale-combat-mob checks\n", checks);
    return 0;
}
