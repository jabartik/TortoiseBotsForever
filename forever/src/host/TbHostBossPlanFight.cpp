#include "playerbot/FollowShutDoorGlue.h"
#include "host/TbCoreGlue.h"
#include "host/TbHostBossPlanFight.h"

#include "host/TbBossPlanStore.h"
#include "host/TbGuidKey.h"
#include "host/TbH3.h"
#include "host/TbRunMarkPure.h"
#include "host/TbHostBossPlanCatalog.h"
#include "host/TbSpellHelpers.h"
#include "host/run/TbRunSneakQuery.h"
#include "TbBotMgr.h"

#include "playerbot/playerbot.h"
#include "playerbot/AvoidAoePolicy.h"
#include "playerbot/BossMovementOwnerPolicy.h"
#include "playerbot/BossPlanTarget.h"
#include "playerbot/BossTacticsFiveManPolicy.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/BossTacticsStand.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/policy/combat/AoeOffPolicy.h"
#include "playerbot/strategy/actions/BossPlanActions.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/triggers/BossPlanTriggers.h"
#include "playerbot/strategy/values/NearestGameObjects.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/PlayerbotAIStorage.h"

#include "CharacterCache.h"
#include "CombatManager.h"
#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "PartyPackets.h"
#include "WorldPacket.h"
#include "PathGenerator.h"
#include "Pet.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "WorldSession.h"

