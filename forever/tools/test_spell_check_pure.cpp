// Standalone test of the #1277 spell floor check (forever/src/host/cmd/TbSpellCheckPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_spell_check_pure.cpp -o /tmp/test_spell_check && /tmp/test_spell_check
#include "forever/src/host/cmd/TbSpellCheckPure.h"
#include "forever/src/host/data/TbSpellReference.gen.h"

#include <cstddef>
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

    Reference shipped;
    for (char const* row : kReferenceRows)
        if (row[0] != '#')
            CHECK(AddRow(shipped, row));
    std::string const source = __FILE__;
    std::ifstream file(source.substr(0, source.find_last_of("/\\") + 1) + "../data/spell-reference.tsv");
    CHECK(file.is_open());
    std::size_t rows = 0;
    for (std::string line; std::getline(file, line);)
        if (!line.empty() && line[0] != '#')
            ++rows;
    CHECK(shipped.size() == rows);

    {
        double const factor = 145.5 / (7 * 21);
        double const tick = (21 + ScriptedMeleeBonus(11574, 278, 0)) * factor;
        SpellResult rend;
        rend.dot = true;
        rend.tick = { tick, tick, tick };
        rend.ticks = 7;
        rend.applications.Add(184.0);
        rend.applications.Add(184.0);
        CHECK(Fixed(DotMean(rend)) == "184.0" && Judge(rend, why) == Verdict::Pass);

        double const clapHit = (103 + ScriptedMeleeBonus(11581, 702, 0)) * (60.8 / 103);
        SpellResult clap;
        clap.direct = true;
        clap.hit = { clapHit, clapHit, clapHit };
        clap.hits = Tally{ 5, 5 * 89.8 };
        CHECK(Fixed(clapHit) == "89.8" && Judge(clap, why) == Verdict::Pass);

        CHECK(IsRupture(1943) && IsRupture(11275) && !IsRupture(11294));
        CHECK(ScriptedMeleeBonus(11275, 1000, 5) == ScriptedMeleeBonus(11275, 1000, 3));
        CHECK(Fixed(ScriptedMeleeBonus(11275, 1000, 3)) == "35.4");
        CHECK(DotTicks(16000, 2000, false) == 8 && DotTicks(12000, 2000, false) == 6);
        CHECK(DotTicks(16000, 2000, true) == 9);
        SpellResult rupture;
        rupture.dot = true;
        rupture.ticks = DotTicks(16000, 2000, false);
        double const modeledTick = 41 + ScriptedMeleeBonus(11275, 1680, 5);
        rupture.tick = { modeledTick, modeledTick, modeledTick };
        rupture.applications = Tally{ 2, 2 * 804.0 };
        CHECK(Fixed(DotMean(rupture)) == "803.8" && Judge(rupture, why) == Verdict::Pass);
    }

    {
        SpellResult sting;
        sting.dot = true;
        sting.ticks = 5;
        double const factor = 1225.8 / (5 * (135 + 0.05 * 1208));
        double const oldTick = 1225.8 / 5;
        sting.tick = { oldTick, oldTick, oldTick };
        Attempt cast;
        cast.application = 1181.7;
        CHECK(Record(sting, cast) && Judge(sting, why) == Verdict::Fail);
        sting.applications = Tally{};
        cast.tickAdjustment = 5 * 0.05 * (1067 - 1208) * factor;
        CHECK(Record(sting, cast) && Record(sting, cast));
        CHECK(Fixed(DotMean(sting)) == "1181.6" && Judge(sting, why) == Verdict::Pass);
        CHECK(NormalTick(300, sting) == 300);
    }

    {
        SpellResult agony;
        agony.dot = true;
        agony.ticks = 12;
        agony.tick = { 88.0, 88.0, 88.0 };
        double oldTotal = 0.0, correctedTotal = 0.0;
        std::uint32_t tick = 0;
        for (double damage : { 66., 44., 44., 44., 88., 88., 88., 88., 132., 132., 132., 132. })
        {
            oldTotal += damage > 88.0 * 1.25 ? damage / 1.5 : damage;
            correctedTotal += NormalTick(damage, agony, TickStage(11713, ++tick));
        }
        CHECK(oldTotal == 902.0 && correctedTotal == 1056.0);
        agony.applications = Tally{ 2, 2 * correctedTotal };
        CHECK(Judge(agony, why) == Verdict::Pass);
    }

    // A critical tick is the core's integer damage: 106 is 212 with Pandemic's doubled bonus, 247 is 370 with 150 %.
    // The old bounds multiplied the fractional expected tick and missed these crits.
    {
        SpellResult criticalAgony;
        criticalAgony.dot = true;
        criticalAgony.tick = { 106.514, 106.514, 106.514 };
        criticalAgony.critMult = 2.0;
        CHECK(Fixed(NormalTick(105.0, criticalAgony, 0.5)) == "52.5");
        CHECK(Fixed(NormalTick(212.0, criticalAgony)) == "106.0");
        CHECK(Fixed(NormalTick(107.0, criticalAgony)) == "107.0");

        SpellResult criticalSting;
        criticalSting.dot = true;
        criticalSting.tick = { 247.5, 247.5, 247.5 };
        criticalSting.critMult = 1.5;
        CHECK(Fixed(NormalTick(370.0, criticalSting)) == "246.7");
        CHECK(Fixed(NormalTick(248.0, criticalSting)) == "248.0");
    }

    {
        for (std::uint32_t spell : { 6064u, 2053u })
        {
            auto const& row = shipped.at({ spell, 0 });
            Range const base{ row.lo, (row.lo + row.hi) / 2.0, row.hi };
            SpellResult priest;
            priest.heal = priest.direct = true;
            priest.hits = Tally{ 5, 5 * (spell == 6064 ? 1111.2 : 230.0) };
            priest.hit = HealExpected(base, row.coeff, 677, 1.10);
            CHECK(Fixed(priest.hit.mean) == (spell == 6064 ? "1379.1" : "717.6"));
            CHECK(Judge(priest, why) == Verdict::Fail);
            double const share = PriestRankShare(spell == 6064 ? 39 : 10, 60);
            priest.hit = HealExpected(base, row.coeff * share, 677, 1.10);
            CHECK(Fixed(priest.hit.mean) == (spell == 6064 ? "1091.9" : "239.1"));
            CHECK(Judge(priest, why) == Verdict::Pass);
        }
        CHECK(PriestRankShare(0, 60) == 1.0 && PriestRankShare(60, 60) == 1.0);
    }

    {
        CHECK(IsArcaneWrath(1326079) && IsArcaneWrath(1326082) && !IsArcaneWrath(10202));
        double const mana = ManaDamageBonus(8000, 3, 1);
        CHECK(mana == 240 && ManaDamageBonus(8001, 5, 0.5) == 200);
        double const factor = 938.8 / (451 + 300);
        SpellResult wrath;
        wrath.direct = true;
        wrath.hit = Add(Range{ 882.2, 938.8, 995.3 }, Scale(Range{ mana, mana, mana }, factor));
        wrath.hits = Tally{ 5, 5 * 1238.2 };
        CHECK(Fixed(wrath.hit.mean) == "1238.8" && Judge(wrath, why) == Verdict::Pass);

        SpellResult flamestrike;
        flamestrike.direct = flamestrike.groundTicks = true;
        flamestrike.hit = { 535.3, 588.6, 641.9 };
        Tally const mixed{ 69, 33 * 588.6 + 36 * 60.0 };
        CHECK(Fixed(mixed.Avg()) == "312.8");
        flamestrike.hits = mixed;
        CHECK(Judge(flamestrike, why) == Verdict::Fail);
        CHECK(ClassifyDamage(flamestrike, true, false) == DamageUse::Ignore);
        CHECK(ClassifyDamage(flamestrike, true, true) == DamageUse::DirectHit);
        flamestrike.hits = Tally{ 33, 33 * 588.6 };
        CHECK(Judge(flamestrike, why) == Verdict::Pass);
    }

    CHECK(SkipLine("Bot", 1293527, "Summon Hawk", KnownCoreFault(1293527)) ==
        "[SPELLCHECK] SKIP bot=Bot spell=1293527 name=Summon_Hawk reason=server-core-fault");
    CHECK(KnownCoreFault(1293525) && !KnownCoreFault(25295));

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

    CHECK(CastHealth(601, false) == 601);
    CHECK(CastHealth(601, true) == 300 && CastHealth(1, true) == 1);

    {
        ChannelAttempt channel{ 4500 };
        channel.Observe(500, 3000);
        channel.Observe(1500, 2000);
        CHECK(channel.CutReason(1500) == "channel-cut channel-ms=1000");
        CHECK(channel.CutReason(2000).empty());
        CHECK(channel.CutReason(3500).empty());
        CHECK(ChannelAttempt{ 3000 }.CutReason(500) == "channel-cut channel-ms=0");

        SpellResult channeled;
        channeled.dot = true;
        channeled.tick = Range{ 100.0, 100.0, 100.0 };
        channeled.ticks = 3;
        std::vector<std::uint32_t> const tickSpells{ 900004 };
        CHECK(IsTriggeredTick(tickSpells, 900004));
        CHECK(!IsTriggeredTick(tickSpells, 900005) && !IsTriggeredTick({}, 900004));
        Attempt ticks;
        for (std::uint32_t id : { 900003u, 900004u, 900005u, 900004u })
            if (id == 900003 || IsTriggeredTick(tickSpells, id))
                ticks.application += NormalTick(100.0, channeled);
        CHECK(Record(channeled, ticks) && channeled.applications.Avg() == 300.0);
        CHECK(Judge(channeled, why) == Verdict::Pass);
    }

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

    // `all` never takes a player's alt or a bot a player has, however low its guid. RED on the old code: FreeCandidate has no
    // freePool/claimed, and the lowest ready guid (the alt's) was picked.
    {
        FreeCandidate alt{ 3, 8, 60, true };
        alt.freePool = false;
        FreeCandidate grouped{ 5, 8, 60, true };
        grouped.claimed = true;
        FreeCandidate pool{ 9, 8, 60, true };
        auto const mageOf = [](std::vector<FreeCandidate> const& list)
        {
            for (AllSlot const& slot : PlanAll(list))
                if (slot.classId == 8)
                    return slot;
            return AllSlot{};
        };
        CHECK(mageOf({ alt, grouped, pool }).guid == 9);
        AllSlot const none = mageOf({ alt, grouped });
        CHECK(none.guid == 0 && none.skipReason == "no-free-bot");
    }

    // A player claims the bot mid-check: master, group mate or a run ends it; the requester alone does not. RED on the old code:
    // only the live master was looked at, and nothing ended the check for a group mate.
    CHECK(TakenByPlayer(true, false, false) && TakenByPlayer(false, true, false) && TakenByPlayer(false, false, true));
    CHECK(!TakenByPlayer(false, false, false));
    CHECK(TakenLine(ClassName(8)) == "[SPELLCHECK] SKIP mage: taken by a player");

    // The heal expectation is the data's sum, the one function production calls: base roll + coefficient x healing power.
    // RED on the old code: the expectation came from the core's own healing functions, and HealExpected had no caller.
    {
        Range const heal = HealExpected(Range{ 100.0, 120.0, 140.0 }, 0.5, 400.0);
        CHECK(heal.lo == 300.0 && heal.mean == 320.0 && heal.hi == 340.0);
        Range const noPower = HealExpected(Range{ 100.0, 120.0, 140.0 }, 0.5, 0.0);
        CHECK(noPower.lo == 100.0 && noPower.hi == 140.0);
    }

    // An empty reference table: every spell reads SKIP no-reference, the sum counts them and `all` ends with a FAIL.
    // RED on the old code: no count, and `all done` read as a clean finish.
    {
        Reference const empty;
        SpellLine const line = SpellVerdict("Bot", 60, 900001, "Test Bolt", now, empty, nullptr);
        CHECK(line.verdict == Verdict::Skip && line.noReference && line.text.find("reason=no-reference") != std::string::npos);
        CHECK(!SpellVerdict("Bot", 60, 900001, "Test Bolt", { ref.at({ 900001u, 0u }) }, ref, nullptr).noReference);
        AllTotals totals;
        totals.skip = totals.noReference = 12;
        std::vector<std::string> const lines = AllDoneLines(totals);
        CHECK(lines.size() == 2 && lines[0].find("skip=12 no-reference=12") != std::string::npos);
        CHECK(lines[1].find("FAIL no reference data") != std::string::npos);
        totals.pass = 1;
        CHECK(AllDoneLines(totals).size() == 1);
        CHECK(AllDoneLines(AllTotals{}).size() == 1 && AllDoneLines(AllTotals{})[0] == "[SPELLCHECK] all done ended=finished");
    }

    if (g_failed)
        return 1;
    std::printf("PASS: test_spell_check_pure\n");
    return 0;
}
