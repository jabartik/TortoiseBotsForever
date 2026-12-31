// Standalone test of the PURE half of the run order executor (forever/src/host/run/TbRunOrdersPure.h; package O6, forever/docs/RUN-S6-O-NOTES.md):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_orders.cpp -o /tmp/test_run_orders && /tmp/test_run_orders
// It runs next to the run leader's own header (runtime/DungeonRunPolicy.h) so that every refusal text is checked against the policy's parsers.
#include "forever/src/host/run/TbRunOrdersPure.h"
#include "forever/src/host/TbOrderOutcomePure.h"
#include "runtime/DungeonRunPolicy.h"

#include <cmath>
#include <cstdio>
#include <map>

namespace od = TortoiseBots::run::orders;
namespace DR = TortoiseBots::DungeonRun;
namespace RC = TortoiseBots::RemoteCommander;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static od::Parsed Parse(std::string const& order, bool expect = true)
{
    od::Parsed p;
    std::string code, message;
    bool const ok = od::ParseOrder(order, p, code, message);
    if (ok != expect)
        std::printf("  parse of '%s': ok=%d code=%s msg=%s\n", order.c_str(), ok, code.c_str(), message.c_str());
    CHECK(ok == expect);
    return p;
}

static std::string CodeOf(std::string const& order)
{
    od::Parsed p;
    std::string code, message;
    od::ParseOrder(order, p, code, message);
    return code;
}

static void TestParse()
{
    // The strings the policy builds (DungeonRunPolicy.h: MoveOrder 3408, WalkOrder 3415, pull/pullback 11716, attack 10309, focus 10652, rest 22903, revive 22084).
    od::Parsed p = Parse(DR::MoveOrder(-405.3f, 12.5f, -19.9f, false));
    CHECK(p.verb == od::Verb::Move && !p.direct && std::fabs(p.x + 405.3f) < 0.06f && std::fabs(p.y - 12.5f) < 0.06f && std::fabs(p.z + 19.9f) < 0.06f);
    p = Parse(DR::MoveOrder(1.0f, 2.0f, 3.0f, true));
    CHECK(p.verb == od::Verb::Move && p.direct);
    p = Parse(DR::WalkOrder("Mdpsa", 4.0f, 5.0f, 6.0f));
    CHECK(p.verb == od::Verb::Walk && p.bot == "Mdpsa" && p.z == 6.0f);
    CHECK(p.stayRangeYd == 0.0f);
    // The fight-back stand return and retreat carry a stay range (DR::WithStayRange): parsed off the end, the point unchanged.
    p = Parse(DR::WithStayRange(DR::MoveOrder(393.3f, 320.0f, 9.9f, false), 1.09f));
    CHECK(p.verb == od::Verb::Move && !p.direct && std::fabs(p.x - 393.3f) < 0.06f && std::fabs(p.z - 9.9f) < 0.06f &&
        std::fabs(p.stayRangeYd - 1.09f) < 0.001f);
    p = Parse(DR::WithStayRange(DR::WalkOrder("Prist", 393.3f, 324.0f, 8.2f), 1.09f));
    CHECK(p.verb == od::Verb::Walk && p.bot == "Prist" && std::fabs(p.y - 324.0f) < 0.06f && std::fabs(p.stayRangeYd - 1.09f) < 0.001f);
    CHECK(DR::WithStayRange(DR::MoveOrder(1.0f, 2.0f, 3.0f, true), 1.0f) == DR::MoveOrder(1.0f, 2.0f, 3.0f, true)); // a direct move takes none
    CHECK(DR::WithStayRange(DR::WalkOrder("A", 1.0f, 2.0f, 3.0f), 0.0f) == DR::WalkOrder("A", 1.0f, 2.0f, 3.0f));
    CHECK(DR::WithoutStayRange(DR::WithStayRange(DR::MoveOrder(1.0f, 2.0f, 3.0f, false), 1.0f)) == DR::MoveOrder(1.0f, 2.0f, 3.0f, false));
    Parse("move 1.0 2.0 3.0 range 0", false);
    Parse("move 1.0 2.0 3.0 range x", false);
    Parse("move 1.0 2.0 3.0 direct range 1.0", false);
    Parse("walk Prist 1.0 2.0 3.0 range -1", false);
    // Issue #1265: `walk <bot> <x> <y> <z> direct` is one bot's own direct crossing (DungeonRun::NotLandedArrivalHeld's resend); it takes no range.
    p = Parse(DR::WalkOrder("Prist", 14.0f, 1.0f, 5.0f) + " direct");
    CHECK(p.verb == od::Verb::Walk && p.direct && p.bot == "Prist" && p.z == 5.0f && p.stayRangeYd == 0.0f);
    p = Parse(DR::WalkOrder("Prist", 14.0f, 1.0f, 5.0f));
    CHECK(p.verb == od::Verb::Walk && !p.direct);
    Parse("walk Prist 14.0 1.0 5.0 direct range 1.0", false);
    p = Parse("pull 12 body");
    CHECK(p.verb == od::Verb::Pull && p.handle == 12 && p.body);
    p = Parse("pull 12");
    CHECK(p.verb == od::Verb::Pull && p.handle == 12 && !p.body);
    p = Parse("pullback 4096");
    CHECK(p.verb == od::Verb::Pullback && p.handle == 4096);
    p = Parse("attack 7 Mpriest");
    CHECK(p.verb == od::Verb::Attack && p.handle == 7 && p.bot == "Mpriest");
    p = Parse("attack 7");
    CHECK(p.verb == od::Verb::Attack && p.bot.empty());
    p = Parse("focus 9");
    CHECK(p.verb == od::Verb::Focus && p.handle == 9);
    CHECK(Parse("portal").verb == od::Verb::Portal);
    CHECK(Parse("portal-gather").verb == od::Verb::Portal && Parse("portal-gather").word == "portal-gather");
    CHECK(CodeOf("portal-gather 656243") == "invalid");
    CHECK(CodeOf("portal 656243") == "invalid");
    CHECK(Parse("rest").verb == od::Verb::Rest);
    CHECK(Parse("REST").verb == od::Verb::Rest);
    CHECK(Parse("revive party").verb == od::Verb::ReviveParty);
    CHECK(Parse("stay").verb == od::Verb::Stay);
    CHECK(Parse("follow").verb == od::Verb::Follow);
    p = Parse("summon Mdpsb");
    CHECK(p.verb == od::Verb::Summon && p.bot == "Mdpsb");

    // G8: the run's crowd-control orders (DungeonRunPolicy.h: CcOrderText, CcClearOrder) are carried out (they were `unsupported` before).
    p = Parse("cc moon 77 Mmage");
    CHECK(p.verb == od::Verb::Cc && p.mark == "moon" && p.handle == 77 && p.bot == "Mmage" && p.family.empty());
    p = Parse("cc square 12 Mmage polymorph");
    CHECK(p.verb == od::Verb::Cc && p.family == "polymorph");
    p = Parse("CC Moon 5 Mmage Shackle Undead", false);       // two words after the bot: more than the grammar's four arguments
    p = Parse("cc moon 5 Mmage shackleundead");
    CHECK(p.verb == od::Verb::Cc && p.family == "shackleundead");
    p = Parse("cc clear Mmage");
    CHECK(p.verb == od::Verb::CcClear && p.bot == "Mmage" && p.mark.empty());
    // M4 (tactical orders, D13): `cc <mark> <guid>` is the party pick (no bot named); the third word is the family when it is one, else a bot.
    p = Parse("cc moon 77");
    CHECK(p.verb == od::Verb::Cc && p.mark == "moon" && p.handle == 77 && p.bot.empty() && p.family.empty());
    p = Parse("cc moon 77 polymorph");
    CHECK(p.verb == od::Verb::Cc && p.bot.empty() && p.family == "polymorph");
    p = Parse("cc moon 77 Shackleundead");
    CHECK(p.verb == od::Verb::Cc && p.bot.empty() && p.family == "shackleundead");
    p = Parse("cc moon 77 Mmage polymorph");
    CHECK(p.verb == od::Verb::Cc && p.bot == "Mmage" && p.family == "polymorph");
    // `none` is not a family in the 3-word form: it names a bot. A bot called like a family uses the 4-word form with `none`.
    p = Parse("cc moon 77 none");
    CHECK(p.verb == od::Verb::Cc && p.bot == "none" && p.family.empty());
    p = Parse("cc moon 77 Sap none");
    CHECK(p.verb == od::Verb::Cc && p.bot == "Sap" && p.family == "none");
    // The commander's unit word is the 32-hex guid text `.tb state` prints: the handle stays 0 and the token goes to the executor (as pull and attack).
    p = Parse("cc moon 0000000000000000F130000100000042");
    CHECK(p.verb == od::Verb::Cc && p.handle == 0 && p.targetToken == "0000000000000000F130000100000042" && p.bot.empty());
    p = Parse("cc moon 0000000000000000F130000100000042 Mmage");
    CHECK(p.verb == od::Verb::Cc && p.handle == 0 && p.bot == "Mmage");
    p = Parse("cc clear Mmage moon 0000000000000000F130000100000042");
    CHECK(p.verb == od::Verb::CcClear && p.handle == 0 && p.targetToken.size() == 32 && p.bot == "Mmage" && p.mark == "moon");
    p = Parse("cc clear");
    CHECK(p.verb == od::Verb::CcClear && p.bot.empty() && p.mark.empty());
    p = Parse("cc moon 5 Mmage fear");
    CHECK(p.verb == od::Verb::Cc && p.bot == "Mmage" && p.family == "fear");
    p = Parse("cc clear Mmage moon 77");
    CHECK(p.verb == od::Verb::CcClear && p.bot == "Mmage" && p.mark == "moon" && p.handle == 77);
    {
        // the strings the policy builds parse back to what it meant
        DR::CcPick pick;
        pick.mark = "moon";
        pick.bot = "Mmage";
        p = Parse(DR::CcOrderText(pick, 4242));
        CHECK(p.verb == od::Verb::Cc && p.handle == 4242 && p.bot == "Mmage" && p.mark == "moon");
        DR::Run::CcHold hold;
        hold.bot = "Mmage";
        hold.mark = "moon";
        p = Parse(DR::CcClearOrder(hold, 4242));
        CHECK(p.verb == od::Verb::CcClear && p.handle == 4242 && p.mark == "moon" && p.bot == "Mmage");
    }
    for (char const* bad : { "cc", "cc moon", "cc blue 5", "cc blue 5 Mmage", "cc moon 0", "cc skull x", "cc moon 0 Mmage", "cc moon 5 Mmage dance", "cc moon 5 Mmage fear extra", "cc clear Mmage moon", "cc clear Mmage blue 5" })
    {
        Parse(bad, false);
        CHECK(CodeOf(bad) == "invalid");
    }
    // the host's refusal words map to the order answer's
    CHECK(od::CcAnswerCode("target-dead") == "invalid-target" && od::CcAnswerCode("not-attackable") == "invalid-target");
    CHECK(od::CcAnswerCode("bad-mark") == "invalid" && od::CcAnswerCode("no-party") == "not-bound");
    CHECK(od::CcAnswerCode("no-engine") == "no-engine" && od::CcAnswerCode("failed") == "failed" && od::CcAnswerCode("anything") == "failed");

    // The stranded lead bot's own teleport (DungeonRunPolicy.h StrandedTeleportTick: "rescue from ... to ..."): carried out by the
    // executor (TbRunOrders.cpp DoRescue), so it parses; a broken one is `invalid`.
    p = Parse("rescue from -445.0 101.0 -190.0 to -422.4 82.4 -172.9");
    CHECK(p.verb == od::Verb::Rescue && std::fabs(p.fromX + 445.0f) < 0.1f && std::fabs(p.x + 422.4f) < 0.1f);
    CHECK(CodeOf("rescue from a to 1 2 3") == "invalid");
    CHECK(CodeOf("rescue -445.0 101.0 -190.0 to -422.4 82.4 -172.9") == "invalid");
    // The approach skip's teleport carries a trailing `skip` (its landing is judged by the executor); the plain one does not.
    p = Parse("rescue from -445.0 101.0 -190.0 to -422.4 82.4 -172.9 skip");
    CHECK(p.verb == od::Verb::Rescue && p.skip && std::fabs(p.x + 422.4f) < 0.1f);
    CHECK(!Parse("rescue from -445.0 101.0 -190.0 to -422.4 82.4 -172.9").skip);
    CHECK(CodeOf("rescue from -445.0 101.0 -190.0 to -422.4 82.4 -172.9 walk") == "invalid");
    // A member's teleport of an approach skip names its bot before "from" (the lead bot's has no name).
    p = Parse("rescue Ann from -445.0 101.0 -190.0 to -422.4 82.4 -172.9 skip");
    CHECK(p.verb == od::Verb::Rescue && p.bot == "Ann" && p.skip && std::fabs(p.x + 422.4f) < 0.1f);
    p = Parse("rescue Ann from -445.0 101.0 -190.0 to -422.4 82.4 -172.9");
    CHECK(p.verb == od::Verb::Rescue && p.bot == "Ann" && !p.skip);
    CHECK(Parse("rescue from -445.0 101.0 -190.0 to -422.4 82.4 -172.9").bot.empty());
    CHECK(CodeOf("rescue Ann from -445.0 101.0 -190.0 to -422.4 82.4 -172.9 walk") == "invalid");
    CHECK(CodeOf("rescue Ann -445.0 101.0 -190.0 to -422.4 82.4 -172.9") == "invalid");
    // The route return's own teleport (DungeonRunPolicy.h RouteReturnTick: "bring <bot>"): a host bot brought to the lead
    // bot by the executor (TbRunOrders.cpp DoBring); a broken one is `invalid`.
    p = Parse("bring Mheal");
    CHECK(p.verb == od::Verb::Bring && p.bot == "Mheal");
    CHECK(CodeOf("bring") == "invalid");
    CHECK(CodeOf("bring Mheal Mheal") == "invalid");
    p = Parse("ritual entry:130511@104.8,272.5,-26.5 Abtank Abhunt Abrogue");
    CHECK(p.verb == od::Verb::Ritual && p.ritual.bots.size() == 3 && p.ritual.spec.entry == 130511);
    // #1265 the sneak row's aggregate orders (the policy's SneakOrderText); a broken one is `invalid`.
    p = Parse("sneak pets away");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "pets");
    p = Parse("sneak drink 9172 92.0 155.0 109.5 3.0");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "drink" && p.item == 9172 && p.x == 92.0f && p.z == 109.5f && p.radiusYd == 3.0f);
    p = Parse("sneak walk 92.0 155.0 109.5 4.0");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "walk" && p.x == 92.0f && p.y == 155.0f && p.z == 109.5f && p.radiusYd == 4.0f);
    CHECK(p.bot.empty());
    p = Parse("sneak walk 163.0 154.0 109.5 3.0 Mheal");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "walk" && p.bot == "Mheal" && p.x == 163.0f);
    CHECK(CodeOf("sneak drink 9172 1 2 3 3 Mheal") == "invalid");
    p = Parse("sneak quiet off");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "quiet");
    p = Parse("sneak end");
    CHECK(p.verb == od::Verb::Sneak && p.sneakSub == "end");
    CHECK(CodeOf("sneak") == "invalid");
    CHECK(CodeOf("sneak drink") == "invalid");
    CHECK(CodeOf("sneak drink 9172") == "invalid");
    CHECK(CodeOf("sneak drink 0 1 2 3 3") == "invalid");
    CHECK(CodeOf("sneak drink x 1 2 3 3") == "invalid");
    CHECK(CodeOf("sneak walk 1 2 3") == "invalid");
    CHECK(CodeOf("sneak walk 1 2 3 0") == "invalid");
    CHECK(CodeOf("sneak pets") == "invalid");
    CHECK(CodeOf("sneak quiet on") == "invalid");
    CHECK(CodeOf("sneak end now") == "invalid");
    CHECK(CodeOf("ritual 5 A a") == "invalid");
    CHECK(CodeOf("ritual 5 A") == "invalid");
    CHECK(CodeOf("ritual bad-target A B") == "invalid");
    // Refused by grammar: the verbs the module does not carry out are `unsupported`, a broken one `invalid`.
    for (char const* order : { "escape from 1 2 3 4 5 6", "fetch 1 2 3", "return Mdps 389", "rejoin Mdps",
             "state 5", "enter near" })
    {
        Parse(order, false);
        CHECK(CodeOf(order) == "unsupported");
    }
    for (char const* order : { "", "dance", "move 1 2", "move 1 2 3 sideways", "move nan 2 3", "walk Mdps 1 2", "pull", "pull abc", "attack", "attack 0", "focus", "focus 1 2", "rest now", "revive Mdps" })
    {
        Parse(order, false);
        std::string const code = CodeOf(order);
        CHECK(code == "invalid" || code == "unsupported");
    }
    // S9 (O9): loot, lootmethod, open and use have a grammar now (the executor judges them: forever/tools/test_run_tasks.cpp); a broken one is `invalid`.
    CHECK(Parse("loot 5 Mdps").verb == od::Verb::Loot);
    CHECK(Parse("lootmethod ffa").verb == od::Verb::LootMethod);
    CHECK(Parse("open entry:1 Mdps").verb == od::Verb::Open);
    CHECK(Parse("use 5 Mdps").verb == od::Verb::Use);
    // WC: the plan's own gossip step has a grammar (`gossip <entry> <bot> <option>`, GossipOrder); the executor judges the menu (test_run_tasks).
    CHECK(Parse("gossip 3678 Mtank 1").verb == od::Verb::Gossip);
    CHECK(Parse("gossip 3678 Mtank 1").bot == "Mtank");
    CHECK(Parse("gossip 3678 Mtank 1").task.gossip.index == 1 && Parse("gossip 3678 Mtank 1").task.gossip.entry == 3678);
    CHECK(Parse("gossip 3678 Mtank \"Let the event begin!\"").task.gossip.text == "Let the event begin!");
    for (char const* order : { "loot", "loot 5", "lootmethod", "lootmethod sideways", "open", "open entry:0 Mdps", "use", "use 5" })
    {
        Parse(order, false);
        CHECK(CodeOf(order) == "invalid");
    }
    // M2: the Turtle command's pull options are carried out, in the canonical text the h3 order takes.
    p = Parse("pull 12 5 ranged");
    CHECK(p.verb == od::Verb::Pull && p.handle == 12 && p.pullOption == "5 ranged" && !p.body);
    p = Parse("pull 12 ranged 5");
    CHECK(p.verb == od::Verb::Pull && p.pullOption == "5 ranged");
    p = Parse("pull 12 body");
    CHECK(p.verb == od::Verb::Pull && p.pullOption == "body" && p.body);
    p = Parse("pull 12");
    CHECK(p.verb == od::Verb::Pull && p.pullOption.empty());
    p = Parse("pullback 12 5");
    CHECK(p.verb == od::Verb::Pullback && p.pullOption == "5");
    Parse("pull 12 ranged body", false);
    CHECK(CodeOf("pull 12 ranged body") == "invalid");
    Parse("pullback 12 61", false);
    CHECK(CodeOf("pullback 12 61") == "invalid");
    Parse("pull 12 5 body extra", false);
}