#include <atomic>
#include <cctype>
#include <cmath>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace TortoiseBots
{
namespace bossplan
{
namespace
{
// ---- whose plan ----

struct Owner
{
    uint32 account = 0;     // 0: nobody's plan counts
    std::string name;
};

bool IsBotCharacter(ObjectGuid guid)
{
    Player* const player = ObjectAccessor::FindConnectedPlayer(guid);
    return player ? h3::IsHostBot(player) : BotMgr::Instance().IsKnownBot(guid);
}

// The group's leader, or the player who commands it when a bot leads.
Owner OwnerOf(Player* player)
{
    Owner owner;
    if (!player)
        return owner;
    Group* const group = player->GetGroup();
    ObjectGuid lead = group ? group->GetLeaderGUID() : player->GetGUID();
    if (IsBotCharacter(lead))
    {
        lead = BotMgr::Instance().MasterOf(lead);
        if (lead.IsEmpty() || !ObjectAccessor::FindConnectedPlayer(lead) || IsBotCharacter(lead))
            return owner;
    }
    if (Player* const online = ObjectAccessor::FindConnectedPlayer(lead))
    {
        owner.account = online->GetSession() ? online->GetSession()->GetAccountId() : 0;
        owner.name = online->GetName();
    }
    else
    {
        owner.account = sCharacterCache->GetCharacterAccountIdByGuid(lead);
        sCharacterCache->GetCharacterNameByGuid(lead, owner.name);
    }
    return owner;
}

// ---- the fight ----

// What a party fights now, read once for all its bots. The core's own combat references name every enemy in the fight, the boss in an
// untargetable phase too, which the bots' target lists leave out.
struct Fight
{
    uint32 readMs = 0;
    uint32 version = 0;
    uint32 map = 0;
    uint32 key = 0;         // 0: no boss with a plan fights this party
    ObjectGuid boss;
    Plan plan;
    std::vector<ObjectGuid> units;
};
using FightPtr = std::shared_ptr<Fight const>;

constexpr uint32 kFightReadMs = 200;
constexpr uint32 kForgetMs = 60 * IN_MILLISECONDS;

std::mutex g_fightLock;
std::map<std::pair<uint64, uint32>, FightPtr> g_fights;     // (group or lone bot, instance)

void AddEnemies(Unit* member, std::map<ObjectGuid, Creature*>& enemies)
{
    for (auto const& [guid, reference] : member->GetCombatManager().GetPvECombatRefs())
    {
        Unit* const other = reference ? reference->GetOther(member) : nullptr;
        Creature* const creature = other ? other->ToCreature() : nullptr;
        if (creature && creature->IsAlive() && creature->IsInWorld() && creature->GetMap() == member->GetMap() &&
            !creature->IsInEvadeMode() && !creature->GetCharmerOrOwnerPlayerOrPlayerItself())
            enemies.emplace(guid, creature);
    }
}

FightPtr ReadFight(Player* bot, uint32 nowMs)
{
    auto fight = std::make_shared<Fight>();
    fight->readMs = nowMs;
    fight->version = Version();
    fight->map = bot->GetMapId();
    Owner const owner = OwnerOf(bot);
    if (!owner.account)
        return fight;
    std::shared_ptr<MapPlans const> const plans = PlansOf(owner.account, fight->map);
    if (!plans || plans->empty())
        return fight;

    std::map<ObjectGuid, Creature*> enemies;
    auto const addMember = [&enemies](Player* member)
    {
        AddEnemies(member, enemies);
        if (Pet* pet = member->GetPet())
            if (pet->IsInWorld())
                AddEnemies(pet, enemies);
    };
    addMember(bot);
    if (Group* group = bot->GetGroup())
        for (Player* member : LiveGroupMembers(group))
            if (member && member != bot && member->IsInWorld() && member->GetMap() == bot->GetMap())
                addMember(member);

    Creature* boss = nullptr;
    for (auto const& [guid, creature] : enemies)
    {
        fight->units.push_back(guid);
        if (plans->count(FightKey(fight->map, creature->GetEntry())) &&
            (!boss || creature->GetMaxHealth() > boss->GetMaxHealth()))
            boss = creature;
    }
    if (boss)
    {
        fight->boss = boss->GetGUID();
        fight->key = FightKey(fight->map, boss->GetEntry());
        fight->plan = plans->at(fight->key);
    }
    return fight;
}

// The fight of this bot's party, or null when no plan applies to it now.
FightPtr FightOf(Player* bot)
{
    if (!AnyPlan() || !bot || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->GetMap()->IsDungeon())
        return nullptr;
    uint32 const now = WorldTimer::getMSTime();
    Group* const group = bot->GetGroup();
    std::pair<uint64, uint32> const id(guid::Key(group ? group->GetGUID() : bot->GetGUID()), bot->GetInstanceId());
    {
        std::lock_guard<std::mutex> lock(g_fightLock);
        auto const have = g_fights.find(id);
        if (have != g_fights.end() && now - have->second->readMs < kFightReadMs && have->second->version == Version())
            return have->second->key ? have->second : nullptr;
    }
    FightPtr const fight = ReadFight(bot, now);
    std::lock_guard<std::mutex> lock(g_fightLock);
    for (auto itr = g_fights.begin(); itr != g_fights.end();)
        itr = now - itr->second->readMs > kForgetMs ? g_fights.erase(itr) : std::next(itr);
    g_fights[id] = fight;
    return fight->key ? fight : nullptr;
}

bool IsBossOf(Fight const& fight, uint32 entry)
{
    return FightKey(fight.map, entry) == fight.key;
}

void Note(Player* bot, Fight const& fight, char const* rule, uint32 target, std::string const& refused = std::string())
{
    sLog.outString("BossPlan bot=%s map=%u boss=%u rule=%s target=%u%s%s", bot->GetName().c_str(), fight.map, fight.key, rule, target,
        refused.empty() ? "" : " refused=", refused.c_str());
}

// ---- kill order ----

constexpr uint32 kPickKeepMs = 250;     // a pick stands this long unless its unit dies or an order changes

struct PickMemo
{
    uint32 tick = 0;
    uint32 pickedMs = 0;
    ObjectGuid ordered;     // the explicit attack target it was made under
    uint32 version = 0;
    ObjectGuid boss;
    ObjectGuid unit;
    bool playerOrder = false;
    ObjectGuid noted;       // the last pick written to the log
};
std::mutex g_pickLock;
std::unordered_map<uint64, PickMemo> g_picks;

int DefaultPriority(Player* bot, Fight const& fight, uint32 bossEntry, uint32 entry)
{
    int priority = kNoPriority;
    if (std::vector<ai::BossTacticRow> const* rows = ai::GetBossTactics().Rows(fight.map, bossEntry))
        for (ai::BossTacticRow const& row : *rows)
            if (row.kind == ai::BossTacticKind::KillFirst && ai::TacticSubjectEntry(row) == entry &&
                (!row.botAura || bot->HasAura(row.botAura)))
                priority = std::min(priority, int(row.priority));
    return priority;
}

// `refused`: why the plan's units could not be taken, for the log.
Unit* PickUnit(PlayerbotAI* ai, Player* bot, Fight const& fight, std::string& refused)
{
    Unit* const boss = ai->GetUnit(fight.boss);
    Unit* const current = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    // A seated caster does not leave its seat for a target, so one out of its reach would leave it idle. With a movement owner rule on
    // it does leave for its kill pick (BossMover::KillPickReach), and that rule asks PickKill itself: it must not be asked from here.
    bool const mayLeaveSeat = ai::BossMovementOwnershipOn(sPlayerbotAIConfig.dungeonRunTankPost,
        sPlayerbotAIConfig.dungeonRunTankPostHealers, sPlayerbotAIConfig.dungeonRunSeekAura, sPlayerbotAIConfig.dungeonRunBossSpread,
        ai::AuraTacticsOnMap(bot->GetMapId(), sPlayerbotAIConfig.dungeonRunAuraTactics, sPlayerbotAIConfig.dungeonRunRaidAuraTactics));
    bool const seated = !mayLeaveSeat && ai->IsRanged(bot) && ai::FindBossStand(ai, bot).valid;
    ai::BeginDamageDealerPick();
    float const spellRange = ai->GetRange("spell");
    std::vector<Candidate> candidates;
    std::vector<Unit*> units;
    for (ObjectGuid const& guid : fight.units)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetMap() != bot->GetMap())
            continue;
        Candidate c;
        c.entry = unit->GetEntry();
        c.boss = IsBossOf(fight, c.entry);
        c.distance = bot->GetDistance(unit);
        // The cheap tests first; the pick's own rules only for a unit this plan could choose.
        if (PlanRank(fight.plan, c) < 0 || c.distance > (c.boss ? kBossRangeYd : kAddRangeYd))
            continue;
        c.crowdControlled = unit->HasBreakableByDamageCrowdControlAura();
        c.current = unit == current;
        c.priority = DefaultPriority(bot, fight, boss ? boss->GetEntry() : fight.key, c.entry);
        Unit* const victim = unit->GetVictim();
        Player* const hit = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        c.onHealer = hit && bot->GetGroup() && hit->GetGroup() == bot->GetGroup() && PlayerbotAI::IsHeal(hit);
        char const* const refusal = seated && c.distance > spellRange ? "out-of-seat-reach" : ai::DamageDealerRefusal(ai, bot, unit);
        c.attackable = refusal == nullptr;
        if (refusal)
            refused += (refused.empty() ? "" : ",") + std::to_string(c.entry) + ":" + refusal;
        candidates.push_back(c);
        units.push_back(unit);
    }
    int const pick = PickPlanTarget(fight.plan, candidates);
    return pick < 0 ? nullptr : units[std::size_t(pick)];
}

// ---- marks a run set by itself ----

struct RunMarks
{
    uint32 usedMs = 0;
    std::vector<ObjectGuid> units;
};
std::mutex g_markLock;
std::unordered_map<uint64, RunMarks> g_runMarks;    // by group
std::unordered_map<uint64, ObjectGuid> g_playerSkulls;   // by group: where a real player put the skull himself

// ---- the tank's spot ----

struct TankSpot
{
    SpotState state;
    SpotStep step = SpotStep::Yield;
    Spot spot;
    ObjectGuid boss;
    uint32 usedMs = 0;
};
std::mutex g_spotLock;
std::unordered_map<uint64, TankSpot> g_spots;       // by tank
std::atomic<bool> g_anySpot{ false };

// A reset, another leader or the end of the fight ends the walk under way at once.
void StopTankWalk(Player* bot)
{
    MotionMaster& motion = *bot->GetMotionMaster();
    if (motion.GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
        motion.Clear();
}

SpotStep LeaveTankSpot(Player* bot)
{
    if (!g_anySpot.load(std::memory_order_acquire) || !bot)
        return SpotStep::Yield;
    bool walking = false;
    {
        std::lock_guard<std::mutex> lock(g_spotLock);
        auto const own = g_spots.find(guid::Key(bot->GetGUID()));
        if (own == g_spots.end())
            return SpotStep::Yield;
        walking = own->second.step == SpotStep::Walk;
        g_spots.erase(own);
        g_anySpot.store(!g_spots.empty(), std::memory_order_release);
    }
    if (walking)
        StopTankWalk(bot);
    return SpotStep::Yield;
}

// The step of this tank's walk now, kept for the action of the same tick.
SpotStep ReadTankSpot(PlayerbotAI* ai, Player* bot)
{
    if (!AnyPlan() || !ai || !bot || !bot->IsAlive() || !PlayerbotAI::IsTank(bot))
        return LeaveTankSpot(bot);
    FightPtr const fight = FightOf(bot);
    if (!fight || !fight->plan.spot.set || RowsPlaceTank(fight->map, fight->key))
        return LeaveTankSpot(bot);
    Unit* const boss = ai->GetUnit(fight->boss);
    if (!boss)
        return LeaveTankSpot(bot);
    Spot const& spot = fight->plan.spot;
    SpotFacts facts;
    facts.boss = guid::Key(fight->boss);
    facts.planVersion = fight->version;
    facts.bossOnBot = boss->GetVictim() == bot;
    facts.bossInMelee = bot->IsWithinMeleeRange(boss);
    facts.standing = bot->movespline->Finalized();
    facts.toSpot = std::sqrt(bot->GetExactDistSq(spot.x, spot.y, spot.z));
    // The player's own stay or passive order holds the tank where he put it.
    facts.survival = (ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) && !ai->HasPullWindow()) ||
        ai->HasStrategy("passive", BotState::BOT_STATE_COMBAT) || ai::BossSurvivalMoveDue(ai, bot);

    uint32 const now = WorldTimer::getMSTime();
    SpotStep before = SpotStep::Yield, step = SpotStep::Yield;
    bool gaveUp = false;
    {
        std::lock_guard<std::mutex> lock(g_spotLock);
        for (auto itr = g_spots.begin(); itr != g_spots.end();)
            itr = now - itr->second.usedMs > kForgetMs ? g_spots.erase(itr) : std::next(itr);
        TankSpot& own = g_spots.try_emplace(guid::Key(bot->GetGUID()), TankSpot{ {}, SpotStep::Yield, {}, {}, now }).first->second;
        uint32 const gaveUpBefore = own.state.gaveUpMs;
        before = own.step;
        step = own.step = StepTankSpot(own.state, facts, now);
        gaveUp = own.state.gaveUpMs && own.state.gaveUpMs != gaveUpBefore;
        own.spot = spot;
        own.boss = fight->boss;
        own.usedMs = now;
        g_anySpot.store(true, std::memory_order_release);
    }
    if (before == SpotStep::Walk && step == SpotStep::Yield && !facts.bossInMelee)
        StopTankWalk(bot);
    if (gaveUp)
        Note(bot, *fight, "tank-spot-given-up", boss->GetEntry());
    else if (step != before && step != SpotStep::Yield)
        Note(bot, *fight, step == SpotStep::Walk ? "tank-spot-walk" : "tank-spot-wait", boss->GetEntry());
    else if (step != before && facts.bossInMelee && facts.toSpot <= kSpotLeaveYd)
        Note(bot, *fight, "tank-spot-held", boss->GetEntry());
    return step;
}

void GiveUpTankSpot(Player* bot)
{
    std::lock_guard<std::mutex> lock(g_spotLock);
    auto const own = g_spots.find(guid::Key(bot->GetGUID()));
    if (own == g_spots.end())
        return;
    own->second.state.walking = false;
    own->second.state.gaveUpMs = std::max<uint32>(1, WorldTimer::getMSTime());
}

// ---- area spells ----

bool DamagesArea(SpellInfo const* info)
{
    if (!ai::IsEnemyAreaSpell(info) || info->IsPositive())
        return false;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (effect.IsEffect(SPELL_EFFECT_SCHOOL_DAMAGE) || effect.IsEffect(SPELL_EFFECT_WEAPON_DAMAGE) ||
            effect.IsEffect(SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL) || effect.IsEffect(SPELL_EFFECT_WEAPON_PERCENT_DAMAGE) ||
            effect.IsEffect(SPELL_EFFECT_NORMALIZED_WEAPON_DMG) || effect.IsEffect(SPELL_EFFECT_PERSISTENT_AREA_AURA))
            return true;
        if (effect.IsAura(SPELL_AURA_PERIODIC_DAMAGE) || effect.IsAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL) ||
            effect.IsAura(SPELL_AURA_PERIODIC_LEECH))
            return true;
    }
    return false;
}

