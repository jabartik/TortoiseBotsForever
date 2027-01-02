// #1277 per-spell floor check: the spell data against the repo's reference file, how many casts a judgement needs, PASS / FAIL /
// SKIP, the command's arguments and the `[SPELLCHECK]` lines. No core header; tested by forever/tools/test_spell_check_pure.cpp.
#pragma once

#include "ai/playerbot/HunterHawkPolicy.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace spellcheck
{
constexpr std::uint32_t kDefaultCasts = 5;
constexpr std::uint32_t kMaxCasts = 60;
constexpr std::uint32_t kDotCasts = 2;          // a tick has no dice: two applications are enough
constexpr double kZFail = 3.02;                 // two-sided 0.25 %: hit and dot together stay under 0.5 % false FAIL per spell
constexpr double kZCatch = 1.645;               // a halved coefficient is caught in 95 %
constexpr double kFloor = 0.5;                  // a weapon hit: at least half of weapon damage plus the flat part
constexpr std::uint32_t kJudgedLevel = 60;      // below it a level 63 dummy resists more than the cast count allows for

inline std::string Fixed(double value, int digits = 1)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, value);
    return buf;
}

// ---- the reference file (forever/data/spell-reference.tsv): one row per damage effect, a snapshot of the core's data ----
struct DataRow
{
    std::uint32_t spell = 0, effect = 0, rank = 0;
    std::string name;
    double lo = 0.0, hi = 0.0;          // the base roll at level 60, no talents
    double coeff = 0.0, apCoeff = 0.0;
    std::uint32_t school = 0, castMs = 0;
    std::string core;                   // the core the row was exported from
};
using Reference = std::map<std::pair<std::uint32_t, std::uint32_t>, DataRow>;

inline std::string FormatRow(DataRow const& r)
{
    return std::to_string(r.spell) + '\t' + std::to_string(r.effect) + '\t' + std::to_string(r.rank) + '\t' + r.name + '\t' +
        Fixed(r.lo) + '\t' + Fixed(r.hi) + '\t' + Fixed(r.coeff, 3) + '\t' + Fixed(r.apCoeff, 3) + '\t' + std::to_string(r.school) +
        '\t' + std::to_string(r.castMs) + '\t' + r.core;
}

// One line of the file; false for a comment or a line that is not a row.
inline bool AddRow(Reference& ref, std::string const& line)
{
    std::vector<std::string> c(1);
    for (char ch : line)
        if (ch == '\t')
            c.emplace_back();
        else if (ch != '\r')
            c.back() += ch;
    if (c.size() != 11 || c[0].empty() || c[0][0] == '#')
        return false;
    auto const number = [](std::string const& text) { double v = 0.0; std::sscanf(text.c_str(), "%lf", &v); return v; };
    DataRow r;
    r.spell = std::uint32_t(number(c[0]));
    r.effect = std::uint32_t(number(c[1]));
    r.rank = std::uint32_t(number(c[2]));
    r.name = c[3];
    r.lo = number(c[4]);
    r.hi = number(c[5]);
    r.coeff = number(c[6]);
    r.apCoeff = number(c[7]);
    r.school = std::uint32_t(number(c[8]));
    r.castMs = std::uint32_t(number(c[9]));
    r.core = c[10];
    ref[{ r.spell, r.effect }] = r;
    return true;
}

enum class DataState : std::uint8_t { Same, Missing, Differs };

// The core's rows of one spell against the reference; `diff` names the first difference.
inline DataState CheckData(std::vector<DataRow> const& now, Reference const& ref, std::string& diff)
{
    diff.clear();
    for (DataRow const& row : now)
    {
        auto const it = ref.find({ row.spell, row.effect });
        if (it == ref.end())
            return DataState::Missing;
        DataRow const& old = it->second;
        struct Field { char const* name; double was, is, slack; int digits; };
        Field const fields[] = { { "base-low", old.lo, row.lo, 0.5, 1 }, { "base-high", old.hi, row.hi, 0.5, 1 },
            { "coefficient", old.coeff, row.coeff, 0.0011, 3 }, { "ap-coefficient", old.apCoeff, row.apCoeff, 0.0011, 3 },
            { "school", double(old.school), double(row.school), 0.0, 0 }, { "cast-ms", double(old.castMs), double(row.castMs), 0.0, 0 } };
        for (Field const& f : fields)
            if (std::fabs(f.was - f.is) > f.slack)
            {
                diff = std::string(f.name) + " " + Fixed(f.was, f.digits) + " -> " + Fixed(f.is, f.digits) +
                    " (reference core " + old.core + ")";
                return DataState::Differs;
            }
    }
    return DataState::Same;
}

