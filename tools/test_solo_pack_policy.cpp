// #1317: a solo world bot in a pack. Pure rule table for ai/playerbot/policy/combat/SoloPackPolicy.h.
// Build: g++ -std=c++17 -I. tools/test_solo_pack_policy.cpp
#include "../ai/playerbot/policy/combat/SoloPackPolicy.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <cstdint>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static SoloPackFight Fight(int count, int levelDiff, int healthPct)
{
    SoloPackFight fight;
    for (int i = 0; i < count; ++i)
        SoloPackCount(fight, levelDiff, healthPct);
    return fight;
}

static bool Has(std::vector<char const*> const& list, char const* name)
{
    for (char const* entry : list)
        if (std::strcmp(entry, name) == 0)
            return true;
    return false;
}

int main()
{
    // Who the rule is for: only a bot on its own in the open world.
    //                        real player, real master, grouped, instanced
    CHECK(SoloPackBotApplies(false, false, false, false));
    CHECK(!SoloPackBotApplies(true, false, false, false));
    CHECK(!SoloPackBotApplies(false, true, false, false));
    CHECK(!SoloPackBotApplies(false, false, true, false));
    CHECK(!SoloPackBotApplies(false, false, false, true));

    // Grey mobs (10 or more levels below) are no part of the pack.
    CHECK(Fight(3, -10, 100).attackers == 0);
    CHECK(Fight(3, -9, 100).attackers == 3);
    SoloPackFight mixed;
    SoloPackCount(mixed, -3, 40);
    SoloPackCount(mixed, 2, 90);
    SoloPackCount(mixed, -1, 10);
    CHECK(mixed.attackers == 3 && mixed.maxLevelDiff == 2 && mixed.healthSum == 140);

    // Three or more: a pack at any health. Two: only below half health and at his level or above.
    struct PackRow { int count; int levelDiff; int mobHp; int botHp; bool threatened; };
    PackRow const packs[] = {
        { 1, 3, 100, 10, false },
        { 2, 0, 100, 100, false },
        { 2, 0, 100, 50, false },
        { 2, 0, 100, 49, true },
        { 2, 1, 100, 49, true },
        { 2, -1, 100, 20, false },
        { 3, -5, 100, 100, true },
        { 3, 0, 100, 100, true },
        // About to win: what is left of them is no more than what is left of him.
        { 3, 0, 30, 90, false },
        { 3, 0, 31, 90, true },
        { 2, 0, 20, 40, false },
    };
    for (PackRow const& row : packs)
        CHECK(SoloPackThreatened(Fight(row.count, row.levelDiff, row.mobHp), row.botHp) == row.threatened);

    // The health he flees at: more enemies and higher levels flee earlier, never at full health, never only at death's door.
    CHECK(SoloPackFleeHealthPct(2, 0) == 40);
    CHECK(SoloPackFleeHealthPct(3, 0) == 50);
    CHECK(SoloPackFleeHealthPct(4, 0) == 60);
    CHECK(SoloPackFleeHealthPct(3, 2) == 60);
    CHECK(SoloPackFleeHealthPct(3, -2) == 40);
    CHECK(SoloPackFleeHealthPct(8, 5) == 75);
    CHECK(SoloPackFleeHealthPct(2, -9) == 25);

    CHECK(!SoloPackFleeDue(Fight(3, 0, 100), 50));
    CHECK(SoloPackFleeDue(Fight(3, 0, 100), 49));
    CHECK(!SoloPackFleeDue(Fight(2, 0, 100), 40));
    CHECK(SoloPackFleeDue(Fight(2, 0, 100), 39));
    CHECK(!SoloPackFleeDue(Fight(2, -2, 100), 10));
    CHECK(!SoloPackFleeDue(Fight(3, 0, 10), 40)); // about to win

    // The time limit: 12 s of running, then 30 s of fighting on, then a new run is allowed.
    SoloFleeClock clock;
    CHECK(!SoloFleeTimeSpent(clock, 1000));
    for (std::uint32_t now = 1000; now <= 12000; now += 1000)
    {
        CHECK(!SoloFleeTimeSpent(clock, now));
        SoloFleeNoteStep(clock, now);
    }
    CHECK(!SoloFleeTimeSpent(clock, 12999));
    CHECK(SoloFleeTimeSpent(clock, 13000));
    CHECK(SoloFleeTimeSpent(clock, 42999));
    CHECK(!SoloFleeTimeSpent(clock, 43000));
    SoloFleeNoteStep(clock, 43000);
    CHECK(clock.startMs == 43000);
    // A short run, then quiet: it is not held against the next fight, which starts its own run.
    SoloFleeNoteStep(clock, 45000);
    CHECK(clock.startMs == 43000);
    CHECK(!SoloFleeTimeSpent(clock, 56000));
    SoloFleeNoteStep(clock, 50001);
    CHECK(clock.startMs == 50001);
    SoloFleeNoteStep(clock, 63000);
    CHECK(clock.startMs == 63000);
    // The 0 of WorldTimer is not "no run".
    SoloFleeClock atWrap;
    SoloFleeNoteStep(atWrap, 0);
    CHECK(atWrap.startMs != 0);

    // The flee of any trigger is held: run too long, about to win, or a melee bot told to hold ground.
    SoloFleeClock fresh;
    CHECK(!SoloPackFleeHeld(Fight(3, 0, 100), 40, fresh, 1000, false));
    SoloFleeClock const spent = { 1000, 12000 };
    CHECK(SoloPackFleeHeld(Fight(3, 0, 100), 40, spent, 14000, false));
    CHECK(SoloPackFleeHeld(Fight(3, 0, 10), 40, fresh, 1000, false));
    CHECK(SoloPackFleeHeld(Fight(3, 0, 100), 40, fresh, 1000, true));
    CHECK(!SoloPackFleeHeld(Fight(1, 0, 10), 40, fresh, 1000, true)); // one enemy: not this rule's business

    // The tools per class, in the order they are tried.
    CHECK(Has(SoloPackTools(8), "frost nova") && Has(SoloPackTools(8), "polymorph"));
    CHECK(Has(SoloPackTools(9), "howl of terror") && Has(SoloPackTools(9), "fear on cc"));
    CHECK(Has(SoloPackTools(3), "frost trap in place") && Has(SoloPackEscapeTools(3), "feign death"));
    CHECK(Has(SoloPackEscapeTools(4), "vanish") && Has(SoloPackEscapeTools(4), "sprint"));
    CHECK(Has(SoloPackTools(5), "power word: shield") && Has(SoloPackTools(5), "psychic scream"));
    CHECK(Has(SoloPackTools(11), "entangling roots on cc") && Has(SoloPackEscapeTools(11), "dash"));
    CHECK(Has(SoloPackTools(2), "hammer of justice") && Has(SoloPackEscapeTools(2), "divine shield"));
    CHECK(!Has(SoloPackTools(2), "divine protection")); // its Forbearance would block the shield on the way out
    CHECK(Has(SoloPackTools(7), "earthbind totem"));
    CHECK(Has(SoloPackTools(1), "hamstring") && Has(SoloPackTools(1), "intimidating shout"));
    CHECK(SoloPackEscapeTools(8).empty()); // no blink: it leaps without looking for other enemies
    CHECK(SoloPackTools(0).empty() && SoloPackEscapeTools(0).empty());

    return 0;
}
