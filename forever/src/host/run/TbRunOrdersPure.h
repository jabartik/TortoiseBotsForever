// Slice 6, package O6 (orders): the PURE half of the run order executor (forever/docs/RUN-S6-O-NOTES.md). Plain data in, plain data out: no core and no
// legacy type, so forever/tools/test_run_orders.cpp runs it standalone, next to the run leader's own header (runtime/DungeonRunPolicy.h) to prove that the
// refusal texts are the ones the policy parses (UnreachableAnswer, ReactTooFarAnswer, LeadNoProgressRefusal, DirectStragglerName, the invalid-target prefix).
//
// What is here: the order parser (P's strings), the refusal/ACK texts in the Turtle shape, the move and direct-step verdicts (the Turtle judge's own pure
// functions from runtime/RemoteCommanderPolicy.h, fed with the facts the core half reads), and the tracker of accepted orders whose queued work is judged
// when the bots' engines have run it.
#pragma once

#include "TbRunTasksPure.h"
#include "ai/playerbot/PullOpeningPolicy.h"
#include "ai/playerbot/policy/combat/StandPullLeashPolicy.h"
#include "runtime/CcOrderFamily.h"
#include "runtime/NoPathStepBackPolicy.h"
#include "runtime/RemoteCommanderPolicy.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace orders
{
enum class Verb : uint8_t
{
    Invalid,        // not an order of the grammar (bad syntax or an unknown word)
    Move,           // move x y z [direct]
    Walk,           // walk <bot> x y z
    Pull,           // pull <handle> [body]
    Pullback,       // pullback <handle>
    Attack,         // attack <handle> [bot]
    Focus,          // focus <handle>
    Portal,         // current plan portal, no caller-supplied target
    Rest,           // rest
    ReviveParty,     // revive party
    Stay,           // stay          (not emitted by the policy: the run's stop and the glue use it)
    Follow,         // follow        (the run's own: the flee chase's withdrawal. `stay` for the lead, `follow` for the rest)
    Hold,           // hold          (+passive in combat and non-combat)
    Summon,         // summon <bot>: the run walks it to the lead bot (no teleport, D3); a commander's is refused
    Cc,             // cc <mark> <handle> [<bot>|<family>] [family] (G8: h8::ApplyCcOrder; no bot: M4's pick)
    CcClear,        // cc clear [<bot> [<mark> <handle>]]           (G8: h8::ClearCcOrder; no bot: every bound bot)
    Open,           // S9 (O9): open <object> <bot>: a door, a lever, a chest (TbRunTasks)
    Loot,           // S9 (O9): loot <corpse or object> <bot> [item]
    LootMethod,     // S9 (O9): lootmethod <ffa|group|rr|master|nbg> [threshold]
    Use,            // S9 (O9): use <item> <bot>: parsed, refused `unsupported` by the executor (the item-use path is not ported)
    Gossip,         // WC: gossip <npc entry> <bot> <option>: the plan's own gossip step (TbRunTasks, GossipOrder)
    Buy,            // quest step: buy <vendor entry> <bot> <item> <count>: the run's own quest row buys its turn-in items
    Quest,          // quest step: quest <npc entry> <bot> <questId>: accept and turn in the run's own quest row
    Rescue,         // rescue from <x> <y> <z> to <x> <y> <z>: the stranded lead bot's own teleport (the run's, never a `cmd`)
    Bring,          // bring <bot>: the run's own teleport of one member to the lead bot (the route return, never a `cmd`)
    Ritual,         // ritual <object> <bot1> <bot2> ... (run-owned aggregate task)
    Sneak,          // #1265 sneak pets away | drink <item> <x y z r> | walk <x y z r> | quiet off | end (the run's own sneak row, TbRunSneak.cpp)
    Unsupported,    // a verb of the grammar the module does not carry out on ForeverCore
};

struct Parsed
{
    Verb verb = Verb::Invalid;
    std::string word;           // the verb word, lower case
    float x = 0, y = 0, z = 0;  // move, walk
    float fromX = 0, fromY = 0, fromZ = 0;  // rescue: where the lead bot was read stranded
    bool skip = false;          // rescue ... skip: the approach cap's teleport (its landing is judged by the executor)
    bool direct = false;        // move ... direct
    float stayRangeYd = 0.0f;   // move, walk: the order's `range <yd>` (DungeonRun::WithStayRange): a tighter stay range than the follow range; 0 = none
    std::string bot;            // walk, attack, summon
    uint64_t handle = 0;        // pull, pullback, attack, focus: the handle of ReadFacts' unit guid (0 when a 32-hex guid)
    std::string targetToken;    // pull, pullback, attack, focus: the raw target token (handle or 32-hex guid)
    bool body = false;          // pull <handle> body
    std::string pullOption;     // pull, pullback: the canonical option text the h3 order parses (`5 ranged`, `body`, empty)
    std::string mark;           // cc, cc clear: the raid mark word, lower case ("" for a `cc clear <bot>`)
    std::string family;         // cc: the family token the policy named after the bot ("" for the plan's own orders)
    RemoteCommander::RitualOrder ritual;
    tasks::TaskOrder task;      // S9 (O9): open, loot, lootmethod, use
    std::string sneakSub;       // sneak: pets | drink | walk | quiet | end
    uint32_t item = 0;          // sneak drink: the item entry
    float radiusYd = 0.0f;      // sneak drink, walk: the arrival radius at x y z
};

inline bool IsGuidHex32(std::string const& token)
{
    if (token.size() != 32)
        return false;
    bool nonZero = false;
    for (char c : token)
    {
        bool const hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!hex)
            return false;
        if (c != '0')
            nonZero = true;
    }
    return nonZero;
}

// The eight raid mark words of a `cc` order (skull parses and is refused by the host: it is the party's kill mark, never a crowd-control mark).
inline bool IsRaidMarkWord(std::string const& word)
{
    for (char const* known : { "star", "circle", "diamond", "triangle", "moon", "square", "cross", "skull" })
        if (word == known)
            return true;
    return false;
}

