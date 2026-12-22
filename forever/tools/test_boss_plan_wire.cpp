// Standalone test of the boss plan words (forever/src/host/TbBossPlanWirePure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. -Iforever/src -Iai forever/tools/test_boss_plan_wire.cpp -o /tmp/test_boss_plan_wire && /tmp/test_boss_plan_wire
#include "host/TbBossPlanWirePure.h"

#include <cstdio>

namespace w = TortoiseBots::bossplan::wire;
namespace bp = TortoiseBots::bossplan;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
std::vector<w::NamedBoss> Bosses()
{
    return {
        { 639, "Edwin VanCleef", {} },
        { 644, "Rhahk'Zor", {} },
        { 645, "Cookie", {} },
        { 3976, "Mograine and Whitemane", { 3976, 3977 } },
        { 646, "Mr. Smite", {} },
        { 6000, "Smite Cookie", {} },
    };
}
}

int main()
{
    // ---- the verb arguments ----
    {
        w::Request r = w::ParseRequest("instances");
        CHECK(r.verb == w::Verb::Instances);
        r = w::ParseRequest("  INSTANCES ");
        CHECK(r.verb == w::Verb::Instances);
        r = w::ParseRequest("instances 5");
        CHECK(r.verb == w::Verb::Invalid && r.code == "usage");
        r = w::ParseRequest("bosses 36");
        CHECK(r.verb == w::Verb::Bosses && r.map == 36);
        r = w::ParseRequest("bosses");
        CHECK(r.verb == w::Verb::Invalid);
        r = w::ParseRequest("set 36 639 kill adds");
        CHECK(r.verb == w::Verb::Set && r.map == 36 && r.key == 639 && r.setting == w::Setting::Kill && r.kill == bp::KillOrder::AddsFirst);
        r = w::ParseRequest("set 36 639 kill default");
        CHECK(r.verb == w::Verb::Set && r.kill == bp::KillOrder::Default);
        r = w::ParseRequest("set 36 639 kill boss");
        CHECK(r.verb == w::Verb::Set && r.kill == bp::KillOrder::BossFirst);
        r = w::ParseRequest("set 36 639 kill custom 645,639,644");
        CHECK(r.verb == w::Verb::Set && r.kill == bp::KillOrder::Custom && r.order.size() == 3 && r.order[0] == 645 && r.order[1] == 639);
        r = w::ParseRequest("set 36 639 kill custom");
        CHECK(r.verb == w::Verb::Invalid && r.code == "bad-order");
        r = w::ParseRequest("set 36 639 kill custom 645,645");
        CHECK(r.verb == w::Verb::Invalid && r.code == "bad-order");
        r = w::ParseRequest("set 36 639 kill custom 645,x");
        CHECK(r.verb == w::Verb::Invalid && r.code == "bad-order");
        r = w::ParseRequest("set 36 639 kill custom 1,2,3,4,5,6,7,8,9,10,11,12,13");
        CHECK(r.verb == w::Verb::Invalid && r.code == "bad-order");
        r = w::ParseRequest("set 36 639 kill custom ,");
        CHECK(r.verb == w::Verb::Invalid && r.code == "bad-order");
        r = w::ParseRequest("set 36 639 aoe none");
        CHECK(r.verb == w::Verb::Set && r.setting == w::Setting::Aoe && r.restrict);
        r = w::ParseRequest("set 36 639 aoe default");
        CHECK(r.verb == w::Verb::Set && !r.restrict);
        r = w::ParseRequest("set 36 639 fear never");
        CHECK(r.setting == w::Setting::Fear && r.restrict);
        r = w::ParseRequest("set 36 639 cc never");
        CHECK(r.setting == w::Setting::Cc && r.restrict);
        r = w::ParseRequest("set 36 639 tank here");
        CHECK(r.setting == w::Setting::Tank && r.restrict);
        r = w::ParseRequest("set 36 639 tank default");
        CHECK(r.verb == w::Verb::Set && !r.restrict);
        r = w::ParseRequest("set 36 639 aoe never");
        CHECK(r.verb == w::Verb::Invalid && r.code == "usage");
        r = w::ParseRequest("set 36 639 speed fast");
        CHECK(r.verb == w::Verb::Invalid);
        r = w::ParseRequest("set 36 639 aoe");
        CHECK(r.verb == w::Verb::Invalid);
        r = w::ParseRequest("set 36 0 aoe none");
        CHECK(r.verb == w::Verb::Invalid);
        r = w::ParseRequest("reset 36 639");
        CHECK(r.verb == w::Verb::Reset && r.map == 36 && r.key == 639);
        r = w::ParseRequest("reset all");
        CHECK(r.verb == w::Verb::ResetAll);
        r = w::ParseRequest("reset");
        CHECK(r.verb == w::Verb::Invalid);
        r = w::ParseRequest("");
        CHECK(r.verb == w::Verb::Invalid && r.word.empty());
        r = w::ParseRequest("dance");
        CHECK(r.verb == w::Verb::Invalid && w::ErrIntent(r) == "bossplan dance");

        CHECK(w::ErrIntent(w::ParseRequest("set 36 639 aoe never")) == "bossplan set:36:639");
        CHECK(w::ErrIntent(w::ParseRequest("set 36 639 aoe none")) == "bossplan set:36:639:aoe");
        CHECK(w::ErrIntent(w::ParseRequest("reset 36 639")) == "bossplan reset:36:639:boss");
        CHECK(w::ErrIntent(w::ParseRequest("reset all")) == "bossplan reset");
        CHECK(w::ErrIntent(w::ParseRequest("bosses 36")) == "bossplan bosses:36");
        CHECK(w::ErrIntent(w::ParseRequest("")) == "bossplan");
        CHECK(w::AckDetail(w::ParseRequest("set 36 639 kill adds")) == "36:639:kill");
        CHECK(w::AckDetail(w::ParseRequest("reset 36 639")) == "36:639:boss");
        CHECK(w::AckDetail(w::ParseRequest("reset all")) == "all");
        CHECK(w::AckIntent(w::ParseRequest("reset all")) == "bossplan reset");
        CHECK(w::AckIntent(w::ParseRequest("set 1 2 aoe none")) == "bossplan set");
    }

    // ---- the lines ----
    {
        w::StatusFacts s;
        s.active = true;
        s.owner = "Sagi";
        s.aoeOn = false;
        s.insideMap = 36;
        s.changed = 3;
        CHECK(w::StatusLine(s) == "TBM:BOSSPLAN_STATUS|1|Sagi|0|36|3");
        s = w::StatusFacts();
        CHECK(w::StatusLine(s) == "TBM:BOSSPLAN_STATUS|0|-|1|0|0");
        s.owner = "a|b";
        CHECK(w::StatusLine(s) == "TBM:BOSSPLAN_STATUS|0|a b|1|0|0");
        CHECK(w::InstancesBeginLine(4) == "TBM:BOSSPLAN_INSTANCES_BEGIN|4");
        CHECK(w::InstanceLine(36, "The Deadmines", false, 7, 1) == "TBM:BOSSPLAN_INSTANCE|36|The Deadmines|d|7|1");
        CHECK(w::InstanceLine(409, "Molten Core", true, 10, 0) == "TBM:BOSSPLAN_INSTANCE|409|Molten Core|r|10|0");
        CHECK(w::InstancesEndLine(4) == "TBM:BOSSPLAN_INSTANCES_END|4");
        CHECK(w::BossesBeginLine(36, 7, 20) == "TBM:BOSSPLAN_BOSSES_BEGIN|36|7|20");
        CHECK(w::BossesEndLine(36, 7) == "TBM:BOSSPLAN_BOSSES_END|36|7");
        CHECK(w::RowBeginLine(36, 639, 3) == "TBM:BOSSPLAN_ROW_BEGIN|36|639|3");
        CHECK(w::RowEndLine(36, 639) == "TBM:BOSSPLAN_ROW_END|36|639");

        w::BossFacts b;
        b.map = 36;
        b.key = 639;
        b.name = "Edwin VanCleef";
        b.defaultAddsFirst = true;
        CHECK(w::BossLine(b) == "TBM:BOSSPLAN_BOSS|36|639|Edwin VanCleef|default|default|default|default|default|adds|ok|ok|-");
        b.plan.kill = bp::KillOrder::Custom;
        b.plan.order = { 645, 639 };
        b.plan.noAoe = true;
        b.plan.noFear = true;
        b.plan.noCc = true;
        b.plan.spot = { true, 1.0f, 2.0f, 3.0f };
        b.defaultAddsFirst = false;
        b.killReason = w::KillReason::NoAdds;
        b.tankReason = w::TankReason::Rows;
        b.members = { 3976, 3977 };
        CHECK(w::BossLine(b) == "TBM:BOSSPLAN_BOSS|36|639|Edwin VanCleef|custom|none|never|never|here|tank|noadds|rows|3976,3977");
        b.killReason = w::KillReason::Multi;
        CHECK(w::BossLine(b).find("|multi|") != std::string::npos);

        CHECK(w::AddLine(36, 639, 645, "Cookie", true, 2) == "TBM:BOSSPLAN_ADD|36|639|645|Cookie|1|2");
        CHECK(w::AddLine(36, 639, 645, "Cookie", false, 0) == "TBM:BOSSPLAN_ADD|36|639|645|Cookie|0|0");

        // Place in a custom order.
        CHECK(w::PlaceOf(b.plan, 645) == 1 && w::PlaceOf(b.plan, 639) == 2 && w::PlaceOf(b.plan, 1) == 0);
        bp::Plan none;
        CHECK(w::PlaceOf(none, 645) == 0);

        // Long and hostile names: every line stays under 255 bytes and keeps its fields.
        std::string longName;
        for (int i = 0; i < 40; ++i)
            longName += "Wordy|Word ";
        b.name = longName;
        std::string const line = w::BossLine(b);
        CHECK(line.size() <= 254);
        CHECK(line.find('\n') == std::string::npos);
        CHECK(line.find("|custom|none|never|never|here|tank|multi|rows|3976,3977") != std::string::npos);
        std::size_t bars = 0;
        for (char c : line)
            bars += c == '|';
        CHECK(bars == 12);
        std::string const add = w::AddLine(4294967295u, 4294967295u, 4294967295u, std::string(400, 'x'), true, 12);
        CHECK(add.size() <= 254 && add.find("|1|12") != std::string::npos);
        std::string const instance = w::InstanceLine(4294967295u, longName, true, 99, 99);
        CHECK(instance.find("|r|99|99") != std::string::npos);
        // A name cut by whole words, and a word longer than the room cut on a character boundary.
        CHECK(w::FitText("Mograine and Whitemane", 14) == "Mograine and");
        CHECK(w::FitText("Mograine and Whitemane", 100) == "Mograine and Whitemane");
        CHECK(w::FitText("", 5) == "-");
        CHECK(w::FitText("a\xC3\xA9" "bcd", 2) == "a");
        CHECK(w::FitText("abcdefgh", 3) == "abc");
        std::string utf;
        for (int i = 0; i < 200; ++i)
            utf += "\xC3\xA9";
        std::string const cut = w::FitText(utf, 101);
        CHECK(cut.size() == 100);
    }

    // ---- `.bot tactics` ----
    {
        w::TacticsRequest r = w::ParseTactics("");
        CHECK(r.kind == w::TacticsKind::Show);
        r = w::ParseTactics("edwin vancleef");
        CHECK(r.kind == w::TacticsKind::ShowBoss && r.boss == "edwin vancleef");
        r = w::ParseTactics("Edwin   VanCleef adds-first");
        CHECK(r.kind == w::TacticsKind::SetBoss && r.boss == "Edwin VanCleef" && r.word == w::TacticsWord::AddsFirst);
        r = w::ParseTactics("target no-aoe");
        CHECK(r.kind == w::TacticsKind::SetBoss && r.boss == "target" && r.word == w::TacticsWord::NoAoe);
        r = w::ParseTactics("639 tank-here");
        CHECK(r.word == w::TacticsWord::TankHere && r.boss == "639");
        r = w::ParseTactics("mr smite RESET");
        CHECK(r.kind == w::TacticsKind::SetBoss && r.word == w::TacticsWord::Reset && r.boss == "mr smite");
        r = w::ParseTactics("reset all");
        CHECK(r.kind == w::TacticsKind::ResetAll);
        r = w::ParseTactics("RESET ALL");
        CHECK(r.kind == w::TacticsKind::ResetAll);
        r = w::ParseTactics("reset");
        CHECK(r.kind == w::TacticsKind::Invalid);
        r = w::ParseTactics("adds-first");
        CHECK(r.kind == w::TacticsKind::Invalid);
        r = w::ParseTactics("edwin adds-first now");
        CHECK(r.kind == w::TacticsKind::ShowBoss);
        for (char const* word : { "adds-first", "boss-first", "default-order", "no-aoe", "default-aoe", "no-fear", "default-fear", "no-cc",
                                  "default-cc", "tank-here", "default-spot", "reset" })
            CHECK(w::TacticsWordOf(word) != w::TacticsWord::None);
        CHECK(w::TacticsWordOf("fear") == w::TacticsWord::None);

        bp::Plan p;
        w::ApplyTacticsWord(p, w::TacticsWord::AddsFirst);
        CHECK(p.kill == bp::KillOrder::AddsFirst);
        w::ApplyTacticsWord(p, w::TacticsWord::NoAoe);
        w::ApplyTacticsWord(p, w::TacticsWord::NoFear);
        w::ApplyTacticsWord(p, w::TacticsWord::NoCc);
        p.spot = { true, 1, 2, 3 };
        CHECK(p.noAoe && p.noFear && p.noCc && !p.Empty());
        w::ApplyTacticsWord(p, w::TacticsWord::BossFirst);
        CHECK(p.kill == bp::KillOrder::BossFirst);
        w::ApplyTacticsWord(p, w::TacticsWord::DefaultOrder);
        w::ApplyTacticsWord(p, w::TacticsWord::DefaultAoe);
        w::ApplyTacticsWord(p, w::TacticsWord::DefaultFear);
        w::ApplyTacticsWord(p, w::TacticsWord::DefaultCc);
        CHECK(p.kill == bp::KillOrder::Default && !p.noAoe && !p.noFear && !p.noCc && p.spot.set);
        w::ApplyTacticsWord(p, w::TacticsWord::DefaultSpot);
        CHECK(p.Empty());
        p.kill = bp::KillOrder::Custom;
        p.order = { 1, 2 };
        p.noAoe = true;
        w::ApplyTacticsWord(p, w::TacticsWord::Reset);
        CHECK(p.Empty() && p.order.empty());
        p.kill = bp::KillOrder::Custom;
        p.order = { 1, 2 };
        w::ApplyTacticsWord(p, w::TacticsWord::AddsFirst);
        CHECK(p.order.empty());
        w::ApplyTacticsWord(p, w::TacticsWord::TankHere);
        CHECK(!p.spot.set);
        CHECK(w::WordNeedsKillOrder(w::TacticsWord::AddsFirst) && w::WordNeedsKillOrder(w::TacticsWord::BossFirst));
        CHECK(!w::WordNeedsKillOrder(w::TacticsWord::NoAoe) && !w::WordNeedsKillOrder(w::TacticsWord::DefaultOrder));
    }

    // ---- matching a boss name ----
    {
        std::vector<w::NamedBoss> const list = Bosses();
        CHECK(w::MatchBoss(list, "edwin").found == std::vector<std::size_t>{ 0 });
        CHECK(w::MatchBoss(list, "EDWIN vancleef").found == std::vector<std::size_t>{ 0 });
        CHECK(w::MatchBoss(list, "rhahk zor").found == std::vector<std::size_t>{ 1 });
        CHECK(w::MatchBoss(list, "rhahk'zor").found == std::vector<std::size_t>{ 1 });
        CHECK(w::MatchBoss(list, "nobody").found.empty());
        CHECK(w::MatchBoss(list, "").found.empty());
        // Two names hold the word: ambiguous, listed.
        std::vector<std::size_t> const smite = w::MatchBoss(list, "smite").found;
        CHECK(smite.size() == 2 && smite[0] == 4 && smite[1] == 5);
        // An exact name wins over a longer one that holds it.
        CHECK(w::MatchBoss(list, "cookie").found == std::vector<std::size_t>{ 2 });
        // The entry, a member entry of a fight.
        CHECK(w::MatchBoss(list, "639").found == std::vector<std::size_t>{ 0 });
        CHECK(w::MatchBoss(list, "3977").found == std::vector<std::size_t>{ 3 });
        CHECK(w::MatchBoss(list, "3976").found == std::vector<std::size_t>{ 3 });
        CHECK(w::MatchBoss(list, "1").found.empty());
    }

    // ---- one plan in plain words ----
    {
        bp::Plan plan;
        CHECK(w::PlanWords(plan) == "everything default");
        CHECK(w::PlanWords(plan, true) == "default");
        plan.kill = bp::KillOrder::AddsFirst;
        plan.noAoe = true;
        plan.spot = { true, 1, 2, 3 };
        CHECK(w::PlanWords(plan) == "adds first, no area spells, tank holds your spot");

        w::BossView view;
        view.name = "Edwin VanCleef";
        view.defaultAddsFirst = true;
        std::vector<std::pair<std::uint32_t, std::string>> const names = { { 639, "Edwin VanCleef" }, { 645, "Cookie" } };
        std::vector<std::string> lines = w::BossLines(view, bp::Plan(), names);
        CHECK(lines.size() == 1);
        CHECK(lines[0].find("kill order default (the damage dealers kill an add first)") != std::string::npos);
        CHECK(lines[0].find("area spells default") != std::string::npos);
        view.defaultAddsFirst = false;
        view.tankPlaced = true;
        lines = w::BossLines(view, plan, names);
        CHECK(lines[0].find("kill order adds first") != std::string::npos && lines[0].find("area spells off") != std::string::npos);
        CHECK(lines[0].find("tank position the tank holds your spot") != std::string::npos);
        plan.kill = bp::KillOrder::Custom;
        plan.order = { 645, 639, 777 };
        lines = w::BossLines(view, plan, names);
        CHECK(lines.size() == 2 && lines[1].find("order Cookie, Edwin VanCleef, 777") != std::string::npos);
        CHECK(lines[0].find("set in the addon") != std::string::npos);
        view.multi = true;
        lines = w::BossLines(view, bp::Plan(), names);
        CHECK(lines[0].find("share one plan") != std::string::npos);
        for (std::string const& line : lines)
            CHECK(line.size() < 255);
        view.name = std::string(300, 'x') + " y";
        for (std::string const& line : w::BossLines(view, plan, names))
            CHECK(line.size() < 255);
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
