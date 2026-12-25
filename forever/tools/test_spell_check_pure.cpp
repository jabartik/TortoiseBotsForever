// Standalone test of the #1277 spell floor check (forever/src/host/cmd/TbSpellCheckPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_spell_check_pure.cpp -o /tmp/test_spell_check && /tmp/test_spell_check
#include "forever/src/host/cmd/TbSpellCheckPure.h"

#include <cstdio>
#include <fstream>

using namespace TortoiseBots::spellcheck;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { ++g_failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

// The hand-made reference beside this file, read with the command's own reader.
static Reference ReadTestReference()
{
    std::string path = __FILE__;
    path = path.substr(0, path.find_last_of('/') + 1) + "spell-reference-test.tsv";
    Reference out;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);)
        AddRow(out, line);
    return out;
}

// A nuke of 596..760 with coefficient 0.857 at `power` spell power, as the command holds it before the first cast.
static SpellResult Nuke(double power)
{
    SpellResult r;
    r.direct = true;
    r.coeff = 0.857;
    r.power = power;
    r.hitBonus = r.coeff * power;
    r.hit = WithBonus(Range{ 596.0, 678.0, 760.0 }, Bonus{ r.coeff, power, 0.0, 0.0, 1.0 });
    r.resist = 0.04;
    return r;
}

// `n` hits spread evenly over the dice, from a server that applies `coefficient`.
static void Cast(SpellResult& r, double coefficient, std::uint32_t n)
{
    for (std::uint32_t i = 0; i < n; ++i)
    {
        ++r.casts;
        Attempt a;
        a.hit = true;
        r.hits.Add(596.0 + 164.0 * (i + 0.5) / n + coefficient * r.power);
        CHECK(Record(r, a));
    }
}