// The code of a refused `cc` / `cc clear` answer from the host's own code (h8::ApplyCcOrder / ClearCcOrder): the words the policy and `.tb run` know.
inline std::string CcAnswerCode(std::string const& hostCode)
{
    if (hostCode == "bad-mark" || hostCode == "bad-family")
        return "invalid";
    if (hostCode == "no-party")
        return "not-bound";
    if (hostCode == "target-not-found" || hostCode == "bad-target" || hostCode == "target-dead" || hostCode == "not-attackable")
        return "invalid-target";
    if (hostCode == "no-engine" || hostCode == "engine-not-built")
        return "no-engine";
    return "failed";
}

// The canonical option text of a parsed pull (TB PullOptionText, Action.cpp:240-249): "[seconds][ ranged|body]". The h3 order parses this
// same text on the bot's tick, so the command and the executor read one grammar.
inline std::string PullOptionText(ai::PullOrderOption const& option)
{
    std::string text = option.hasSeconds ? std::to_string(option.seconds) : std::string();
    if (option.ranged)
        text += text.empty() ? "ranged" : " ranged";
    if (option.body)
        text += text.empty() ? "body" : " body";
    if (option.stationary)
        text += text.empty() ? "stand" : " stand";
    return text;
}

// The text after the legacy `.bot cmd`: P's own grammar. A refused parse sets `code` (always "invalid" or "unsupported") and the reason in the legacy words.
inline bool ParseOrder(std::string const& order, Parsed& out, std::string& code, std::string& message)
{
    out = Parsed();
    std::vector<std::string> words = RemoteCommander::SplitOrderArgs(order);
    if (words.empty())
    {
        code = "invalid";
        message = "Empty order.";
        return false;
    }
    std::string verb = words[0];
    for (char& c : verb)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.word = verb;
    std::vector<std::string> const args(words.begin() + 1, words.end());
    auto const invalid = [&](std::string const& usage)
    {
        code = "invalid";
        message = "Usage: " + usage;
        return false;
    };
    auto const targetOf = [&](std::string const& token, uint64_t& handleOut, std::string& tokenOut)
    {
        uint64_t raw = 0;
        if (RemoteCommander::ParseGuid(token, raw) && raw != 0)
        {
            handleOut = raw;
            tokenOut = token;
            return true;
        }
        if (IsGuidHex32(token))
        {
            handleOut = 0;
            tokenOut = token;
            return true;
        }
        return false;
    };
    // `range <yd>` closes a move or a walk order (DungeonRun::WithStayRange): the run's own tighter stay range. A range of 0 or less, or one
    // on a `direct` move (a straight line takes none), is no order the run sends.
    float stayRangeYd = 0.0f;
    std::vector<std::string> plain = args;
    if (plain.size() >= 2 && plain[plain.size() - 2] == "range" && (verb == "move" || verb == "walk"))
    {
        char* end = nullptr;
        float const yd = std::strtof(plain.back().c_str(), &end);
        if (!end || *end != '\0' || !(yd > 0.0f) || !(yd < 100.0f))
            return invalid(verb == "move" ? "move <x> <y> <z> [direct|range <yd>] (map coordinates on the lead bot's map)"
                                          : "walk <bot> <x> <y> <z> [range <yd>]");
        stayRangeYd = yd;
        plain.resize(plain.size() - 2);
    }
    if (verb == "move")
    {
        RemoteCommander::MoveOrder request;
        std::string rest;
        for (size_t i = 0; i < plain.size(); ++i)
            rest += (i ? " " : "") + plain[i];
        if (!RemoteCommander::ParseMoveOrder(rest, request) || (request.direct && stayRangeYd > 0.0f))
            return invalid("move <x> <y> <z> [direct|range <yd>] (map coordinates on the lead bot's map)");
        out.stayRangeYd = stayRangeYd;
        out.verb = Verb::Move;
        out.x = request.point.x;
        out.y = request.point.y;
        out.z = request.point.z;
        out.direct = request.direct;
        return true;
    }
    if (verb == "walk")
    {
        // Issue #1265: `walk <bot> <x> <y> <z> direct` is that one bot's own direct crossing (the exact hop's landing hold, DungeonRun::NotLandedArrivalHeld):
        // a straight line to the point, judged for that bot alone. It takes no range.
        bool const directWalk = plain.size() == 5 && plain.back() == "direct" && stayRangeYd <= 0.0f;
        if (directWalk)
            plain.pop_back();
        std::string rest;
        for (size_t i = 1; i < plain.size(); ++i)
            rest += (i > 1 ? " " : "") + plain[i];
        RemoteCommander::MovePoint point;
        if (plain.size() != 4 || !RemoteCommander::ParseMovePoint(rest, point))
            return invalid("walk <bot> <x> <y> <z> [range <yd>]");
        out.stayRangeYd = stayRangeYd;
        out.verb = Verb::Walk;
        out.direct = directWalk;
        out.bot = plain[0];
        out.x = point.x;
        out.y = point.y;
        out.z = point.z;
        return true;
    }
    if (verb == "pull" || verb == "pullback")
    {
        std::string const usage = "pull|pullback <guid> [seconds 0-60] [ranged|body] (pullback also takes stand)";
        if (args.empty() || !targetOf(args[0], out.handle, out.targetToken))
            return invalid(usage);
        out.verb = verb == "pull" ? Verb::Pull : Verb::Pullback;
        std::string optionText;
        for (size_t i = 1; i < args.size(); ++i)
            optionText += (i > 1 ? " " : "") + args[i];
        ai::PullOrderOption option;
        // `stand` is a pullback's word (the shot from where the tank stands); a plain pull walks in, so it refuses it.
        if (!ai::ParsePullOrderOption(optionText, option) || (verb == "pull" && option.stationary))
            return invalid(usage);
        out.body = option.body;
        out.pullOption = PullOptionText(option);
        return true;
    }
    if (verb == "attack")
    {
        if (args.empty() || args.size() > 2 || !targetOf(args[0], out.handle, out.targetToken))
            return invalid("attack <guid> [bot]");
        out.verb = Verb::Attack;
        if (args.size() == 2)
            out.bot = args[1];
        return true;
    }
    if (verb == "focus")
    {
        if (args.size() != 1 || !targetOf(args[0], out.handle, out.targetToken))
            return invalid("focus <guid>");
        out.verb = Verb::Focus;
        return true;
    }
    if (verb == "rescue")
    {
        // rescue [<bot>] from <x> <y> <z> to <x> <y> <z> [skip] (DungeonRun::StrandedTeleportTick): the run's own teleport of the lead
        // bot, or of a member of an approach skip (<bot>), to a point it already walked, never a `.tb cmd` order. `skip`: the approach
        // cap's teleport, whose landing the executor judges (DoRescue).
        std::size_t const at = (!args.empty() && args[0] != "from") ? 1 : 0;
        bool const skip = args.size() == at + 9 && args[at + 8] == "skip";
        if ((args.size() != at + 8 && !skip) || args[at] != "from" || args[at + 4] != "to")
            return invalid("rescue [<bot>] from <x> <y> <z> to <x> <y> <z> [skip]");
        RemoteCommander::MovePoint from, to;
        if (!RemoteCommander::ParseMovePoint(args[at + 1] + " " + args[at + 2] + " " + args[at + 3], from) ||
            !RemoteCommander::ParseMovePoint(args[at + 5] + " " + args[at + 6] + " " + args[at + 7], to))
            return invalid("rescue [<bot>] from <x> <y> <z> to <x> <y> <z> [skip]");
        out.verb = Verb::Rescue;
        out.bot = at ? args[0] : std::string();
        out.skip = skip;
        out.fromX = from.x;
        out.fromY = from.y;
        out.fromZ = from.z;
        out.x = to.x;
        out.y = to.y;
        out.z = to.z;
        return true;
    }
    if (verb == "bring")
    {
        // bring <bot>: the run's own teleport of one member to the lead bot (DungeonRun::RouteReturnTick): a member that
        // made no way to the lead bot for the route's stall budget. Bot-only, and never a `.tb cmd`.
        if (args.size() != 1)
            return invalid("bring <bot>");
        out.verb = Verb::Bring;
        out.bot = args[0];
        return true;
    }
    if (verb == "stay")
    {
        // The run's own stop of ONE member (RouteReturnTick: a route-returning bot that stalls stops where it stands); `.tb cmd stay`
        // stays party-wide. The bot token is resolved like `walk`'s and must name a bot of the party.
        if (args.size() > 1)
            return invalid("stay [bot]");
        out.verb = Verb::Stay;
        if (args.size() == 1)
            out.bot = args[0];
        return true;
    }
    if (verb == "portal" || verb == "portal-gather")
    {
        if (!args.empty())
            return invalid("portal");
        out.verb = Verb::Portal;
        return true;
    }
    if (verb == "rest" || verb == "follow" || verb == "hold")
    {
        if (!args.empty())
            return invalid(verb);
        out.verb = verb == "rest" ? Verb::Rest : verb == "follow" ? Verb::Follow : Verb::Hold;
        return true;
    }
    if (verb == "revive")
    {
        if (args.size() == 1 && (args[0] == "party" || args[0] == "Party" || args[0] == "PARTY"))
        {
            out.verb = Verb::ReviveParty;
            return true;
        }
        code = "unsupported";
        message = "Only `revive party` is carried out: a single bot's revive is not ported.";
        return false;
    }
    if (verb == "summon")
    {
        if (args.size() != 1)
            return invalid("summon <bot>");
        out.verb = Verb::Summon;
        out.bot = args[0];
        return true;
    }
    if (verb == "cc")
    {
        auto const lower = [](std::string text)
        {
            for (char& c : text)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return text;
        };
        if (!args.empty() && lower(args[0]) == "clear")
        {
            // cc clear: every bound bot's crowd-control mark goes (M4, D13). cc clear <bot> [<mark> <handle>]: the bot's crowd-control mark goes; the icon
            // only while it still holds that unit.
            if (args.size() == 1)
            {
                out.verb = Verb::CcClear;
                return true;
            }
            if (args.size() != 2 && args.size() != 4)
                return invalid("cc clear [<bot> [<mark> <guid>]]");
            out.verb = Verb::CcClear;
            out.bot = args[1];
            if (args.size() == 4)
            {
                out.mark = lower(args[2]);
                if (!IsRaidMarkWord(out.mark) || !targetOf(args[3], out.handle, out.targetToken))
                    return invalid("cc clear [<bot> [<mark> <guid>]]");
            }
            return true;
        }
        // cc <mark> <handle> [<bot>|<family>] [family] (M4, D13): the run names the bot always; `.tb cmd` may leave it out, and then the module picks the
        // bot from the run's cc table. With three words the last is a family when CcOrderFamilyKnown says so (and it is not `none`), else a bot; a bot
        // named like a family word writes the four-word form `cc <mark> <guid> <bot> none`.
        if (args.size() < 2 || args.size() > 4)
            return invalid("cc <mark> <guid> [<bot>|<family>] [family]");
        out.mark = lower(args[0]);
        if (!IsRaidMarkWord(out.mark) || !targetOf(args[1], out.handle, out.targetToken))
            return invalid("cc <mark> <guid> [<bot>|<family>] [family]");
        if (args.size() == 4 && !DungeonRun::CcOrderFamilyKnown(args[3]))
            return invalid("cc <mark> <guid> [<bot>|<family>] [family]");
        out.verb = Verb::Cc;
        if (args.size() == 3 && DungeonRun::CcOrderFamilyKnown(args[2]) && DungeonRun::CcFamilyTokenNorm(args[2]) != "none")
            out.family = DungeonRun::CcFamilyTokenNorm(args[2]);
        else if (args.size() >= 3)
            out.bot = args[2];
        if (args.size() == 4)
            out.family = DungeonRun::CcFamilyTokenNorm(args[3]);
        return true;
    }
    // S9 (O9): the task verbs have a grammar and an executor (TbRunTasks); `use` is parsed and then refused by the executor with its own reason.
    // `buy` and `quest` are the run's own quest step's orders and are refused for a `.tb cmd` by the executor.
    if (verb == "loot" || verb == "open" || verb == "lootmethod" || verb == "use" || verb == "gossip" || verb == "buy" || verb == "quest")
    {
        if (!tasks::ParseTaskOrder(verb, args, out.task, code, message))
            return false;
        out.verb = verb == "loot" ? Verb::Loot : verb == "open" ? Verb::Open : verb == "lootmethod" ? Verb::LootMethod
                 : verb == "gossip" ? Verb::Gossip : verb == "buy" ? Verb::Buy : verb == "quest" ? Verb::Quest : Verb::Use;
        out.bot = out.task.bot;
        return true;
    }
    if (verb == "sneak")
    {
        // #1265 the sneak row's aggregate orders, the run's own (a `.tb cmd` is refused by the executor): every member gets the same act in one tick.
        std::string const usage = "sneak pets away | drink <item> <x> <y> <z> <radius> | walk <x> <y> <z> <radius> [<bot>] | quiet off | end";
        if (args.empty())
            return invalid(usage);
        out.verb = Verb::Sneak;
        out.sneakSub = args[0];
        if (args[0] == "pets" && args.size() == 2 && args[1] == "away")
            return true;
        if (args[0] == "quiet" && args.size() == 2 && args[1] == "off")
            return true;
        if (args[0] == "end" && args.size() == 1)
            return true;
        // drink <item> <x> <y> <z> <radius> and walk <x> <y> <z> <radius>: the end of the walk, so the executor leaves a bot already there alone.
        bool const drink = args[0] == "drink" && args.size() == 6;
        if (drink || (args[0] == "walk" && (args.size() == 5 || args.size() == 6)))
        {
            std::size_t const at = drink ? 2 : 1;
            if (drink)
            {
                char* end = nullptr;
                unsigned long const entry = std::strtoul(args[1].c_str(), &end, 10);
                if (!end || *end != '\0' || entry == 0 || entry >= 0x7fffffffUL)
                    return invalid(usage);
                out.item = static_cast<uint32_t>(entry);
            }
            RemoteCommander::MovePoint point;
            char* end = nullptr;
            float const radius = std::strtof(args[at + 3].c_str(), &end);
            if (!RemoteCommander::ParseMovePoint(args[at] + " " + args[at + 1] + " " + args[at + 2], point) || !end || *end != '\0' ||
                !(radius > 0.0f) || !(radius <= 100.0f))
                return invalid(usage);
            out.x = point.x;
            out.y = point.y;
            out.z = point.z;
            out.radiusYd = radius;
            if (!drink && args.size() == 6)
                out.bot = args[5];      // one walker only (the way back after it lost the invisibility)
            return true;
        }
        return invalid(usage);
    }
    if (verb == "ritual")
    {
        if (!RemoteCommander::ParseRitualOrder(args, out.ritual))
            return invalid("ritual <object> <bot1> <bot2> [<bot3> ...]");
        out.verb = Verb::Ritual;
        return true;
    }
    for (char const* known : { "escape", "fetch", "return", "rejoin", "state", "enter" })
        if (verb == known)
        {
            out.verb = Verb::Unsupported;
            code = "unsupported";
            message = "The order `" + verb + "` is not carried out on ForeverCore.";
            return false;
        }
    code = "invalid";
    message = "Usage: attack <guid> [bot] / pull|pullback <guid> [seconds 0-60] [ranged|body] (pullback also takes stand) / focus <guid> / cc <mark> <guid> [<bot>|<family>] [family] / cc clear [<bot> [<mark> <guid>]] / move <x> <y> <z> [direct] / walk <bot> <x> <y> <z> / bring <bot> / stay / follow / hold / rest / revive party / open <object> <bot> / loot <corpse or object> <bot> [item] / lootmethod <ffa|group|rr|master|nbg> [threshold]";
    return false;
}

