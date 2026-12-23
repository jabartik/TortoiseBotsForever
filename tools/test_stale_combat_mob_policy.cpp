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
    std::printf("PASS: %d stale-combat-mob checks\n", checks);
    return 0;
}
