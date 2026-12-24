// Standalone test of the #1277 spell floor check (forever/src/host/cmd/TbSpellCheckPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_spell_check_pure.cpp -o /tmp/test_spell_check && /tmp/test_spell_check
#include "forever/src/host/cmd/TbSpellCheckPure.h"

#include <cstdio>

using namespace TortoiseBots::spellcheck;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { ++g_failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

// A nuke of 596..760 with coefficient 1.0 at 200 spell power: what the data promises.
static SpellResult Nuke()
{
    SpellResult r;
    r.direct = true;
    r.coeff = 1.0;
    r.power = 200.0;
    Bonus b;
    b.coeff = r.coeff;
    b.power = r.power;
    r.hit = WithBonus(Range{ 596.0, 678.0, 760.0 }, b);
    r.resist = 0.04;
    return r;
}

static void Cast(SpellResult& r, double coefficientOfTheServer, double critMult = 1.5)
{
    double const rolls[] = { 610.0, 645.0, 678.0, 711.0, 746.0 };
    for (double roll : rolls)
    {
        ++r.casts;
        r.hits.Add(roll + coefficientOfTheServer * r.power, false);
    }
    r.hits.Add((678.0 + coefficientOfTheServer * r.power) * critMult, true);
}

int main()
{
    std::string why;

    // The ticket's proof: the server's numbers follow the data -> PASS; a deliberately broken coefficient -> FAIL.
    SpellResult good = Nuke();
    Cast(good, 1.0);
    CHECK(Judge(good, why) == Verdict::Pass);
    SpellResult broken = Nuke();
    Cast(broken, 0.5);
    CHECK(Judge(broken, why) == Verdict::Fail);
    CHECK(why == "hit");                        // one crit is too little to tell 1.0 from 0.5
    CHECK(ResultLine("Bot", 133, "Fire Ball", broken).find("[SPELLCHECK] FAIL bot=Bot spell=133 name=Fire_Ball") == 0);
    CHECK(ResultLine("Bot", 133, "Fire Ball", broken).find(" off=hit look=the-coefficient") != std::string::npos);

    SpellResult critOff = Nuke();
    Cast(critOff, 1.0, 2.0);
    CHECK(Judge(critOff, why) == Verdict::Fail && why == "crit");

    // Few hits widen the band, many narrow it.
    Range const e{ 90.0, 100.0, 110.0 };
    CHECK(Within(112.0, e, 1, 0.0) && !Within(112.0, e, 20, 0.0));
    CHECK(Within(105.0, e, 20, 0.0) && !Within(120.0, e, 1, 0.0));

    // A dot counts its total over time; a tick far over the highest one is a crit and counts as a normal tick.
    SpellResult dot;
    dot.dot = true;
    dot.tick = Range{ 100.0, 100.0, 100.0 };
    dot.ticks = 6;
    CHECK(NormalTick(100.0, dot) == 100.0 && NormalTick(150.0, dot) == 100.0);
    dot.applications.Add(600.0, false);
    CHECK(Judge(dot, why) == Verdict::Pass);
    dot.applications = Tally{};
    dot.applications.Add(500.0, false);       // one tick lost
    CHECK(Judge(dot, why) == Verdict::Fail && why == "dot");

    SpellResult lost = good;                  // the hit is right, its dot never ticked
    lost.dot = true;
    lost.tick = Range{ 100.0, 100.0, 100.0 };
    lost.ticks = 6;
    CHECK(Judge(lost, why) == Verdict::Fail && why == "dot");

    SpellResult none = Nuke();
    CHECK(Judge(none, why) == Verdict::Fail && why == "no-damage");
    none.misses = 3;
    CHECK(Judge(none, why) == Verdict::Skip && why == "every-cast-missed");

    Facts f;
    CHECK(std::string(SkipReason(f)) == "no-damage");
    f.triggered = true;
    CHECK(std::string(SkipReason(f)) == "damage-comes-from-a-triggered-spell");
    f.direct = true;
    CHECK(SkipReason(f) == nullptr);
    f.stealth = true;
    CHECK(std::string(SkipReason(f)) == "needs-stealth");

    Args a = ParseArgs({ "Bot", "Shadow", "Bolt", "casts=8", "level=60" });
    CHECK(a.ok && a.bot == "Bot" && a.spell == "shadow bolt" && a.casts == 8 && a.level == 60 && !a.classId);
    a = ParseArgs({ "Bot", "Mage" });
    CHECK(a.ok && a.classId == 8 && a.spell.empty() && a.casts == kDefaultCasts);
    CHECK(!ParseArgs({}).ok && !ParseArgs({ "Bot", "casts=0" }).ok && !ParseArgs({ "Bot", "casts=99" }).ok);

    if (g_failed)
        return 1;
    std::printf("PASS: test_spell_check_pure\n");
    return 0;
}