// ---- the answer texts, in the Turtle shape (commands/CommandShared.cpp:75-96) ----

inline std::string ProtocolSafe(std::string value)
{
    for (char& c : value)
        if (c == '|' || c == '\r' || c == '\n')
            c = ' ';
    return value;
}

inline std::string RefusalText(std::string const& code, std::string const& message)
{
    return code + ": " + ProtocolSafe(message);
}

inline std::string AckText(std::string const& scope, uint32_t count)
{
    return ProtocolSafe(scope) + " " + std::to_string(count);
}

// ---- verdicts ----

struct Judged
{
    bool ok = true;
    std::string code;
    std::string text;           // RefusalText(...) when !ok
};

inline Judged Refused(std::string const& code, std::string const& message)
{
    Judged j;
    j.ok = false;
    j.code = code;
    j.text = RefusalText(code, message);
    return j;
}

// CommanderMove's verdict and the three texts (Commander.cpp:3636-3657): the point is refused when it is too far for the stay strategy (ReactDistance), has
// no navmesh path, or is not on walkable ground. The no-progress mark rides on an unreachable answer whose path ends where the mover stands.
inline Judged JudgeMove(RemoteCommander::MoveFacts const& facts)
{
    RemoteCommander::MoveVerdict const verdict = RemoteCommander::CheckMove(facts);
    if (verdict == RemoteCommander::MoveVerdict::Ok)
        return Judged();
    std::string message;
    if (verdict == RemoteCommander::MoveVerdict::TooFar)
        message = "The point is more than " + std::to_string(static_cast<uint32_t>(facts.maxDistance)) +
            " yd (AiPlayerbot.ReactDistance) from the lead bot. Move in shorter legs.";
    else if (verdict == RemoteCommander::MoveVerdict::NoPath)
    {
        message = std::string("The lead bot has no walkable path to that point ") + NoPathBack::kNoRouteMark + ".";
        if (RemoteCommander::NoProgressFromLead(facts))
            message += std::string(" Every path from the lead bot ends where it stands") + ".";
    }
    else
        message = "The point is not on walkable ground (the path ends more than 5 yd from it).";
    return Refused(RemoteCommander::MoveVerdictCode(verdict), message);
}

