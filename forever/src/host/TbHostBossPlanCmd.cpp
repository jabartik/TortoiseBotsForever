#include "host/TbHostBossPlanCmd.h"

#include "TbBotMgr.h"
#include "host/TbAddonChannel.h"
#include "host/TbBossPlanStore.h"
#include "host/TbBossPlanWirePure.h"
#include "host/TbHostBossPlanCatalog.h"
#include "host/TbHostBossPlanFight.h"
#include "host/TbTactics.h"
#include "host/player/TbPlayerCmd.h"

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "WorldSession.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace bossplan
{
namespace
{
char const* const kOffText = "Boss plans are off on this server (TortoiseBots.Player.BossPlans = 0 in tortoisebots.conf; set it to 1 and reload).";

std::uint32_t AccountOf(Player* player)
{
    return player && player->GetSession() ? player->GetSession()->GetAccountId() : 0;
}

// The map the player stands in when it is a dungeon or a raid.
std::uint32_t InsideMapOf(Player* player)
{
    Map const* const map = player ? player->GetMap() : nullptr;
    return map && (map->IsDungeon() || map->IsRaid()) ? player->GetMapId() : 0;
}

// Off only when the caller's party bots are all readable and every one has area spells off: the party order turns them off for all.
bool PartyAoeOn(Player* player)
{
    std::vector<Player*> bots;
    if (Group* group = player->GetGroup())
    {
        for (GroupReference const& reference : group->GetMembers())
        {
            Player* member = reference.GetSource();
            if (member && member != player && BotMgr::Instance().IsBot(member->GetGUID()))
                bots.push_back(member);
        }
    }
    else
        bots = BotMgr::Instance().BotsOfMaster(player->GetGUID());
    bool read = false;
    for (Player* bot : bots)
    {
        bool on = true;
        if (!bot || !tactics::ReadToggle(bot, "aoe", on))
            continue;
        if (on)
            return true;
        read = true;
    }
    return !read;
}

Plan PlanOf(std::uint32_t account, std::uint32_t map, std::uint32_t key)
{
    std::shared_ptr<MapPlans const> const plans = PlansOf(account, map);
    auto const at = plans->find(key);
    return at == plans->end() ? Plan() : at->second;
}

std::vector<std::uint32_t> MembersOfFight(std::uint32_t map, std::uint32_t key)
{
    std::vector<std::uint32_t> members;
    if (MultiFight const* fight = MultiFightOf(map, key))
        for (std::uint32_t member : fight->entries)
            if (member)
                members.push_back(member);
    return members;
}

std::size_t ChangedEverywhere(std::uint32_t account)
{
    return CountAll(account);
}

// ---- the addon side ----

wire::StatusFacts StatusOf(Player* player, std::uint32_t account)
{
    wire::StatusFacts facts;
    ActivePlan const active = ActiveFor(player);
    facts.active = active.active;
    facts.owner = active.owner;
    facts.aoeOn = PartyAoeOn(player);
    facts.insideMap = InsideMapOf(player);
    facts.changed = ChangedEverywhere(account);
    return facts;
}

void SendStatus(Player* player, std::uint32_t account)
{
    addon::Send(player, wire::StatusLine(StatusOf(player, account)));
}

wire::BossFacts FactsOf(std::uint32_t map, Boss const& boss, Plan const& plan)
{
    wire::BossFacts facts;
    facts.map = map;
    facts.key = boss.key;
    facts.name = boss.name;
    facts.plan = plan;
    facts.defaultAddsFirst = boss.defaultAddsFirst;
    facts.killReason = boss.multi ? wire::KillReason::Multi : boss.adds.empty() ? wire::KillReason::NoAdds : wire::KillReason::Ok;
    facts.tankReason = boss.tankPlaced ? wire::TankReason::Rows : wire::TankReason::Ok;
    facts.members = MembersOfFight(map, boss.key);
    return facts;
}

// The boss line and its add lines; the boss itself is the first add so a custom order can place it.
void SendBoss(Player* player, std::uint32_t map, Boss const& boss, Plan const& plan)
{
    addon::Send(player, wire::BossLine(FactsOf(map, boss, plan)));
    addon::Send(player, wire::AddLine(map, boss.key, boss.key, boss.name, true, wire::PlaceOf(plan, boss.key)));
    for (Add const& add : boss.adds)
        addon::Send(player, wire::AddLine(map, boss.key, add.entry, add.name, add.own, wire::PlaceOf(plan, add.entry)));
}

void SendRow(Player* player, std::uint32_t map, Boss const& boss, Plan const& plan)
{
    addon::Send(player, wire::RowBeginLine(map, boss.key, boss.adds.size() + 1));
    SendBoss(player, map, boss, plan);
    addon::Send(player, wire::RowEndLine(map, boss.key));
}

void Fail(Player* player, wire::Request const& request, char const* code, std::string const& text)
{
    addon::Err(player, wire::ErrIntent(request), code, text);
}

void SendInstances(Player* player, std::uint32_t account)
{
    std::vector<Instance> const& instances = Instances();
    SendStatus(player, account);
    addon::Send(player, wire::InstancesBeginLine(instances.size()));
    for (Instance const& instance : instances)
    {
        std::vector<Boss> bosses;
        BossesOf(instance.map, bosses);
        addon::Send(player, wire::InstanceLine(instance.map, instance.name, instance.raid, bosses.size(), PlansOf(account, instance.map)->size()));
    }
    addon::Send(player, wire::InstancesEndLine(instances.size()));
    addon::Ack(player, "bossplan instances", "self", std::uint32_t(instances.size()), "-");
}

void SendBosses(Player* player, std::uint32_t account, wire::Request const& request)
{
    std::vector<Boss> bosses;
    if (!BossesOf(request.map, bosses))
    {
        Fail(player, request, "unknown-instance", "No known bosses on this map.");
        return;
    }
    std::size_t adds = 0;
    for (Boss const& boss : bosses)
        adds += boss.adds.size() + 1;
    std::shared_ptr<MapPlans const> const plans = PlansOf(account, request.map);
    SendStatus(player, account);
    addon::Send(player, wire::BossesBeginLine(request.map, bosses.size(), adds));
    for (Boss const& boss : bosses)
    {
        auto const at = plans->find(boss.key);
        SendBoss(player, request.map, boss, at == plans->end() ? Plan() : at->second);
    }
    addon::Send(player, wire::BossesEndLine(request.map, bosses.size()));
    addon::Ack(player, "bossplan bosses", "self", std::uint32_t(bosses.size()), wire::Num(request.map));
}

// The order must name only the boss and its adds.
bool OrderFits(Boss const& boss, std::vector<std::uint32_t> const& order)
{
    for (std::uint32_t entry : order)
    {
        bool known = entry == boss.key;
        for (Add const& add : boss.adds)
            known = known || add.entry == entry;
        if (!known)
            return false;
    }
    return !order.empty();
}

void HandleSet(Player* player, std::uint32_t account, wire::Request const& request)
{
    Boss boss;
    if (!FindBoss(request.map, request.key, boss))
    {
        bool known = false;
        for (Instance const& instance : Instances())
            known = known || instance.map == request.map;
        Fail(player, request, known ? "unknown-boss" : "unknown-instance", known ? "No such boss in this instance." : "No known bosses on this map.");
        return;
    }
    Plan plan = PlanOf(account, request.map, request.key);
    switch (request.setting)
    {
        case wire::Setting::Kill:
            if (boss.multi && request.kill != KillOrder::Default)
            {
                Fail(player, request, "multi-boss", "The bosses of this fight share one plan; the kill order is off.");
                return;
            }
            if (request.kill == KillOrder::Custom)
            {
                if (boss.adds.empty())
                {
                    Fail(player, request, "no-adds", "No known adds for this boss.");
                    return;
                }
                if (!OrderFits(boss, request.order))
                {
                    Fail(player, request, "bad-order", "The order may only hold this boss and its adds.");
                    return;
                }
                plan.order = request.order;
            }
            else
                plan.order.clear();
            plan.kill = request.kill;
            break;
        case wire::Setting::Aoe: plan.noAoe = request.restrict; break;
        case wire::Setting::Fear: plan.noFear = request.restrict; break;
        case wire::Setting::Cc: plan.noCc = request.restrict; break;
        case wire::Setting::Tank:
            if (request.restrict)
            {
                SpotRefusal const refusal = CheckSpot(player, request.map, request.key);
                if (refusal != SpotRefusal::None)
                {
                    Fail(player, request, SpotRefusalCode(refusal), SpotRefusalText(refusal));
                    return;
                }
                plan.spot = { true, player->GetPositionX(), player->GetPositionY(), player->GetPositionZ() };
            }
            else
                plan.spot = Spot();
            break;
        default:
            Fail(player, request, "usage", "bossplan set <map> <key> kill|aoe|fear|cc|tank <value>");
            return;
    }
    Store(account, request.map, request.key, plan);
    SendStatus(player, account);
    SendRow(player, request.map, boss, plan);
    addon::Ack(player, wire::AckIntent(request), "self", 1, wire::AckDetail(request));
}

void HandleReset(Player* player, std::uint32_t account, wire::Request const& request)
{
    Boss boss;
    bool const known = FindBoss(request.map, request.key, boss);
    bool const stored = !PlanOf(account, request.map, request.key).Empty();
    if (!known && !stored)
    {
        Fail(player, request, "unknown-boss", "No such boss in this instance.");
        return;
    }
    Store(account, request.map, request.key, Plan());
    SendStatus(player, account);
    if (known)
        SendRow(player, request.map, boss, Plan());
    addon::Ack(player, wire::AckIntent(request), "self", 1, wire::AckDetail(request));
}

void HandleBossPlan(Player* player, std::string_view args)
{
    wire::Request const request = wire::ParseRequest(args);
    if (!Enabled())
    {
        Fail(player, request, "disabled", kOffText);
        return;
    }
    std::uint32_t const account = AccountOf(player);
    if (!account)
    {
        Fail(player, request, "no-account", "No account to keep plans for.");
        return;
    }
    switch (request.verb)
    {
        case wire::Verb::Instances: SendInstances(player, account); break;
        case wire::Verb::Bosses: SendBosses(player, account, request); break;
        case wire::Verb::Set: HandleSet(player, account, request); break;
        case wire::Verb::Reset: HandleReset(player, account, request); break;
        case wire::Verb::ResetAll:
        {
            std::size_t const removed = ClearAll(account);
            SendStatus(player, account);
            addon::Ack(player, "bossplan reset", "self", std::uint32_t(removed), "all");
            break;
        }
        default:
            Fail(player, request, request.code.empty() ? "usage" : request.code.c_str(),
                request.code == "bad-order" ? "The order is a comma list of entries, each once." :
                    "bossplan instances | bosses <map> | set <map> <key> <setting> <value> | reset <map> <key> | reset all");
    }
}

// ---- the chat side ----

struct Found
{
    std::uint32_t map = 0;
    Boss boss;
    std::string instance;
};

std::vector<Found> AllBosses(std::uint32_t firstMap)
{
    std::vector<Found> all;
    auto const add = [&all](Instance const& instance)
    {
        std::vector<Boss> bosses;
        BossesOf(instance.map, bosses);
        for (Boss& boss : bosses)
            all.push_back({ instance.map, std::move(boss), instance.name });
    };
    for (Instance const& instance : Instances())
        if (instance.map == firstMap)
            add(instance);
    for (Instance const& instance : Instances())
        if (instance.map != firstMap)
            add(instance);
    return all;
}

std::vector<wire::NamedBoss> NamedOf(std::vector<Found> const& list, std::size_t from, std::size_t to)
{
    std::vector<wire::NamedBoss> named;
    for (std::size_t i = from; i < to; ++i)
        named.push_back({ list[i].boss.key, list[i].boss.name, MembersOfFight(list[i].map, list[i].boss.key) });
    return named;
}

// The player's own instance first, then everywhere. Says why and returns false when no single boss is meant.
bool ResolveBoss(Player* player, std::string const& typed, Found& out)
{
    std::uint32_t const inside = InsideMapOf(player);
    std::vector<Found> const all = AllBosses(inside);
    std::size_t split = 0;
    while (split < all.size() && all[split].map == inside && inside)
        ++split;
    std::string const word = wire::Lower(typed);
    if (word == "target")
    {
        Creature const* const target = player->GetSelectedUnit() ? player->GetSelectedUnit()->ToCreature() : nullptr;
        if (!target)
        {
            player::Refuse(player, "tactics", "no-target", "select a boss first, or say its name");
            return false;
        }
        for (Found const& found : all)
        {
            std::vector<std::uint32_t> const members = MembersOfFight(found.map, found.boss.key);
            bool const mine = found.boss.key == target->GetEntry() ||
                std::find(members.begin(), members.end(), target->GetEntry()) != members.end();
            if (mine && (!inside || found.map == inside))
            {
                out = found;
                return true;
            }
        }
        player::Refuse(player, "tactics", "unknown-boss", "your target is not a boss with a plan");
        return false;
    }
    wire::BossMatch match = wire::MatchBoss(NamedOf(all, 0, split), typed);
    std::size_t base = 0;
    if (match.found.empty())
    {
        match = wire::MatchBoss(NamedOf(all, split, all.size()), typed);
        base = split;
    }
    if (match.found.empty())
    {
        player::Refuse(player, "tactics", "unknown-boss", "no boss called '" + typed + "'");
        return false;
    }
    if (match.found.size() > 1)
    {
        std::string list;
        for (std::size_t i = 0; i < match.found.size() && i < 6; ++i)
        {
            Found const& found = all[base + match.found[i]];
            list += (list.empty() ? "" : "; ") + found.boss.name + " (" + found.instance + ")";
        }
        player::Refuse(player, "tactics", "ambiguous-boss", "more than one boss fits '" + typed + "': " + list + (match.found.size() > 6 ? "; ..." : ""));
        return false;
    }
    out = all[base + match.found[0]];
    return true;
}

void SayActive(Player* player)
{
    ActivePlan const active = ActiveFor(player);
    if (active.active)
        player::Say(player, "TortoiseBots: tactics: your plan is the one the bots use");
    else if (active.owner.empty())
        player::Say(player, "TortoiseBots: tactics: no plan is used now (no player leads this group)");
    else
        player::Say(player, "TortoiseBots: tactics: not active now: the plan of " + active.owner + " is used while they lead");
}

wire::BossView ViewOf(Boss const& boss)
{
    return { boss.name, boss.multi, boss.defaultAddsFirst, boss.tankPlaced, boss.adds.empty() };
}

std::vector<std::pair<std::uint32_t, std::string>> NamesOf(Boss const& boss)
{
    std::vector<std::pair<std::uint32_t, std::string>> names;
    names.emplace_back(boss.key, boss.name);
    for (Add const& add : boss.adds)
        names.emplace_back(add.entry, add.name);
    return names;
}

void SayBoss(Player* player, std::uint32_t account, Found const& found)
{
    Plan const plan = PlanOf(account, found.map, found.boss.key);
    for (std::string const& line : wire::BossLines(ViewOf(found.boss), plan, NamesOf(found.boss)))
        player::Say(player, line);
}

void ShowActive(Player* player, std::uint32_t account)
{
    std::uint32_t const inside = InsideMapOf(player);
    std::size_t const total = CountAll(account);
    if (!inside)
    {
        player::Say(player, "TortoiseBots: tactics: you are not inside a dungeon or raid; say a boss: .bot tactics <boss> (or: target). "
            "You changed " + std::to_string(total) + " boss(es) in all instances");
        return;
    }
    std::vector<Boss> bosses;
    BossesOf(inside, bosses);
    std::shared_ptr<MapPlans const> const plans = PlansOf(account, inside);
    std::size_t shown = 0;
    for (Boss const& boss : bosses)
    {
        auto const at = plans->find(boss.key);
        if (at == plans->end() || at->second.Empty())
            continue;
        player::Say(player, "TortoiseBots: tactics: " + wire::FitText(boss.name, 60) + ": " + wire::PlanWords(at->second));
        ++shown;
    }
    SayActive(player);
    if (!shown)
        player::Say(player, "TortoiseBots: tactics: no boss changed in this instance; .bot tactics <boss> shows one, .bot tactics <boss> adds-first sets one");
}
} // namespace

bool HandleTactics(Player* player, std::string_view args)
{
    if (!Enabled())
    {
        player::Refuse(player, "tactics", "disabled", kOffText);
        return true;
    }
    std::uint32_t const account = AccountOf(player);
    if (!account)
    {
        player::Refuse(player, "tactics", "no-account", "no account to keep plans for");
        return true;
    }
    wire::TacticsRequest const request = wire::ParseTactics(args);
    switch (request.kind)
    {
        case wire::TacticsKind::Show:
            ShowActive(player, account);
            return true;
        case wire::TacticsKind::ResetAll:
            player::Say(player, "TortoiseBots: tactics: ok reset all: " + std::to_string(ClearAll(account)) + " boss plan(s) removed");
            return true;
        case wire::TacticsKind::Invalid:
            player::Refuse(player, "tactics", "usage", "name the boss first: .bot tactics <boss> adds-first|boss-first|default-order|no-aoe|default-aoe|"
                "no-fear|default-fear|no-cc|default-cc|tank-here|default-spot|reset, or .bot tactics reset all");
            return true;
        default:
            break;
    }
    Found found;
    if (!ResolveBoss(player, request.boss, found))
        return true;
    if (request.kind == wire::TacticsKind::ShowBoss)
    {
        SayBoss(player, account, found);
        SayActive(player);
        return true;
    }
    if (wire::WordNeedsKillOrder(request.word) && found.boss.multi)
    {
        player::Refuse(player, "tactics", "multi-boss", "the bosses of this fight share one plan; the kill order is off");
        return true;
    }
    Plan plan = PlanOf(account, found.map, found.boss.key);
    if (request.word == wire::TacticsWord::TankHere)
    {
        SpotRefusal const refusal = CheckSpot(player, found.map, found.boss.key);
        if (refusal != SpotRefusal::None)
        {
            player::Refuse(player, "tactics", SpotRefusalCode(refusal), SpotRefusalText(refusal));
            return true;
        }
        plan.spot = { true, player->GetPositionX(), player->GetPositionY(), player->GetPositionZ() };
    }
    else
        wire::ApplyTacticsWord(plan, request.word);
    Store(account, found.map, found.boss.key, plan);
    SayBoss(player, account, found);
    SayActive(player);
    return true;
}

void RegisterAddonVerbsBossPlan()
{
    addon::RegisterVerb("bossplan", &HandleBossPlan);
}
}
}