int main()
{
    std::string why, diff;
    Reference const ref = ReadTestReference();
    CHECK(ref.size() == 2);

    // Core data against the reference file: the ticket's proof that a deliberately broken coefficient FAILs.
    std::vector<DataRow> now{ ref.at({ 900001u, 0u }) };
    CHECK(CheckData(now, ref, diff) == DataState::Same && diff.empty());
    // The command's own verdict: a good measurement does not save data that is not the reference's.
    SpellResult landed = Nuke(200.0);
    Cast(landed, 0.857, 22);
    auto const verdictOf = [&](std::uint32_t level, std::vector<DataRow> const& data, SpellResult const* measured)
    {
        return SpellVerdict("Bot", level, 900001, "Test Bolt", data, ref, measured);
    };
    CHECK(verdictOf(60, now, &landed).verdict == Verdict::Pass);
    CHECK(verdictOf(60, now, nullptr).text.empty());                        // the data holds: cast it
    now[0].coeff = 0.429;
    CHECK(verdictOf(60, now, &landed).verdict == Verdict::Fail);
    CHECK(verdictOf(60, now, nullptr).text.find(
        "[SPELLCHECK] FAIL data: coefficient 0.857 -> 0.429 (reference core a7675fb9b7) bot=Bot spell=900001") == 0);
    now[0].coeff = 0.857;
    CHECK(verdictOf(51, now, nullptr).verdict == Verdict::Skip);
    CHECK(verdictOf(51, now, nullptr).text.find("reason=level-60-only") != std::string::npos);
    now[0].spell = 900003;
    CHECK(verdictOf(60, now, nullptr).text.find("reason=no-reference") != std::string::npos);

    // What the exporter writes, the reader reads back.
    Reference again;
    CHECK(AddRow(again, FormatRow(ref.at({ 900001u, 0u }))) && again.at({ 900001u, 0u }).hi == 760.0);
    CHECK(CheckData({ again.at({ 900001u, 0u }) }, ref, diff) == DataState::Same);
    CHECK(!AddRow(again, "# a comment") && !AddRow(again, "1\t2\t3"));

    // Casts follow the wanted certainty: enough spell power gives a number, too little gives 0 (the command says SKIP).
    std::uint32_t const many = CastsWanted(Nuke(200.0), 5);
    CHECK(many >= 5 && many <= kMaxCasts);
    CHECK(CastsWanted(Nuke(150.0), 5) > many);
    CHECK(CastsWanted(Nuke(20.0), 5) == 0);
    CHECK(CastsWanted(Nuke(0.0), 5) == 0);
    SpellResult plain = Nuke(0.0);
    plain.coeff = 0.0;
    CHECK(CastsWanted(plain, 5) == 5);

    // Applied coefficient: the server follows the data -> PASS; half the coefficient at that many casts -> FAIL.
    SpellResult good = Nuke(200.0);
    Cast(good, 0.857, many);
    CHECK(Judge(good, why) == Verdict::Pass);
    SpellResult broken = Nuke(200.0);
    Cast(broken, 0.4285, many);
    CHECK(Judge(broken, why) == Verdict::Fail && why == "hit");
    CHECK(ResultLine("Bot", 900001, "Test Bolt", broken).find("[SPELLCHECK] FAIL bot=Bot spell=900001 name=Test_Bolt") == 0);

    // A dot counts its total over time; a dummy reset during it voids that cast.
    SpellResult dot;
    dot.dot = true;
    dot.tick = Range{ 100.0, 100.0, 100.0 };
    dot.ticks = 6;
    CHECK(NormalTick(100.0, dot) == 100.0 && NormalTick(150.0, dot) == 100.0);
    Attempt lost;
    lost.application = 300.0;
    lost.reset = true;
    CHECK(!Record(dot, lost) && dot.resets == 1 && dot.applications.n == 0);
    CHECK(Judge(dot, why) == Verdict::Skip && why == "dummy-reset");
    Attempt full;
    full.application = 600.0;
    CHECK(Record(dot, full));
    CHECK(Judge(dot, why) == Verdict::Pass);
    Attempt half;
    half.application = 300.0;
    CHECK(Record(dot, half));
    CHECK(Judge(dot, why) == Verdict::Fail && why == "dot");

    // A self-heal is held to the same data sum: base roll plus healing power at the coefficient.
    SpellResult heal;
    heal.heal = heal.direct = true;
    heal.coeff = 0.5;
    heal.power = 400.0;
    heal.hitBonus = 0.5 * 400.0;
    heal.hit = HealExpected(Range{ 1000.0, 1000.0, 1000.0 }, 0.5, 400.0);
    heal.hits.Add(1200.0);
    CHECK(Judge(heal, why) == Verdict::Pass);
    SpellResult healLow = heal;
    healLow.hits = Tally{};
    healLow.hits.Add(1100.0);      // half the coefficient: below the floor
    CHECK(Judge(healLow, why) == Verdict::Fail && why == "hit");
    Range const healRange = HealExpected(Range{ 1000.0, 1200.0, 1400.0 }, 0.5, 400.0);
    CHECK(healRange.lo == 1200.0 && healRange.mean == 1400.0 && healRange.hi == 1600.0);

    // A weapon hit is held to its floor only.
    SpellResult swing;
    swing.direct = swing.floor = true;
    swing.hit = Range{ 200.0, 250.0, 300.0 };
    swing.hits.Add(140.0);
    CHECK(Judge(swing, why) == Verdict::Pass);
    swing.hits.Add(10.0);
    CHECK(Judge(swing, why) == Verdict::Fail);

    SpellResult crits = Nuke(200.0);      // a crit is counted and does not stand in for a hit
    Attempt critical;
    critical.crit = true;
    CHECK(!Record(crits, critical) && crits.crits == 1);
    CHECK(Judge(crits, why) == Verdict::Skip && why == "only-crits");

    SpellResult none = Nuke(200.0);
    CHECK(Judge(none, why) == Verdict::Fail && why == "no-damage");
    Attempt miss;
    miss.missed = true;
    CHECK(!Record(none, miss) && none.misses == 1);
    CHECK(Judge(none, why) == Verdict::Fail && why == "never-landed");

    Facts f;
    CHECK(std::string(SkipReason(f)) == "no-damage");
    f.triggered = true;
    CHECK(std::string(SkipReason(f)) == "damage-comes-from-a-triggered-spell");
    f.direct = true;
    CHECK(SkipReason(f) == nullptr);
    f.stealth = true;
    CHECK(std::string(SkipReason(f)) == "needs-stealth");
    Facts healFacts;
    healFacts.healDirect = true;
    CHECK(SkipReason(healFacts) == nullptr);

    Args a = ParseArgs({ "Bot", "Shadow", "Bolt", "casts=8" });
    CHECK(a.ok && a.bot == "Bot" && a.spell == "shadow bolt" && a.casts == 8 && !a.exportData);
    a = ParseArgs({ "Bot", "export" });
    CHECK(a.ok && a.exportData && a.spell.empty() && a.casts == kDefaultCasts);
    CHECK(!ParseArgs({}).ok && !ParseArgs({ "Bot", "casts=0" }).ok && !ParseArgs({ "Bot", "casts=99" }).ok);

    // `.tb spellcheck all`: one free level 60 bot per class; a missing class gets one SKIP line.
    Args all = ParseArgs({ "all", "casts=3" });
    CHECK(all.ok && all.all && all.casts == 3 && all.spell.empty());
    CHECK(!ParseArgs({ "all", "fireball" }).ok && !ParseArgs({ "all", "export" }).ok);
    std::vector<FreeCandidate> freeBots = {
        { 7, 2, 60, true },     // paladin
        { 5, 1, 60, true },     // warrior
        { 6, 2, 59, true },     // a paladin below 60 is not enough
    };
    std::vector<AllSlot> const plan = PlanAll(freeBots);
    CHECK(plan.size() == 9);
    auto const slotOf = [&plan](std::uint8_t cls)
    {
        for (AllSlot const& slot : plan)
            if (slot.classId == cls)
                return slot;
        return AllSlot{};
    };
    CHECK(slotOf(1).guid == 5 && slotOf(1).skipReason.empty());
    CHECK(slotOf(2).guid == 7 && slotOf(2).skipReason.empty());
    CHECK(slotOf(5).guid == 0 && slotOf(5).skipReason == "no-free-bot");
    CHECK(slotOf(7).guid == 0 && slotOf(7).skipReason == "no-free-bot");
    CHECK(ClassSkipLine("priest", "no-free-bot") == "[SPELLCHECK] SKIP class=priest reason=no-free-bot");
    std::vector<AllSlot> const paladinOnly = PlanAll({ { 6, 2, 59, true } });
    auto const paladinSlot = [&paladinOnly]()
    {
        for (AllSlot const& slot : paladinOnly)
            if (slot.classId == 2)
                return slot;
        return AllSlot{};
    }();
    CHECK(paladinSlot.guid == 0 && paladinSlot.skipReason == "no-free-level-60-bot");

    if (g_failed)
        return 1;
    std::printf("PASS: test_spell_check_pure\n");
    return 0;
}
