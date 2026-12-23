#include "host/TbBossPlanStore.h"

#include "host/TbCharStore.h"

#include "Config.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "StringFormat.h"

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <utility>

namespace TortoiseBots
{
namespace bossplan
{
namespace
{
char const* const kTable = "tortoise_bots_boss_plan";
char const* const kCreate =
    "CREATE TABLE IF NOT EXISTS `tortoise_bots_boss_plan` ("
    "`account` int unsigned NOT NULL,"
    "`map` int unsigned NOT NULL,"
    "`boss` int unsigned NOT NULL,"
    "`plan` varchar(255) NOT NULL DEFAULT '',"
    "PRIMARY KEY (`account`, `map`, `boss`)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8";

std::set<std::string> const& Columns()
{
    static std::set<std::string> const columns = { "account", "map", "boss", "plan" };
    return columns;
}

using Key = std::pair<std::uint32_t, std::uint32_t>;   // account, map

struct State
{
    std::mutex lock;
    std::map<Key, std::shared_ptr<MapPlans const>> plans;
    std::size_t total = 0;
};

State& Plans()
{
    static State state;
    return state;
}

std::atomic<bool> g_enabled{ true };
std::atomic<bool> g_any{ false };       // the switch is on and a plan is stored
std::atomic<std::uint32_t> g_version{ 1 };

void Bump()
{
    g_version.fetch_add(1, std::memory_order_acq_rel);
}

// Called with the lock held.
void Refresh(State const& state)
{
    g_any.store(g_enabled.load(std::memory_order_acquire) && state.total > 0, std::memory_order_release);
}

// A server whose characters user may not create tables still runs: the migration makes the table, and without it the
// plans stay in memory until the next restart. A statement naming a missing table would abort the core.
bool Ready()
{
    static bool tried = false;
    static bool ready = false;
    if (!tried)
    {
        tried = true;
        if (!TbCharStore::HasColumns(kTable, Columns()))
            TbCharStore::Execute(kCreate);
        ready = TbCharStore::HasColumns(kTable, Columns());
        if (!ready)
            TC_LOG_ERROR("tortoisebots", "TortoiseBots: `{}` is missing and could not be created; boss plans are not kept over a restart", kTable);
    }
    return ready;
}

void Write(std::uint32_t account, std::uint32_t map, std::uint32_t key, Plan const& plan)
{
    if (!Ready())
        return;
    std::string text = PlanText(plan);
    if (text.empty())
    {
        TbCharStore::ExecuteAsync(Trinity::StringFormat(
            "DELETE FROM `tortoise_bots_boss_plan` WHERE `account` = {} AND `map` = {} AND `boss` = {}", account, map, key));
        return;
    }
    CharacterDatabase.EscapeString(text);
    TbCharStore::ExecuteAsync(Trinity::StringFormat(
        "INSERT INTO `tortoise_bots_boss_plan` (`account`, `map`, `boss`, `plan`) VALUES ({}, {}, {}, '{}') "
        "ON DUPLICATE KEY UPDATE `plan` = VALUES(`plan`)",
        account, map, key, text));
}
} // namespace

void LoadConfig()
{
    bool const now = sConfigMgr->GetBoolDefault("TortoiseBots.Player.BossPlans", true);
    if (g_enabled.exchange(now, std::memory_order_acq_rel) != now)
    {
        std::lock_guard<std::mutex> guard(Plans().lock);
        Refresh(Plans());
        Bump();
    }
}

bool Enabled()
{
    return g_enabled.load(std::memory_order_acquire);
}

namespace
{
// A boss the core renumbered keeps its stored plan: the row moves to today's key, unless a plan is already stored there (the
// newer one). Read from the core's own creatures, so an older core leaves its rows alone, and a second start moves nothing.
void CarryOverRenumbered(std::map<Key, std::map<std::uint32_t, Plan>>& loaded, std::size_t& total)
{
    auto has = [](std::uint32_t entry) { return sObjectMgr->GetCreatureTemplate(entry) != nullptr; };
    std::vector<std::string> statements;
    for (auto& [owner, plans] : loaded)
    {
        std::map<std::uint32_t, std::pair<int, std::uint32_t>> best;   // today's key -> rank, stored key
        std::vector<std::pair<std::uint32_t, std::uint32_t>> moved;    // stored key, today's key
        for (auto const& [stored, plan] : plans)
        {
            StoredKey const now = CurrentKey(owner.second, stored, has);
            auto const [at, fresh] = best.try_emplace(now.key, now.rank, stored);
            if (!fresh && now.rank < at->second.first)
                at->second = { now.rank, stored };
            if (now.key != stored)
                moved.emplace_back(stored, now.key);
        }
        if (moved.empty())
            continue;
        std::map<std::uint32_t, Plan> next;
        for (auto const& [key, winner] : best)
        {
            next[key] = plans[winner.second];
            if (winner.second == key)
                continue;
            std::string text = PlanText(next[key]);
            CharacterDatabase.EscapeString(text);
            statements.push_back(Trinity::StringFormat(
                "INSERT INTO `tortoise_bots_boss_plan` (`account`, `map`, `boss`, `plan`) VALUES ({}, {}, {}, '{}') "
                "ON DUPLICATE KEY UPDATE `plan` = VALUES(`plan`)",
                owner.first, owner.second, key, text));
        }
        for (auto const& [stored, key] : moved)
            statements.push_back(Trinity::StringFormat(
                "DELETE FROM `tortoise_bots_boss_plan` WHERE `account` = {} AND `map` = {} AND `boss` = {}",
                owner.first, owner.second, stored));
        total -= plans.size() - next.size();
        plans = std::move(next);
    }
    if (statements.empty())
        return;
    TbCharStore::Transaction(statements);
    TC_LOG_INFO("tortoisebots", "TortoiseBots: stored boss plans moved to the core's new creature ids ({} statements)", statements.size());
}
} // namespace

void LoadPlans()
{
    std::map<Key, std::map<std::uint32_t, Plan>> loaded;
    std::size_t total = 0;
    if (Ready())
    {
        QueryResult result = TbCharStore::Query("SELECT `account`, `map`, `boss`, `plan` FROM `tortoise_bots_boss_plan`");
        if (result)
            do
            {
                Field* fields = result->Fetch();
                Plan const plan = ParsePlan(fields[3].GetString());
                if (plan.Empty())
                    continue;
                loaded[{ fields[0].GetUInt32(), fields[1].GetUInt32() }][fields[2].GetUInt32()] = plan;
                ++total;
            } while (result->NextRow());
        CarryOverRenumbered(loaded, total);
    }
    {
        State& state = Plans();
        std::lock_guard<std::mutex> guard(state.lock);
        state.plans.clear();
        for (auto& [key, plans] : loaded)
            state.plans[key] = std::make_shared<MapPlans const>(std::move(plans));
        state.total = total;
        Refresh(state);
        Bump();
    }
    TC_LOG_INFO("tortoisebots", "TortoiseBots: {} stored boss plan(s) loaded", total);
}

bool AnyPlan()
{
    return g_any.load(std::memory_order_acquire);
}

std::uint32_t Version()
{
    return g_version.load(std::memory_order_acquire);
}

std::shared_ptr<MapPlans const> PlansOf(std::uint32_t account, std::uint32_t map)
{
    static std::shared_ptr<MapPlans const> const none = std::make_shared<MapPlans const>();
    State& state = Plans();
    std::lock_guard<std::mutex> guard(state.lock);
    auto const at = state.plans.find({ account, map });
    return at == state.plans.end() ? none : at->second;
}

void Store(std::uint32_t account, std::uint32_t map, std::uint32_t key, Plan const& plan)
{
    if (!account || !map || !key)
        return;
    {
        State& state = Plans();
        std::lock_guard<std::mutex> guard(state.lock);
        auto const at = state.plans.find({ account, map });
        MapPlans next = at == state.plans.end() ? MapPlans() : *at->second;
        bool const had = next.count(key) != 0;
        if (plan.Empty())
            next.erase(key);
        else
            next[key] = plan;
        if (had && plan.Empty())
            --state.total;
        else if (!had && !plan.Empty())
            ++state.total;
        if (next.empty())
            state.plans.erase({ account, map });
        else
            state.plans[{ account, map }] = std::make_shared<MapPlans const>(std::move(next));
        Refresh(state);
        Bump();
    }
    Write(account, map, key, plan);
}

std::size_t ClearAll(std::uint32_t account)
{
    std::size_t removed = 0;
    {
        State& state = Plans();
        std::lock_guard<std::mutex> guard(state.lock);
        for (auto it = state.plans.begin(); it != state.plans.end();)
            if (it->first.first == account)
            {
                removed += it->second->size();
                it = state.plans.erase(it);
            }
            else
                ++it;
        state.total -= removed;
        Refresh(state);
        if (removed)
            Bump();
    }
    if (removed && Ready())
        TbCharStore::ExecuteAsync(Trinity::StringFormat("DELETE FROM `tortoise_bots_boss_plan` WHERE `account` = {}", account));
    return removed;
}

std::size_t CountAll(std::uint32_t account)
{
    State& state = Plans();
    std::lock_guard<std::mutex> guard(state.lock);
    std::size_t count = 0;
    for (auto const& [key, plans] : state.plans)
        if (key.first == account)
            count += plans->size();
    return count;
}
}
}