// The direct-step distance refusal's wording: a run's own plan row may drop farther down; a person's command keeps 8 yd down.
inline std::string DirectStepLimitText(bool runOwned)
{
    std::string const head = "The point is more than " +
        std::to_string(static_cast<uint32_t>(RemoteCommander::kDirectMaxDistance)) + " yd (or " +
        std::to_string(static_cast<uint32_t>(RemoteCommander::kDirectMaxVertical)) + " yd up";
    if (runOwned)
        return head + ", " + std::to_string(static_cast<uint32_t>(RemoteCommander::kDirectMaxVerticalRunDown)) + " yd down)";
    return head + " or down)";
}

// Direct-step precheck before any height, line-of-sight or follower pathfinding: distance limits first, then the lead's queue room.
inline Judged DirectStepPrecheck(float horizontal, float vertical, bool leadQueueReady, bool runOwned = false)
{
    RemoteCommander::DirectVerdict const step = RemoteCommander::CheckDirectStep(horizontal, vertical, runOwned);
    if (step != RemoteCommander::DirectVerdict::Ok)
        return Refused(RemoteCommander::DirectVerdictCode(step), DirectStepLimitText(runOwned) + ". A direct step is short: walk closer first.");
    if (!leadQueueReady)
        return Refused("queue-full", "The lead bot's order queue is full.");
    return Judged();
}