// ---- what lands against what the core's data promises ----
struct Range
{
    double lo = 0.0, mean = 0.0, hi = 0.0;
};

inline Range Scale(Range r, double factor) { return Range{ r.lo * factor, r.mean * factor, r.hi * factor }; }
inline Range Add(Range a, Range b) { return Range{ a.lo + b.lo, a.mean + b.mean, a.hi + b.hi }; }

inline bool IsRupture(std::uint32_t spell)
{
    switch (spell)
    {
        case 1943: case 8639: case 8640: case 11273: case 11274: case 11275: return true;
        default: return false;
    }
}

inline bool IsArcaneWrath(std::uint32_t spell)
{
    return spell >= 1326079 && spell <= 1326082;
}

// These shares are applied by spell scripts and are absent from the damage effect's AP coefficient.
inline double ScriptedMeleeBonus(std::uint32_t spell, double meleeAp, std::uint32_t comboPoints)
{
    switch (spell)
    {
        case 11574: return 0.02 * meleeAp;
        case 11581: return 0.07 * meleeAp;
        default: return IsRupture(spell) ? 0.0118 * std::min(comboPoints, 3u) * meleeAp : 0.0;
    }
}

inline double ManaDamageBonus(double maxMana, float percent, float coefficient)
{
    return std::trunc((float(maxMana) * percent / 100.0f) * coefficient);
}

inline std::uint32_t DotTicks(std::uint32_t durationMs, std::uint32_t periodMs, bool initialTick)
{
    return periodMs ? durationMs / periodMs + std::uint32_t(initialTick) : 0;
}

// The data's own sum: the base roll plus spell power and attack power at their coefficients, then the caster's percent bonus.
struct Bonus
{
    double coeff = 0.0, power = 0.0, apCoeff = 0.0, ap = 0.0, pct = 1.0, extra = 0.0;
};

inline Range WithBonus(Range base, Bonus const& b)
{
    double const flat = b.coeff * b.power + b.apCoeff * b.ap + b.extra;
    return Scale(Range{ base.lo + flat, base.mean + flat, base.hi + flat }, b.pct);
}

// Non-crit damage seen for one spell; crits are counted only. `applications` are totals over a dot's time.
struct Tally
{
    std::uint32_t n = 0;
    double sum = 0.0;
    void Add(double damage) { ++n; sum += damage; }
    double Avg() const { return n ? sum / n : 0.0; }
};

struct SpellResult
{
    bool direct = false;            // the spell has a direct hit
    bool dot = false;               // and / or damage over time
    bool groundTicks = false;       // the ground effect can report damage under the direct hit's spell ID
    bool heal = false;              // the expected hit and tick are healing (no armour or resist)
    bool floor = false;             // a weapon hit: held to its floor only
    Range hit, tick;                // expected non-crit hit and tick
    std::uint32_t ticks = 0;        // ticks in one application
    double resist = 0.0;            // average resisted share of a hit
    double tickShare = 1.0;         // and the part of it a tick rolls
    double hitBonus = 0.0;          // the coefficient's part of the expected hit, and of a tick
    double tickBonus = 0.0;
    double tickBaseAp = 0.0, tickApPerPoint = 0.0, tickAdjustment = 0.0;
    double coeff = 0.0, power = 0.0;
    double critMult = 1.5;
    Tally hits, applications;
    std::uint32_t casts = 0, misses = 0, crits = 0, resets = 0;
};

// The ramp changes the expected tick before the critical multiplier is applied.
inline double TickStage(std::uint32_t spell, std::uint32_t tick)
{
    switch (spell)
    {
        case 980: case 1014: case 6217: case 11711: case 11712: case 11713:
            return tick <= 4 ? 0.5 : tick <= 8 ? 1.0 : 1.5;
        default: return 1.0;
    }
}