// The refusal texts against the run leader's own parsers (the whole point of "the answer is in the Turtle shape").
static void TestTexts()
{
    RC::MoveFacts f;
    f.maxDistance = 150.0f;
    f.distanceFromLead = 40.0f;
    f.pathType = 0x0001;

    // ok: a complete path that ends on the point
    CHECK(od::JudgeMove(f).ok);

    // too far
    f.distanceFromLead = 200.0f;
    od::Judged j = od::JudgeMove(f);
    CHECK(!j.ok && j.code == "too-far");
    CHECK(DR::ReactTooFarAnswer(j.text));
    CHECK(!DR::UnreachableAnswer(j.text));
    CHECK(DR::DirectStragglerName(j.text).empty());      // a plain too-far is not a direct step's straggler

    // review fix 6: the glue answers a too-far point from the distance alone, before it reads a path: so the verdict must not depend on any path fact
    // (CheckLeadMove returns early on CheckMove == TooFar with pathType 0 and no end facts; the judge must then say the same as with the real ones).
    for (unsigned type : {0u, 0x0001u, 0x0004u, 0x0008u, 0x0010u})
        for (float endOffset : {0.0f, 12.0f})
        {
            RC::MoveFacts far;
            far.maxDistance = 150.0f;
            far.distanceFromLead = 20000.0f;
            far.pathType = type;
            far.endOffset = endOffset;
            far.endFromLead = 0.5f;
            RC::MoveFacts bare = far;
            bare.pathType = 0;
            bare.endOffset = 0.0f;
            bare.endFromLead = -1.0f;
            CHECK(RC::CheckMove(far) == RC::MoveVerdict::TooFar);
            CHECK(RC::CheckMove(bare) == RC::MoveVerdict::TooFar);
            CHECK(od::JudgeMove(far).code == od::JudgeMove(bare).code && od::JudgeMove(far).text == od::JudgeMove(bare).text);
        }
    RC::MoveFacts none;
    none.distanceFromLead = 1.0f;       // no ReactDistance configured: always too far (the early return takes this too)
    none.maxDistance = 0.0f;
    CHECK(RC::CheckMove(none) == RC::MoveVerdict::TooFar);

    // no path, and a path that goes nowhere from the lead's own spot
    f.distanceFromLead = 40.0f;
    f.pathType = 0x0008;
    j = od::JudgeMove(f);
    CHECK(!j.ok && j.code == "unreachable" && DR::UnreachableAnswer(j.text) && DR::IsPathRefusal(j.text) && !DR::LeadNoProgressRefusal(j.text));
    f.pathType = 0x0004;
    f.endFromLead = 0.5f;
    j = od::JudgeMove(f);
    CHECK(!j.ok && j.code == "unreachable" && DR::LeadNoProgressRefusal(j.text) && DR::UnreachableAnswer(j.text));
    // a complete path that ends far from the point
    f.pathType = 0x0001;
    f.endFromLead = 30.0f;
    f.endOffset = 12.0f;
    j = od::JudgeMove(f);
    CHECK(!j.ok && j.code == "off-mesh" && DR::UnreachableAnswer(j.text) && DR::IsPathRefusal(j.text));
    // hold here (within a yard) is ok whatever the path says
    f.distanceFromLead = 0.5f;
    f.pathType = 0x0008;
    CHECK(od::JudgeMove(f).ok);
    // a gather onto the lead's own spot within 3 yd
    f.distanceFromLead = 2.5f;
    f.leadSpotGather = true;
    f.fromRunLeader = true;
    CHECK(od::JudgeMove(f).ok);
    f.leadSpotGather = false;
    CHECK(!od::JudgeMove(f).ok);

    // direct steps (#718): the lead's own checks, then each follower's join onto the lead bot's line
    std::vector<od::DirectFollower> party;
    od::DirectFollower a;
    a.name = "Mpriest";
    a.horizontalToLead = 30.0f;      // a 30 yd navmesh path to the lead bot's spot
    a.pathComplete = true;
    a.pathLength = 30.0f;
    party.push_back(a);
    CHECK(od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party).ok);
    j = od::JudgeDirect("Mtank", 40.0f, 1.0f, true, 20.0f, 20.0f, true, party);
    CHECK(!j.ok && j.code == "too-far" && !DR::ReactTooFarAnswer(j.text));
    j = od::JudgeDirect("Mtank", 10.0f, 1.0f, false, 0.0f, 20.0f, true, party);
    CHECK(!j.ok && j.code == "no-ground");
    j = od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, false, party);
    CHECK(!j.ok && j.code == "no-los");
    // The far follower takes the lead bot's line: to its spot on the navmesh, then across the hole.
    RC::DirectJoin const farJoin = RC::ChooseDirectJoin(a.horizontalToLead, a.verticalToLead, a.seesLead, a.pathComplete, a.pathLength, a.ownLine);
    CHECK(farJoin == RC::DirectJoin::Path);
    od::DirectWalk farWalk = od::FollowerWalk(farJoin, 1.0f, 2.0f, 3.0f, 5.0f, 6.0f, 4.0f);
    CHECK(farWalk.ok && farWalk.launch && farWalk.launchX == 1.0f && farWalk.launchY == 2.0f && farWalk.launchZ == 3.0f);
    CHECK(farWalk.x == 5.0f && farWalk.y == 6.0f && farWalk.z == 4.0f);
    // One without a path that stands beside the lead bot on its floor in its sight: straight to its spot, then the line.
    od::DirectFollower beside;
    beside.name = "Mdps";
    beside.horizontalToLead = 4.0f;
    beside.verticalToLead = 0.5f;
    beside.seesLead = true;
    party.push_back(beside);
    CHECK(od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party).ok);
    RC::DirectJoin const besideJoin = RC::ChooseDirectJoin(beside.horizontalToLead, beside.verticalToLead, beside.seesLead, false, -1.0f, false);
    CHECK(besideJoin == RC::DirectJoin::Straight);
    CHECK(od::FollowerWalk(besideJoin, 1.0f, 2.0f, 3.0f, 5.0f, 6.0f, 4.0f).launch);
    // One on a ledge 2.5 yd below the lead bot with no path and no own line: the step is refused too-far, naming it; nothing moves.
    od::DirectFollower ledge;
    ledge.name = "Mledger";
    ledge.horizontalToLead = 6.0f;
    ledge.verticalToLead = -2.5f;
    party.push_back(ledge);
    j = od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party);
    CHECK(!j.ok && j.code == "too-far" && DR::DirectStragglerName(j.text) == "Mledger");
    CHECK(!od::FollowerWalk(RC::DirectJoin::None, 1.0f, 2.0f, 3.0f, 5.0f, 6.0f, 4.0f).ok);
    // Its own line to the point (in reach and in sight on the lead bot's floor) is a join of its own kind.
    party.back().verticalToLead = 0.5f;
    party.back().ownLine = true;
    CHECK(od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party).ok);
    CHECK(RC::ChooseDirectJoin(party.back().horizontalToLead, party.back().verticalToLead, false, false, -1.0f, true) ==
        RC::DirectJoin::Own);
    od::DirectWalk ownWalk = od::FollowerWalk(RC::DirectJoin::Own, 1.0f, 2.0f, 3.0f, 5.0f, 6.0f, 4.0f);
    CHECK(ownWalk.ok && !ownWalk.launch && ownWalk.x == 5.0f && ownWalk.z == 4.0f);
    // A dead follower alone does not stop the step (the living party crosses); it is named first when the step is refused anyway.
    party.pop_back();
    od::DirectFollower b;
    b.name = "Mdps";
    b.alive = false;
    party.push_back(b);
    CHECK(od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party).ok);
    od::DirectFollower behind;
    behind.name = "Mbehind";
    behind.horizontalToLead = 12.0f;
    party.push_back(behind);
    j = od::JudgeDirect("Mtank", 10.0f, 1.0f, true, 20.0f, 20.0f, true, party);
    CHECK(!j.ok && DR::DirectStragglerName(j.text) == "Mdps");
    CHECK(j.text.find("is not with Mtank (dead)") != std::string::npos);
    CHECK(DR::IsPathRefusal("no-ground: x") && DR::IsPathRefusal("no-los: x"));

    // targets: the invalid-target prefix the pull rules read (DungeonRunPolicy.h:8161 compare(0, 14, "invalid-target"))
    RC::TargetFacts t;
    j = od::JudgeTarget(t);
    CHECK(!j.ok && j.text.compare(0, 14, "invalid-target") == 0);
    t.found = t.inWorld = t.alive = t.attackable = t.visible = true;
    CHECK(od::JudgeTarget(t).ok);
    t.attackable = false;
    CHECK(od::JudgeTarget(t).text.compare(0, 14, "invalid-target") == 0);
    t.attackable = true;
    t.alive = false;
    CHECK(od::JudgeTarget(t).code == "dead-target");
    t.alive = true;
    t.groupMemberOrBot = true;
    CHECK(od::JudgeTarget(t).code == "invalid-target");
    t.groupMemberOrBot = false;
    t.visible = false;
    CHECK(od::JudgeTarget(t).code == "no-target");

    // ack and ProtocolSafe
    CHECK(od::AckText("party", 5) == "party 5");
    CHECK(od::RefusalText("failed", "a|b\nc") == "failed: a b c");
}