// One follower of a direct step as the core half measured it, in TortoiseBots' terms: a follower walks to the lead bot's spot first, then on along the lead
// bot's line. The join itself is chosen here, from these raw reads, so the facts glue and the executor ask one question.
struct DirectFollower
{
    std::string name;
    bool alive = true;
    bool landed = false;                // already on the direct step's landing (within kArriveYd of its point): never crossed
    bool across = false;                // already past this drop by the chain rule: no crossing, does not refuse the step
    bool acrossPlain = false;           // already across a plain direct landing (DirectFollowerAcross): no crossing join, no order at all
    float horizontalToLead = 0.0f;      // 2D, the follower to the lead's spot
    float verticalToLead = 0.0f;
    bool seesLead = false;              // line of sight to the lead bot (both ends raised kDirectLosHeight)
    bool pathComplete = false;          // a complete navmesh path from the follower to the lead bot's spot
    float pathLength = -1.0f;           // its length, yd
    bool ownLine = false;               // OwnDirectLineFits: its own straight line to the point is safe
};

// How the follower of a direct step is walked, as TortoiseBots walks it: to the lead bot's spot first (Path: on the navmesh; Straight: straight there when it
// stands beside it), then along the lead bot's line to the point; Own walks its own straight line to the point, never the lead bot's.
struct DirectWalk
{
    bool ok = false;                    // a real join (never None)
    bool launch = false;                // walk to the launch (the lead bot's spot) before the landing
    float launchX = 0.0f, launchY = 0.0f, launchZ = 0.0f;
    float x = 0.0f, y = 0.0f, z = 0.0f; // the landing (the point's floor)
};

inline DirectWalk FollowerWalk(RemoteCommander::DirectJoin join, float leadX, float leadY, float leadZ, float x, float y, float z)
{
    DirectWalk walk;
    walk.x = x;
    walk.y = y;
    walk.z = z;
    walk.ok = join != RemoteCommander::DirectJoin::None;
    if (join == RemoteCommander::DirectJoin::Path || join == RemoteCommander::DirectJoin::Straight)
    {
        walk.launch = true;
        walk.launchX = leadX;
        walk.launchY = leadY;
        walk.launchZ = leadZ;
    }
    return walk;
}

// A follower already on a direct step's landing (within arriveYd horizontally of its point and on the destination's
// verified resolved ground, groundZ) is held where it stands: it is never judged for a join and never walked back to
// the lead bot's spot and across again (a landed member must never get an order that sends it back across). A follower
// 2.5 yd under the destination ramp is not landed.
inline bool DirectFollowerLanded(float fx, float fy, float fz, float x, float y, float z, float arriveYd,
    float groundZ)
{
    return RemoteCommander::DirectLandedOnGround(fx, fy, fz, x, y, z, arriveYd, true, groundZ);
}

// Review r5 H2: the same landing test for a queued follower order whose x/y/z carry the verified landing point (z
// its resolved floor). Used at execution, after the queue delay, before holding or building a crossing route.
inline bool DirectFollowerOnLanding(float fx, float fy, float fz, float x, float y, float z, float arriveYd)
{
    return RemoteCommander::DirectLandedOnGround(fx, fy, fz, x, y, z, arriveYd, true, z);
}

// What a queued follower order does now that it is executed: re-check its queue-time landing decision. A crossing
// order whose follower has since landed is done (AlreadyLanded, never sent back); a hold whose follower has left the
// landing is refused (RefusedHoldNotLanded, never freezes it short of the landing).
enum class DirectFollowerExec : uint8_t
{
    Hold,
    Cross,
    AlreadyLanded,
    RefusedHoldNotLanded,
};

inline DirectFollowerExec DirectFollowerExecution(bool hold, bool onLanding)
{
    if (hold)
        return onLanding ? DirectFollowerExec::Hold : DirectFollowerExec::RefusedHoldNotLanded;
    return onLanding ? DirectFollowerExec::AlreadyLanded : DirectFollowerExec::Cross;
}

