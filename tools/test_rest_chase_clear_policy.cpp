// TortoiseBots.Run.RestChaseClear: while the run rests or gathers, no bot (ranged and healers too) starts a chase that
// ends inside a seen sleeping pack's waking range plus 2 yd. Standalone table; g++ -std=c++17 -O0 -I. -Iruntime.
#include "../runtime/IdleClearPolicy.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

namespace
{
using Point = ai::StandPullWalkPoint;
using Pack = ai::StandPullIdlePack;

Point P(float x, float y, float z = 0.0f)
{
    return Point{x, y, z};
}

Pack Idle(float x, float y, float radius, float z = 0.0f)
{
    return Pack{x, y, radius, z, 0, 0.0f};
}

ai::IdleClearRuleFacts RestRule(bool rest = true, bool gather = false)
{
    ai::IdleClearRuleFacts f;
    f.restChaseKey = true;
    f.phaseRest = rest;
    f.phaseGather = gather;
    return f;
}

struct Case
{
    char const* name = "";
    ai::IdleClearRuleFacts rule;
    bool tank = false;
    bool ranged = false;
    bool healer = false;
    Point from = P(0.0f, 0.0f);
    Point to = P(19.0f, 0.0f);
    float stopYd = 5.0f;
    std::vector<Pack> packs;
    bool walled = false;
    bool hurtsHealer = false;
    bool playerOrdered = false;
    bool alsoNoPacks = false;  // the row's "or no sleeper near the end"
    bool alsoHealer = false;   // the row's "hunter / priest"
    bool alsoKeysOff = false;  // the row's "or key 0"
    bool stall = false;
    bool stallHurt = false;
    std::uint32_t stallMs = 0;
    bool expectHeld = true;
    bool expectStallOff = false;
};

Case RestCase(char const* name, Point to, std::vector<Pack> packs)
{
    Case c;
    c.name = name;
    c.rule = RestRule();
    c.to = to;
    c.packs = std::move(packs);
    return c;
}

// The production pure pieces in the order the glue asks them: which rule is live, whether this role is held, where the
// chase ends and whether that end is held, and the 6 s way out of a party the pack shoots and nobody reaches.
bool ChaseHeld(Case const& c, bool& stallOff)
{
    stallOff = false;
    bool restRule = false;
    if (!ai::IdleClearRuleActive(c.rule, restRule))
        return false;
    if (!ai::IdleClearRoleHeld(restRule, c.tank, c.ranged, c.healer))
        return false;
    Point const end = ai::IdleClearWalkEnd(c.from, c.to, c.stopYd);
    auto const seen = [&c](Pack const&) { return !c.walled; };
    if (!ai::IdleClearEndHeld(end, c.packs, c.hurtsHealer, c.playerOrdered, seen))
        return false;
    if (!c.stall)
        return true;
    ai::IdleClearStall stall;
    std::uint64_t health = 15000;
    for (std::uint32_t t = 0; t <= c.stallMs; t += 500)
    {
        if (c.stallHurt && t > 0)
            health -= 100;
        if (ai::IdleClearStallTick(stall, false, health, 1000 + t))
            stallOff = true;
    }
    return !stallOff;
}

void CheckCase(Case const& c)
{
    bool stallOff = false;
    bool const held = ChaseHeld(c, stallOff);
    if (held != c.expectHeld || stallOff != c.expectStallOff)
    {
        std::cerr << "case '" << c.name << "': held=" << held << " want " << c.expectHeld
                  << ", stallOff=" << stallOff << " want " << c.expectStallOff << "\n";
        std::exit(1);
    }
}
} // namespace

