// #1277 per-spell floor check: what the spell data says a hit should do, the PASS / FAIL judgement, the SKIP reasons, the command's
// arguments and the `[SPELLCHECK]` lines. No core header; tested by forever/tools/test_spell_check_pure.cpp.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace spellcheck
{
constexpr double kTolerance = 0.05;
constexpr std::uint32_t kDefaultCasts = 5;
constexpr std::uint32_t kMaxCasts = 20;
constexpr std::uint32_t kDotCasts = 2;          // a tick has no dice: two applications are enough
constexpr double kCritTickOverHi = 1.25;        // a tick this far over the highest normal tick was a crit (they have no hit roll)

struct Range
{
    double lo = 0.0;
    double mean = 0.0;
    double hi = 0.0;
};

inline Range Scale(Range r, double factor) { return Range{ r.lo * factor, r.mean * factor, r.hi * factor }; }
inline Range Add(Range a, Range b) { return Range{ a.lo + b.lo, a.mean + b.mean, a.hi + b.hi }; }

// The data's own sum: the base roll plus spell power and attack power at their coefficients, then the caster's percent bonus.
struct Bonus
{
    double coeff = 0.0;
    double power = 0.0;
    double apCoeff = 0.0;
    double ap = 0.0;
    double pct = 1.0;
};

inline Range WithBonus(Range base, Bonus const& b)
{
    double const flat = b.coeff * b.power + b.apCoeff * b.ap;
    return Scale(Range{ base.lo + flat, base.mean + flat, base.hi + flat }, b.pct);
}

// Damage seen for one spell. `dot` sums are per application (the total over its time).
struct Tally
{
    std::uint32_t n = 0;
    double sum = 0.0;
    std::uint32_t crits = 0;
    double critSum = 0.0;

    void Add(double damage, bool crit)
    {
        if (crit)
        {
            ++crits;
            critSum += damage;
        }
        else
        {
            ++n;
            sum += damage;
        }
    }
    double Avg() const { return n ? sum / n : 0.0; }
    double CritAvg() const { return crits ? critSum / crits : 0.0; }
};

// The mean must lie within the tolerance of the expected one, wider while few hits can still be far from it: two standard errors of
// the dice (even roll over lo..hi) and of the partial resist steps (`resist` = average resisted share; a hit's share spreads about
// 1.6 times that). One point for the core's rounding.
inline double Slack(Range e, std::uint32_t n, double resist)
{
    double const dice = (e.hi - e.lo) / std::sqrt(12.0);
    double const steps = 1.6 * resist * e.mean;
    double const error = 2.0 * std::sqrt(dice * dice + steps * steps) / std::sqrt(double(n ? n : 1));
    return std::max(e.mean * kTolerance, error) + 1.0;
}

inline bool Within(double avg, Range e, std::uint32_t n, double resist)
{
    return std::fabs(avg - e.mean) <= Slack(e, n, resist);
}

enum class Verdict : std::uint8_t { Pass, Fail, Skip };

inline char const* VerdictName(Verdict v)
{
    return v == Verdict::Pass ? "PASS" : v == Verdict::Fail ? "FAIL" : "SKIP";
}

struct SpellResult
{
    bool direct = false;            // the spell has a direct hit
    bool dot = false;               // and / or damage over time
    Range hit;                      // expected non-crit hit
    double critMult = 1.5;
    double resist = 0.0;
    Range tick;                     // expected non-crit tick
    std::uint32_t ticks = 0;        // ticks in one application
    Tally hits;
    Tally applications;             // total per application, crit ticks divided back to normal ones
    std::uint32_t casts = 0;
    std::uint32_t misses = 0;
    double coeff = 0.0;
    double power = 0.0;
};

inline Range DotTotal(SpellResult const& r) { return Scale(r.tick, double(r.ticks)); }

// One tick as part of an application's total.
inline double NormalTick(double damage, SpellResult const& r)
{
    return damage > r.tick.hi * kCritTickOverHi && r.critMult > 1.0 ? damage / r.critMult : damage;
}

// `why` names the parts outside the tolerance: hit, crit, dot, or no-damage.
inline Verdict Judge(SpellResult const& r, std::string& why)
{
    why.clear();
    auto const flag = [&why](char const* part) { why += why.empty() ? part : (std::string("+") + part); };
    bool measured = false;
    if (r.direct)
    {
        if (r.hits.n)
        {
            measured = true;
            if (!Within(r.hits.Avg(), r.hit, r.hits.n, r.resist))
                flag("hit");
        }
        if (r.hits.crits)
        {
            measured = true;
            if (!Within(r.hits.CritAvg(), Scale(r.hit, r.critMult), r.hits.crits, r.resist))
                flag("crit");
        }
    }
    if (r.dot && r.applications.n)
    {
        measured = true;
        // the ticks of one application average the resist rolls between them
        if (!Within(r.applications.Avg(), DotTotal(r), r.applications.n * std::max(r.ticks, 1u), r.resist))
            flag("dot");
    }
    // the hit landed but its damage over time never ticked
    if (r.dot && r.direct && measured && !r.applications.n)
        flag("dot");
    if (!measured)
    {
        if (r.misses)
        {
            why = "every-cast-missed";
            return Verdict::Skip;
        }
        why = "no-damage";
        return Verdict::Fail;
    }
    return why.empty() ? Verdict::Pass : Verdict::Fail;
}

// What the spell's data says about whether the bench can cast it.
struct Facts
{
    bool direct = false;
    bool periodic = false;
    bool triggered = false;         // its damage is another spell's
    bool groundArea = false;
    bool comboPoints = false;
    bool stealth = false;
    bool pet = false;
};

// nullptr: the bench casts it.
inline char const* SkipReason(Facts const& f)
{
    if (!f.direct && !f.periodic)
        return f.triggered ? "damage-comes-from-a-triggered-spell" : "no-damage";
    if (f.pet)
        return "needs-a-pet";
    if (f.stealth)
        return "needs-stealth";
    if (f.comboPoints)
        return "needs-combo-points";
    if (f.groundArea)
        return "ground-area-damage";
    return nullptr;
}

struct ClassName
{
    char const* name;
    std::uint32_t id;       // the core's class id
};

inline constexpr ClassName kClassNames[] = { { "warrior", 1 }, { "paladin", 2 }, { "hunter", 3 }, { "rogue", 4 },
    { "priest", 5 }, { "shaman", 7 }, { "mage", 8 }, { "warlock", 9 }, { "druid", 11 } };

struct Args
{
    bool ok = false;
    std::string bot;
    std::string spell;              // lower case name or an id; empty: every damage spell of the class
    std::uint32_t classId = 0;      // a class name was given
    std::uint32_t casts = kDefaultCasts;
    std::uint32_t level = 63;       // the dummy's level
};

inline bool ParseNumber(std::string const& word, std::uint32_t& out)
{
    if (word.empty() || word.size() > 9 || word.find_first_not_of("0123456789") != std::string::npos)
        return false;
    out = 0;
    for (char c : word)
        out = out * 10u + std::uint32_t(c - '0');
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
    a.bot = words[0];
    for (std::size_t i = 1; i < words.size(); ++i)
    {
        std::string const word = Lower(words[i]);
        if (word.rfind("casts=", 0) == 0)
        {
            if (!ParseNumber(word.substr(6), a.casts) || !a.casts || a.casts > kMaxCasts)
                return a;
        }
        else if (word.rfind("level=", 0) == 0)
        {
            if (!ParseNumber(word.substr(6), a.level) || !a.level || a.level > 63)
                return a;
        }
        else
            a.spell += a.spell.empty() ? word : " " + word;
    }
    for (ClassName const& c : kClassNames)
        if (a.spell == c.name)
        {
            a.classId = c.id;
            a.spell.clear();
        }
    a.ok = true;
    return a;
}

inline std::string Fixed(double value, int digits = 1)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, value);
    return buf;
}

