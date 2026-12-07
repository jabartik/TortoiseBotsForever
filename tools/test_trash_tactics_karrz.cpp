// TBF #955: the trash rows imported from Karrz's tactics tables reach the bots' table. Reads the shipped migration,
// feeds every row through BossTacticTable::Add (the loader's own validation, ai/playerbot/BossTacticsMgr.cpp), seals,
// and asks the lookups the interrupt and dispel pickers use (InterruptTargetValue.cpp ReadHandInterruptRows,
// IsInterruptListed, HasDispelMap).
#include "../ai/playerbot/BossTacticsFiveManPolicy.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
using namespace ai;

// No CHECK(): a failed check prints its line and exits 1, whatever NDEBUG says.
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main(int argc, char** argv)
{
    // The migration is found from any working directory: an explicit path argument, else the first hit of the repo
    // root guessed from this source file's path (absolute when compiled with an absolute path), then by walking up
    // from the working directory and from the binary's directory.
    std::string const rel = "forever/sql/world/2026_12_06_03_tortoisebots_trash_tactics_karrz.sql";
    std::string path = argc > 1 ? argv[1] : "";
    if (argc <= 1)
    {
        std::vector<std::string> starts;
        std::string const src = __FILE__;
        std::string::size_type slash = src.find_last_of("/\\");
        starts.push_back((slash == std::string::npos ? std::string(".") : src.substr(0, slash)) + "/..");
        starts.push_back(".");
        std::string const self = argv[0] ? argv[0] : "";
        slash = self.find_last_of("/\\");
        starts.push_back(slash == std::string::npos ? std::string(".") : self.substr(0, slash));
        for (std::string const& start : starts)
        {
            std::string base = start;
            for (int up = 0; up < 8 && path.empty(); ++up, base += "/..")
                if (std::ifstream(base + "/" + rel)) path = base + "/" + rel;
            if (!path.empty()) break;
        }
    }
    std::ifstream in(path);
    CHECK(in && "migration not found (pass its path as the first argument)");
    BossTacticTable table;
    size_t rows = 0, interrupts = 0, dispels = 0;
    std::string line;
    std::vector<BossTacticRow> parsed;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] != '(' || line.find("'") == std::string::npos) continue;
        // (map, boss_entry, 'kind', target_entry, spell_id, priority, param, hp_min, hp_max, 'comment')
        std::istringstream s(line.substr(1));
        BossTacticRow r; char c; std::string kind;
        unsigned map, boss, target, spell, prio, param, lo, hi;
        s >> map >> c >> boss >> c >> c; std::getline(s, kind, '\''); s >> c >> target >> c >> spell >> c >> prio >> c >> param >> c >> lo >> c >> hi;
        r.map = map; r.bossEntry = boss; r.targetEntry = target; r.spellId = spell; r.priority = (uint8_t)prio;
        r.param = (float)param; r.hpMin = (uint8_t)lo; r.hpMax = (uint8_t)hi;
        r.kind = kind == "interrupt" ? BossTacticKind::Interrupt : kind == "dispel_priority" ? BossTacticKind::DispelPriority : BossTacticKind::None;
        CHECK(r.kind != BossTacticKind::None);
        CHECK(table.Add(r));                       // the loader accepts it
        CHECK(TacticKindRuns(r.map, r.kind));      // and its map runs the kind
        parsed.push_back(r); ++rows;
        (r.kind == BossTacticKind::Interrupt ? interrupts : dispels)++;
    }
    table.Seal();
    // 24 new rows: 22 interrupts and 2 dispels. The Druid of the Fang's 3 other interrupts (8040, 5187, 9532) already
    // ship in 2026_11_22_30_tortoisebots_boss_tactics_wc.sql and are not repeated here.
    CHECK(rows == 24 && interrupts == 22 && dispels == 2);
    for (BossTacticRow const& r : parsed)
    {
        const std::vector<BossTacticRow>* found = table.Rows(r.map, r.bossEntry);
        CHECK(found);                              // the caster's entry finds its rows with no boss flag
        ActiveBossRows active;
        for (BossTacticRow const& f : *found) active.push_back(&f);
        if (r.kind == BossTacticKind::Interrupt)
            CHECK(IsInterruptListed(active, r.bossEntry, r.spellId));
        else
            CHECK(table.HasDispelMap(r.map));
    }
    // A few named rows: the Holdout Medic's Heal (Gnomeregan), the Ragefire Shaman's Healing Wave, the Druid of the
    // Fang's Slumber (kicked and cleansed).
    {
        ActiveBossRows a; for (auto const& f : *table.Rows(90, 6392)) a.push_back(&f);
        CHECK(IsInterruptListed(a, 6392, 22167)); CHECK(!IsInterruptListed(a, 6392, 22168));
    }
    {
        ActiveBossRows a; for (auto const& f : *table.Rows(389, 11319)) a.push_back(&f);
        CHECK(IsInterruptListed(a, 11319, 11986));
    }
    {
        // The Druid of the Fang's Slumber cleanse is the one new row of that creature; its kicks are the older migration's.
        ActiveBossRows a; for (auto const& f : *table.Rows(43, 3840)) a.push_back(&f);
        CHECK(!IsInterruptListed(a, 3840, 8040));
        CHECK(table.HasDispelMap(43));
    }
    std::cout << "trash tactics karrz: PASS (" << rows << " new rows)\n";
    return 0;
}