struct FakeHost
{
    std::map<int, std::pair<uint32_t, std::string>> last;   // bot -> (seq, result)
    od::SlotResult Look(int bot, uint32_t seq) const
    {
        od::SlotResult r;
        auto it = last.find(bot);
        if (it == last.end())
            return r;
        if (it->second.first > seq)
            r.state = od::SlotState::Superseded;
        else if (it->second.first == seq && it->second.second == "ok")
            r.state = od::SlotState::Ok;
        else if (it->second.first == seq && it->second.second.compare(0, 5, "fail:") == 0)
        {
            r.state = od::SlotState::Failed;
            r.result = it->second.second;
        }
        return r;
    }
};

static void TestSettle()
{
    FakeHost host;
    auto const look = [&](int bot, uint32_t seq) { return host.Look(bot, seq); };
    od::PendingOrder<int> pending;
    pending.order = "pull 5 body";
    pending.queuedMs = 1000;
    pending.slots.push_back({ 1, 10, true });
    std::string failure;
    // queued: waits
    host.last[1] = { 10, "queued" };
    CHECK(!od::Settle(pending, 2000, look, failure) && failure.empty());
    // ok: settled, no failure
    host.last[1] = { 10, "ok" };
    CHECK(od::Settle(pending, 2000, look, failure) && failure.empty());
    // fail: settled with a failure text in the refusal shape
    host.last[1] = { 10, "fail:pull" };
    CHECK(od::Settle(pending, 2000, look, failure) && failure.compare(0, 8, "failed: ") == 0 && failure.find("fail:pull") != std::string::npos);
    // CODEX r8: a wait's walker pull whose exact unit is gone (or no longer vetted) when the bot ran it keeps its own code, so the
    // policy re-reads the walker instead of pausing on a generic failure; every other failure stays `failed`.
    host.last[1] = { 10, "fail:invalid-target" };
    CHECK(od::Settle(pending, 2000, look, failure) && failure.compare(0, 16, "invalid-target: ") == 0);
    CHECK(od::FailureOf("fail:invalid-target").compare(0, 16, "invalid-target: ") == 0);
    CHECK(od::FailureOf("fail:pullback").compare(0, 8, "failed: ") == 0);
    // never ran: expires after 20 s
    host.last[1] = { 10, "queued" };
    CHECK(!od::Settle(pending, 1000 + od::kPendingExpiryMs, look, failure));
    CHECK(od::Settle(pending, 1001 + od::kPendingExpiryMs, look, failure) && failure.find("fail:expired") != std::string::npos);
    // superseded by a later order of the same bot: says nothing
    host.last[1] = { 11, "ok" };
    CHECK(od::Settle(pending, 2000, look, failure) && failure.empty());

    // party-wide: one success is enough, a failure of the others is no failure; a helper's failure is ignored
    od::PendingOrder<int> party;
    party.order = "focus 5";
    party.queuedMs = 0;
    party.slots.push_back({ 1, 20, true });
    party.slots.push_back({ 2, 21, true });
    party.slots.push_back({ 3, 22, false });
    host.last[1] = { 20, "fail:focus" };
    host.last[2] = { 21, "queued" };
    host.last[3] = { 22, "fail:follow" };
    CHECK(!od::Settle(party, 100, look, failure));              // bot 2 is still to run
    host.last[2] = { 21, "ok" };
    CHECK(od::Settle(party, 100, look, failure) && failure.empty());
    host.last[2] = { 21, "fail:focus" };
    CHECK(od::Settle(party, 100, look, failure) && !failure.empty());   // every decisive bot failed
    host.last[3] = { 22, "ok" };
    CHECK(od::Settle(party, 100, look, failure) && !failure.empty());   // a helper's success does not rescue it

    // a direct step's crossing: every member must carry it out, so one failure fails the order and every other success is no rescue
    od::PendingOrder<int> crossing;
    crossing.order = "move 5.0 0.0 0.0 direct";
    crossing.queuedMs = 100;
    crossing.slots.push_back({ 1, 30, false, true });
    crossing.slots.push_back({ 2, 31, false, true });
    host.last[1] = { 30, "ok" };
    host.last[2] = { 31, "queued" };
    CHECK(!od::Settle(crossing, 100, look, failure));                    // the second crossing is still to run
    host.last[2] = { 31, "fail:liquid" };
    CHECK(od::Settle(crossing, 100, look, failure) && failure.compare(0, 8, "failed: ") == 0 &&
        failure.find("fail:liquid") != std::string::npos);
    host.last[2] = { 31, "ok" };
    CHECK(od::Settle(crossing, 100, look, failure) && failure.empty());  // every member crossed
    host.last[1] = { 30, "queued" };
    host.last[2] = { 31, "ok" };
    CHECK(!od::Settle(crossing, 100 + od::kPendingExpiryMs, look, failure));  // the lead's engine has not run it yet
    CHECK(od::Settle(crossing, 101 + od::kPendingExpiryMs, look, failure) && failure.find("fail:expired") != std::string::npos);
}

static void TestWadeGate()
{
    // WadeOrder's permission (DungeonRun::MoveMayWade: the origin flag and a live plan step): a move the run issues for
    // itself may wade shallow water on any leg. The wet bit (ai::kPlanFlagWadeOk) is plan data, not an input, and the wade
    // rule (TbRunLiquid.h, test_run_liquid) judges the depth of every sample, so the permission never lets deep water by.
    CHECK(DR::MoveMayWade(true, true));
    CHECK(!DR::MoveMayWade(false, true));                     // a player's `.tb cmd move`: never the permission (RFC rule)
    CHECK(!DR::MoveMayWade(false, false));                    // a player's order with no run behind it
    CHECK(!DR::MoveMayWade(true, false));                     // the run has no plan, or its step is past the plan's end
    // The bit still marks the probed shallow hops, and the loader keeps refusing it on other row kinds.
    ai::PlanStep move;
    move.kind = ai::PlanStepKind::Move;
    move.flags = ai::kPlanFlagWadeOk;
    CHECK(ai::NormalizePlanStep(move) == ai::PlanStepRefusal::None && (move.flags & ai::kPlanFlagWadeOk));
    ai::PlanStep hold;
    hold.kind = ai::PlanStepKind::Hold;
    hold.flags = ai::kPlanFlagWadeOk;
    CHECK(ai::NormalizePlanStep(hold) == ai::PlanStepRefusal::BadParam);
}

static void TestCommanderP3()
{
    // `hold` verb + 32-hex guid targets for pull/pullback/attack/focus
    CHECK(Parse("hold").verb == od::Verb::Hold);
    CHECK(Parse("HOLD").verb == od::Verb::Hold);
    Parse("hold now", false);
    CHECK(CodeOf("hold now") == "invalid");

    std::string const hexGuid = "2000000000000000000000000000002A";
    od::Parsed p = Parse("pull " + hexGuid);
    CHECK(p.verb == od::Verb::Pull && p.handle == 0 && p.targetToken == hexGuid);
    p = Parse("pullback " + hexGuid);
    CHECK(p.verb == od::Verb::Pullback && p.handle == 0 && p.targetToken == hexGuid);
    p = Parse("attack " + hexGuid + " Mdpsa");
    CHECK(p.verb == od::Verb::Attack && p.handle == 0 && p.targetToken == hexGuid && p.bot == "Mdpsa");
    p = Parse("focus " + hexGuid);
    CHECK(p.verb == od::Verb::Focus && p.handle == 0 && p.targetToken == hexGuid);

    // Invalid 32-hex edge cases (all-zero, wrong length, non-hex)
    for (char const* bad : {
             "pull 00000000000000000000000000000000",
             "pull 2000000000000000000000000000002",
             "attack 2000000000000000000000000000002AA",
             "focus 2000000000000000000000000000002G" })
    {
        Parse(bad, false);
        CHECK(CodeOf(bad) == "invalid");
    }

    // Table-driven parity: identical facts produce identical verdicts for run and commander.
    struct TargetCase
    {
        RC::TargetFacts facts;
        bool expectOk;
        char const* expectCode;
    };
    TargetCase const targetCases[] = {
        { { true, true, false, true, false, true, true }, true, "" },
        { { false, false, false, false, false, false, false }, false, "invalid-target" },
        { { true, false, false, false, false, false, false }, false, "invalid-target" },
        { { true, true, false, false, false, false, false }, false, "dead-target" },
        { { true, true, false, true, true, false, false }, false, "friendly" },
        { { true, true, false, true, false, false, false }, false, "invalid-target" },
        { { true, true, false, true, false, true, false }, false, "no-target" },
        { { true, true, true, true, false, true, true }, false, "invalid-target" },
    };
    for (TargetCase const& tc : targetCases)
    {
        od::Judged const runJudge = od::JudgeTarget(tc.facts);
        od::Judged const cmdJudge = od::JudgeTarget(tc.facts);
        CHECK(runJudge.ok == tc.expectOk && cmdJudge.ok == tc.expectOk);
        CHECK(runJudge.code == tc.expectCode && cmdJudge.code == tc.expectCode);
        CHECK(runJudge.text == cmdJudge.text);
    }

    // Move parity: same MoveFacts yield identical verdicts regardless of fromRun.
    for (bool fromRun : { true, false })
    {
        RC::MovePoint origin{ 0.0f, 0.0f, 0.0f };
        RC::MovePoint dest{ 20.0f, 0.0f, 0.0f };
        RC::MoveFacts okFacts = RC::LeadMoveFacts(origin, dest, 0x0001u, 0.0f, 20.0f, 150.0f, false, fromRun);
        CHECK(od::JudgeMove(okFacts).ok);
        RC::MoveFacts noPathFacts = RC::LeadMoveFacts(origin, dest, 0x0008u, 10.0f, 0.0f, 150.0f, false, fromRun);
        od::Judged const j = od::JudgeMove(noPathFacts);
        CHECK(!j.ok && j.code == "unreachable");
    }
    // Direct-move precheck order: distance check before queue check, queue check before ground/LOS/follower pathfinding.
    {
        CHECK(od::DirectStepPrecheck(40.0f, 0.0f, false).code == "too-far");
        CHECK(od::DirectStepPrecheck(10.0f, 12.0f, false).code == "too-far");
        CHECK(od::DirectStepPrecheck(10.0f, 1.0f, false).code == "queue-full");
        CHECK(od::DirectStepPrecheck(10.0f, 1.0f, true).ok);
    }
}