inline double NormalTick(double damage, SpellResult const& r, double stage = 1.0, double adjustment = 0.0)
{
    // The core rounds a tick and its critical bonus to whole numbers: compare against whole-number bounds.
    double const normalLo = std::floor((r.tick.lo + adjustment) * stage);
    double const normalHi = std::ceil((r.tick.hi + adjustment) * stage);
    double const critLo = normalLo * r.critMult - r.critMult;
    double const critHi = normalHi * r.critMult + r.critMult;
    return damage > normalHi + 1.0 && damage >= critLo && damage <= critHi ? damage / r.critMult : damage;
}

enum class DamageUse : std::uint8_t { DirectHit, Tick, Ignore };

inline DamageUse ClassifyDamage(SpellResult const& r, bool fromCast, bool hitRolled)
{
    if (!fromCast || !r.direct)
        return DamageUse::Tick;
    if (r.groundTicks && !hitRolled)
        return DamageUse::Ignore;
    return hitRolled || !r.dot ? DamageUse::DirectHit : DamageUse::Tick;
}

// What one cast did. A dummy reset takes the debuffs off, so a dot cast it happens to is void; the others stand.
struct Attempt
{
    bool hit = false, crit = false, missed = false, reset = false;      // hit: a direct hit that did not crit
    double application = 0.0;
    double tickAdjustment = 0.0;
    std::uint32_t ticksSeen = 0;
};

inline std::uint64_t CastHealth(std::uint64_t full, bool heal)
{
    return heal ? std::max<std::uint64_t>(1, full / 2) : full;
}

struct ChannelAttempt
{
    std::uint32_t durationMs = 0;
    std::uint32_t startMs = 0;
    bool started = false;

    void Observe(std::uint32_t nowMs, std::uint32_t remainingMs)
    {
        if (started)
            return;
        started = true;
        startMs = nowMs;
        durationMs = remainingMs;
    }

    std::string CutReason(std::uint32_t nowMs) const
    {
        std::uint32_t const elapsedMs = started ? nowMs - startMs : 0;
        return 2ull * elapsedMs < durationMs ? "channel-cut channel-ms=" + std::to_string(elapsedMs) : std::string();
    }
};

inline bool IsTriggeredTick(std::vector<std::uint32_t> const& tickSpells, std::uint32_t spellId)
{
    return std::find(tickSpells.begin(), tickSpells.end(), spellId) != tickSpells.end();
}

// Every cast missed and nothing landed: the command casts once more with double casts before judging.
inline bool AllMissed(SpellResult const& r)
{
    return r.misses > 0 && !r.hits.n && !r.applications.n && !r.crits && !r.resets;
}

// True when the cast counts towards the number wanted: the judgement needs that many non-crit hits (or applications).
inline bool Record(SpellResult& r, Attempt const& a)
{
    if (a.reset && r.dot)
    {
        ++r.resets;
        return false;
    }
    if (a.missed && !a.hit && !a.crit)
    {
        ++r.misses;
        return false;
    }
    if (a.crit)
        ++r.crits;                  // counted only
    if (a.application > 0.0)
    {
        r.applications.Add(a.application);
        r.tickAdjustment += a.tickAdjustment;
    }
    return a.hit || a.application > 0.0;
}

// Standard deviation of one partial resist roll, as a share of the mean left (steps of a tenth, average share `a`).
inline double ResistSigma(double a) { return a > 0.0 ? std::sqrt(std::max(0.15 * a - a * a, 0.0)) / (1.0 - a) : 0.0; }
inline double HitSigma(SpellResult const& r)
{
    double const dice = (r.hit.hi - r.hit.lo) / std::sqrt(12.0), steps = ResistSigma(r.resist) * r.hit.mean;
    return std::sqrt(dice * dice + steps * steps);
}
inline double DotMean(SpellResult const& r)
{
    return r.tick.mean * r.ticks + (r.applications.n ? r.tickAdjustment / r.applications.n : 0.0);
}

inline double DotSigma(SpellResult const& r)
{
    return r.ticks ? ResistSigma(r.resist * r.tickShare) * DotMean(r) / std::sqrt(double(r.ticks)) : 0.0;
}
inline double Tolerance(double mean) { return 0.01 * mean + 1.0; }      // the core's rounding

// Casts so that `shift` (what halving the coefficient takes away) is caught; 0 when kMaxCasts are not enough.
inline std::uint32_t CastsFor(double shift, double sigma, double tolerance)
{
    if (shift <= tolerance)
        return 0;
    double const root = (kZFail + kZCatch) * sigma / (shift - tolerance);
    double const n = std::max(1.0, std::ceil(root * root));
    return n > kMaxCasts ? 0u : std::uint32_t(n);
}