// Review r7: a follower that landed while its crossing was queued (AlreadyLanded) is held on the landing exactly as one that had
// landed at dispatch (Hold): movement stopped, a stay placed and recorded as the run's hold. It is never left under its old
// follow or movement order, which could walk it off the landing while the lead bot still crosses.
inline bool DirectFollowerPlacesHold(DirectFollowerExec exec)
{
    return exec == DirectFollowerExec::Hold || exec == DirectFollowerExec::AlreadyLanded;
}

// #direct-gather: whether this follower has a join to the lead bot, as JudgeDirect and PlanDirectFollower judge it.
inline bool DirectFollowerJoined(DirectFollower const& f)
{
    return RemoteCommander::ChooseDirectJoin(f.horizontalToLead, f.verticalToLead, f.seesLead, f.pathComplete,
        f.pathLength, f.ownLine) != RemoteCommander::DirectJoin::None;
}

// The server's `acrossPlain` of one follower of a run's plain direct step: the shared rule
// (RemoteCommander::DirectAcrossFollower), never for a landed or a joined one.
inline bool DirectFollowerAcross(DirectFollower const& f, bool sameMapCopy, bool airborne, float fx, float fy, float fz,
    float landingX, float landingY, float groundZ, float startX, float startY, bool pathReaches, float pathLengthYd)
{
    return !f.landed && RemoteCommander::DirectAcrossFollower(f.alive, sameMapCopy, airborne, DirectFollowerJoined(f),
        fx, fy, fz, landingX, landingY, groundZ, startX, startY, pathReaches, pathLengthYd);
}

// What a living follower of a direct step does: a landed one holds (a stay, no crossing route); every other takes its join.
struct DirectFollowerPlan
{
    bool hold = false;                  // already on the landing: stay there, no move-direct order
    bool skip = false;                  // already across the landing: no order at all, his normal follow takes him to it
    RemoteCommander::DirectJoin join = RemoteCommander::DirectJoin::None;
    DirectWalk walk;
};

inline DirectFollowerPlan PlanDirectFollower(bool alive, bool landed, DirectFollower const& f,
    float leadX, float leadY, float leadZ, float x, float y, float z)
{
    DirectFollowerPlan plan;
    if (!alive)
        return plan;
    if (f.acrossPlain)
    {
        plan.skip = true;
        return plan;
    }
    if (landed)
    {
        plan.hold = true;
        return plan;
    }
    plan.join = RemoteCommander::ChooseDirectJoin(f.horizontalToLead, f.verticalToLead, f.seesLead, f.pathComplete, f.pathLength, f.ownLine);
    plan.walk = FollowerWalk(plan.join, leadX, leadY, leadZ, x, y, z);
    return plan;
}

// CommanderMoveDirect's checks for the LEAD (Commander.cpp:3810-3865) and the followers' joins (the lead bot's spot, then its line; TortoiseBots commit
// 562459f15). `groundValid` false = no floor read. runOwned: a run's own plan row or a member's own direct crossing, which may drop to
// kDirectMaxVerticalRunDown and must land on a floor within kDirectDropFloorYd of the row's z.
inline Judged JudgeDirect(std::string const& leadName, float horizontal, float vertical, bool groundValid, float groundZ, float pointZ, bool leadSees,
    std::vector<DirectFollower> const& followers, bool runOwned = false)
{
    RemoteCommander::DirectVerdict const step = RemoteCommander::CheckDirectStep(horizontal, vertical, runOwned);
    if (step != RemoteCommander::DirectVerdict::Ok)
        return Refused(RemoteCommander::DirectVerdictCode(step),
            DirectStepLimitText(runOwned) + " from " + leadName + ". A direct step is short: walk closer first.");
    bool const runDrop = runOwned && vertical < -RemoteCommander::kDirectMaxVertical;
    bool const groundOk = groundValid && (runDrop
        ? RemoteCommander::CheckDirectDropLanding(vertical, groundZ, pointZ) == RemoteCommander::DirectVerdict::Ok
        : RemoteCommander::CheckDirectGround(groundZ, pointZ) == RemoteCommander::DirectVerdict::Ok);
    if (!groundOk)
        return Refused(RemoteCommander::DirectVerdictCode(RemoteCommander::DirectVerdict::NoGround),
            runDrop ? "The point has no landing ground within 1.5 yd below it (or 0.5 yd above it), or the floor lies more than 14.5 yd down."
                    : "The point has no ground within 3 yd below it (or 0.5 yd above it).");
    if (RemoteCommander::CheckDirectLos(leadSees) != RemoteCommander::DirectVerdict::Ok)
        return Refused(RemoteCommander::DirectVerdictCode(RemoteCommander::DirectVerdict::NoLos),
            leadName + " has no line of sight to the point. A direct step does not cut through walls: walk the lead bot to where it sees it first.");
    // The follower the step is refused for: a dead one first (it is the one not with the party), else the one farthest from the lead (as T names it).
    std::string refusedName;
    float refusedYd = -1.0f;
    bool refusedDead = false, refused = false;
    for (DirectFollower const& f : followers)
    {
        if (!f.alive)
        {
            // A dead follower cannot walk, but it alone does not stop the step (the living party crosses; the run's rez rules take the body on). It is
            // named first when the step is refused anyway, as T names it.
            if (!refusedDead)
            {
                refusedName = f.name;
                refusedDead = true;
            }
            continue;
        }
        if (f.landed || f.across || f.acrossPlain)
            continue; // already on the landing or a later landing of the chain: no crossing join (never refuses the step)
        RemoteCommander::DirectJoin const join = RemoteCommander::ChooseDirectJoin(f.horizontalToLead, f.verticalToLead, f.seesLead,
            f.pathComplete, f.pathLength, f.ownLine);
        if (join != RemoteCommander::DirectJoin::None)
            continue;
        refused = true;
        if (!refusedDead && f.horizontalToLead > refusedYd)
        {
            refusedYd = f.horizontalToLead;
            refusedName = f.name;
        }
    }
    if (refused)
        return Refused(RemoteCommander::DirectVerdictCode(RemoteCommander::DirectVerdict::TooFar),
            refusedName + " is not with " + leadName + (refusedDead ? " (dead)" : "") + " (no navmesh path of at most " +
            std::to_string(static_cast<uint32_t>(RemoteCommander::kDirectMaxGatherPath)) + " yd to its spot, and not within " +
            std::to_string(static_cast<uint32_t>(RemoteCommander::kDirectNearLead)) +
            " yd of it on its floor in its sight). A direct step takes the lead bot's line: gather the party on it first.");
    return Judged();
}