// A landed follower is held on the landing: never judged for a join (a denied one included) and never given a crossing route back
// to the lead bot's spot and across (the all-landed exact hop).
static void TestDirectLandedFollowerHeldOut()
{
    float const arrive = DR::kArriveYd;
    CHECK(od::DirectFollowerLanded(13.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));
    CHECK(od::DirectFollowerLanded(11.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));  // on the 3 yd tolerance
    CHECK(!od::DirectFollowerLanded(10.9f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));
    CHECK(!od::DirectFollowerLanded(std::nanf(""), 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));
    // H4 (review r1): the landing needs the resolved destination floor: a follower 2.5 yd under the ramp is not landed.
    CHECK(!od::DirectFollowerLanded(14.0f, 1.0f, 2.5f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));
    CHECK(!od::DirectFollowerLanded(13.0f, 1.0f, 2.5f, 14.0f, 1.0f, 5.0f, arrive, 5.0f));
    CHECK(od::DirectFollowerLanded(14.0f, 1.0f, 4.5f, 14.0f, 1.0f, 5.0f, arrive, 5.0f)); // on the resolved floor
    CHECK(!RC::DirectLandedOnGround(14.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive, false, 5.0f)); // no verified floor

    // The old route for the landed rogue: ChooseDirectJoin(13,0,true,true,18,true) picks Path (to the launch, then across).
    od::DirectFollower landed;
    landed.name = "Roguey";
    landed.landed = true;
    landed.horizontalToLead = 13.0f;
    landed.seesLead = true;
    landed.pathComplete = true;
    landed.pathLength = 18.0f;
    landed.ownLine = true;
    CHECK(RC::ChooseDirectJoin(landed.horizontalToLead, landed.verticalToLead, landed.seesLead, landed.pathComplete,
        landed.pathLength, landed.ownLine) == RC::DirectJoin::Path);
    od::DirectFollowerPlan const held = od::PlanDirectFollower(true, landed.landed, landed, 0.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f);
    CHECK(held.hold && !held.walk.ok && !held.walk.launch); // held on the landing: no move-direct back to the launch

    // A denied join on a landed follower is skipped by the judge too: it never refuses the step.
    od::DirectFollower denied;
    denied.name = "Roguey";
    denied.landed = true;
    CHECK(RC::ChooseDirectJoin(denied.horizontalToLead, denied.verticalToLead, denied.seesLead, denied.pathComplete,
        denied.pathLength, denied.ownLine) == RC::DirectJoin::None);
    std::vector<od::DirectFollower> party = {denied};
    CHECK(od::JudgeDirect("Tanky", 14.0f, 0.0f, true, 5.0f, 5.0f, true, party).ok);

    // All landed: every follower holds; no plan has a crossing route.
    od::DirectFollower landed2 = landed;
    landed2.name = "Nearby";
    std::vector<od::DirectFollower> all = {landed, landed2};
    for (od::DirectFollower const& f : all)
    {
        od::DirectFollowerPlan const p = od::PlanDirectFollower(f.alive, f.landed, f, 0.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f);
        CHECK(p.hold && !p.walk.ok && !p.walk.launch && p.join == RC::DirectJoin::None);
    }

    // A follower behind the lead still takes the lead bot's line.
    od::DirectFollower behind;
    behind.name = "Behind";
    behind.horizontalToLead = 2.0f;
    behind.seesLead = true;
    od::DirectFollowerPlan const crosses = od::PlanDirectFollower(true, false, behind, 0.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f);
    CHECK(!crosses.hold && crosses.join == RC::DirectJoin::Straight && crosses.walk.ok && crosses.walk.launch);
}

// Review r5 H2: the queued follower's landing decision is rechecked where the order executes. A crossing order for
// a follower that has since landed is already done (never sent back); a hold order for a follower that has left the
// landing is refused (never freezes it short of the landing). FailureOf reports a recoverable not-landed failure.
static void TestDirectFollowerLandingRecheck()
{
    float const arrive = DR::kArriveYd;
    CHECK(od::DirectFollowerOnLanding(13.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive));
    CHECK(od::DirectFollowerOnLanding(11.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive));
    CHECK(!od::DirectFollowerOnLanding(10.0f, 1.0f, 5.0f, 14.0f, 1.0f, 5.0f, arrive));
    CHECK(!od::DirectFollowerOnLanding(13.0f, 1.0f, 2.5f, 14.0f, 1.0f, 5.0f, arrive)); // under the floor
    // (a) landed while queued: not sent back.
    CHECK(od::DirectFollowerExecution(false, true) == od::DirectFollowerExec::AlreadyLanded);
    CHECK(od::DirectFollowerExecution(false, false) == od::DirectFollowerExec::Cross);
    // (b) still moving off the landing when a stay runs: not frozen short of the landing.
    CHECK(od::DirectFollowerExecution(true, true) == od::DirectFollowerExec::Hold);
    CHECK(od::DirectFollowerExecution(true, false) == od::DirectFollowerExec::RefusedHoldNotLanded);
    // Review r7: a follower that landed while its crossing was queued is held like one that had landed at dispatch.
    CHECK(od::DirectFollowerPlacesHold(od::DirectFollowerExecution(false, true)));
    CHECK(od::DirectFollowerPlacesHold(od::DirectFollowerExecution(true, true)));
    CHECK(!od::DirectFollowerPlacesHold(od::DirectFollowerExecution(false, false)));
    CHECK(!od::DirectFollowerPlacesHold(od::DirectFollowerExecution(true, false)));
    std::string const fail = od::FailureOf("fail:not-landed");
    CHECK(fail.compare(0, 11, "not-landed:") == 0);
    CHECK(fail.find("fail:not-landed") != std::string::npos);
}

// Review r2: the landing decision must round-trip serialise -> parse -> executor at the 2.99 / 3.03 yd boundary. The
// direct order preserves the plan's authored point (up to three decimals); 2.99 counts as landed (no gather move), 3.03
// does not. The real path is taken: the policy's emitted order is parsed, then the executor's own landing decision runs.
static ai::DungeonPlan HopPlan(float landX, float landY, float landZ)
{
    ai::DungeonPlan plan;
    plan.name = "lbrs";
    ai::PlanStep exact;
    exact.kind = ai::PlanStepKind::Move;
    exact.x = 0; exact.y = 1; exact.z = 5;
    exact.flags = ai::kPlanFlagExact;
    ai::NormalizePlanStep(exact);
    ai::PlanStep hop;
    hop.kind = ai::PlanStepKind::MoveDirect;
    hop.x = landX; hop.y = landY; hop.z = landZ;
    ai::NormalizePlanStep(hop);
    hop.exactLaunch = true;
    ai::PlanStep rest;
    rest.kind = ai::PlanStepKind::Rest;
    ai::NormalizePlanStep(rest);
    plan.steps = {exact, hop, rest};
    return plan;
}

static DR::Facts PartyAtHop()
{
    DR::Facts f;
    f.total = 5;
    f.alive = 5;
    f.leadX = 0; f.leadY = 1; f.leadZ = 5;
    f.carrier = "Tanky";
    f.seen = true;
    f.holdUnitsRead = true;
    f.directJoinRead = true;
    f.directJoinSupported = true;
    return f;
}

static DR::Run ProvedAtHop(const ai::DungeonPlan& plan, DR::Facts& f)
{
    f = PartyAtHop();
    DR::Run r = DR::Start(&plan, 0);
    for (int i = 0; i < 8 && r.step == 0; ++i)
        CHECK(DR::Tick(r, f).empty());
    CHECK(r.step == 1 && r.exactProved == 0);
    return r;
}

static DR::MemberFact HopMember(const char* name, float x, float y, float z, float yd)
{
    DR::MemberFact m;
    m.name = name;
    m.x = x; m.y = y; m.z = z;
    m.yd = yd;
    return m;
}

static void TestExactHopLandingBoundaryRoundTrip()
{
    float const arrive = DR::kArriveYd;
    {
        // 2.99 yd from the authored landing: the real path emits the direct order, no gather move.
        ai::DungeonPlan plan = HopPlan(14.06f, 1, 5);
        DR::Facts f;
        DR::Run r = ProvedAtHop(plan, f);
        DR::MemberFact roguey = HopMember("Roguey", 11.07f, 1, 5, 11.07f);
        roguey.withLead = false;
        f.members = {HopMember("Tanky", 0, 1, 5, 0), roguey};
        f.maxMemberYd = 11.07f;
        std::string const order = DR::Tick(r, f);
        CHECK(order == "move 14.06 1.0 5.0 direct"); // 2.99 yd landed: no gather move
        od::Parsed const hop = Parse(order);
        CHECK(hop.verb == od::Verb::Move && hop.direct);
        CHECK(std::fabs(hop.x - 14.06f) < 0.001f);
        bool const landed = od::DirectFollowerLanded(11.07f, 1.0f, 5.0f, hop.x, hop.y, hop.z, arrive, 5.0f);
        CHECK(landed);
        od::DirectFollower const follower;
        od::DirectFollowerPlan const planOut =
            od::PlanDirectFollower(true, landed, follower, 0.0f, 1.0f, 5.0f, hop.x, hop.y, hop.z);
        CHECK(planOut.hold && !planOut.walk.ok && !planOut.walk.launch);
    }
    {
        // 3.03 yd from the authored landing: not landed, the pre-hop gather move goes out (no direct order).
        ai::DungeonPlan plan = HopPlan(14.04f, 1, 5);
        DR::Facts f;
        DR::Run r = ProvedAtHop(plan, f);
        f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 11.01f, 1, 5, 11.01f)};
        f.maxMemberYd = 11.01f;
        std::string const order = DR::Tick(r, f);
        CHECK(order == "move 0.0 1.0 5.0"); // not landed: the pre-hop gather move, no direct order
        od::Parsed const gather = Parse(order);
        CHECK(gather.verb == od::Verb::Move && !gather.direct);
        // The serializer's direct order for the same plan parses to the authored point and is not landed at 3.03 yd.
        od::Parsed const hop = Parse(DR::MoveOrder(plan.steps[1].x, plan.steps[1].y, plan.steps[1].z, true));
        CHECK(hop.verb == od::Verb::Move && hop.direct);
        CHECK(std::fabs(hop.x - 14.04f) < 0.001f);
        CHECK(!od::DirectFollowerLanded(11.01f, 1.0f, 5.0f, hop.x, hop.y, hop.z, arrive, 5.0f));
    }
}

// A plain `move_direct` crossing (no exact launch): the start row, the crossing, a rest.
static ai::DungeonPlan PlainPlan()
{
    ai::DungeonPlan plan = HopPlan(14, 1, 5);
    plan.steps[0].flags = 0;
    ai::NormalizePlanStep(plan.steps[0]);
    plan.steps[1].exactLaunch = false;
    return plan;
}

// The run with the plain crossing's order out, the lead bot still on the start.
static DR::Run AtPlainCrossing(const ai::DungeonPlan& plan, DR::Facts& f)
{
    f = PartyAtHop();
    f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 2, 1, 5, 2)};
    f.maxMemberYd = 2.0f;
    DR::Run r = DR::Start(&plan, 1);
    std::string order;
    for (int i = 0; i < 12 && order.find(" direct") == std::string::npos; ++i)
        order = DR::Tick(r, f);
    CHECK(order == "move 14.0 1.0 5.0 direct" && r.step == 1);
    return r;
}