// The same spells the party's own area switch stops (its list is by action name, which is the spell's name), plus every other area
// that does damage.
bool IsAreaSpell(uint32 spellId)
{
    static std::mutex lock;
    static std::unordered_map<uint32, bool> known;
    std::lock_guard<std::mutex> guard(lock);
    auto const have = known.find(spellId);
    if (have != known.end())
        return have->second;
    bool area = false;
    if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE))
    {
        char const* const raw = TbSpellHelpers::SpellName(info);
        std::string name = raw ? raw : "";
        for (char& c : name)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        area = ai::IsAreaSpellAction(name) || DamagesArea(info);
    }
    known.emplace(spellId, area);
    return area;
}
}

// ---- runtime/BossPlanQuery.h ----

KillPick PickKill(PlayerbotAI* ai, Player* bot)
{
    KillPick pick;
    if (!AnyPlan() || !ai || !bot || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
        return pick;
    FightPtr const fight = FightOf(bot);
    if (!fight || fight->plan.kill == KillOrder::Default || MultiFightOf(fight->map, fight->key))
        return pick;

    uint64 const self = guid::Key(bot->GetGUID());
    uint32 const tick = ai->UpdateTick();
    uint32 const now = WorldTimer::getMSTime();
    ObjectGuid const ordered = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
    {
        std::lock_guard<std::mutex> lock(g_pickLock);
        auto const memo = g_picks.find(self);
        if (memo != g_picks.end() && memo->second.version == fight->version && memo->second.boss == fight->boss &&
            memo->second.ordered == ordered && (memo->second.tick == tick || now - memo->second.pickedMs < kPickKeepMs))
        {
            pick.playerOrder = memo->second.playerOrder;
            pick.unit = memo->second.unit.IsEmpty() ? nullptr : ai->GetUnit(memo->second.unit);
            if (memo->second.unit.IsEmpty() || (pick.unit && pick.unit->IsAlive() && !pick.unit->HasBreakableByDamageCrowdControlAura()))
                return pick;
            pick = KillPick();
        }
    }

    TargetFacts facts;
    facts.planKillOrder = true;
    facts.hardRule = ai::TargetPickedByHardRule(ai, bot);
    if (!facts.hardRule)
    {
        facts.playerAttack = ai::TargetOrderedByPlayer(ai, bot);
        if (!facts.playerAttack)
            facts.playerMark = ai::TargetMarkedByPlayer(ai, bot, facts.markYieldsToTank);
    }
    std::string refused;
    TargetSource const source = DecideTargetSource(facts);
    pick.playerOrder = source == TargetSource::PlayerOrder;
    if (source == TargetSource::Plan)
        pick.unit = PickUnit(ai, bot, *fight, refused);

    ObjectGuid const unit = pick.unit ? pick.unit->GetGUID() : ObjectGuid::Empty;
    bool noted = true;
    {
        std::lock_guard<std::mutex> lock(g_pickLock);
        PickMemo& memo = g_picks[self];
        noted = memo.noted == unit && memo.playerOrder == pick.playerOrder && memo.version == fight->version;
        memo = { tick, now, ordered, fight->version, fight->boss, unit, pick.playerOrder, unit };
    }
    if (!noted)
        Note(bot, *fight, pick.unit ? KillOrderWord(fight->plan.kill) : pick.playerOrder ? "player-order" : "default-pick",
            pick.unit ? pick.unit->GetEntry() : 0, refused);
    return pick;
}

bool OverridesRunOrder(PlayerbotAI* ai, Player* bot, ObjectGuid unit)
{
    Unit* const planned = PickKill(ai, bot).unit;
    return planned && planned->GetGUID() != unit;
}

bool BlocksSpell(PlayerbotAI* ai, std::uint32_t spellId)
{
    // #1265: every cast and item use of the bot AI passes here; a `sneak` row that holds the bot's pets lets nothing be summoned.
    if (run::sneakrow::BlocksSummon(ai, spellId))
        return true;
    if (!AnyPlan() || !ai || !spellId)
        return false;
    FightPtr const fight = FightOf(ai->GetBot());
    return fight && fight->plan.noAoe && IsAreaSpell(spellId);
}

std::uint32_t DeniedCc(PlayerbotAI* ai, Unit* target)
{
    if (!AnyPlan() || !ai)
        return 0;
    Player* const bot = ai->GetBot();
    FightPtr const fight = FightOf(bot);
    if (!fight || (!fight->plan.noFear && !fight->plan.noCc))
        return 0;
    Unit* const mark = ai->GetAiObjectContext()->GetValue<Unit*>("rti cc target")->Get();
    bool const marked = mark && !IsRunMark(bot->GetGroup(), mark->GetGUID());
    std::uint32_t const denied = PlanDeniedCc(fight->plan, marked && mark == target);
    // A trap is laid on the ground, so its cast names no mob.
    return marked ? denied & ~std::uint32_t(ai::CcPermissions::kTrap) : denied;
}

bool SkipsSeats(Player* bot, std::uint32_t bossEntry)
{
    FightPtr const fight = FightOf(bot);
    return fight && fight->plan.spot.set && IsBossOf(*fight, bossEntry) && !RowsPlaceTank(fight->map, fight->key);
}

// Whether the unit wears any of the group's raid icons now.
static bool WearsIcon(Group* group, ObjectGuid unit)
{
    for (uint8 icon = 0; icon < 8; ++icon)
        if (group->GetTargetIcon(icon) == unit)
            return true;
    return false;
}

void NoteMark(Group* group, ObjectGuid unit, bool byRun)
{
    if (!group || unit.IsEmpty())
        return;
    uint32 const now = WorldTimer::getMSTime();
    std::lock_guard<std::mutex> lock(g_markLock);
    for (auto itr = g_runMarks.begin(); itr != g_runMarks.end();)
        itr = now - itr->second.usedMs > 30 * kForgetMs ? g_runMarks.erase(itr) : std::next(itr);
    uint64 const key = guid::Key(group->GetGUID());
    auto const have = g_runMarks.find(key);
    if (have == g_runMarks.end() && !byRun)
        return;
    RunMarks& marks = have != g_runMarks.end() ? have->second : g_runMarks[key];
    marks.usedMs = now;
    NoteRunMark(marks.units, unit, byRun, [group](ObjectGuid const& marked) { return WearsIcon(group, marked); });
}

bool IsRunMark(Group* group, ObjectGuid unit)
{
    if (!group)
        return false;
    std::lock_guard<std::mutex> lock(g_markLock);
    auto const marks = g_runMarks.find(guid::Key(group->GetGUID()));
    if (marks == g_runMarks.end())
        return false;
    return IsRunMarked(marks->second.units, unit, [group](ObjectGuid const& marked) { return WearsIcon(group, marked); });
}

ObjectGuid PlayerSkull(Group* group)
{
    if (!group)
        return ObjectGuid::Empty;
    std::lock_guard<std::mutex> lock(g_markLock);
    auto const his = g_playerSkulls.find(guid::Key(group->GetGUID()));
    if (his == g_playerSkulls.end())
        return ObjectGuid::Empty;
    if (group->GetTargetIcon(7) != his->second)
    {
        g_playerSkulls.erase(his);
        return ObjectGuid::Empty;
    }
    return his->second;
}

void OnRaidTargetPacket(WorldSession* session, WorldPacket const& packet)
{
    if (!session || session->IsBot() || packet.GetOpcode() != CMSG_UPDATE_RAID_TARGET)
        return;
    Player* const player = session->GetPlayer();
    if (!player)
        return;
    try
    {
        WorldPacket copy(packet);
        if (copy.rpos() == 0 || copy.rpos() >= copy.size())
            return;
        WorldPackets::Party::UpdateRaidTarget update(std::move(copy));
        update.Read();
        if (update.Symbol < 0 || update.Symbol >= 8)
            return;                 // a request for the list
        Group* const group = player->GetGroup(update.PartyIndex);
        // The core's own refusal (HandleUpdateRaidTargetOpcode): in a raid only the leader and assistants mark.
        if (!group || (group->isRaidGroup() && !group->IsLeader(player->GetGUID()) && !group->IsAssistant(player->GetGUID())))
            return;
        std::lock_guard<std::mutex> lock(g_markLock);
        NotePlayerSkull(g_playerSkulls[guid::Key(group->GetGUID())], int(update.Symbol), update.Target);
        auto const marks = g_runMarks.find(guid::Key(group->GetGUID()));
        if (marks != g_runMarks.end())
            ForgetMarksSetByPlayer(marks->second.units, update.Target, group->GetTargetIcon(uint8(update.Symbol)));
    }
    catch (ByteBufferException const&)
    {
        // A short packet: the core's own handler refuses it.
    }
}

void BeforeTick(Player* bot, PlayerbotAI* ai)
{
    if (!bot || !ai || !ai->GetAiObjectContext())
        return;
    // The player's skull is kept only while its unit lives on the party's map and still wears the skull: a dead or
    // despawned unit, or the party leaving the map, ends the mark (a later mark is never taken for it).
    if (bot->IsInWorld() && bot->FindMap())
        if (Group* const group = bot->GetGroup())
        {
            std::lock_guard<std::mutex> lock(g_markLock);
            auto const his = g_playerSkulls.find(guid::Key(group->GetGUID()));
            if (his != g_playerSkulls.end())
            {
                Unit* const marked = his->second.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*bot, his->second);
                if (PlayerSkullGone(marked && marked->IsAlive(), marked && marked->IsInWorld(),
                        marked && marked->GetMap() == bot->GetMap(), group->GetTargetIcon(7) == his->second))
                    g_playerSkulls.erase(his);
            }
        }
    static std::unordered_map<uint64, uint32> seen;
    uint32& version = seen[guid::Key(bot->GetGUID())];
    if (version != Version())
    {
        version = Version();
        for (char const* name : { "dps target", "dps aoe target" })
            if (ai::Value<Unit*>* value = ai->GetAiObjectContext()->GetValue<Unit*>(name))
                value->Reset();
    }
    if (!AnyPlan())
        return;
    for (CurrentSpellTypes slot : { CURRENT_CHANNELED_SPELL, CURRENT_GENERIC_SPELL })
        if (Spell* spell = bot->GetCurrentSpell(slot))
            if (BlocksSpell(ai, spell->GetSpellInfo()->Id))
                bot->InterruptSpell(slot, true);
}