// The target of a unit order (attack, focus), as RemoteCommander::CheckOrderTarget judges it, in the legacy words.
inline Judged JudgeTarget(RemoteCommander::TargetFacts const& facts)
{
    RemoteCommander::TargetVerdict const verdict = RemoteCommander::CheckOrderTarget(facts);
    if (verdict == RemoteCommander::TargetVerdict::Ok)
        return Judged();
    return Refused(RemoteCommander::TargetVerdictCode(verdict), RemoteCommander::TargetVerdictText(verdict));
}

// ---- the tracker of accepted orders ----
// An order is accepted when every bot it needs passed the host's pre-flight and was queued. The result of each queued order is known when the bot's
// engine ticks (h3::LastOrder: `queued` until then, `ok` or `fail:<code>` after). The core half records one slot per queued bot; `decisive` marks the
// bots whose result decides the order (the lead for a move or a pull, the named bot for a walk or an attack; every bot of a party-wide order, where one
// success is enough, as T's "No bot of the group accepted the order"), and `required` marks the slots of an order every bot must carry out (a direct
// step's crossing: the whole living party must arrive, so one failure fails the order).
constexpr uint32_t kPendingExpiryMs = 20000;     // a queued order the bot's engine did not run within this long counts as failed (the host expires at 15 s on the next tick)
constexpr size_t kMaxPending = 32;

template <class Key>
struct Slot
{
    Key bot{};
    uint32_t seq = 0;
    bool decisive = true;
    bool required = false;      // every required slot must succeed; mixing with `decisive` is not used
};

template <class Key>
struct PendingOrder
{
    std::string order;          // the string the policy sent
    uint32_t queuedMs = 0;
    std::vector<Slot<Key>> slots;
};

enum class SlotState : uint8_t { Queued, Ok, Failed, Superseded };

struct SlotResult
{
    SlotState state = SlotState::Queued;
    std::string result;         // the host's result text when Failed ("fail:<code>")
};

// The refusal a failed slot settles as. `fail:invalid-target` (a pull whose exact unit is gone or no longer vetted when the bot ran it, TbOrders.cpp)
// keeps its own code, so the policy's invalid-target handling (the wait's walker pull re-reads its walker) sees it; every other failure is `failed`.
inline std::string FailureOf(std::string const& result)
{
    if (result == "fail:invalid-target")
        return RefusalText("invalid-target", "the order's unit is gone or no longer qualifies (" + result + ")");
    if (result == "fail:not-landed")
        return RefusalText("not-landed", "a follower is no longer on the landing the direct step's order held it on (" + result + ")");
    return RefusalText("failed", "the bot's engine could not carry the order out (" + result + ")");
}

// Round 5 (review): a body pull's outbound route (the navmesh way from the walker to its step-off point) is usable for the pack check only when it
// is COMPLETE: at least two vertices, and its last vertex within the body-walk arrival tolerance of the point. An incomplete or empty way (a
// prefix of the request, or no way at all) proves nothing about the walk and is refused before any pack is judged.
inline bool BodyWalkRouteComplete(std::size_t vertices, float endX, float endY, float endZ, float pointX, float pointY,
    float pointZ, float tolYd)
{
    if (vertices < 2)
        return false;
    float const dx = endX - pointX, dy = endY - pointY, dz = endZ - pointZ;
    return dx * dx + dy * dy + dz * dz <= tolYd * tolYd;
}

// Round 6 (review, finding 2): the route the pack check judges must be a real navmesh path. A plain PATHFIND_NORMAL only: the core's shortcut
// (a straight two-point line when mesh tiles are missing, NORMAL|NOT_USING_PATH), an incomplete path (a prefix that made progress), no path,
// and the shortcut bit are refused. The type bits: NORMAL 1, SHORTCUT 2, INCOMPLETE 4, NOPATH 8, NOT_USING_PATH 0x10 (TbRunFacts.cpp).
inline bool BodyWalkPathUsable(std::uint32_t pathType)
{
    constexpr std::uint32_t kNormal = 0x1, kShortcut = 0x2, kIncomplete = 0x4, kNoPath = 0x8, kNotUsingPath = 0x10;
    return (pathType & kNormal) != 0 && (pathType & (kShortcut | kIncomplete | kNoPath | kNotUsingPath)) == 0;
}

// A body pull's step-off point, judged on the navmesh (TbRunFacts.cpp ReadStepOffPoint, body rows only). The candidate has sight from the stand;
// the stand's own path to it decides: Accept when the path ends on the point (3D, inside arriveYd less 0.25 yd); Snap when the path ends beside
// it (2 yd flat, 1.5 yd up), so the point becomes where the path really ends; Skip otherwise, and the search goes on. A route of fewer than two
// vertices, or one that is not a plain navmesh path (BodyWalkPathUsable), is always Skip.
enum class StepOffMeshPick : std::uint8_t
{
    Accept,
    Snap,
    Skip,
};
inline StepOffMeshPick StepOffOnMesh(std::uint32_t pathType, std::size_t vertices, float endX, float endY, float endZ, float candX, float candY,
    float candZ, float arriveYd)
{
    if (vertices < 2 || !BodyWalkPathUsable(pathType))
        return StepOffMeshPick::Skip;
    if (BodyWalkRouteComplete(vertices, endX, endY, endZ, candX, candY, candZ, arriveYd - 0.25f))
        return StepOffMeshPick::Accept;
    float const dx = endX - candX, dy = endY - candY;
    if (std::sqrt(dx * dx + dy * dy) <= 2.0f && std::fabs(endZ - candZ) <= 1.5f)
        return StepOffMeshPick::Snap;
    return StepOffMeshPick::Skip;
}