// Ticks until a member's own crossing goes out (the landing hold's resend); "" when none does.
static std::string TickToJump(DR::Run& r, const DR::Facts& f)
{
    for (std::uint32_t ms = 0; ms < 2 * DR::kLandingResendFirstMs + 5000; ms += DR::kTickMs)
    {
        std::string const order = DR::Tick(r, f);
        if (order.compare(0, 5, "walk ") == 0 && order.find(" direct") != std::string::npos)
            return order;
    }
    return std::string();
}

// #1265: the glue's slot read and Settle over the real outcome ring. A required follower's crossing that failed is read by its own
// number although a newer order of that bot has taken its record, and the answer reaches the run.
static void TestReplacedFollowerCrossingKeepsItsOwnAnswer()
{
    TortoiseBots::h3::OrderOutcomeRing ring;
    bool cancelCounts = false;
    auto const own = [&ring](uint32_t seq, std::string& word) { return ring.Find(seq, word); };
    auto const look = [&](int, uint32_t seq) { return od::ReadSlot(seq, 40u, std::string("ok"), own, cancelCounts); };
    od::PendingOrder<int> crossing;
    crossing.order = "move 14.0 1.0 5.0 direct";
    crossing.queuedMs = 100;
    crossing.slots.push_back({ 1, 30, false, true });
    crossing.slots.push_back({ 2, 31, false, true });
    std::string failure;
    ring.Push(30, "ok");
    ring.Push(31, "queued");
    CHECK(!od::Settle(crossing, 100, look, failure));                       // its own order has not run yet
    ring.Push(31, "fail:not-landed");
    CHECK(od::Settle(crossing, 100, look, failure) && failure.compare(0, 11, "not-landed:") == 0);
    std::string const notLanded = failure;
    ring.Push(31, "fail:cancelled");
    CHECK(od::Settle(crossing, 100, look, failure) && failure.empty());     // the host withdrew it
    cancelCounts = true;
    CHECK(od::Settle(crossing, 100, look, failure) && !failure.empty());    // the stand hold's walk is refunded by it
    cancelCounts = false;
    crossing.slots[1].seq = 32;                                             // no word of its own is known
    CHECK(od::Settle(crossing, 100, look, failure) && failure.empty());

    ai::DungeonPlan const plan = PlainPlan();
    DR::Facts f;
    DR::Run r = AtPlainCrossing(plan, f);
    DR::OrderRefused(r, crossing.order, notLanded, &f);
    CHECK(r.state == DR::State::Running && r.phase != DR::Phase::Walk && r.note.find("re-reading") != std::string::npos);
}

// #1265: a plain direct crossing does not end while a member is still on the start's side; a member past the landing is across.
static void TestPlainCrossingDoesNotEndWithAFollowerBehind()
{
    ai::DungeonPlan const plan = PlainPlan();
    {
        DR::Facts f;
        DR::Run r = AtPlainCrossing(plan, f);
        f.leadX = 14.0f;
        f.members = {HopMember("Tanky", 14, 1, 5, 0), HopMember("Roguey", 2, 1, 5, 12)};
        f.maxMemberYd = 12.0f;
        DR::Tick(r, f);
        CHECK(r.step == 1 && r.note.find("waiting for the party on the landing") != std::string::npos);
        std::string const jump = TickToJump(r, f);
        CHECK(jump == "walk Roguey 14.0 1.0 5.0 direct" && r.step == 1); // the retry: he crosses from the start again
        f.members[1] = HopMember("Roguey", 13, 1, 5, 1);
        DR::Tick(r, f);
        CHECK(r.step == 2);
    }
    {
        DR::Facts f;
        DR::Run r = AtPlainCrossing(plan, f);
        f.leadX = 14.0f;
        f.members = {HopMember("Tanky", 14, 1, 5, 0), HopMember("Roguey", 19, 1, 5, 5)};
        f.maxMemberYd = 5.0f;
        DR::Tick(r, f);
        CHECK(r.step == 2);
    }
}

// #1265: the refusal of a jump sent on an earlier pass of the same landing carries the same text; its number tells it apart.
static void TestOldJumpRefusalOfAnEarlierPassIsDropped()
{
    ai::DungeonPlan const plan = HopPlan(14, 1, 5);
    DR::Facts f;
    DR::Run r = ProvedAtHop(plan, f);
    f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 2, 1, 5, 2)};
    f.maxMemberYd = 2.0f;
    CHECK(DR::Tick(r, f) == "move 14.0 1.0 5.0 direct");
    DR::NoteOrderWindow(r, 10);
    f.leadX = 14.0f;
    f.members = {HopMember("Tanky", 14, 1, 5, 0), HopMember("Roguey", 0, 1, 5, 14)};
    f.maxMemberYd = 14.0f;
    std::string const first = TickToJump(r, f);
    CHECK(first == "walk Roguey 14.0 1.0 5.0 direct");
    DR::ResetStep(r); // a resume: the same landing again
    std::string const again = TickToJump(r, f);
    DR::NoteOrderWindow(r, 20);
    CHECK(again == first);
    std::string const refused = "refused \"unreachable: no line\"";
    DR::OrderRefused(r, first, refused, &f, 12);
    CHECK(r.landingRefused.empty());
    DR::OrderRefused(r, again, refused, &f, 21);
    CHECK(r.landingRefused.count("Roguey") == 1);
}

// #1265: once a plain crossing's hold is armed (a not-landed refusal, a member left behind), a member is landed only strictly: a
// follower on a separate floor 2.5 yd under the landing is not. On a slope of the same floor a walking route to the landing counts.
static void TestArmedPlainCrossingJudgesTheFloorStrictly()
{
    ai::DungeonPlan const plan = PlainPlan();
    std::string const lost = od::FailureOf("fail:not-landed");
    auto const crossed = [&](DR::Facts& f, DR::Run& r, float x, float z, float pathYd)
    {
        r = AtPlainCrossing(plan, f);
        std::string const order = "move 14.0 1.0 5.0 direct";
        f.leadX = 14.0f;
        f.pointFloorZ = [](float, float, float pz) { return pz < 4.0f ? pz : 5.0f; }; // each stands on the floor read under him
        DR::MemberFact m = HopMember("Roguey", x, 1, z, 1);
        if (pathYd > 0.0f)
        {
            m.landPathRead = true;
            m.landPathReaches = true;
            m.landPathLenYd = pathYd;
        }
        f.members = {HopMember("Tanky", 14, 1, 5, 0), m};
        DR::OrderRefused(r, order, lost, &f);
        DR::Tick(r, f);
    };
    DR::Facts f;
    DR::Run r;
    float lx = 0, ly = 0, lz = 0;
    bool fresh = false;
    crossed(f, r, 14.0f, 2.5f, 0.0f); // under the landing, no way up
    CHECK(r.step == 1 && r.note.find("waiting for the party on the landing") != std::string::npos);
    CHECK(DR::HopLandingPathWanted(r, "Roguey", 2.5f, lx, ly, lz, fresh) && lx == 14.0f && lz == 5.0f);
    crossed(f, r, 14.0f, 2.5f, 30.0f); // ... or only a long way round
    CHECK(r.step == 1);
    crossed(f, r, 12.0f, 3.0f, 0.0f); // lower, no route read yet
    CHECK(r.step == 1);
    crossed(f, r, 12.0f, 3.0f, 3.0f); // a slope of the same floor: he walks to the landing
    CHECK(r.step == 2);
    crossed(f, r, 13.0f, 5.0f, 0.0f); // on the landing's floor within the radius
    CHECK(r.step == 2);
}

// A plain `move_direct` drop from the launch row (no exact launch) to a lower (or higher) landing floor.
static ai::DungeonPlan PlainDropPlan(float launchZ, float landZ)
{
    ai::DungeonPlan plan;
    plan.name = "plain-drop";
    ai::PlanStep launch;
    launch.kind = ai::PlanStepKind::Move;
    launch.x = 0.0f; launch.y = 1.0f; launch.z = launchZ;
    ai::NormalizePlanStep(launch);
    ai::PlanStep drop;
    drop.kind = ai::PlanStepKind::MoveDirect;
    drop.x = 3.0f; drop.y = 1.0f; drop.z = landZ;
    ai::NormalizePlanStep(drop);
    ai::PlanStep rest;
    rest.kind = ai::PlanStepKind::Rest;
    ai::NormalizePlanStep(rest);
    plan.steps = {launch, drop, rest};
    return plan;
}

// Review MEDIUM 1: a steep hop (launch and landing floors more than 3 yd apart) tells its sides by height, not the plane
// distance. Launch (0,1,5), landing 3 yd across and 4 or 12.2 yd down; a member at (1.8,1,5) is nearer the landing in the
// plane but standing on the launch floor: he is launch-side and sent his own crossing at 4 s, not paused as neither side.
// A member down on the landing floor but horizontally nearer the launch is landing-side. The climb up is mirrored.
static void TestSteepHopSidesByHeight()
{
    for (float drop : {4.0f, 12.2f})
    {
        ai::DungeonPlan const plan = HopPlan(3.0f, 1.0f, 5.0f - drop);
        DR::Facts f;
        DR::Run r = ProvedAtHop(plan, f);
        f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 1.8f, 1, 5, 1.8f)};
        f.maxMemberYd = 1.8f;
        CHECK(DR::Tick(r, f) == DR::MoveOrder(3.0f, 1.0f, 5.0f - drop, true));
        f.leadX = 3.0f;
        f.leadY = 1.0f;
        f.leadZ = 5.0f - drop;
        f.members = {HopMember("Tanky", 3.0f, 1, 5.0f - drop, 0), HopMember("Roguey", 1.8f, 1, 5, 1.8f)};
        // 1.8 yd off the launch: first walks to the launch point (within 1 yd), then crosses.
        std::string back;
        for (int i = 0; i < 8 && back.empty(); ++i)
            back = DR::Tick(r, f);
        CHECK(back == DR::WalkOrder("Roguey", 0.0f, 1.0f, 5.0f) + " range 1.00");
        f.members[1] = HopMember("Roguey", 0.5f, 1, 5, 0.5f);
        std::string const jump = TickToJump(r, f);
        CHECK(jump == DR::WalkOrder("Roguey", 3.0f, 1.0f, 5.0f - drop) + " direct");
        CHECK(r.state == DR::State::Running && r.step == 1);
        f.members[1] = HopMember("Roguey", 3.0f, 1, 5.0f - drop, 0.0f);
        DR::Tick(r, f);
        CHECK(r.state == DR::State::Running && r.step == 2);
    }
    {
        // A member down on the landing floor but horizontally nearer the launch is on the landing side.
        ai::DungeonPlan const plan = HopPlan(3.0f, 1.0f, -7.2f);
        DR::Facts f;
        DR::Run r = ProvedAtHop(plan, f);
        f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 0.5f, 1, 5, 0.5f)};
        f.maxMemberYd = 0.5f;
        CHECK(DR::Tick(r, f) == DR::MoveOrder(3.0f, 1.0f, -7.2f, true));
        f.leadX = 3.0f;
        f.leadY = 1.0f;
        f.leadZ = -7.2f;
        f.pointFloorZ = [](float, float, float z) { return z; };
        f.members = {HopMember("Tanky", 3.0f, 1, -7.2f, 0), HopMember("Roguey", -2.0f, 1, -7.2f, 5.0f)};
        f.maxMemberYd = 5.0f;
        DR::Tick(r, f);
        CHECK(r.state == DR::State::Running && r.step == 2);
    }
    {
        // Mirrored: a 4 yd climb (launch 5, landing 9) with the member nearer the landing in the plane, on the launch floor.
        ai::DungeonPlan const plan = HopPlan(3.0f, 1.0f, 9.0f);
        DR::Facts f;
        DR::Run r = ProvedAtHop(plan, f);
        f.members = {HopMember("Tanky", 0, 1, 5, 0), HopMember("Roguey", 1.8f, 1, 5, 1.8f)};
        f.maxMemberYd = 1.8f;
        CHECK(DR::Tick(r, f) == DR::MoveOrder(3.0f, 1.0f, 9.0f, true));
        f.leadX = 3.0f;
        f.leadY = 1.0f;
        f.leadZ = 9.0f;
        f.members = {HopMember("Tanky", 3.0f, 1, 9.0f, 0), HopMember("Roguey", 1.8f, 1, 5, 1.8f)};
        std::string const jump = TickToJump(r, f);
        CHECK(jump == DR::WalkOrder("Roguey", 3.0f, 1.0f, 9.0f) + " direct");
        CHECK(r.state == DR::State::Running && r.step == 1);
        f.members[1] = HopMember("Roguey", 3.0f, 1, 9.0f, 0.0f);
        DR::Tick(r, f);
        CHECK(r.state == DR::State::Running && r.step == 2);
    }
}

