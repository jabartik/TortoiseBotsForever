// The words of boss plans without the core: the `bossplan` addon verb's arguments, every line the server sends back, the words
// of `.bot tactics`, how a typed boss name finds its boss, and one plan in plain words for chat. No core header; tested standalone
// by forever/tools/test_boss_plan_wire.cpp. The live halves are TbHostBossPlanCmd.cpp (the handlers) and TbHostBossPlanCatalog.cpp
// (the bosses).
//
// Every addon line stays under 255 bytes: a name is shortened by whole words (a single word longer than the room is cut on a
// character boundary), never the fixed fields around it.
#pragma once

#include "host/TbBossPlanPure.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace bossplan
{
namespace wire
{
constexpr std::size_t kMaxLineBytes = 254;   // an addon line is cut at 255 bytes; the longest line sent is one under

inline std::string Lower(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text)
        out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

inline std::vector<std::string> Words(std::string_view text)
{
    std::vector<std::string> words;
    std::size_t at = 0;
    while (at < text.size())
    {
        while (at < text.size() && std::isspace(static_cast<unsigned char>(text[at])))
            ++at;
        std::size_t const start = at;
        while (at < text.size() && !std::isspace(static_cast<unsigned char>(text[at])))
            ++at;
        if (at > start)
            words.emplace_back(text.substr(start, at - start));
    }
    return words;
}

inline std::string Join(std::vector<std::string> const& words, std::size_t from, std::size_t to, char separator = ' ')
{
    std::string out;
    for (std::size_t i = from; i < to && i < words.size(); ++i)
    {
        if (!out.empty())
            out += separator;
        out += words[i];
    }
    return out;
}

// A field of an addon line: no '|' and no line break, "-" when empty (the channel's Safe).
inline std::string Safe(std::string_view field)
{
    if (field.empty())
        return "-";
    std::string out(field);
    for (char& c : out)
        if (c == '|' || c == '\r' || c == '\n')
            c = ' ';
    return out;
}

// The longest start of `text` that fits `room` bytes: whole words, and only a single word that is itself too long is cut, on a
// character boundary.
inline std::string FitText(std::string_view text, std::size_t room)
{
    std::string const safe = Safe(text);
    if (safe.size() <= room)
        return safe;
    std::vector<std::string> const words = Words(safe);
    std::string out;
    for (std::string const& word : words)
    {
        std::string const next = out.empty() ? word : out + " " + word;
        if (next.size() > room)
            break;
        out = next;
    }
    if (!out.empty())
        return out;
    std::size_t cut = std::min(room, safe.size());
    while (cut > 0 && (static_cast<unsigned char>(safe[cut]) & 0xC0) == 0x80)
        --cut;
    return cut ? safe.substr(0, cut) : std::string("-");
}

// `head` + a name + `tail`, the name shortened to what is left of the line.
inline std::string WithName(std::string const& head, std::string_view name, std::string const& tail)
{
    std::size_t const fixed = head.size() + tail.size();
    std::size_t const room = fixed >= kMaxLineBytes ? 1 : kMaxLineBytes - fixed;
    return head + FitText(name, room) + tail;
}

inline std::string Num(std::uint64_t value)
{
    return std::to_string(value);
}

// ---- what the addon asks ----

enum class Verb : std::uint8_t { Invalid, Instances, Bosses, Set, Reset, ResetAll };
enum class Setting : std::uint8_t { None, Kill, Aoe, Fear, Cc, Tank };

inline char const* SettingWord(Setting setting)
{
    switch (setting)
    {
        case Setting::Kill: return "kill";
        case Setting::Aoe: return "aoe";
        case Setting::Fear: return "fear";
        case Setting::Cc: return "cc";
        case Setting::Tank: return "tank";
        default: return "boss";
    }
}

struct Request
{
    Verb verb = Verb::Invalid;
    std::string word;                       // the verb word as typed, lowercased, for an error's name
    std::uint32_t map = 0;
    std::uint32_t key = 0;
    Setting setting = Setting::None;
    KillOrder kill = KillOrder::Default;    // set kill
    std::vector<std::uint32_t> order;       // set kill custom
    bool restrict = false;                  // aoe none, fear never, cc never, tank here
    std::string code;                       // an Invalid request's error code (`usage` or `bad-order`)
};

// The strict list of `kill custom`: every entry a number, none twice, at most kMaxOrderEntries.
inline bool ParseStrictOrder(std::string_view text, std::vector<std::uint32_t>& out)
{
    out.clear();
    for (std::string_view part : SplitText(text, ','))
    {
        std::uint32_t entry = 0;
        if (!ParseEntry(part, entry) || std::find(out.begin(), out.end(), entry) != out.end() || out.size() >= kMaxOrderEntries)
            return false;
        out.push_back(entry);
    }
    return !out.empty();
}

inline bool ParseNumber(std::string_view text, std::uint32_t& out)
{
    return ParseEntry(text, out);
}

// The arguments after the verb word: `instances`, `bosses <map>`, `set <map> <key> <setting> <value> [list]`, `reset <map> <key>`,
// `reset all`.
inline Request ParseRequest(std::string_view args)
{
    Request request;
    request.code = "usage";
    std::vector<std::string> const words = Words(Lower(args));
    if (words.empty())
        return request;
    request.word = words[0];
    if (words[0] == "instances" && words.size() == 1)
    {
        request.verb = Verb::Instances;
        return request;
    }
    if (words[0] == "bosses" || words[0] == "set" || words[0] == "reset")
    {
        if (words[0] == "reset" && words.size() == 2 && words[1] == "all")
        {
            request.verb = Verb::ResetAll;
            return request;
        }
        if (words.size() < 2 || !ParseNumber(words[1], request.map))
            return request;
        if (words[0] == "bosses")
        {
            if (words.size() == 2)
                request.verb = Verb::Bosses;
            return request;
        }
        if (words.size() < 3 || !ParseNumber(words[2], request.key))
            return request;
        if (words[0] == "reset")
        {
            request.setting = Setting::None;
            if (words.size() == 3)
                request.verb = Verb::Reset;
            return request;
        }
        if (words.size() < 5)
            return request;
        std::string const& setting = words[3];
        std::string const& value = words[4];
        if (setting == "kill")
        {
            request.setting = Setting::Kill;
            if (value == "custom")
            {
                request.kill = KillOrder::Custom;
                if (words.size() != 6 || !ParseStrictOrder(words[5], request.order))
                {
                    request.code = "bad-order";
                    return request;
                }
            }
            else if (words.size() == 5 && (value == "default" || value == "adds" || value == "boss"))
                KillOrderFromWord(value, request.kill);
            else
                return request;
        }
        else if (words.size() == 5 && setting == "aoe" && (value == "default" || value == "none"))
        {
            request.setting = Setting::Aoe;
            request.restrict = value == "none";
        }
        else if (words.size() == 5 && setting == "fear" && (value == "default" || value == "never"))
        {
            request.setting = Setting::Fear;
            request.restrict = value == "never";
        }
        else if (words.size() == 5 && setting == "cc" && (value == "default" || value == "never"))
        {
            request.setting = Setting::Cc;
            request.restrict = value == "never";
        }
        else if (words.size() == 5 && setting == "tank" && (value == "default" || value == "here"))
        {
            request.setting = Setting::Tank;
            request.restrict = value == "here";
        }
        else
            return request;
        request.verb = Verb::Set;
        request.code.clear();
    }
    return request;
}

// The intent of an ACTION_ERR: the verb word, then whatever of map, key and setting could be read.
inline std::string ErrIntent(Request const& request)
{
    std::string intent = "bossplan";
    std::string const word = request.word.empty() ? std::string() : Safe(request.word);
    if (!word.empty())
        intent += " " + word;
    if (request.map)
    {
        intent += ":" + Num(request.map);
        if (request.key)
        {
            intent += ":" + Num(request.key);
            if (request.verb == Verb::Set || request.verb == Verb::Reset || request.setting != Setting::None)
                intent += std::string(":") + SettingWord(request.setting);
        }
    }
    return intent;
}

// The ACTION_ACK of a set or reset: its intent, and the detail `<map>:<key>:<setting>`.
inline std::string AckIntent(Request const& request)
{
    return request.verb == Verb::Set ? "bossplan set" : "bossplan reset";
}

inline std::string AckDetail(Request const& request)
{
    if (request.verb == Verb::ResetAll)
        return "all";
    return Num(request.map) + ":" + Num(request.key) + ":" + SettingWord(request.setting);
}

// ---- what the server sends ----

enum class KillReason : std::uint8_t { Ok, Multi, NoAdds };
enum class TankReason : std::uint8_t { Ok, Rows };

inline char const* KillReasonWord(KillReason reason)
{
    return reason == KillReason::Multi ? "multi" : reason == KillReason::NoAdds ? "noadds" : "ok";
}

inline char const* TankReasonWord(TankReason reason)
{
    return reason == TankReason::Rows ? "rows" : "ok";
}

struct StatusFacts
{
    bool active = false;
    std::string owner;               // whose plan is used; empty: nobody's
    bool aoeOn = true;               // the party's area spells are on
    std::uint32_t insideMap = 0;     // the map the player is inside, 0 outside an instance
    std::size_t changed = 0;         // bosses with a plan in every instance
};

inline std::string StatusLine(StatusFacts const& facts)
{
    return WithName("TBM:BOSSPLAN_STATUS|" + Num(facts.active ? 1 : 0) + "|", facts.owner,
        "|" + Num(facts.aoeOn ? 1 : 0) + "|" + Num(facts.insideMap) + "|" + Num(facts.changed));
}

inline std::string InstancesBeginLine(std::size_t count)
{
    return "TBM:BOSSPLAN_INSTANCES_BEGIN|" + Num(count);
}

inline std::string InstanceLine(std::uint32_t map, std::string_view name, bool raid, std::size_t bosses, std::size_t changed)
{
    return WithName("TBM:BOSSPLAN_INSTANCE|" + Num(map) + "|", name,
        std::string("|") + (raid ? "r" : "d") + "|" + Num(bosses) + "|" + Num(changed));
}

inline std::string InstancesEndLine(std::size_t count)
{
    return "TBM:BOSSPLAN_INSTANCES_END|" + Num(count);
}

inline std::string BossesBeginLine(std::uint32_t map, std::size_t bosses, std::size_t adds)
{
    return "TBM:BOSSPLAN_BOSSES_BEGIN|" + Num(map) + "|" + Num(bosses) + "|" + Num(adds);
}

struct BossFacts
{
    std::uint32_t map = 0;
    std::uint32_t key = 0;
    std::string name;
    Plan plan;
    bool defaultAddsFirst = false;
    KillReason killReason = KillReason::Ok;
    TankReason tankReason = TankReason::Ok;
    std::vector<std::uint32_t> members;   // the entries of a multi-boss fight
};

inline std::string BossLine(BossFacts const& boss)
{
    std::string tail = std::string("|") + KillOrderWord(boss.plan.kill) + "|" + (boss.plan.noAoe ? "none" : "default") + "|" +
        (boss.plan.noFear ? "never" : "default") + "|" + (boss.plan.noCc ? "never" : "default") + "|" +
        (boss.plan.spot.set ? "here" : "default") + "|" + (boss.defaultAddsFirst ? "adds" : "tank") + "|" +
        KillReasonWord(boss.killReason) + "|" + TankReasonWord(boss.tankReason) + "|" +
        (boss.members.empty() ? std::string("-") : OrderText(boss.members));
    return WithName("TBM:BOSSPLAN_BOSS|" + Num(boss.map) + "|" + Num(boss.key) + "|", boss.name, tail);
}

// `place`: the add's place in the custom order, 1.., 0 when it is not listed or the boss has no custom order.
inline std::string AddLine(std::uint32_t map, std::uint32_t key, std::uint32_t entry, std::string_view name, bool own, std::size_t place)
{
    return WithName("TBM:BOSSPLAN_ADD|" + Num(map) + "|" + Num(key) + "|" + Num(entry) + "|", name,
        std::string("|") + (own ? "1" : "0") + "|" + Num(place));
}

inline std::string BossesEndLine(std::uint32_t map, std::size_t bosses)
{
    return "TBM:BOSSPLAN_BOSSES_END|" + Num(map) + "|" + Num(bosses);
}

inline std::string RowBeginLine(std::uint32_t map, std::uint32_t key, std::size_t adds)
{
    return "TBM:BOSSPLAN_ROW_BEGIN|" + Num(map) + "|" + Num(key) + "|" + Num(adds);
}

inline std::string RowEndLine(std::uint32_t map, std::uint32_t key)
{
    return "TBM:BOSSPLAN_ROW_END|" + Num(map) + "|" + Num(key);
}

// The place of an entry in a plan's custom order, 1.., 0 when the plan has none or does not list it.
inline std::size_t PlaceOf(Plan const& plan, std::uint32_t entry)
{
    if (plan.kill != KillOrder::Custom)
        return 0;
    auto const at = std::find(plan.order.begin(), plan.order.end(), entry);
    return at == plan.order.end() ? 0 : std::size_t(at - plan.order.begin()) + 1;
}

// ---- `.bot tactics` ----

enum class TacticsKind : std::uint8_t { Show, ShowBoss, SetBoss, ResetAll, Invalid };

enum class TacticsWord : std::uint8_t
{
    None, AddsFirst, BossFirst, DefaultOrder, NoAoe, DefaultAoe, NoFear, DefaultFear, NoCc, DefaultCc, TankHere, DefaultSpot, Reset
};

inline TacticsWord TacticsWordOf(std::string_view word)
{
    struct Row { char const* text; TacticsWord value; };
    static constexpr Row kRows[] =
    {
        { "adds-first", TacticsWord::AddsFirst }, { "boss-first", TacticsWord::BossFirst },
        { "default-order", TacticsWord::DefaultOrder }, { "no-aoe", TacticsWord::NoAoe },
        { "default-aoe", TacticsWord::DefaultAoe }, { "no-fear", TacticsWord::NoFear },
        { "default-fear", TacticsWord::DefaultFear }, { "no-cc", TacticsWord::NoCc },
        { "default-cc", TacticsWord::DefaultCc }, { "tank-here", TacticsWord::TankHere },
        { "default-spot", TacticsWord::DefaultSpot }, { "reset", TacticsWord::Reset },
    };
    for (Row const& row : kRows)
        if (word == row.text)
            return row.value;
    return TacticsWord::None;
}

struct TacticsRequest
{
    TacticsKind kind = TacticsKind::Show;
    std::string boss;                       // the words naming the boss, as typed
    TacticsWord word = TacticsWord::None;
};

// `<boss words> [setting word]`, `reset all`, nothing. The boss words may hold spaces, so the setting is the last word and
// everything before it names the boss. A setting with no boss is a usage error.
inline TacticsRequest ParseTactics(std::string_view args)
{
    TacticsRequest request;
    std::vector<std::string> const words = Words(args);
    if (words.empty())
        return request;
    if (words.size() == 2 && Lower(words[0]) == "reset" && Lower(words[1]) == "all")
    {
        request.kind = TacticsKind::ResetAll;
        return request;
    }
    TacticsWord const last = TacticsWordOf(Lower(words.back()));
    if (last == TacticsWord::None)
    {
        request.kind = TacticsKind::ShowBoss;
        request.boss = Join(words, 0, words.size());
        return request;
    }
    request.word = last;
    request.boss = Join(words, 0, words.size() - 1);
    request.kind = request.boss.empty() ? TacticsKind::Invalid : TacticsKind::SetBoss;
    return request;
}

// The plan after one chat word. `tank-here` is the caller's: it needs the position, so the plan is left as it was.
inline void ApplyTacticsWord(Plan& plan, TacticsWord word)
{
    switch (word)
    {
        case TacticsWord::AddsFirst: plan.kill = KillOrder::AddsFirst; plan.order.clear(); break;
        case TacticsWord::BossFirst: plan.kill = KillOrder::BossFirst; plan.order.clear(); break;
        case TacticsWord::DefaultOrder: plan.kill = KillOrder::Default; plan.order.clear(); break;
        case TacticsWord::NoAoe: plan.noAoe = true; break;
        case TacticsWord::DefaultAoe: plan.noAoe = false; break;
        case TacticsWord::NoFear: plan.noFear = true; break;
        case TacticsWord::DefaultFear: plan.noFear = false; break;
        case TacticsWord::NoCc: plan.noCc = true; break;
        case TacticsWord::DefaultCc: plan.noCc = false; break;
        case TacticsWord::DefaultSpot: plan.spot = Spot(); break;
        case TacticsWord::Reset: plan = Plan(); break;
        default: break;
    }
}

// Whether a word changes the kill order, which a fight of several bosses does not have.
inline bool WordNeedsKillOrder(TacticsWord word)
{
    return word == TacticsWord::AddsFirst || word == TacticsWord::BossFirst;
}

// ---- which boss a typed name means ----

struct NamedBoss
{
    std::uint32_t key = 0;
    std::string name;
    std::vector<std::uint32_t> members;   // the entries of a multi-boss fight
};

struct BossMatch
{
    std::vector<std::size_t> found;       // indexes into the list: one is the boss, more are an ambiguous name, none is unknown
};

// Letters and digits only, lowercase: "Rhahk'Zor" and "rhahk zor" read the same.
inline std::string NameKey(std::string_view text)
{
    std::string out;
    for (char c : text)
        if (std::isalnum(static_cast<unsigned char>(c)) || (static_cast<unsigned char>(c) & 0x80))
            out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

// The entry or key as a number, an exact name, or the one name that holds the typed words. Case does not matter.
inline BossMatch MatchBoss(std::vector<NamedBoss> const& bosses, std::string_view typed)
{
    BossMatch match;
    std::uint32_t entry = 0;
    if (ParseEntry(typed, entry))
    {
        for (std::size_t i = 0; i < bosses.size(); ++i)
            if (bosses[i].key == entry || std::find(bosses[i].members.begin(), bosses[i].members.end(), entry) != bosses[i].members.end())
                match.found.push_back(i);
        return match;
    }
    std::string const want = NameKey(typed);
    if (want.empty())
        return match;
    std::vector<std::size_t> exact;
    for (std::size_t i = 0; i < bosses.size(); ++i)
    {
        std::string const have = NameKey(bosses[i].name);
        if (have == want)
            exact.push_back(i);
        else if (have.find(want) != std::string::npos)
            match.found.push_back(i);
    }
    if (!exact.empty())
        match.found = exact;
    return match;
}

// ---- one plan in plain words ----

struct BossView
{
    std::string name;
    bool multi = false;               // a fight of several bosses: no kill order
    bool defaultAddsFirst = false;
    bool tankPlaced = false;          // the boss's own rows place the tank
    bool noAdds = false;              // no known adds: no custom order
};

inline std::string PlanWords(Plan const& plan, bool brief = false)
{
    std::vector<std::string> parts;
    switch (plan.kill)
    {
        case KillOrder::AddsFirst: parts.push_back("adds first"); break;
        case KillOrder::BossFirst: parts.push_back("boss first"); break;
        case KillOrder::Custom: parts.push_back("own kill order"); break;
        default: break;
    }
    if (plan.noAoe)
        parts.push_back("no area spells");
    if (plan.noFear)
        parts.push_back("no fear");
    if (plan.noCc)
        parts.push_back("no other crowd control");
    if (plan.spot.set)
        parts.push_back("tank holds your spot");
    if (parts.empty())
        return brief ? "default" : "everything default";
    std::string out;
    for (std::string const& part : parts)
        out += (out.empty() ? "" : ", ") + part;
    return out;
}

// The lines for one boss: every setting in plain words, and the custom order by name. `names` maps an entry to its name.
inline std::vector<std::string> BossLines(BossView const& view, Plan const& plan,
    std::vector<std::pair<std::uint32_t, std::string>> const& names)
{
    std::string kill;
    if (view.multi)
        kill = "not available (these bosses share one plan)";
    else if (plan.kill == KillOrder::AddsFirst)
        kill = "adds first";
    else if (plan.kill == KillOrder::BossFirst)
        kill = "boss first";
    else if (plan.kill == KillOrder::Custom)
        kill = "your own order (set in the addon)";
    else
        kill = view.defaultAddsFirst ? "default (the damage dealers kill an add first)" : "default (the damage dealers help the tank on its target)";
    std::string tank = plan.spot.set ? "the tank holds your spot" : view.tankPlaced ? "default (this boss has a fixed tank position)" : "default";
    std::string head = "TortoiseBots: tactics: " + Safe(view.name) + ": kill order " + kill + "; area spells " +
        (plan.noAoe ? "off" : "default") + "; fear " + (plan.noFear ? "never" : "default") + "; other crowd control " +
        (plan.noCc ? "never" : "default") + "; tank position " + tank;
    std::vector<std::string> lines;
    lines.push_back(head);
    if (!view.multi && plan.kill == KillOrder::Custom && !plan.order.empty())
    {
        std::string order;
        for (std::uint32_t entry : plan.order)
        {
            std::string name = std::to_string(entry);
            for (auto const& known : names)
                if (known.first == entry)
                    name = known.second;
            order += (order.empty() ? "" : ", ") + name;
        }
        lines.push_back("TortoiseBots: tactics: " + Safe(view.name) + ": order " + order);
    }
    for (std::string& line : lines)
        line = FitText(line, kMaxLineBytes - 12);
    return lines;
}
}
}
}