// ---- TbHostBossPlanFight.h ----

ActivePlan ActiveFor(Player* player)
{
    ActivePlan result;
    Owner const owner = OwnerOf(player);
    result.owner = owner.name;
    result.active = Enabled() && owner.account && player->GetSession() && owner.account == player->GetSession()->GetAccountId();
    return result;
}

SpotRefusal CheckSpot(Player* player, uint32 map, uint32 key)
{
    SpotRequest request;
    request.rowsPlaceTank = RowsPlaceTank(map, key);
    request.insideInstance = player && player->IsInWorld() && player->GetMapId() == map && player->GetMap()->IsDungeon();
    if (!request.insideInstance || request.rowsPlaceTank)
        return JudgeSpot(request);

    float const x = player->GetPositionX(), y = player->GetPositionY(), z = player->GetPositionZ();
    LiquidData liquid;
    ZLiquidStatus const status = player->GetMap()->GetLiquidStatus(player->GetPhaseShift(), x, y, z, {}, &liquid);
    bool const inLiquid = (status & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER | LIQUID_MAP_WATER_WALK)) != 0;
    request.hazard = inLiquid &&
        liquid.type_flags.HasFlag(map_liquidHeaderTypeFlags::Magma | map_liquidHeaderTypeFlags::Slime);
    if (Group* group = player->GetGroup())
        for (Player* member : LiveGroupMembers(group))
        {
            PlayerbotAI* const ai = member && member->GetMap() == player->GetMap() ? PlayerbotAIStorage::Instance().GetAI(member) : nullptr;
            if (!ai)
                continue;
            std::vector<ai::AoeHazardCircle> circles;
            ai::CollectDamagingDynObjHazardsAt(ai, member, x, y, z, circles, true);
            ai::CollectDamagingTrapHazardsAt(ai, member, x, y, z, circles);
            for (ai::AoeHazardCircle const& circle : circles)
                request.hazard = request.hazard || ai::InsideAoeHazard(circle, x, y, z);
            break;
        }

    // A route to the boss: the one near the player first (it may be a summon, or fight far from its home), else where it stands by
    // default. A boss that is not there yet (an event) leaves the ground itself to test.
    Creature* boss = nullptr;
    MultiFight const* const multi = MultiFightOf(map, key);
    for (uint32 entry : multi ? std::vector<uint32>(std::begin(multi->entries), std::end(multi->entries)) : std::vector<uint32>{ key })
        if (entry && !boss)
            boss = player->FindNearestCreature(entry, 150.0f);
    if (!boss)
        for (auto const& [spawnId, creature] : player->GetMap()->GetCreatureBySpawnIdStore())
            if (creature && creature->IsAlive() && FightKey(map, creature->GetEntry()) == key)
            {
                boss = creature;
                break;
            }
    auto const walkable = [player](float toX, float toY, float toZ)
    {
        PathGenerator path(player);
        if (!path.CalculatePath(toX, toY, toZ) || (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT)))
            return false;
        G3D::Vector3 const& end = path.GetActualEndPosition();
        return std::hypot(end.x - toX, end.y - toY) <= 5.0f;
    };
    if (boss)
    {
        Position const at = boss->IsInCombat() ? boss->GetPosition() : boss->GetHomePosition();
        request.walkable = walkable(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ());
    }
    else
        for (int side = 0; side < 4 && !request.walkable; ++side)
            request.walkable = walkable(x + (side == 0 ? 3.0f : side == 1 ? -3.0f : 0.0f), y + (side == 2 ? 3.0f : side == 3 ? -3.0f : 0.0f), z);
    return JudgeSpot(request);
}
}
}