// Casts (hits, or dot applications) to make; 0: the spell has a coefficient and the bot too little power to judge it.
inline std::uint32_t CastsWanted(SpellResult const& r, std::uint32_t asked)
{
    std::uint32_t const least = r.direct ? asked : std::min(asked, kDotCasts);
    if (r.floor || r.coeff <= 0.0)
        return least;
    std::uint32_t const hit = r.direct ? CastsFor(r.hitBonus / 2.0, HitSigma(r), Tolerance(r.hit.mean)) : 0;
    std::uint32_t const dot = r.dot ? CastsFor(r.tickBonus * r.ticks / 2.0, DotSigma(r), Tolerance(r.tick.mean * r.ticks)) : 0;
    std::uint32_t const need = hit && dot ? std::min(hit, dot) : std::max(hit, dot);
    return need ? std::max(least, need) : 0;
}

enum class Verdict : std::uint8_t { Pass, Fail, Skip };
inline char const* VerdictName(Verdict v) { return v == Verdict::Pass ? "PASS" : v == Verdict::Fail ? "FAIL" : "SKIP"; }

// `why` names the parts outside the tolerance (hit, dot, no-damage), or why there is nothing to judge.
inline Verdict Judge(SpellResult const& r, std::string& why)
{
    why.clear();
    auto const flag = [&why](char const* part) { why += why.empty() ? part : (std::string("+") + part); };
    auto const off = [](Tally const& seen, double mean, double sigma)
    {
        return std::fabs(seen.Avg() - mean) > Tolerance(mean) + kZFail * sigma / std::sqrt(double(seen.n));
    };
    if (r.hits.n && (r.floor ? r.hits.Avg() < kFloor * r.hit.mean - 1.0 : off(r.hits, r.hit.mean, HitSigma(r))))
        flag("hit");
    if (r.dot && r.applications.n && off(r.applications, DotMean(r), DotSigma(r)))
        flag("dot");
    if (r.dot && !r.applications.n && r.hits.n && !r.resets)
        flag("dot");                // the hit landed, its damage over time never ticked
    if (!r.hits.n && !r.applications.n)
    {
        why = r.resets ? "dummy-reset" : r.crits ? "only-crits" : r.misses ? "never-landed" : "no-damage";
        return r.resets || r.crits ? Verdict::Skip : Verdict::Fail;
    }
    return why.empty() ? Verdict::Pass : Verdict::Fail;
}

// ---- which spells are cast, the arguments, the lines ----
struct Facts
{
    bool direct = false, periodic = false;
    bool healDirect = false, healPeriodic = false;
    bool triggered = false;         // its damage is another spell's
    bool groundArea = false, comboPoints = false, stealth = false, pet = false;
    bool groundTicks = false;
};

inline char const* KnownCoreFault(std::uint32_t spell)
{
    if (ai::IsHunterHawkSpell(spell))
        return "server-core-fault";
    return nullptr;
}

// nullptr: the bench casts it.
inline char const* SkipReason(Facts const& f)
{
    bool const hurts = f.direct || f.periodic;
    bool const heals = f.healDirect || f.healPeriodic;
    if (!hurts && !heals)
        return f.triggered ? "damage-comes-from-a-triggered-spell" : "no-damage";
    if (f.pet)
        return "needs-a-pet";
    if (f.stealth)
        return "needs-stealth";
    if (f.comboPoints)
        return "needs-combo-points";
    if (f.groundArea)
        return "ground-area-damage";
    return hurts && heals ? "mixed-damage-and-heal" : nullptr;
}

struct Args
{
    bool ok = false;
    bool exportData = false;        // write the reference rows instead of casting
    bool all = false;               // one free level 60 bot per class
    std::string bot;
    std::string spell;              // lower case name; empty: every key spell of the class
    std::uint32_t casts = kDefaultCasts;
};

inline double PriestRankShare(std::uint32_t maxLevel, std::uint32_t casterLevel)
{
    return maxLevel ? std::clamp((32.0 + maxLevel - casterLevel) / 20.0, 0.1, 1.0) : 1.0;
}

