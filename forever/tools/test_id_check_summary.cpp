// The id-check summary formatter (#1075). Compiled and run by
// forever/tools/test_id_check_wiring.py; no core, no stores.

#include "host/TbIdCheckPure.h"
#include "runtime/policy/pet/PetSpellRankPolicy.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using TortoiseBots::idcheck::IdCheckSummary;
using TortoiseBots::idcheck::TableResult;

namespace
{
int checks = 0;

void Check(bool ok, char const* what)
{
    ++checks;
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        std::exit(1);
    }
}

void CheckEqual(std::string const& got, char const* want, char const* what)
{
    ++checks;
    if (got != want)
    {
        std::printf("FAIL: %s\n  got:  %s\n  want: %s\n", what, got.c_str(), want);
        std::exit(1);
    }
}
} // namespace

int main()
{
    {
        std::vector<TableResult> tables = {
            { "portals", 20, {} },
            { "mounts", 26, {} },
            { "petranks", 120, {} },
            { "ahgroups", 180, {} },
        };
        CheckEqual(IdCheckSummary(tables), "id check: 4 tables, 0 ids missing", "no missing ids");
    }

    {
        std::vector<TableResult> tables = {
            { "portals", 20, { 49000 } },
            { "mounts", 26, {} },
            { "petranks", 120, { 46271, 36523 } },
            { "ahgroups", 180, {} },
        };
        CheckEqual(IdCheckSummary(tables), "id check: 4 tables, 3 ids missing (portals:49000 petranks:36523,46271)",
            "two tables with missing ids, ascending, input order");
    }

    {
        std::vector<std::uint32_t> missing;
        for (std::uint32_t id = 25; id >= 1; --id)
            missing.push_back(id);
        std::vector<TableResult> tables = { { "petranks", 25, missing } };
        Check(IdCheckSummary(tables) ==
            "id check: 1 tables, 25 ids missing (petranks:1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20 +5 more)",
            "25 missing: 20 ids then +5 more");
    }

    {
        std::vector<std::uint32_t> const warlock = TortoiseBots::WarlockPetRankSpellIds();
        Check(std::find(warlock.begin(), warlock.end(), 19647) != warlock.end(), "warlock rank id present");
        Check(std::find(warlock.begin(), warlock.end(), 6358) != warlock.end(), "warlock single id present");
    }

    Check(!TortoiseBots::idcheck::RidingTurtleAllowed(false, false), "turtle: neither id");
    Check(!TortoiseBots::idcheck::RidingTurtleAllowed(true, false), "turtle: item missing");
    Check(!TortoiseBots::idcheck::RidingTurtleAllowed(false, true), "turtle: spell missing");
    Check(TortoiseBots::idcheck::RidingTurtleAllowed(true, true), "turtle: both ids");
    Check(!TortoiseBots::idcheck::CampAllowed(false, false), "camp: neither id");
    Check(!TortoiseBots::idcheck::CampAllowed(true, false), "camp: spell missing");
    Check(!TortoiseBots::idcheck::CampAllowed(false, true), "camp: item missing");
    Check(TortoiseBots::idcheck::CampAllowed(true, true), "camp: both ids");

    {
        auto const exists = [](std::uint32_t id) { return id == 2040 || id == 5225; };
        std::vector<std::uint32_t> const missing =
            TortoiseBots::idcheck::IsolatedZonesMissing({ 5536, 2040, 5225, 5536, 99999 }, exists);
        Check(missing == std::vector<std::uint32_t>({ 5536, 99999 }), "isolated zones: missing ids ascending, no repeats");
        Check(TortoiseBots::idcheck::IsolatedZonesMissing({}, exists).empty(), "isolated zones: none configured");
        Check(TortoiseBots::idcheck::IsolatedZonesMissing({ 2040, 5225 }, exists).empty(), "isolated zones: all valid");
        CheckEqual(TortoiseBots::idcheck::IsolatedZoneMissingLine(5536),
            "AiPlayerbot.IsolatedStartZones: id 5536 is not in the area table (no zone or area has it); the entry does nothing",
            "isolated zones: error line");
    }

    std::printf("PASS test_id_check_summary: %d checks\n", checks);
    return 0;
}