int main()
{
    std::vector<Case> cases;

    // 1. Rest, tank, rat 19 yd off, end 6 yd from pack (pack at 20, waking 5 + 2 = 7).
    {
        Case c = RestCase("Rest, tank, rat 19 yd off, end 6 yd from pack", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        cases.push_back(c);
    }
    // 2. The same, hunter / priest: both held (no role is left out at rest).
    {
        Case c = RestCase("Rest, hunter / priest", P(19, 0), {Idle(20, 0, 5)});
        c.ranged = true;
        c.alsoHealer = true;
        cases.push_back(c);
    }
    // 3. Rest, ghoul 14 yd off, end 8 yd from the sleepers (end at 9, pack at 17, waking 7 + 2 = 9).
    {
        Case c = RestCase("Rest, ghoul 14 yd off, end 8 yd from sleepers", P(14, 0), {Idle(17, 0, 7)});
        c.tank = true;
        cases.push_back(c);
    }
    // 4. Rest, enemy in reach: the chase ends where the bot stands, outside the pack: it fights.
    {
        Case c = RestCase("Rest, enemy in reach", P(3, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.expectHeld = false;
        cases.push_back(c);
    }
    // 5. No sleeper near the end, or behind a wall: it chases.
    {
        Case c = RestCase("No sleeper near the end, or behind a wall", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.walled = true;
        c.alsoNoPacks = true;
        c.expectHeld = false;
        cases.push_back(c);
    }
    // 6. Target hits the healer: the healer comes first, the chase runs.
    {
        Case c = RestCase("Target hits the healer", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.hurtsHealer = true;
        c.expectHeld = false;
        cases.push_back(c);
    }
    // 7. Held 6 s, health falling, nobody in reach: released.
    {
        Case c = RestCase("Held 6 s, health falling, nobody in reach", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.stall = true;
        c.stallHurt = true;
        c.stallMs = 6000;
        c.expectHeld = false;
        c.expectStallOff = true;
        cases.push_back(c);
    }
    // 8. Rat held, no damage: the rule stays on and the run rests on; nothing pauses.
    {
        Case c = RestCase("Rat held, no damage", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.stall = true;
        c.stallMs = 12000;
        cases.push_back(c);
    }
    // 9. Pull out, key on: not the rest/gather phase, so as today.
    {
        Case c = RestCase("Pull out, key on", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.rule = ai::IdleClearRuleFacts();
        c.rule.restChaseKey = true;
        c.expectHeld = false;
        cases.push_back(c);
    }
    // 10. Player-led, or key 0: as today.
    {
        Case c = RestCase("Player-led, or key 0", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.rule.playerLed = true;
        c.alsoKeysOff = true;
        c.expectHeld = false;
        cases.push_back(c);
    }
    // 11. Raid, bot-led, rest: held (the rest rule runs in raids too).
    {
        Case c = RestCase("Raid, bot-led, rest", P(19, 0), {Idle(20, 0, 5)});
        c.tank = true;
        c.rule.raid = true;
        cases.push_back(c);
    }

    for (Case const& c : cases)
        CheckCase(c);

    // The second half of the rows that name two situations.
    for (Case const& c : cases)
    {
        if (c.alsoNoPacks)
        {
            Case none = c;
            none.packs.clear();
            none.walled = false;
            CheckCase(none);
        }
        if (c.alsoHealer)
        {
            Case priest = c;
            priest.ranged = false;
            priest.healer = true;
            CheckCase(priest);
        }
        if (c.alsoKeysOff)
        {
            Case off = c;
            off.rule.restChaseKey = false;
            off.rule.holdClearKey = false;
            off.rule.playerLed = false;
            CheckCase(off);
        }
    }

    // Gather is the rule's other phase.
    {
        Case gather = cases[0];
        gather.name = "Gather, tank";
        gather.rule = RestRule(false, true);
        CheckCase(gather);
    }
    // A hold or event leaves the rest rule off.
    {
        Case event = cases[0];
        event.name = "Rest inside a hold or event";
        event.rule.holdOrEvent = true;
        event.expectHeld = false;
        CheckCase(event);
    }

    std::vector<std::string> failures;
    // The three review cases as tables (Opus review of 6134180df5):
    // 1. Which fight the rule counts from (TbRun.cpp IdleClearOfMember): at rest any living party member (pets too) in combat
    //    counts; the stand rule keeps the member-or-lead gate.
    struct GateCase
    {
        char const* name;
        bool restRule;
        bool memberInCombat;
        bool leadInCombat;
        bool partyInCombat;
        bool expect;
    };
    GateCase const gateCases[] = {
        { "Mage hit by a rat, both tanks out of combat (rest)", true, false, false, true, true },
        { "Mage hit by a rat, both tanks out of combat (stand)", false, false, false, true, false },
        { "Rest, nobody in combat", true, false, false, false, false },
        { "Stand, the lead in combat", false, false, true, false, true },
    };
    for (GateCase const& c : gateCases)
    {
        bool const got = ai::IdleClearFightGate(c.restRule, c.memberInCombat, c.leadInCombat, c.partyInCombat);
        if (got != c.expect)
            failures.push_back(std::string("gate case '") + c.name + "': got " + std::to_string(got) +
                " want " + std::to_string(c.expect));
    }

    // 2. Where a ranged reach will really stand (ReachTargetActions.h Execute): without line of sight a bot in range still
    //    walks to get sight, so the end is judged near the target; with sight it stops at the approach band really used
    //    (RangedApproachStopDistance less the contact distance), and inside that band it stays put.
    struct ReachCase
    {
        char const* name;
        Point from;
        Point to;
        float range;
        bool inLos;
        float contact;
        std::vector<Pack> packs;
        bool expectHeld;
    };
    ReachCase const reachCases[] = {
        // A hunter 25 yd from a rat behind a pillar (range 30, no sight): the walk continues to the rat's end; pack beside it.
        { "Hunter in range behind a pillar", P(0, 0), P(25, 0), 30.0f, false, 0.5f, { Idle(25, 5, 5) }, true },
        // With sight out of the stop band (29 yd), the real stop is 26.5 yd from the target, 2.5 yd ahead of the bot.
        { "Hunter in sight outside the stop band", P(0, 0), P(29, 0), 30.0f, true, 0.5f, { Idle(9.4f, 0, 5) }, true },
        // In range with sight the bot stays put where it is; a pack beside the target does not hold the cast.
        { "Hunter in range with sight stays put", P(0, 0), P(20, 0), 30.0f, true, 0.5f, { Idle(20, 5, 5) }, false },
    };
    for (ReachCase const& c : reachCases)
    {
        float const stopYd = ai::IdleClearReachStopYd(c.range, c.inLos, c.contact);
        Point const end = ai::IdleClearWalkEnd(c.from, c.to, stopYd);
        auto const seen = [](Pack const&) { return true; };
        bool const roleHeld = ai::IdleClearRoleHeld(true, false, true, false);
        bool const held = roleHeld && ai::IdleClearEndHeld(end, c.packs, false, false, seen);
        if (held != c.expectHeld)
            failures.push_back(std::string("reach case '") + c.name + "': stop=" + std::to_string(stopYd) +
                " held=" + std::to_string(held) + " want " + std::to_string(c.expectHeld));
    }

    // 3. The 6 s release (ReachTargetActions.cpp IdleClearPartyInReach): in reach means a tank or melee member can hit
    //    the attacker from where he stands (melee reach). A ranged victim beaten in melee, and the tanks out of reach,
    //    do not hold the clock: after 6 s of falling health the rule lets go and the nearest tank goes. 5-member and
    //    40-member (4 tanks, 10 healers) party shapes cover raids.
    struct PartyMember
    {
        bool tank = false;
        bool ranged = false;
        bool healer = false;
        bool withinMelee = false;
    };
    struct StallCase
    {
        char const* name;
        std::vector<PartyMember> party;
        bool stallHurt;
        std::uint32_t stallMs;
        bool expectOff;
    };
    std::vector<PartyMember> mageBeaten = {
        { false, true, false, true },  // the mage hit by the rat: in melee range, but ranged
        { true, false, false, false }, // both tanks out of the rat's melee reach
        { true, false, false, false },
    };
    std::vector<PartyMember> tankInReach = {
        { false, true, false, true },
        { true, false, false, true },  // a tank is in melee reach of the attacker
    };
    std::vector<PartyMember> party5 = { { true, false, false, false }, { false, false, true, false },
        { false, true, false, true }, { false, false, false, false }, { false, true, false, false } };
    std::vector<PartyMember> party40;
    for (int i = 0; i < 4; ++i) party40.push_back({ true, false, false, false });
    for (int i = 0; i < 10; ++i) party40.push_back({ false, false, true, false });
    party40.push_back({ false, true, false, true }); // the mage hit by the rat
    for (int i = 0; i < 25; ++i) party40.push_back({ false, i % 2 == 0, false, false });
    StallCase const stallCases[] = {
        { "Mage beaten for 6 s, both tanks out of combat", mageBeaten, true, 6000, true },
        { "Mage beaten, no damage yet", mageBeaten, false, 12000, false },
        { "Tank in melee reach keeps the hold", tankInReach, true, 12000, false },
        { "Mage beaten for 6 s, 5 members (1 tank, 1 healer)", party5, true, 6000, true },
        { "Mage beaten for 6 s, 40 members (4 tanks, 10 healers)", party40, true, 6000, true },
    };
    for (StallCase const& c : stallCases)
    {
        bool inReach = false;
        for (PartyMember const& m : c.party)
            inReach = inReach || ai::IdleClearMeleeReaches(m.tank, m.ranged, m.healer, m.withinMelee);
        ai::IdleClearStall stall;
        std::uint64_t health = 15000;
        bool off = false;
        for (std::uint32_t t = 0; t <= c.stallMs; t += 500)
        {
            if (c.stallHurt && t > 0)
                health -= 100;
            if (ai::IdleClearStallTick(stall, inReach, health, 1000 + t))
                off = true;
        }
        if (off != c.expectOff)
            failures.push_back(std::string("stall case '") + c.name + "': inReach=" + std::to_string(inReach) +
                " off=" + std::to_string(off) + " want " + std::to_string(c.expectOff));
    }
    if (!failures.empty())
    {
        for (std::string const& f : failures)
            std::cerr << f << "\n";
        std::exit(1);
    }

    std::cout << "rest chase clear policy: PASS\n";
    return 0;
}
