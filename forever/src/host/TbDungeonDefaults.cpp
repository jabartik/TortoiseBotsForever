// The one server-start block naming a server owner's explicit dungeon settings that differ from the tested defaults
// (host/TbDungeonDefaults.h): only the four dungeon families of the shipped-defaults table, compared from the lines the
// owner's files already have; nothing is written or changed.

#include "host/TbDungeonDefaults.h"

#include "Config.h"
#include "Log.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
#include "playerbot/PlayerbotAIConfig.h"
#endif

namespace TortoiseBots
{
namespace defaults
{

void LogDungeonSettingsAtStartup()
{
    static bool logged = false;
    if (logged)
        return;
    logged = true;

    std::vector<std::pair<std::string, std::string>> explicitValues;
    for (std::string const& key : sConfigMgr->GetKeysByString(""))
    {
        if (!IsDungeonFamilyKey(key) || Lower(key).rfind("tortoisebots.run.", 0) != 0)
            continue;
        explicitValues.emplace_back(key, sConfigMgr->GetStringDefault(key, "", true));
    }
#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1
    for (auto const& entry : sPlayerbotAIConfig.FindConfigEntries(""))
        if (IsDungeonFamilyKey(entry.first) && Lower(entry.first).rfind("tortoisebots.run.", 0) != 0)
            explicitValues.emplace_back(entry.first, entry.second);
#endif
    std::vector<Diff> const diffs = DiffAgainstTested(explicitValues);
    if (!diffs.empty())
        TC_LOG_WARN("tortoisebots", "{}", DiffLogLine(diffs));
}

} // namespace defaults
} // namespace TortoiseBots