// A self-heal's floor: the base roll plus healing power at the data's coefficient, then its percent bonus.
inline Range HealExpected(Range base, double coeff, double healingPower, double pct = 1.0)
{
    return WithBonus(base, Bonus{ coeff, healingPower, 0.0, 0.0, pct });
}

struct FreeCandidate
{
    std::uint64_t guid = 0;
    std::uint8_t classId = 0;
    std::uint32_t level = 0;
    bool ready = true;
    bool freePool = true;           // BotMgr::IsFreePoolBot: a pool bot nobody owns (a player's alt playing on its own is not)
    bool claimed = false;           // grouped with a player, bound to one, or in a run
};

struct AllSlot
{
    std::uint8_t classId = 0;
    std::string className;
    std::uint64_t guid = 0;
    std::string skipReason;
};

// The classes of the game, in the order `.tb spellcheck all` runs them: one free level 60 bot each.
inline std::vector<AllSlot> PlanAll(std::vector<FreeCandidate> const& candidates)
{
    static std::pair<std::uint8_t, char const*> const classes[] = {
        { 1, "warrior" }, { 2, "paladin" }, { 3, "hunter" }, { 4, "rogue" }, { 5, "priest" },
        { 7, "shaman" }, { 8, "mage" }, { 9, "warlock" }, { 11, "druid" }
    };
    std::vector<AllSlot> slots;
    for (auto const& [classId, className] : classes)
    {
        AllSlot slot;
        slot.classId = classId;
        slot.className = className;
        bool anyClass = false, anyLevel60 = false, anyReady = false;
        std::uint64_t best = 0;
        for (FreeCandidate const& c : candidates)
        {
            if (c.classId != classId || !c.freePool || c.claimed)
                continue;
            anyClass = true;
            if (c.level != kJudgedLevel)
                continue;
            anyLevel60 = true;
            if (!c.ready)
                continue;
            anyReady = true;
            if (c.guid && (!best || c.guid < best))
                best = c.guid;
        }
        slot.guid = best;
        if (!best)
            slot.skipReason = !anyClass ? "no-free-bot" : !anyLevel60 ? "no-free-level-60-bot"
                : !anyReady ? "free-bot-not-ready" : "no-free-bot";
        slots.push_back(std::move(slot));
    }
    return slots;
}

// A player (not the one who ran the command) has taken the bot: its master or a group member. A bot's own master or group
// mate does not count.
inline bool TakenByPlayer(bool masterIsOtherPlayer, bool groupHasOtherPlayer, bool inLiveRun)
{
    return masterIsOtherPlayer || groupHasOtherPlayer || inLiveRun;
}

inline std::string ClassName(std::uint8_t classId)
{
    switch (classId)
    {
        case 1: return "warrior";
        case 2: return "paladin";
        case 3: return "hunter";
        case 4: return "rogue";
        case 5: return "priest";
        case 7: return "shaman";
        case 8: return "mage";
        case 9: return "warlock";
        case 11: return "druid";
        default: return "class" + std::to_string(unsigned(classId));
    }
}

inline std::string TakenLine(std::string const& className)
{
    return "[SPELLCHECK] SKIP " + className + ": taken by a player";
}

// What `all` adds up over its classes.
struct AllTotals
{
    std::uint32_t pass = 0, fail = 0, skip = 0, noReference = 0;
};

// The last lines of `all`: the sum, and a FAIL when nothing could be judged because the reference file has no row for what was
// cast (an empty table is never read as a pass).
inline std::vector<std::string> AllDoneLines(AllTotals const& t, char const* ended = "finished")
{
    std::vector<std::string> lines;
    std::string done = std::string("[SPELLCHECK] all done ended=") + ended;
    if (t.pass + t.fail + t.skip)
        done += " pass=" + std::to_string(t.pass) + " fail=" + std::to_string(t.fail) + " skip=" + std::to_string(t.skip) +
            " no-reference=" + std::to_string(t.noReference);
    lines.push_back(done);
    if (t.pass == 0 && t.fail == 0 && t.skip > 0 && t.noReference > 0)
        lines.push_back("[SPELLCHECK] FAIL no reference data: all " + std::to_string(t.skip) + " spells were skipped");
    return lines;
}

inline std::string ClassSkipLine(std::string const& className, std::string const& reason)
{
    return "[SPELLCHECK] SKIP class=" + className + " reason=" + reason;
}

