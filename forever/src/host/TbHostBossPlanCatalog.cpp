#include "host/TbHostBossPlanCatalog.h"

#include "host/TbBossPlanPure.h"
#include "host/player/TbDungeonTelePure.h"

#include "playerbot/BossStandMgr.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/DungeonPlanMgr.h"

#include "DB2Stores.h"
#include "ObjectMgr.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>

namespace TortoiseBots
{
namespace bossplan
{
namespace
{
constexpr std::size_t kMaxAdds = 11;

struct Cache
{
    std::shared_ptr<ai::DungeonPlanTable const> table;
    std::vector<Instance> instances;
    std::map<std::uint32_t, std::vector<Boss>> bosses;
};

Cache& Built()
{
    static Cache cache;
    return cache;
}

std::string TemplateName(std::uint32_t entry)
{
    CreatureTemplate const* const info = sObjectMgr->GetCreatureTemplate(entry);
    return info ? info->Name : std::string();
}

std::vector<std::uint32_t> MembersOf(std::uint32_t map, std::uint32_t key)
{
    if (MultiFight const* fight = MultiFightOf(map, key))
    {
        std::vector<std::uint32_t> members;
        for (std::uint32_t member : fight->entries)
            if (member)
                members.push_back(member);
        return members;
    }
    return { key };
}

bool Contains(std::vector<std::uint32_t> const& list, std::uint32_t entry)
{
    return std::find(list.begin(), list.end(), entry) != list.end();
}

std::string BaseName(std::string const& name)
{
    std::size_t cut = name.find(" - ");
    std::size_t const paren = name.find(" (");
    if (paren != std::string::npos && (cut == std::string::npos || paren < cut))
        cut = paren;
    return cut == std::string::npos ? name : name.substr(0, cut);
}

std::vector<std::string> SplitWords(std::string const& text)
{
    std::vector<std::string> words;
    std::size_t at = 0;
    while (at < text.size())
    {
        std::size_t const end = text.find(' ', at);
        words.push_back(text.substr(at, end == std::string::npos ? end : end - at));
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    return words;
}

// One name for the rows that share a map: what is left when the part after " - " or in brackets is cut, or else the words they
// end alike ("Lower Blackrock Spire", "Upper Blackrock Spire").
std::string SharedName(std::vector<std::string> const& names)
{
    std::vector<std::string> bases;
    for (std::string const& name : names)
        bases.push_back(BaseName(name));
    if (std::all_of(bases.begin(), bases.end(), [&bases](std::string const& b) { return b == bases[0]; }))
        return bases[0];
    std::vector<std::string> common = SplitWords(bases[0]);
    for (std::string const& base : bases)
    {
        std::vector<std::string> const words = SplitWords(base);
        std::size_t same = 0;
        while (same < common.size() && same < words.size() && common[common.size() - 1 - same] == words[words.size() - 1 - same])
            ++same;
        common.erase(common.begin(), common.end() - std::ptrdiff_t(same));
    }
    std::string out;
    for (std::string const& word : common)
        out += (out.empty() ? "" : " ") + word;
    return out.empty() ? bases[0] : out;
}

struct MapInfo
{
    std::string name;
    bool raid = false;
    bool listed = false;                // a kDungeons row
    int group = 3;                      // 0 dungeon with a level, 1 dungeon without, 2 raid, 3 the rest
    int level = 0;
};

MapInfo InfoOf(std::uint32_t map, MapEntry const* entry)
{
    MapInfo info;
    std::vector<dtele::Dungeon const*> rows;
    for (dtele::Dungeon const& row : dtele::kDungeons)
        if (row.mapId == map)
            rows.push_back(&row);
    if (!rows.empty())
    {
        info.listed = true;
        if (rows.size() == 1)
        {
            info.name = rows[0]->name;
            info.raid = rows[0]->raid;
        }
        else
        {
            std::vector<std::string> names;
            for (dtele::Dungeon const* row : rows)
                names.push_back(row->name);
            info.name = SharedName(names);
            info.raid = entry && entry->IsRaid();
        }
        info.level = rows[0]->minLevel;
        for (dtele::Dungeon const* row : rows)
            info.level = std::min<int>(info.level, row->minLevel);
        info.group = info.raid ? 2 : (info.level > 0 ? 0 : 1);
        return info;
    }
    if (entry)
    {
        char const* const name = entry->MapName[LOCALE_enUS];
        info.name = name ? name : std::string();
        info.raid = entry->IsRaid();
    }
    if (info.name.empty())
        info.name = "Map " + std::to_string(map);
    return info;
}

// The bosses of a map in the order the plans meet them (plan name order, steps in order), then the others by name.
std::vector<std::uint32_t> OrderedKeys(ai::DungeonPlanTable const& table, std::uint32_t map, std::vector<Boss> const& bosses)
{
    std::vector<std::uint32_t> keys;
    for (std::string const& planName : table.PlansOnMap(map))
        if (ai::DungeonPlan const* plan = table.Find(planName))
            for (ai::PlanStep const& step : plan->steps)
            {
                if (step.kind != ai::PlanStepKind::Boss)
                    continue;
                std::uint32_t const key = FightKey(map, step.entry);
                bool const known = std::any_of(bosses.begin(), bosses.end(), [key](Boss const& b) { return b.key == key; });
                if (known && !Contains(keys, key))
                    keys.push_back(key);
            }
    std::vector<Boss const*> rest;
    for (Boss const& boss : bosses)
        if (!Contains(keys, boss.key))
            rest.push_back(&boss);
    std::sort(rest.begin(), rest.end(), [](Boss const* a, Boss const* b) { return a->name != b->name ? a->name < b->name : a->key < b->key; });
    for (Boss const* boss : rest)
        keys.push_back(boss->key);
    return keys;
}

void AddOnce(std::vector<Add>& adds, std::set<std::uint32_t>& seen, std::uint32_t entry, bool own)
{
    if (adds.size() >= kMaxAdds || !seen.insert(entry).second)
        return;
    std::string const name = TemplateName(entry);
    if (name.empty())
        return;
    adds.push_back({ entry, name, own });
}

// The creatures that stand on each map and are bosses by their template: the core's dungeon-boss flag or the boss rank.
std::map<std::uint32_t, std::set<std::uint32_t>> const& SpawnedBosses()
{
    static std::map<std::uint32_t, std::set<std::uint32_t>> const found = []
    {
        std::map<std::uint32_t, std::set<std::uint32_t>> bosses;
        std::map<std::uint32_t, bool> known;
        for (auto const& [spawnId, data] : sObjectMgr->GetAllCreatureData())
        {
            auto const [at, isNew] = known.try_emplace(data.id, false);
            if (isNew)
            {
                CreatureTemplate const* const info = sObjectMgr->GetCreatureTemplate(data.id);
                at->second = info && !IsStoryUnit(data.id) && ((info->flags_extra & CREATURE_FLAG_EXTRA_DUNGEON_BOSS) ||
                    info->Classification == CreatureClassifications::Obsolete);
            }
            if (at->second)
                bosses[data.mapId].insert(data.id);
        }
        return bosses;
    }();
    return found;
}

std::vector<std::uint32_t> BossEntries(ai::DungeonPlanTable const& table, std::uint32_t map)
{
    std::vector<std::uint32_t> const named = table.BossEntriesOf(map);
    std::set<std::uint32_t> entries(named.begin(), named.end());
    auto const spawned = SpawnedBosses().find(map);
    if (spawned != SpawnedBosses().end())
        entries.insert(spawned->second.begin(), spawned->second.end());
    for (MapBoss const& boss : kMoreBosses)
        if (boss.map == map)
            entries.insert(boss.entry);
    return { entries.begin(), entries.end() };
}

std::vector<Boss> BuildMap(ai::DungeonPlanTable const& table, std::uint32_t map)
{
    std::vector<std::uint32_t> const entries = BossEntries(table, map);
    std::set<std::uint32_t> isBoss(entries.begin(), entries.end());
    for (std::uint32_t entry : entries)
        for (std::uint32_t member : MembersOf(map, FightKey(map, entry)))
            isBoss.insert(member);

    std::vector<Boss> bosses;
    std::set<std::uint32_t> seenKeys;
    for (std::uint32_t entry : entries)
    {
        MultiFight const* const fight = MultiFightOf(map, entry);
        std::uint32_t const key = FightKey(map, entry);
        if (!fight && TemplateName(entry).empty())
            continue;
        if (!seenKeys.insert(key).second)
            continue;
        Boss boss;
        boss.key = key;
        boss.multi = fight != nullptr;
        boss.name = fight ? fight->name : TemplateName(entry);
        boss.tankPlaced = RowsPlaceTank(map, key);

        std::vector<std::uint32_t> const members = MembersOf(map, key);
        std::set<std::uint32_t> seen(members.begin(), members.end());
        std::vector<std::pair<int, std::uint32_t>> own;
        for (std::uint32_t member : members)
            if (std::vector<ai::BossTacticRow> const* rows = ai::GetBossTactics().Rows(map, member))
                for (ai::BossTacticRow const& row : *rows)
                {
                    std::uint32_t const subject = ai::TacticSubjectEntry(row);
                    if (row.kind == ai::BossTacticKind::KillFirst && !Contains(members, subject) && !isBoss.count(subject))
                        own.emplace_back(row.priority, subject);
                }
        boss.defaultAddsFirst = !own.empty();
        std::stable_sort(own.begin(), own.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        for (auto const& [priority, subject] : own)
            AddOnce(boss.adds, seen, subject, true);

        std::vector<ai::DungeonPlan const*> plans;
        for (std::string const& planName : table.PlansOnMap(map))
            if (ai::DungeonPlan const* plan = table.Find(planName))
                plans.push_back(plan);
        for (ai::DungeonPlan const* plan : plans)
            for (ai::PlanStep const& step : plan->steps)
                if (step.kind == ai::PlanStepKind::Boss && FightKey(map, step.entry) == key)
                    for (std::uint32_t kill : plan->killFirst)
                        if (Contains(step.entries, kill) && !isBoss.count(kill))
                            AddOnce(boss.adds, seen, kill, true);
        for (ai::DungeonPlan const* plan : plans)
            for (std::uint32_t kill : plan->killFirst)
                if (!isBoss.count(kill))
                    AddOnce(boss.adds, seen, kill, false);
        bosses.push_back(std::move(boss));
    }
    return bosses;
}

void Rebuild(Cache& cache, std::shared_ptr<ai::DungeonPlanTable const> table)
{
    cache.instances.clear();
    cache.bosses.clear();
    std::set<std::uint32_t> maps;
    for (dtele::Dungeon const& row : dtele::kDungeons)
        maps.insert(row.mapId);
    for (MapEntry const* entry : sMapStore)
        if (entry && (entry->IsNonRaidDungeon() || entry->IsRaid()))
            maps.insert(entry->ID);

    struct Sorted { Instance instance; MapInfo info; };
    std::vector<Sorted> found;
    for (std::uint32_t map : maps)
    {
        std::vector<Boss> bosses = BuildMap(*table, map);
        if (bosses.empty())
            continue;
        MapEntry const* const entry = sMapStore.LookupEntry(map);
        MapInfo const info = InfoOf(map, entry);
        if (!info.listed && !(entry && (entry->IsNonRaidDungeon() || entry->IsRaid())))
            continue;
        Instance instance;
        instance.map = map;
        instance.name = info.name;
        instance.raid = info.raid;
        instance.bosses = OrderedKeys(*table, map, bosses);
        cache.bosses[map] = std::move(bosses);
        found.push_back({ std::move(instance), info });
    }
    std::sort(found.begin(), found.end(), [](Sorted const& a, Sorted const& b)
    {
        if (a.info.group != b.info.group)
            return a.info.group < b.info.group;
        if (a.info.level != b.info.level)
            return a.info.level < b.info.level;
        return a.instance.name != b.instance.name ? a.instance.name < b.instance.name : a.instance.map < b.instance.map;
    });
    for (Sorted& item : found)
        cache.instances.push_back(std::move(item.instance));
    // An unsealed table is read again next time: its rows are still being loaded.
    if (table->Sealed())
        cache.table = std::move(table);
    else
        cache.table.reset();
}

Cache& Current()
{
    Cache& cache = Built();
    std::shared_ptr<ai::DungeonPlanTable const> table = ai::DungeonPlanSnapshot();
    if (!cache.table || cache.table != table)
        Rebuild(cache, std::move(table));
    return cache;
}
} // namespace

std::vector<Instance> const& Instances()
{
    return Current().instances;
}

bool BossesOf(std::uint32_t map, std::vector<Boss>& out)
{
    Cache const& cache = Current();
    auto const at = cache.bosses.find(map);
    if (at == cache.bosses.end())
        return false;
    Instance const* instance = nullptr;
    for (Instance const& item : cache.instances)
        if (item.map == map)
            instance = &item;
    out.clear();
    if (instance)
        for (std::uint32_t key : instance->bosses)
            for (Boss const& boss : at->second)
                if (boss.key == key)
                    out.push_back(boss);
    return !out.empty();
}

bool FindBoss(std::uint32_t map, std::uint32_t key, Boss& out)
{
    Cache const& cache = Current();
    auto const at = cache.bosses.find(map);
    if (at == cache.bosses.end())
        return false;
    for (Boss const& boss : at->second)
        if (boss.key == key)
        {
            out = boss;
            return true;
        }
    return false;
}

bool RowsPlaceTank(std::uint32_t map, std::uint32_t key)
{
    for (std::uint32_t member : MembersOf(map, key))
    {
        if (std::vector<ai::BossTacticRow> const* rows = ai::GetBossTactics().Rows(map, member))
            for (ai::BossTacticRow const& row : *rows)
                if (row.kind == ai::BossTacticKind::TankPost || row.kind == ai::BossTacticKind::Anchor)
                    return true;
        if (std::vector<ai::BossStandRow> const* stands = ai::GetBossStands().Rows(map, member))
            for (ai::BossStandRow const& row : *stands)
                if (row.role == ai::StandRole::Tank)
                    return true;
    }
    return false;
}
}
}