// DirectMemberAcross's own test: plain crossings keep the plane rule; the steep height exception is gone from it (marked
// drops use HopChainAcross, the floor of the landing or a later landing of the chain, marked drops and drops only).
static void TestDirectMemberAcrossSteepByHeight()
{
    ai::DungeonPlan const down = PlainDropPlan(5.0f, -7.2f);
    ai::PlanStep const& fromDown = down.steps[0];
    DR::ExactHopLanding hop;
    hop.x = 3.0f; hop.y = 1.0f; hop.z = -7.2f; hop.groundZ = -7.2f; hop.groundValid = true;
    CHECK(!DR::DirectMemberAcross(HopMember("Down", 0.0f, 1, -7.2f, 3.0f), hop, fromDown));
    CHECK(DR::DirectMemberAcross(HopMember("Far", 60.0f, 1, -7.2f, 3.0f), hop, fromDown));
    CHECK(!DR::DirectMemberAcross(HopMember("Up", 1.8f, 1, 5.0f, 1.8f), hop, fromDown));
    DR::MemberFact air = HopMember("Air", 0.0f, 1, -7.2f, 3.0f);
    air.airborne = true;
    CHECK(!DR::DirectMemberAcross(air, hop, fromDown));
    ai::DungeonPlan const up = PlainDropPlan(5.0f, 12.2f);
    ai::PlanStep const& fromUp = up.steps[0];
    DR::ExactHopLanding hopUp = hop;
    hopUp.z = 12.2f;
    hopUp.groundZ = 12.2f;
    CHECK(DR::DirectMemberAcross(HopMember("Down", 0.0f, 1, 5.0f, 3.0f), hopUp, fromUp) == false);
    CHECK(DR::DirectMemberAcross(HopMember("Up", 1.8f, 1, 12.2f, 1.8f), hopUp, fromUp));
    // A height difference just over 3 yd: a member still beside the start must not read as near the landing height.
    // Uldaman leg 5 seq 2 climbs 3.2 yd; he stands 0.25 yd above the start, 2.95 yd below the landing: not across.
    ai::DungeonPlan const climb = PlainDropPlan(0.0f, 3.2f);
    ai::PlanStep const& fromClimb = climb.steps[0];
    DR::ExactHopLanding hopClimb;
    hopClimb.x = 3.0f; hopClimb.y = 1.0f; hopClimb.z = 3.2f; hopClimb.groundZ = 3.2f; hopClimb.groundValid = true;
    CHECK(!DR::DirectMemberAcross(HopMember("Beside", 0.5f, 1, 0.25f, 0.5f), hopClimb, fromClimb));
    CHECK(DR::DirectMemberAcross(HopMember("Landed", 1.8f, 1, 3.0f, 1.8f), hopClimb, fromClimb));
    // Mirror: a 3.2 yd drop, a member 0.25 yd below the start is not across; one 0.2 yd above the landing is.
    ai::DungeonPlan const drop32 = PlainDropPlan(0.0f, -3.2f);
    ai::PlanStep const& fromDrop32 = drop32.steps[0];
    DR::ExactHopLanding hopDrop32;
    hopDrop32.x = 3.0f; hopDrop32.y = 1.0f; hopDrop32.z = -3.2f; hopDrop32.groundZ = -3.2f; hopDrop32.groundValid = true;
    CHECK(!DR::DirectMemberAcross(HopMember("Beside", 0.5f, 1, -0.25f, 0.5f), hopDrop32, fromDrop32));
    CHECK(DR::DirectMemberAcross(HopMember("Landed", 1.8f, 1, -3.0f, 1.8f), hopDrop32, fromDrop32));
    ai::DungeonPlan const flat = PlainDropPlan(5.0f, 2.0f);
    ai::PlanStep const& fromFlat = flat.steps[0];
    DR::ExactHopLanding hopFlat = hop;
    hopFlat.z = 2.0f;
    hopFlat.groundZ = 2.0f;
    CHECK(DR::DirectMemberAcross(HopMember("NearLanding", 1.8f, 1, 5.0f, 1.8f), hopFlat, fromFlat));
    CHECK(!DR::DirectMemberAcross(HopMember("NearLaunch", 0.5f, 1, 5.0f, 0.5f), hopFlat, fromFlat));
    // The chain rule: floor of the landing within 5 yd; the floor is the map read under the member, not his height.
    auto const floorAt = [](float, float, float z) { return z; };
    DR::MemberFact downFloor = HopMember("Down", 0.0f, 1, -7.2f, 3.0f);
    CHECK(DR::HopChainAcross(&down, 1, floorAt, downFloor.x, downFloor.y, downFloor.z, downFloor.airborne));
    DR::MemberFact far = HopMember("Far", 60.0f, 1, -7.2f, 3.0f);
    CHECK(!DR::HopChainAcross(&down, 1, floorAt, far.x, far.y, far.z, far.airborne));
    DR::MemberFact upFloor = HopMember("Up", 1.8f, 1, 5.0f, 1.8f);
    CHECK(!DR::HopChainAcross(&down, 1, floorAt, upFloor.x, upFloor.y, upFloor.z, upFloor.airborne));
    DR::MemberFact airDown = HopMember("Air", 0.0f, 1, -7.2f, 3.0f);
    airDown.airborne = true;
    CHECK(!DR::HopChainAcross(&down, 1, floorAt, airDown.x, airDown.y, airDown.z, airDown.airborne));
    // A row that goes up never counts by the chain floor rule.
    CHECK(!DR::HopChainAcross(&up, 1, floorAt, 3.0f, 1.0f, 12.2f, false));
    CHECK(DR::HopSameDropChain(&down, 1, 1));
    CHECK(!DR::HopSameDropChain(&down, 1, 2));
}

// Existing plain move_direct rows with a drop over 3 yd arm the landing hold: a member down on the landing floor is across
// at once by height (even horizontally nearer the launch); one up on the launch floor is launch-side and resent at 4 s; a
// dead member (absent from the facts) and one far away on the landing floor hold nothing. Tested for a 4 yd and a 7.5 yd drop.
static void TestPlainDropLeafMemberStates()
{
    for (float drop : {4.0f, 7.5f})
    {
        float const landZ = 5.0f - drop;
        for (int state = 0; state < 5; ++state)
        {
            ai::DungeonPlan const plan = PlainDropPlan(5.0f, landZ);
            DR::Facts f = PartyAtHop();
            f.leadX = 0.0f;
            f.leadY = 1.0f;
            f.leadZ = 5.0f;
            f.directJoinRead = true;
            f.directJoinSupported = true;
            DR::MemberFact roguey = state == 1 ? HopMember("Roguey", 1.8f, 1, 5.0f, 1.8f)   // up on the launch floor
                                 : state == 4 ? HopMember("Roguey", 60.0f, 1, landZ, 3.0f) // far away on the landing floor
                                              : HopMember("Roguey", -2.0f, 1, landZ, 5.0f); // down, horizontally nearer the launch
            if (state == 2)
            {
                f.members = {HopMember("Tanky", 0, 1, 5, 0)}; // the rogue is dead: not in the facts at all
                f.maxMemberYd = 0.0f;
            }
            else
            {
                f.members = {HopMember("Tanky", 0, 1, 5, 0), roguey};
                f.maxMemberYd = state == 1 ? 1.8f : state == 4 ? 3.0f : 5.0f;
            }
            f.pointFloorZ = [](float, float, float z) { return z; };
            DR::Run r = DR::Start(&plan, 1);
            std::string order;
            for (int i = 0; i < 8 && order.empty() && r.state == DR::State::Running; ++i)
                order = DR::Tick(r, f);
            if (state == 4)
            {
                // 60 yd off on the same floor is outside the chain's 5 yd: not across, the row gathers on the launch.
                CHECK(order == DR::MoveOrder(0.0f, 1.0f, 5.0f, false));
                continue;
            }
            CHECK(order == DR::MoveOrder(3.0f, 1.0f, landZ, true));
            f.leadX = 3.0f;
            f.leadY = 1.0f;
            f.leadZ = landZ;
            if (state == 2)
                f.members = {HopMember("Tanky", 3.0f, 1, landZ, 0)};
            else if (state == 1)
                f.members = {HopMember("Tanky", 3.0f, 1, landZ, 0), HopMember("Roguey", 1.8f, 1, 5.0f, 1.8f)};
            else if (state == 4)
                f.members = {HopMember("Tanky", 3.0f, 1, landZ, 0), HopMember("Roguey", 60.0f, 1, landZ, 57.0f)};
            else
                f.members = {HopMember("Tanky", 3.0f, 1, landZ, 0), HopMember("Roguey", -2.0f, 1, landZ, 5.0f)};
            if (state == 1)
            {
                // Rule 1: up on the launch floor is the launch side: he walks first to the launch point (within 1 yd), then crosses.
                std::string back;
                for (int i = 0; i < 8 && back.empty(); ++i)
                    back = DR::Tick(r, f);
                CHECK(back == DR::WalkOrder("Roguey", 0.0f, 1.0f, 5.0f) + " range 1.00");
                f.members[1] = HopMember("Roguey", 0.5f, 1, 5, 0.5f);
                std::string const jump = TickToJump(r, f);
                CHECK(jump == DR::WalkOrder("Roguey", 3.0f, 1.0f, landZ) + " direct");
                CHECK(r.state == DR::State::Running && r.step == 1);
                f.members[1] = HopMember("Roguey", 3.0f, 1, landZ, 0.0f);
                DR::Tick(r, f);
                CHECK(r.state == DR::State::Running && r.step == 2);
            }
            else
            {
                // Down on the landing floor is across at once; dead is gone: the plain row ends without a hold.
                DR::Tick(r, f);
                CHECK(r.state == DR::State::Running && r.step == 2);
            }
        }
    }
}