inline std::string Head(Verdict v, std::string const& bot, std::uint32_t spellId, std::string name)
{
    std::replace(name.begin(), name.end(), ' ', '_');
    return std::string("[SPELLCHECK] ") + VerdictName(v) + " bot=" + bot + " spell=" + std::to_string(spellId) + " name=" + name;
}

inline std::string SkipLine(std::string const& bot, std::uint32_t spellId, std::string const& name, std::string const& reason)
{
    return Head(Verdict::Skip, bot, spellId, name) + " reason=" + reason;
}

inline std::string ResultLine(std::string const& bot, std::uint32_t spellId, std::string const& name, SpellResult const& r)
{
    std::string why;
    Verdict const v = Judge(r, why);
    std::string line = Head(v, bot, spellId, name) + " casts=" + std::to_string(r.casts) + " misses=" + std::to_string(r.misses);
    if (v == Verdict::Skip)
        return line + " reason=" + why;
    if (r.direct)
    {
        line += " hits=" + std::to_string(r.hits.n) + " avg=" + Fixed(r.hits.Avg()) + " expect=" + Fixed(r.hit.mean) +
            " range=" + Fixed(r.hit.lo) + "-" + Fixed(r.hit.hi);
        if (r.hits.crits)
            line += " crits=" + std::to_string(r.hits.crits) + " critavg=" + Fixed(r.hits.CritAvg()) +
                " critexpect=" + Fixed(r.hit.mean * r.critMult);
    }
    if (r.dot)
        line += " dots=" + std::to_string(r.applications.n) + " dotavg=" + Fixed(r.applications.Avg()) +
            " dotexpect=" + Fixed(DotTotal(r).mean) + " ticks=" + std::to_string(r.ticks);
    // With no spell power a wrong coefficient cannot show.
    line += " coef=" + Fixed(r.coeff, 3) + " power=" + Fixed(r.power, 0);
    if (v == Verdict::Fail)
        line += " off=" + why + " look=" + (why == "no-damage" ? "the-cast-and-the-spell-script"
            : why == "crit" ? "the-crit-multiplier-and-crit-talents"
            : "the-coefficient,base-points,done/taken-percents,armor-and-resist-of-the-core");
    return line;
}
} // namespace spellcheck
} // namespace TortoiseBots
