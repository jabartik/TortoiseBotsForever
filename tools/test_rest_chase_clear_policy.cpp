// TortoiseBots.Run.RestChaseClear: while the run rests or gathers, no bot (ranged and healers too) starts a chase that
// ends inside a seen sleeping pack's waking range plus 2 yd. Standalone table; g++ -std=c++17 -O0 -I. -Iruntime.
#include "../runtime/IdleClearPolicy.h"

#include <cstdlib>
#include <iostream>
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

    std::cout << "rest chase clear policy: PASS\n";
    return 0;
}