// #direct-gather: a living follower already across a plain five-man direct step's landing is skipped by JudgeDirect and
// gets no order at all (PlanDirectFollower). Shadowfang Keep step 250's coordinates: the hunter -135.2 2184.1 114.0,
// landing -138.6 2182.4 111.6 (3.8 yd flat, 2.4 yd above the landing floor), start row -140.5 2183.0 110.4.
// `od::DirectFollowerAcross` is what TbRunOrders.cpp fills `acrossPlain` with.
static void TestDirectAcrossFollowerAtTheLanding()
{
    float const lx = -138.6f, ly = 2182.4f, lz = 111.6f, ground = 111.6f;
    float const sx = -140.5f, sy = 2183.0f, sz = 110.4f;
    float const hx = -135.2f, hy = 2184.1f, hz = 114.0f;
    // The shared rule: living, same map copy, not airborne, no join, nearer the landing than the start, on the landing's
    // floor (3 yd) and a walkable path of at most 12 yd.
    auto const rule = [&](bool alive, bool same, bool air, bool joined, float x, float y, float z, bool reaches, float len)
    {
        return RC::DirectAcrossFollower(alive, same, air, joined, x, y, z, lx, ly, ground, sx, sy, reaches, len);
    };
    CHECK(rule(true, true, false, false, hx, hy, hz, true, 4.0f));
    CHECK(rule(true, true, false, false, hx, hy, hz, true, 12.0f));
    CHECK(!rule(true, true, false, false, hx, hy, hz, true, 13.0f)); // 13 yd path
    CHECK(!rule(true, true, false, false, hx, hy, hz, false, -1.0f)); // no path
    CHECK(!rule(true, true, false, true, hx, hy, hz, true, 4.0f)); // joined to the lead bot
    CHECK(!rule(false, true, false, false, hx, hy, hz, true, 4.0f)); // dead
    CHECK(!rule(true, false, false, false, hx, hy, hz, true, 4.0f)); // other copy
    CHECK(!rule(true, true, true, false, hx, hy, hz, true, 4.0f)); // airborne
    CHECK(!rule(true, true, false, false, hx, hy, 108.0f, true, 4.0f)); // below the landing's floor
    CHECK(!rule(true, true, false, false, hx, hy, 115.0f, true, 4.0f)); // above it
    CHECK(!rule(true, true, false, false, sx - 1.0f, sy, ground, true, 4.0f)); // farther than the start
    CHECK(!rule(true, true, false, false, -134.8f, 2182.4f, ground, false, -1.0f)); // near on the floor, no path

    float const leadH = std::sqrt((lx - sx) * (lx - sx) + (ly - sy) * (ly - sy));
    float const leadV = lz - sz;
    od::DirectFollower hunter;
    hunter.name = "Hunter";
    hunter.alive = true;
    hunter.landed = false;
    hunter.horizontalToLead = std::sqrt((hx - sx) * (hx - sx) + (hy - sy) * (hy - sy));
    hunter.verticalToLead = hz - sz;
    hunter.seesLead = false;
    hunter.pathComplete = false;
    hunter.pathLength = -1.0f;
    hunter.ownLine = false;
    CHECK(!od::DirectFollowerJoined(hunter));
    hunter.acrossPlain = od::DirectFollowerAcross(hunter, true, false, hx, hy, hz, lx, ly, ground, sx, sy, true, 4.0f);
    CHECK(hunter.acrossPlain);
    od::DirectFollower landed = hunter;
    landed.landed = true;
    CHECK(!od::DirectFollowerAcross(landed, true, false, hx, hy, hz, lx, ly, ground, sx, sy, true, 4.0f));
    std::vector<od::DirectFollower> party = {hunter};
    CHECK(od::JudgeDirect("Mtank", leadH, leadV, true, ground, lz, true, party).ok);
    od::DirectFollowerPlan const plan = od::PlanDirectFollower(true, false, hunter, sx, sy, sz, lx, ly, lz);
    CHECK(plan.skip && !plan.hold && !plan.walk.ok && !plan.walk.launch && plan.join == RC::DirectJoin::None);

    // Without across the old refusal and plan stand: no join, refused too-far naming him, no order.
    hunter.acrossPlain = false;
    party[0].acrossPlain = false;
    od::Judged const refused = od::JudgeDirect("Mtank", leadH, leadV, true, ground, lz, true, party);
    CHECK(!refused.ok && refused.code == "too-far" && DR::DirectStragglerName(refused.text) == "Hunter");
    od::DirectFollowerPlan const oldPlan = od::PlanDirectFollower(true, false, hunter, sx, sy, sz, lx, ly, lz);
    CHECK(!oldPlan.skip && !oldPlan.hold && !oldPlan.walk.ok && oldPlan.join == RC::DirectJoin::None);

    // On a floor below the landing he is not across: refused too-far by name.
    od::DirectFollower under;
    under.name = "Under";
    under.alive = true;
    under.landed = false;
    under.horizontalToLead = hunter.horizontalToLead;
    under.verticalToLead = 108.0f - sz;
    under.acrossPlain = od::DirectFollowerAcross(under, true, false, hx, hy, 108.0f, lx, ly, ground, sx, sy, true, 4.0f);
    CHECK(!under.acrossPlain);
    std::vector<od::DirectFollower> underParty = {under};
    od::Judged const underRefused = od::JudgeDirect("Mtank", leadH, leadV, true, ground, lz, true, underParty);
    CHECK(!underRefused.ok && underRefused.code == "too-far" && DR::DirectStragglerName(underRefused.text) == "Under");

    // A dead follower is not across, does not stop the step, and gets no order.
    od::DirectFollower dead;
    dead.name = "Dead";
    dead.alive = false;
    dead.landed = false;
    std::vector<od::DirectFollower> deadParty = {dead};
    CHECK(od::JudgeDirect("Mtank", leadH, leadV, true, ground, lz, true, deadParty).ok);
    od::DirectFollowerPlan const deadPlan = od::PlanDirectFollower(false, false, dead, sx, sy, sz, lx, ly, lz);
    CHECK(!deadPlan.skip && !deadPlan.hold && !deadPlan.walk.ok && deadPlan.join == RC::DirectJoin::None);
}

// #direct-gather: one plain direct step through the judge: the gather passes with a member already across, the direct
// order is accepted, nobody is summoned, and the step ends (Shadowfang Keep step 250's coordinates).
static void TestDirectPlainAcrossTickThroughJudge()
{
    ai::DungeonPlan plan;
    plan.name = "sfk";
    ai::PlanStep start;
    start.kind = ai::PlanStepKind::Move;
    start.x = -140.5f; start.y = 2183.0f; start.z = 110.4f;
    ai::NormalizePlanStep(start);
    ai::PlanStep hop;
    hop.kind = ai::PlanStepKind::MoveDirect;
    hop.x = -138.6f; hop.y = 2182.4f; hop.z = 111.6f;
    ai::NormalizePlanStep(hop);
    ai::PlanStep rest;
    rest.kind = ai::PlanStepKind::Rest;
    ai::NormalizePlanStep(rest);
    plan.steps = {start, hop, rest};

    DR::Facts f = PartyAtHop();
    f.leadX = -142.0f; f.leadY = 2183.0f; f.leadZ = 110.4f;
    f.pointFloorZ = [](float, float, float z) { return z; };
    f.members = {HopMember("Tanky", f.leadX, f.leadY, f.leadZ, 0.0f),
        HopMember("Hunter", -135.2f, 2184.1f, 114.0f, 7.4f)};
    DR::MemberFact& hunter = f.members[1];
    hunter.withLead = false;
    hunter.landPathRead = true;
    hunter.landPathReaches = true;
    hunter.landPathAgeMs = 0;
    hunter.landPathLenYd = 4.0f;
    f.maxMemberYd = 7.4f;
    DR::Run r = DR::Start(&plan, 1);
    std::string const order = DR::Tick(r, f);
    CHECK(order == "move -138.6 2182.4 111.6 direct");

    od::Parsed const p = Parse(order);
    CHECK(p.verb == od::Verb::Move && p.direct);
    od::DirectFollower follower;
    follower.name = "Hunter";
    follower.alive = true;
    follower.landed = false;
    follower.horizontalToLead = std::sqrt(6.8f * 6.8f + 1.1f * 1.1f);
    follower.verticalToLead = 3.6f;
    follower.seesLead = false;
    follower.pathComplete = false;
    follower.pathLength = -1.0f;
    follower.ownLine = false;
    CHECK(DR::DirectAcrossRow(&plan, 1));
    follower.acrossPlain = od::DirectFollowerAcross(follower, true, false, -135.2f, 2184.1f, 114.0f, p.x, p.y, p.z,
        start.x, start.y, true, 4.0f);
    CHECK(follower.acrossPlain);
    float const leadH = std::sqrt((p.x - f.leadX) * (p.x - f.leadX) + (p.y - f.leadY) * (p.y - f.leadY));
    float const leadV = p.z - f.leadZ;
    std::vector<od::DirectFollower> party = {follower};
    CHECK(od::JudgeDirect("Tanky", leadH, leadV, true, p.z, p.z, true, party).ok);

    f.leadX = -138.6f; f.leadY = 2182.4f; f.leadZ = 111.6f;
    std::string const next = DR::Tick(r, f);
    CHECK(next.find("summon") == std::string::npos && next.find("bring") == std::string::npos &&
        next.find("rescue") == std::string::npos);
    CHECK(r.step == 2); // the direct row is done, the rest row is next
}

// #direct-gather: a level crossing, start 0 0 0, landing 10.5 0 0. A follower 5 yd short of the landing who has a way to
// the lead bot crosses with him as always; one 3 yd from it without a short walking path (a pillar, a shut door) is not
// counted across, and the step is refused for him by name.
static void TestDirectAcrossNeedsNoJoinAndAPath()
{
    od::DirectFollower near;
    near.name = "Near";
    near.alive = true;
    near.horizontalToLead = 5.5f;
    near.seesLead = true;
    near.pathComplete = true;
    near.pathLength = 5.5f;
    CHECK(od::DirectFollowerJoined(near));
    near.acrossPlain = od::DirectFollowerAcross(near, true, false, 5.5f, 0, 0, 10.5f, 0, 0, 0, 0, true, 5.0f);
    CHECK(!near.acrossPlain);
    CHECK(od::JudgeDirect("Mtank", 10.5f, 0, true, 0, 0, true, {near}).ok);
    od::DirectFollowerPlan const plan = od::PlanDirectFollower(true, false, near, 0, 0, 0, 10.5f, 0, 0);
    CHECK(!plan.skip && !plan.hold && plan.walk.ok && plan.join == RC::DirectJoin::Path);

    od::DirectFollower blocked;
    blocked.name = "Blocked";
    blocked.alive = true;
    blocked.horizontalToLead = 7.5f;
    CHECK(!od::DirectFollowerJoined(blocked));
    // A pillar: the only way round is 14 yd. A shut door: no complete path at all.
    CHECK(!od::DirectFollowerAcross(blocked, true, false, 7.5f, 0, 0, 10.5f, 0, 0, 0, 0, true, 14.0f));
    CHECK(!od::DirectFollowerAcross(blocked, true, false, 7.5f, 0, 0, 10.5f, 0, 0, 0, 0, false, -1.0f));
    od::Judged const refused = od::JudgeDirect("Mtank", 10.5f, 0, true, 0, 0, true, {blocked});
    CHECK(!refused.ok && refused.code == "too-far" && DR::DirectStragglerName(refused.text) == "Blocked");
}

// Round 5 (review, findings 3 and 4): a body pull's outbound route is judged for packs only when complete, and no vertex may leave the
// tank's roam bound of the firing stand. Body-walk arrival tolerance: DungeonRun::kStandPullStepOffArriveYd (1 yd, round 6); roam bound: ai::kStandPullTankRoamYd.
static void TestBodyWalkRoute()
{
    // Complete: two vertices, the last one on the point.
    // Round 6 (review, finding 2): the tolerance is the body walk's own arrival (kStandPullStepOffArriveYd, 1 yd), not kArriveYd (3 yd).
    CHECK(od::BodyWalkRouteComplete(2, 10.0f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, DR::kStandPullStepOffArriveYd));
    CHECK(od::BodyWalkRouteComplete(3, 10.5f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, DR::kStandPullStepOffArriveYd)); // 0.5 yd: inside 1 yd
    // Incomplete: an empty way, a single vertex, or an endpoint beyond the arrival tolerance (a prefix of the request).
    CHECK(!od::BodyWalkRouteComplete(0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, DR::kStandPullStepOffArriveYd));
    CHECK(!od::BodyWalkRouteComplete(1, 10.0f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, DR::kStandPullStepOffArriveYd));
    CHECK(!od::BodyWalkRouteComplete(2, 10.0f, 0.0f, 5.0f, 14.0f, 0.0f, 5.0f, DR::kStandPullStepOffArriveYd)); // 4 yd short of the point
    CHECK(!od::BodyWalkRouteComplete(2, 10.0f, 0.0f, 5.0f, 10.0f, 0.0f, 9.0f, DR::kStandPullStepOffArriveYd)); // 4 yd above the point
    // A route that ends 2 yd short (inside the old 3 yd tolerance, a 14-yd-of-16 walk) is incomplete now.
    CHECK(!od::BodyWalkRouteComplete(2, 14.0f, 0.0f, 5.0f, 16.0f, 0.0f, 5.0f, DR::kStandPullStepOffArriveYd));

    // Round 6 (finding 2): only a plain navmesh path is judged. NORMAL 1 alone; the shortcut (2), incomplete (4), no path (8) and
    // NOT_USING_PATH (0x10, the straight line when tiles are missing) bits each refuse it, alone or with NORMAL.
    CHECK(od::BodyWalkPathUsable(0x1));
    CHECK(!od::BodyWalkPathUsable(0x0));
    CHECK(!od::BodyWalkPathUsable(0x1 | 0x2));
    CHECK(!od::BodyWalkPathUsable(0x1 | 0x4));
    CHECK(!od::BodyWalkPathUsable(0x1 | 0x8));
    CHECK(!od::BodyWalkPathUsable(0x1 | 0x10));

    // Roam: a vertex inside the bound from the firing stand is fine; one beyond it (even with the endpoint inside) is a detour.
    float const bound = ai::kStandPullTankRoamYd;
    CHECK(od::BodyWalkVertexInRoam(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, bound));
    CHECK(od::BodyWalkVertexInRoam(bound, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, bound));
    CHECK(!od::BodyWalkVertexInRoam(bound + 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, bound));
    CHECK(!od::BodyWalkVertexInRoam(0.0f, bound, 1.0f, 0.0f, 0.0f, 0.0f, bound));
}