// The tail of the refusal "is not read in full" (DoWalk, TbRunOrders.cpp): where the way ended, and how far that is from the step-off point (3D).
// An empty way says so instead of printing the origin as its end.
inline std::string BodyWalkUnreadTail(std::size_t vertices, float endX, float endY, float endZ, float pointX, float pointY, float pointZ)
{
    if (vertices == 0)
        return " (the way has no points).";
    float const dx = endX - pointX, dy = endY - pointY, dz = endZ - pointZ;
    char buf[160];
    std::snprintf(buf, sizeof buf, " (the way ends %.1f yd from it, at %.1f %.1f %.1f).", std::sqrt(dx * dx + dy * dy + dz * dz), endX, endY, endZ);
    return buf;
}

// Round 5 (review): whether one route vertex lies inside the tank's roam bound of the firing stand (3D, the metric of ai::PlanDistance). A
// route with ANY vertex beyond the bound is a detour the tank's leash and tank hold do not cover, and is refused.
inline bool BodyWalkVertexInRoam(float x, float y, float z, float standX, float standY, float standZ, float boundYd)
{
    float const dx = x - standX, dy = y - standY, dz = z - standZ;
    return dx * dx + dy * dy + dz * dz <= boundYd * boundYd;
}

// One idle pack beside a body-pull outbound route leg (TbRunOrders.cpp DoWalk). `otherFloor` marks a pack more than
// kBodyPullFloorDz off the step-off point's height that neither a direct sight line nor a navmesh route from the tank
// reaches: TortoiseBots.Run.BodyPullFloorFilter drops it from the veto (DungeonRun::BodyPullScanOtherFloor).
struct BodyWalkPack
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float reachYd = 0.0f;
    bool otherFloor = false;
};

// The executor's pack veto for the body pull's outbound walk: any leg whose line passes within a pack's aggro reach plus
// the idle margin refuses the order, unless the floor filter has put that pack on another floor (not counted).
template <class Point>
inline bool BodyWalkRoutePackVeto(std::vector<Point> const& route, std::vector<BodyWalkPack> const& packs, float idleMarginYd)
{
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        ai::StandPullWalkPoint const a{route[i - 1].x, route[i - 1].y, route[i - 1].z};
        ai::StandPullWalkPoint const b{route[i].x, route[i].y, route[i].z};
        for (BodyWalkPack const& pack : packs)
        {
            if (pack.otherFloor)
                continue;
            ai::StandPullWalkPoint const at{pack.x, pack.y, pack.z};
            if (ai::StandPullSegmentDistanceYd(a, b, at) <= pack.reachYd + idleMarginYd)
                return true;
        }
    }
    return false;
}

// What one slot of a pending order reads, from the bot's newest order (`lastSeq`, `lastResult`) and, by number, from the outcome ring
// (`own`). Once a newer order has taken the bot's record, the slot is read by its OWN word: superseded only when none is known any more
// (never held, or dropped from the ring) or when the host withdrew the order unrun (fail:cancelled). `cancelCounts`: the stand hold's
// walk, whose withdrawal the hold is told about.
template <class Own>
inline SlotResult ReadSlot(uint32_t seq, uint32_t lastSeq, std::string const& lastResult, Own own, bool cancelCounts)
{
    SlotResult r;
    if (lastSeq > seq)
    {
        std::string word;
        if (!own(seq, word) || word == "fail:evicted" || (word == "fail:cancelled" && !cancelCounts))
            r.state = SlotState::Superseded;
        else if (word == "ok")
            r.state = SlotState::Ok;
        else if (word.compare(0, 5, "fail:") == 0)
        {
            r.state = SlotState::Failed;
            r.result = word;
        }
    }
    else if (lastSeq == seq && lastResult == "ok")
        r.state = SlotState::Ok;
    else if (lastSeq == seq && lastResult.compare(0, 5, "fail:") == 0)
    {
        r.state = SlotState::Failed;
        r.result = lastResult;
    }
    return r;
}

// One look at a pending order. Returns true when it is settled (drop it); `failure` is then non-empty exactly when the order failed: no decisive bot
// carried it out and at least one reported a failure (or never ran it), or one required bot failed. A decisive success settles it as done at once; every
// required slot must succeed (all are waited for, any failure settles it as failed at once). A superseded slot (a later order of the same bot replaced its
// result) says nothing.
template <class Key, class Lookup>
inline bool Settle(PendingOrder<Key> const& pending, uint32_t nowMs, Lookup lookup, std::string& failure)
{
    failure.clear();
    size_t waiting = 0, failed = 0;
    std::string firstFailure;
    for (Slot<Key> const& slot : pending.slots)
    {
        if (!slot.decisive && !slot.required)
            continue;
        SlotResult r = lookup(slot.bot, slot.seq);
        if (r.state == SlotState::Queued && nowMs - pending.queuedMs > kPendingExpiryMs)
        {
            r.state = SlotState::Failed;
            r.result = "fail:expired";
        }
        if (slot.required)
        {
            if (r.state == SlotState::Failed)
            {
                failure = FailureOf(r.result);
                return true;
            }
            if (r.state == SlotState::Queued)
                ++waiting;
            continue;
        }
        switch (r.state)
        {
            case SlotState::Ok:
                return true;
            case SlotState::Queued:
                ++waiting;
                break;
            case SlotState::Failed:
                if (!failed++)
                    firstFailure = r.result;
                break;
            case SlotState::Superseded:
                break;
        }
    }
    if (waiting)
        return false;
    if (failed)
        failure = FailureOf(firstFailure);
    return true;
}
}
}
}
