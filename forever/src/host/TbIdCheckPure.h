#pragma once

// The one-line summary of the boot id check (#1075). Pure: no core includes, so
// forever/tools/test_id_check_summary.cpp builds it standalone and the host
// side (TbIdCheck.cpp) only fills the results.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace idcheck
{

struct TableResult
{
    std::string name;
    std::uint32_t checked = 0;
    std::vector<std::uint32_t> missing;
};

// The Riding Turtle is allowed only when both its spell and its item resolve. The
// host starts with "false" and stores this answer; MountValue::IsAllowedFor reads it.
inline bool RidingTurtleAllowed(bool spellExists, bool itemExists)
{
    return spellExists && itemExists;
}

// Camp needs both its tent item and its spell; when either is missing on this core
// the host keeps camp off and IsAutonomousCampEligible refuses it.
inline bool CampAllowed(bool itemExists, bool spellExists)
{
    return itemExists && spellExists;
}

// The configured isolated start zone ids (AiPlayerbot.IsolatedStartZones) that `exists` says name no
// area table row: ascending, without repeats. A missing id is harmless but does nothing, so the host
// logs each one at boot (#1250). `exists` is the host's area table lookup for one id.
template <typename Exists>
inline std::vector<std::uint32_t> IsolatedZonesMissing(std::vector<std::uint32_t> ids, Exists exists)
{
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<std::uint32_t> missing;
    for (std::uint32_t id : ids)
        if (!exists(id))
            missing.push_back(id);
    return missing;
}

// The error line for one such id (logged at ERROR on "server.loading").
inline std::string IsolatedZoneMissingLine(std::uint32_t id)
{
    return "AiPlayerbot.IsolatedStartZones: id " + std::to_string(id) +
        " is not in the area table (no zone or area has it); the entry does nothing";
}

// `id check: <N> tables, <M> ids missing`, then ` (<table>:<id>,<id> <table>:<id>)`
// when M > 0: tables in input order, ids ascending, at most 20 ids per table and
// ` +<k> more` for the rest.
inline std::string IdCheckSummary(std::vector<TableResult> const& tables)
{
    std::size_t missingTotal = 0;
    for (TableResult const& table : tables)
        missingTotal += table.missing.size();

    std::string out = "id check: " + std::to_string(tables.size()) + " tables, " +
        std::to_string(missingTotal) + " ids missing";
    if (missingTotal == 0)
        return out;

    out += " (";
    bool firstTable = true;
    for (TableResult const& table : tables)
    {
        if (table.missing.empty())
            continue;
        if (!firstTable)
            out += " ";
        firstTable = false;

        std::vector<std::uint32_t> ids = table.missing;
        std::sort(ids.begin(), ids.end());

        out += table.name + ":";
        std::size_t const shown = std::min<std::size_t>(ids.size(), 20);
        for (std::size_t i = 0; i < shown; ++i)
        {
            if (i != 0)
                out += ",";
            out += std::to_string(ids[i]);
        }
        if (ids.size() > shown)
            out += " +" + std::to_string(ids.size() - shown) + " more";
    }
    out += ")";
    return out;
}

} // namespace idcheck
} // namespace TortoiseBots