// TortoiseBots.Run.BodyPullFloorFilter and the executor's outbound body-walk route check (DoWalk, TbRunOrders.cpp):
// a pack within its reach plus the idle margin of a leg vetoes the order unless the floor filter drops it as another
// floor's unreached unit (DungeonRun::BodyPullScanOtherFloor). A pack a sight line or route reaches still vetoes.
static void TestBodyWalkRoutePackVeto()
{
    std::vector<ai::StandPullWalkPoint> route = {{0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}};
    float const margin = DR::kBodyPullIdleMarginYd;
    od::BodyWalkPack near;
    near.x = 5.0f;
    near.y = 5.0f;
    near.z = 0.0f;
    near.reachYd = 4.0f; // 5 yd from the leg, reach plus margin 7 yd
    CHECK(od::BodyWalkRoutePackVeto(route, {near}, margin));
    // Another floor's unreached unit (the policy's own floor filter) is not counted: the order is accepted.
    near.otherFloor = true;
    CHECK(!od::BodyWalkRoutePackVeto(route, {near}, margin));
    // A unit 14 yd below the scanned point (Scholomance step 48's ghoul) that no sight line or route reaches.
    CHECK(DR::BodyPullScanOtherFloor(-14.0f, 0.0f, false));
    CHECK(!DR::BodyPullScanOtherFloor(-14.0f, 0.0f, true)); // reachable: counted
    CHECK(!DR::BodyPullScanOtherFloor(-6.0f, 0.0f, false)); // inside the 6 yd vertical band: counted
    near.z = -14.0f;
    near.reachYd = 20.0f; // the ghoul's reach: 14.9 yd from the leg is inside reach plus margin (23 yd)
    near.otherFloor = DR::BodyPullScanOtherFloor(near.z, 0.0f, false);
    CHECK(!od::BodyWalkRoutePackVeto(route, {near}, margin));
    near.otherFloor = false; // floor filter off: the same unreached unit vetoes as today
    CHECK(od::BodyWalkRoutePackVeto(route, {near}, margin));
    // Off the line by more than the reach plus margin is no refusal.
    near.z = 0.0f;
    near.reachYd = 4.0f;
    near.y = 8.0f;
    CHECK(!od::BodyWalkRoutePackVeto(route, {near}, margin));
    // Every leg is tested, not only its ends: a pack beside the middle of a long leg (100 yd) still vetoes.
    std::vector<ai::StandPullWalkPoint> longLeg = {{0.0f, 0.0f, 0.0f}, {100.0f, 0.0f, 0.0f}};
    od::BodyWalkPack middle;
    middle.x = 50.0f;
    middle.y = 5.0f;
    middle.z = 0.0f;
    middle.reachYd = 4.0f;
    CHECK(od::BodyWalkRoutePackVeto(longLeg, {middle}, margin));
    middle.otherFloor = true;
    CHECK(!od::BodyWalkRoutePackVeto(longLeg, {middle}, margin));
}

static void TestPlainStepOffMesh()
{
    float const arrive = DR::kStandPullStepOffArriveYd;
    using Pick = od::StepOffMeshPick;
    // The first visible point is 4.6 yd over the walking floor. Continue to the next visible point.
    CHECK(od::StepOffOnMesh(0x1, 2, 4.0f, 0.0f, 100.0f, 4.0f, 0.0f, 104.6f, arrive) == Pick::Skip);
    CHECK(od::StepOffOnMesh(0x1, 2, 6.0f, 0.0f, 100.0f, 6.0f, 0.0f, 101.0f, arrive) == Pick::Snap);
    // The unit is at z 85. The six-yard sample uses the floor at the stand's z 100.
    CHECK(od::StepOffOnMesh(0x1, 2, 6.0f, 0.0f, 100.4f, 6.0f, 0.0f, 100.0f, arrive) == Pick::Accept);
    // A path that ends below the bridge cannot replace the bridge sample.
    CHECK(od::StepOffOnMesh(0x1, 2, 6.0f, 0.0f, 97.0f, 6.0f, 0.0f, 100.0f, arrive) == Pick::Skip);
    CHECK(od::StepOffOnMesh(0x1, 2, 6.0f, 0.0f, 100.0f, 6.0f, 0.0f, 100.0f, arrive) == Pick::Accept);

    float const walkLimit = DR::kStandPullStepOffYd;
    CHECK(od::PlainStepOffCanWalk(6.0f, 6.0f, walkLimit, arrive));
    CHECK(od::PlainStepOffCanWalk(walkLimit, walkLimit, walkLimit, arrive));
    CHECK(!od::PlainStepOffCanWalk(10.0f, 10.0f, walkLimit, arrive));
    CHECK(!od::PlainStepOffCanWalk(6.0f, arrive, walkLimit, arrive));

    DR::RunTuning tuning;
    CHECK(!tuning.stepOffOnMesh);
    tuning.stepOffOnMesh = true;
    CHECK(!(tuning == DR::RunTuning{}));
}

// bp-strat180-r2-1217: a body pull's step-off point is judged on the navmesh (StepOffOnMesh). The candidate is (10, 0, 5); the path ends at `end`.
// The refusal's tail says where the way ended (BodyWalkUnreadTail).
static void TestBodyPullStepOffMesh()
{
    float const arrive = DR::kStandPullStepOffArriveYd;
    using Pick = od::StepOffMeshPick;
    // A plain navmesh path that ends 0.4 yd from the point: accepted (the 3D tolerance is 1 yd less 0.25).
    CHECK(od::StepOffOnMesh(0x1, 2, 10.4f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Accept);
    // 0.8 yd: past the accept tolerance, but beside the point (2 yd flat): the point moves to the path's end.
    CHECK(od::StepOffOnMesh(0x1, 2, 10.8f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Snap);
    // 1.6 yd flat, 0.9 yd up: Snap (3D 1.84 is past the accept tolerance, flat 1.6 and up 0.9 inside the snap box).
    CHECK(od::StepOffOnMesh(0x1, 2, 11.6f, 0.0f, 5.9f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Snap);
    // 3.0 yd flat: the path stops well short of the point: skipped.
    CHECK(od::StepOffOnMesh(0x1, 2, 13.0f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Skip);
    // Not a plain navmesh path: incomplete (NORMAL|INCOMPLETE), shortcut, no path: skipped whatever the end.
    CHECK(od::StepOffOnMesh(0x5, 2, 10.4f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Skip);
    CHECK(od::StepOffOnMesh(0x2, 2, 10.4f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Skip);
    CHECK(od::StepOffOnMesh(0x8, 2, 10.4f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Skip);
    // One vertex is no route, even when its only vertex sits on the point.
    CHECK(od::StepOffOnMesh(0x1, 1, 10.0f, 0.0f, 5.0f, 10.0f, 0.0f, 5.0f, arrive) == Pick::Skip);
    // The shape of the live refusal (assumed end, 2.1 yd off the point, 1.7 yd up): skipped, the search goes on.
    CHECK(od::StepOffOnMesh(0x1, 2, 3596.0f, -3093.3f, 135.0f, 3596.1f, -3094.5f, 136.7f, arrive) == Pick::Skip);

    // The refusal's tail: the way's end and its distance from the point (3D), one decimal; an empty way says so.
    CHECK(od::BodyWalkUnreadTail(2, 3596.0f, -3093.3f, 135.0f, 3596.1f, -3094.5f, 136.7f) ==
        " (the way ends 2.1 yd from it, at 3596.0 -3093.3 135.0).");
    CHECK(od::BodyWalkUnreadTail(0, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f, 3.0f) == " (the way has no points).");
}

// A plan's own direct rows (move_direct, move_hop_exact) may drop up to 14 yd (below the core's 14.57 yd fall damage start);
// up stays 8 yd and the plane 25 yd. A person's `.tb cmd move ... direct` keeps 8 yd up or down, and a member's own
// direct crossing (DoWalkDirect) gets the plan row's limits. A drop lands only on a floor within 1.5 yd of the row's z.
static void TestRunPlanDrop()
{
    CHECK(od::DirectStepPrecheck(10.0f, -8.08f, true, true).ok);
    CHECK(od::DirectStepPrecheck(10.0f, -12.2f, true, true).ok);
    CHECK(od::DirectStepPrecheck(10.0f, -14.0f, true, true).ok);
    CHECK(od::DirectStepPrecheck(10.0f, -14.6f, true, true).code == "too-far");
    CHECK(od::DirectStepPrecheck(10.0f, 8.1f, true, true).code == "too-far");
    CHECK(od::DirectStepPrecheck(10.0f, 8.0f, true, true).ok);
    CHECK(od::DirectStepPrecheck(25.1f, -12.2f, true, true).code == "too-far");
    // A person's command keeps 8 yd down (and up).
    CHECK(od::DirectStepPrecheck(10.0f, -8.1f, true, false).code == "too-far");
    CHECK(od::DirectStepPrecheck(10.0f, -8.0f, true, false).ok);
    CHECK(od::DirectStepPrecheck(10.0f, 8.1f, true, false).code == "too-far");
    // A member's own direct crossing (DoWalkDirect) is judged from where HE stands: his own vertical to the point, his own
    // drop to the floor under it (the same 14.5 yd cap), and a member already on the landing is held, not sent again.
    CHECK(od::DirectStepPrecheck(10.0f, -13.0f, true, true).ok); // 13 yd from the member
    CHECK(od::DirectStepPrecheck(10.0f, -14.6f, true, true).code == "too-far");
    CHECK(RC::CheckDirectDropLanding(-13.0f, -48.3f, -46.8f) == RC::DirectVerdict::Ok); // 14.5 yd actual fall
    CHECK(RC::CheckDirectDropLanding(-13.1f, -48.3f, -46.8f) == RC::DirectVerdict::NoGround); // 14.6 yd
    CHECK(od::DirectFollowerLanded(14.0f, 1.0f, -46.8f, 14.0f, 1.0f, -46.8f, DR::kArriveYd, -46.8f));

    std::vector<od::DirectFollower> party;
    // The drop's floor is within 1.5 yd of the row's z; farther below is refused no-ground.
    CHECK(od::JudgeDirect("Mtank", 10.0f, -12.2f, true, 22.9f, 22.9f, true, party, true).ok);
    CHECK(od::JudgeDirect("Mtank", 10.0f, -12.2f, true, 21.4f, 22.9f, true, party, true).ok);
    CHECK(od::JudgeDirect("Mtank", 10.0f, -12.2f, true, 21.3f, 22.9f, true, party, true).code == "no-ground");
    CHECK(od::JudgeDirect("Mtank", 10.0f, -12.2f, false, 0.0f, 22.9f, true, party, true).code == "no-ground");
    // The actual fall from the lead bot to the landing floor stays below 14.5 yd (the core's damage starts at 14.57).
    CHECK(od::JudgeDirect("Mtank", 10.0f, -14.0f, true, 21.4f, 22.9f, true, party, true).code == "no-ground"); // 15.5 yd
    CHECK(od::JudgeDirect("Mtank", 10.0f, -13.1f, true, 21.4f, 22.9f, true, party, true).code == "no-ground"); // 14.6 yd
    CHECK(od::JudgeDirect("Mtank", 10.0f, -14.0f, true, 22.4f, 22.9f, true, party, true).ok); // 14.5 yd on the limit
    CHECK(od::JudgeDirect("Mtank", 10.0f, -14.6f, true, 22.9f, 22.9f, true, party, true).code == "too-far");
    CHECK(od::JudgeDirect("Mtank", 10.0f, 8.1f, true, 22.9f, 22.9f, true, party, true).code == "too-far");
    // A person's command still takes the old floor band and height limit.
    CHECK(od::JudgeDirect("Mtank", 10.0f, -8.1f, true, 22.9f, 22.9f, true, party, false).code == "too-far");
    CHECK(od::JudgeDirect("Mtank", 10.0f, -7.0f, true, 19.9f, 22.9f, true, party, false).ok);
}

int main()
{
    TestParse();
    TestTexts();
    TestSettle();
    TestCommanderP3();
    TestDirectLandedFollowerHeldOut();
    TestDirectFollowerLandingRecheck();
    TestExactHopLandingBoundaryRoundTrip();
    TestReplacedFollowerCrossingKeepsItsOwnAnswer();
    TestPlainCrossingDoesNotEndWithAFollowerBehind();
    TestOldJumpRefusalOfAnEarlierPassIsDropped();
    TestArmedPlainCrossingJudgesTheFloorStrictly();
    TestSteepHopSidesByHeight();
    TestDirectMemberAcrossSteepByHeight();
    TestPlainDropLeafMemberStates();
    TestRunPlanDrop();
    TestDirectAcrossFollowerAtTheLanding();
    TestDirectAcrossNeedsNoJoinAndAPath();
    TestDirectPlainAcrossTickThroughJudge();
    TestWadeGate();
    TestBodyWalkRoute();
    TestBodyPullStepOffMesh();
    TestPlainStepOffMesh();
    TestBodyWalkRoutePackVeto();

    if (g_fail)
    {
        std::printf("RESULT: FAIL (%d of %d checks)\n", g_fail, g_checks);
        return 1;
    }
    std::printf("RESULT: PASS (%d checks)\n", g_checks);
    return 0;
}