namespace ai
{
bool BossPlanTankSpotTrigger::IsActive()
{
    return TortoiseBots::bossplan::ReadTankSpot(ai, bot) != TortoiseBots::bossplan::SpotStep::Yield;
}

bool BossPlanTankSpotAction::Execute(Event&)
{
    using namespace TortoiseBots::bossplan;
    TankSpot own;
    {
        std::lock_guard<std::mutex> lock(g_spotLock);
        auto const found = g_spots.find(TortoiseBots::guid::Key(bot->GetGUID()));
        if (found == g_spots.end())
            return false;
        own = found->second;
    }
    if (own.step == SpotStep::Yield || !ai->CanMove() || bot->IsNonMeleeSpellCast(false))
        return false;

    MotionMaster& motion = *bot->GetMotionMaster();
    if (own.step == SpotStep::Wait)
    {
        // The chase would run back to the boss instead of letting it come.
        if (motion.GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        {
            motion.Clear();
            motion.MoveIdle();
        }
        return true;
    }

    if (motion.GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE && !bot->movespline->Finalized())
    {
        G3D::Vector3 const end = bot->movespline->FinalDestination();
        if (std::hypot(end.x - own.spot.x, end.y - own.spot.y) <= 1.0f)
            return true;
    }
    PathGenerator path(bot);
    bool clear = path.CalculatePath(own.spot.x, own.spot.y, own.spot.z) && path.GetPathType() == PATHFIND_NORMAL;
    if (clear)
        for (G3D::Vector3 const& point : path.GetPath())
            clear = clear && !IsHazardNearPosition(WorldPosition(bot->GetMapId(), point.x, point.y, point.z));
    if (!clear)
    {
        GiveUpTankSpot(bot);
        return false;
    }
    motion.Clear();
    return ai::RunDoorPoint(ai, bot, 0, own.spot.x, own.spot.y, own.spot.z, true,
        getName().c_str(), MovementWalkRunSpeedSelectionMode::ForceRun);
}
}