inline bool ParseNumber(std::string const& word, std::uint32_t& out)
{
    if (word.empty() || word.size() > 9 || word.find_first_not_of("0123456789") != std::string::npos)
        return false;
    out = std::uint32_t(std::stoul(word));
    return true;
}

inline std::string Lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}

inline Args ParseArgs(std::vector<std::string> const& words)
{
    Args a;
    if (words.empty())
        return a;
    if (Lower(words[0]) == "all")
    {
        a.all = true;
        for (std::size_t i = 1; i < words.size(); ++i)
        {
            std::string const word = Lower(words[i]);
            if (word.rfind("casts=", 0) != 0 || !ParseNumber(word.substr(6), a.casts) || !a.casts || a.casts > kMaxCasts)
                return a;
        }
        a.ok = true;
        return a;
    }
    a.bot = words[0];
    for (std::size_t i = 1; i < words.size(); ++i)
    {
        std::string const word = Lower(words[i]);
        if (word.rfind("casts=", 0) == 0)
        {
            if (!ParseNumber(word.substr(6), a.casts) || !a.casts || a.casts > kMaxCasts)
                return a;
        }
        else if (word == "export" && a.spell.empty())
            a.exportData = true;
        else
            a.spell += a.spell.empty() ? word : " " + word;
    }
    a.ok = true;
    return a;
}

inline std::string Who(std::string const& bot, std::uint32_t spellId, std::string name)
{
    std::replace(name.begin(), name.end(), ' ', '_');
    return " bot=" + bot + " spell=" + std::to_string(spellId) + " name=" + name;
}

inline std::string SkipLine(std::string const& bot, std::uint32_t spellId, std::string const& name, std::string const& reason)
{
    return "[SPELLCHECK] SKIP" + Who(bot, spellId, name) + " reason=" + reason;
}

inline std::string ResultLine(std::string const& bot, std::uint32_t spellId, std::string const& name, SpellResult const& r)
{
    std::string why;
    Verdict const v = Judge(r, why);
    std::string line = std::string("[SPELLCHECK] ") + VerdictName(v) + Who(bot, spellId, name) + " casts=" +
        std::to_string(r.casts) + " misses=" + std::to_string(r.misses) + " crits=" + std::to_string(r.crits);
    if (r.resets)
        line += " resets=" + std::to_string(r.resets);
    if (v == Verdict::Skip)
        return line + " reason=" + why;
    if (r.direct)
        line += " hits=" + std::to_string(r.hits.n) + " avg=" + Fixed(r.hits.Avg()) + (r.floor ? " floor=" : " expect=") +
            Fixed(r.floor ? kFloor * r.hit.mean : r.hit.mean) + " range=" + Fixed(r.hit.lo) + "-" + Fixed(r.hit.hi);
    if (r.dot)
        line += " dots=" + std::to_string(r.applications.n) + " dotavg=" + Fixed(r.applications.Avg()) +
            " dotexpect=" + Fixed(DotMean(r)) + " ticks=" + std::to_string(r.ticks);
    line += " coef=" + Fixed(r.coeff, 3) + " power=" + Fixed(r.power, 0);
    return v == Verdict::Fail ? line + " off=" + why : line;
}

struct SpellLine
{
    Verdict verdict = Verdict::Pass;
    std::string text;
    bool noReference = false;       // a SKIP because the reference file has no row for the spell
};

// The one verdict of a spell: the core's data against the reference, the bot's level, then what landed against that data.
// Without `measured` an empty text means: cast it.
inline SpellLine SpellVerdict(std::string const& bot, std::uint32_t botLevel, std::uint32_t spellId, std::string const& name,
    std::vector<DataRow> const& data, Reference const& ref, SpellResult const* measured)
{
    std::string diff;
    DataState const state = CheckData(data, ref, diff);
    if (state == DataState::Differs)
        return { Verdict::Fail, "[SPELLCHECK] FAIL data: " + diff + Who(bot, spellId, name) };
    if (state == DataState::Missing)
        return { Verdict::Skip, SkipLine(bot, spellId, name, "no-reference"), true };
    if (botLevel < kJudgedLevel)
        return { Verdict::Skip, SkipLine(bot, spellId, name, "level-60-only") };
    if (!measured)
        return { Verdict::Pass, "" };
    std::string why;
    return { Judge(*measured, why), ResultLine(bot, spellId, name, *measured) };
}
} // namespace spellcheck
} // namespace TortoiseBots
