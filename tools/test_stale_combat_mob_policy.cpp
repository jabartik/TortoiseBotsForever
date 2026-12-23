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

    // The party's own attack keeps it too (a rift, a pylon, an egg, a raid object): the clock starts again while anybody hits it.
    // The bot's clock as PlayerbotAI keeps it: it runs only while the mob is a candidate. When the mob goes home, 0 = it stays.
    auto const play = [](StaleCombatMobFacts m, std::uint32_t hitMs, std::uint32_t totalMs)
    {
        std::uint32_t since = 0;
        bool running = false;
        for (std::uint32_t now = kStaleCombatCheckMs; now <= totalMs; now += kStaleCombatCheckMs)
        {
            m.partyAttacksIt = now <= hitMs;
            if (!StaleCombatMobCandidate(m))
            {
                running = false;
                continue;
            }
            if (!running)
                since = now;
            running = true;
            m.msWithoutVictim = now - since;
            if (StaleCombatMobEvades(m))
                return now;
        }
        return std::uint32_t(0);
    };
    StaleCombatMobFacts rift;
    rift.alive = true; rift.inCombat = true; rift.passive = true; rift.scripted = true; rift.partyNear = true;
    CHECK(play(rift, 100000, 100000) == 0);                                                     // attacked for 100 s: it stays
    CHECK(play(rift, 100000, 300000) == 100000 + kStaleCombatCheckMs + kStaleScriptedQuietMs);  // stopped 90 s ago: home
    // 40 members and one of them attacks: it stays.
    StaleCombatMobFacts raid = rift;
    raid.msWithoutVictim = 600000;
    for (int i = 0; i < 40; ++i)
        StaleCombatMobNoteMember(raid, false, i == 31);
    CHECK(raid.partyAttacksIt && !raid.partyAttacked);
    CHECK(!StaleCombatMobCandidate(raid) && !StaleCombatMobEvades(raid));
    // Only the scripted passive creature: an unscripted mob nobody can reach goes home however hard the party tries.
    raid.scripted = false;        CHECK(StaleCombatMobEvades(raid));

    // A training dummy in use never has a victim: sent home every 10 s, a dummy fight lost its debuffs and targets.
    StaleCombatMobFacts d;
    d.alive = true; d.inCombat = true; d.passive = true; d.msWithoutVictim = 300000; d.dummyInUse = true;
    CHECK(!StaleCombatMobCandidate(d) && !StaleCombatMobEvades(d));
    d.dummyInUse = false;         CHECK(StaleCombatMobEvades(d));                              // left behind: rest again
    std::printf("PASS: %d stale-combat-mob checks\n", checks);
    return 0;
}
