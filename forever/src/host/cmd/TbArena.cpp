// `.tb arena`: see TbArena.h. A bot is moved to a free slot on GM Island, one creature (or a small group) is summoned there, and the
// fight is judged from the world tick until it ends; the bot is then put back where it stood. The `[ARENA]` lines are the shared contract
// in forever-local/diag/arena/common.md.
#include "host/TbCoreGlue.h"
#include "host/cmd/TbArena.h"

#include "CharmInfo.h"
#include "Chat.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "TbBotMgr.h"
#include "host/TbH3.h"
#include "host/TbHostAbandoned.h"
#include "host/TbLiveKeys.h"
#include "host/TbSpellHelpers.h"
#include "host/run/TbRunHooks.h"
#include "host/cmd/TbArenaPure.h"
#include "host/cmd/TbBenchPure.h"
#include "host/cmd/TbSpellCheck.h"

#include "ai/playerbot/PlayerbotAI.h"
#include "PlayerbotAIStorage.h"
#include "playerbot/policy/world/PoolRegistryPolicy.h"
#include "runtime/ClaimLifecycle.h"
#include "runtime/HireLifecycle.h"

#include "AccountMgr.h"
#include "CharacterCache.h"
#include "Creature.h"
#include "Group.h"
#include "GroupMgr.h"
#include "CreatureAI.h"
#include "CreatureData.h"
#include "GridDefines.h"
#include "Log.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "PathGenerator.h"
#include "PhasingHandler.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraDefines.h"
#include "SpellHistory.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "UpdateFields.h"
#include "WorldSession.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace arena
{
using namespace h3;

namespace
{
constexpr float kIslandZ = 13.0f;
constexpr float kSlotArriveYd = 5.0f;
constexpr float kSpawnDistanceYd = 20.0f;
constexpr uint32 kSpawnDespawnMs = 150000;
constexpr uint32 kHostileFaction = 14;
constexpr uint32 kSpellCheckMaxMs = 30 * 60 * 1000;
constexpr float kDummyLeashYd = 60.0f;

struct Slot
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool taken = false;
    bool bad = false;   // no direction gave a spawn the bot can walk to: never offered again
};

struct Home
{
    uint32 mapId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float o = 0.0f;
};

enum class Phase { Travel, Ready, Fight };

struct PendingSpellDmg
{
    ObjectGuid attackerGuid;
    uint32 damage = 0;
    bool valid = false;
};

struct Fight
{
    ObjectGuid botGuid;
    ObjectGuid requesterGuid;
    std::string botName;
    uint32 classId = 0;
    uint32 level = 0;
    uint32 entry = 0;
    std::string mobName;
    uint32 mobLevel = 0;
    uint32 mobArmor = 0;
    int count = 1;
    uint32 levelWanted = 0;
    bool dummy = false;
    bool dummyActive = false;
    bool dummyHeld = false;     // the dummy was in combat at the last tick
    uint32 resets = 0;          // times it left combat or evaded after that
    bool fightBack = false;
    uint32 durationMs = 0;
    int slot = -1;
    float spawnAngle = 0.0f;
    Phase phase = Phase::Travel;
    uint32 phaseMs = 0;
    uint32 travelMs = 0;
    uint32 fightMs = 0;
    uint32 noContactMs = 0;
    bool pet = false;
    std::string kit;
    Home home;
    std::vector<ObjectGuid> spawns;
    std::map<uint32, uint32> casts;
    bench::BenchTally bench;
    PendingSpellDmg pendingSpellDmg;
    bench::SwingMiss<ObjectGuid> swingMiss;
    std::shared_ptr<spellcheck::Session> check;   // `.tb spellcheck`: the dummy is measured spell by spell
    char const* checkEnded = "gone";
    bool allRun = false;        // part of `.tb spellcheck all`: the next class starts after this one
    bool movedAway = false;     // something else moved the bot or runs it: leave it where it is
    bool groupBench = false;
};

std::atomic<uint32> g_activeBenches{ 0 };
std::atomic<uint32> g_activeChecks{ 0 };
std::atomic<bool> g_groupStaging{ false };

std::mutex& FightsMutex()
{
    static std::mutex m;
    return m;
}

std::map<uint64, Fight>& Fights()
{
    static std::map<uint64, Fight> fights;
    return fights;
}

struct GroupBench
{
    int slot = -1;
    ObjectGuid requester;
    ObjectGuid party;
    ObjectGuid dummy;
    std::vector<uint64> members;
    uint32 elapsedMs = 0;
    bool cancelling = false;
};

GroupBench& GroupBenchState()
{
    static GroupBench group;
    return group;
}

struct AllRun
{
    bool active = false;
    ObjectGuid requester;
    uint32 casts = spellcheck::kDefaultCasts;
    std::vector<spellcheck::AllSlot> slots;
    std::size_t next = 0;
    bool waiting = false;
    spellcheck::AllTotals totals;
};

AllRun& AllState()
{
    static AllRun run;
    return run;
}

bool FindDummyTemplate(uint32& outEntry, CreatureTemplate const*& outTmpl)
{
    outEntry = 0;
    outTmpl = nullptr;
    for (uint32 candidate : bench::kDummyEntryCandidates)
    {
        if (CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(candidate))
        {
            outEntry = candidate;
            outTmpl = tmpl;
            return true;
        }
    }
    return false;
}

void OrderAttackDummy(Player* bot, Creature* dummy)
{
    if (!bot || !dummy || !dummy->IsAlive())
        return;
    bot->SetSelection(dummy->GetGUID());
    PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!ai)
        return;
    ai->EndStayForOrder();
    ai->DoSpecificAction("attack my target", ai::Event("tb arena", "", bot), true);
    if (ai::AiObjectContext* ctx = ai->GetAiObjectContext())
    {
        ctx->GetValue<ObjectGuid>("explicit attack target")->Set(dummy->GetGUID());
        ctx->GetValue<ObjectGuid>("attack target")->Set(dummy->GetGUID());
        ctx->GetValue<Unit*>("current target")->Set(dummy);
    }
}

void ClearDummyOrder(Player* bot, ObjectGuid target = ObjectGuid::Empty)
{
    if (!bot)
        return;
    if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot))
    {
        ai::AiObjectContext* ctx = ai->GetAiObjectContext();
        if (!target.IsEmpty() && (!ctx || ctx->GetValue<ObjectGuid>("explicit attack target")->Get() != target))
            return;
        if (ctx)
        {
            ctx->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());
            ctx->GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());
            ctx->GetValue<Unit*>("current target")->Set(nullptr);
        }
        bot->CombatStopWithPets(true);
        bot->InterruptNonMeleeSpells(false);
        ai->Reset(false);
    }
}

std::vector<Slot>& Slots()
{
    static std::vector<Slot> slots;
    static bool built = false;
    if (built)
        return slots;
    built = true;

    Map* map = sMapMgr->FindMap(kIslandMapId, 0);
    if (!map)
        map = sMapMgr->PrewarmContinentMap(kIslandMapId);
    if (map)
    {
        PhaseShift const& phase = PhasingHandler::GetEmptyPhaseShift();
        for (Spot const& spot : GridSpots(kIslandX, kIslandY))
        {
            if (!MapManager::IsValidMapCoord(kIslandMapId, spot.x, spot.y))
                continue;
            float const z = map->GetHeight(phase, spot.x, spot.y, kIslandZ + 100.0f, true, 300.0f);
            if (z <= INVALID_HEIGHT || z < kIslandZ - 50.0f || map->IsInWater(phase, spot.x, spot.y, z))
                continue;
            slots.push_back(Slot{ spot.x, spot.y, z, false });
        }
    }
    TC_LOG_INFO("tortoisebots", "[ARENA] slots={} island=gm", uint32(slots.size()));
    return slots;
}

int FreeSlot()
{
    std::vector<Slot>& slots = Slots();
    for (std::size_t i = 0; i < slots.size(); ++i)
        if (!slots[i].taken && !slots[i].bad)
            return int(i);
    return -1;
}

void FreeSlot(int index)
{
    std::vector<Slot>& slots = Slots();
    if (index >= 0 && std::size_t(index) < slots.size())
        slots[std::size_t(index)].taken = false;
}

bool Say(ChatHandler* handler, std::string const& line)
{
    handler->PSendSysMessage("TortoiseBots: arena %s", line.c_str());
    return true;
}

bool Refuse(ChatHandler* handler, std::string const& bot, std::string_view reason)
{
    return Say(handler, "refused bot=" + bot + " reason=" + std::string(reason));
}

void ReportArena(ObjectGuid requester, std::string const& line)
{
    TC_LOG_INFO("tortoisebots", "{}", line);
    if (!requester.IsEmpty())
        if (Player* gm = ObjectAccessor::FindPlayer(requester); gm && gm->GetSession())
            ChatHandler(gm->GetSession()).SendSysMessage(line);
}

// A bot named on the command: in the world, a host bot, with an AI controller.
Player* ResolveBot(std::string const& name, std::string& refusal)
{
    std::string normalized = name;
    ObjectGuid const guid = normalizePlayerName(normalized) ?
        sCharacterCache->GetCharacterGuidByName(normalized) : ObjectGuid::Empty;
    Player* bot = guid.IsEmpty() ? nullptr : ObjectAccessor::FindPlayer(guid);
    bool const inWorld = bot && bot->IsInWorld();
    bool const hostBot = inWorld && IsHostBot(bot);
    bool const hasEngine = hostBot && PlayerbotAIStorage::Instance().GetAI(bot);
    refusal = BotRefusal(!guid.IsEmpty(), inWorld, hostBot, hasEngine, normalized);
    return refusal.empty() ? bot : nullptr;
}

bool HasLivingPet(Player* bot)
{
    if (Pet* pet = bot->GetPet(); pet && pet->IsAlive())
        return true;
    // GetGuardianPet() clears the pet slot of a normal pet it does not recognise, so read the minion by guid instead.
    ObjectGuid const guid = bot->GetPetGUID();
    if (guid.IsEmpty())
        return false;
    Creature* minion = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
    return minion && minion->IsAlive() && minion->HasUnitTypeMask(UNIT_MASK_GUARDIAN);
}

std::string CombatStrategies(Player* bot)
{
    static std::string const prefix = "combat strategies: ";
    for (std::string const& line : BotMgr::Instance().DescribeBrain(bot->GetGUID()))
        if (line.compare(0, prefix.size(), prefix) == 0)
            return KitText(std::string_view(line).substr(prefix.size()));
    return std::string();
}

// The arena runs fight after fight with about a second between them, but a hunter's
// Revive Pet is a 10 s channel and the class keeps Call Pet off a dead pet on purpose.
// A pet that died in fight N therefore loaded back from its saved corpse is cleared
// here the way EffectResurrectPet does it, so fight N+1 measures the class in combat
// instead of a petless hunter the class had no downtime to fix.
void RestorePet(Player* bot)
{
    Pet* pet = bot->GetPet();
    if (!pet)
    {
        if (PetStable const* stable = bot->GetPetStable())
        {
            // The stable remembers the pet's dead body when it is not out; summoning slot 0 loads it for the revive.
            auto const dead = std::find_if(stable->ActivePets.begin(), stable->ActivePets.end(),
                [](Optional<PetStable::PetInfo> const& info) { return info && !info->Health; });
            if (dead != stable->ActivePets.end())
            {
                bot->SummonPet(0, PetSaveMode(std::distance(stable->ActivePets.begin(), dead)), 0.0f, 0.0f, 0.0f, 0.0f, 0);
                pet = bot->GetPet();
            }
        }
    }
    if (!pet)
        return;
    if (!pet->IsAlive())
    {
        float x, y, z;
        bot->GetClosePoint(x, y, z, pet->GetCombatReach(), PET_FOLLOW_DIST, pet->GetFollowAngle());
        pet->NearTeleportTo(x, y, z, bot->GetOrientation());
        pet->Relocate(x, y, z, bot->GetOrientation());
        pet->ReplaceAllDynamicFlags(UNIT_DYNFLAG_NONE);
        pet->RemoveUnitFlag(UNIT_FLAG_SKINNABLE);
        pet->setDeathState(ALIVE);
        pet->ClearUnitState(UNIT_STATE_ALL_ERASABLE);
        if (CharmInfo* ci = pet->GetCharmInfo())
        {
            ci->SaveStayPosition();
            ci->SetIsAtStay(ci->HasStayCommand());
            ci->SetIsFollowing(false);
            ci->SetIsCommandAttack(false);
            ci->SetIsCommandFollow(false);
            ci->SetIsReturning(false);
        }
    }
    pet->SetHealth(pet->GetMaxHealth());
}

void FillHealthAndPower(Player* bot)
{
    bot->SetHealth(bot->GetMaxHealth());
    for (int power = POWER_MANA; power < MAX_POWERS; ++power)
        bot->SetFullPower(Powers(power));
    bot->GetSpellHistory()->ResetAllCooldowns();
    RestorePet(bot);
}

Creature* SpawnCreature(Player* bot, ObjectGuid guid)
{
    if (bot)
        if (Creature* creature = ObjectAccessor::GetCreature(*bot, guid))
            return creature;
    if (Map* map = sMapMgr->FindMap(kIslandMapId, 0))
        return map->GetCreature(guid);
    return nullptr;
}

void SetSpawnLevel(Creature* creature, uint8 level)
{
    // The plain level is only the fallback for creatures without content tuning: GetLevelForTarget() reads the scaling range,
    // so a `level=` fight must pin both ends of it (and the delta) to the same level.
    auto minLevel = creature->m_values.ModifyValue(&Unit::m_unitData).ModifyValue(&UF::UnitData::ScalingLevelMin);
    UF::SetUpdateFieldValue(minLevel, int32(level));
    auto maxLevel = creature->m_values.ModifyValue(&Unit::m_unitData).ModifyValue(&UF::UnitData::ScalingLevelMax);
    UF::SetUpdateFieldValue(maxLevel, int32(level));
    auto levelDelta = creature->m_values.ModifyValue(&Unit::m_unitData).ModifyValue(&UF::UnitData::ScalingLevelDelta);
    UF::SetUpdateFieldValue(levelDelta, int32(0));
    creature->SetLevel(level);
    creature->UpdateLevelDependantStats();
    creature->SetHealth(creature->GetMaxHealth());
}

// A spawn the bot cannot walk to (across water, up a cliff) never meets it: both stand still until the fight is called broke.
bool WalkableSpawnPoint(Player* bot, float angle, float& x, float& y, float& z)
{
    bot->GetNearPoint(nullptr, x, y, z, kSpawnDistanceYd, angle);
    if (std::fabs(z - bot->GetPositionZ()) > 6.0f)
        return false;
    PathGenerator path(bot);
    path.CalculatePath(x, y, z);
    return (path.GetPathType() & PATHFIND_NORMAL) != 0;
}

// The first of eight directions around the bot where a spawn can walk to it; false when there is none.
bool PickSpawnAngle(Player* bot, Fight& fight)
{
    for (int i = 0; i < 8; ++i)
    {
        float const angle = bot->GetOrientation() + float(i) * float(M_PI) / 4.0f;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (WalkableSpawnPoint(bot, angle, x, y, z))
        {
            fight.spawnAngle = angle;
            return true;
        }
    }
    return false;
}

bool Spawn(Player* bot, Fight& fight)
{
    if (!PickSpawnAngle(bot, fight))
    {
        Slots()[std::size_t(fight.slot)].bad = true;
        TC_LOG_INFO("tortoisebots", "[ARENA] slot={} dropped: no walkable spawn point", fight.slot);
        return false;
    }
    uint32 mobLevel = 0;
    for (int i = 0; i < fight.count; ++i)
    {
        // The spawns stand in an arc in front of the bot; the middle one is straight ahead.
        float const spread = fight.count == 1 ? 0.0f
            : (float(i) / float(fight.count - 1) - 0.5f) * float(M_PI) / 2.0f;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        // A spread point on unwalkable ground falls back to the direction already found walkable.
        if (!WalkableSpawnPoint(bot, fight.spawnAngle + spread, x, y, z) && !WalkableSpawnPoint(bot, fight.spawnAngle, x, y, z))
            continue;

        uint32 const despawnMs = fight.dummy && !fight.check
            ? std::max(kSpawnDespawnMs, fight.durationMs + kReadyMs) : kSpawnDespawnMs;
        TempSummon* summon = bot->SummonCreature(fight.entry, Position(x, y, z, bot->GetOrientation()),
            TEMPSUMMON_TIMED_OR_DEAD_DESPAWN, Milliseconds(despawnMs));
        if (!summon)
            continue;

        Creature* creature = summon;
        if (fight.levelWanted)
            SetSpawnLevel(creature, uint8(fight.levelWanted));
        if (!mobLevel)
            mobLevel = creature->GetLevelForTarget(bot);
        if (fight.dummy)
        {
            uint32 const targetArmor = bench::BossArmorForLevel(mobLevel);
            // The core's own way (Creature::SelectLevel): the flat base armour, then the stat recalculation writes the field.
            creature->SetStatFlatModifier(UNIT_MOD_ARMOR, BASE_VALUE, float(targetArmor));
            creature->UpdateArmor();
            if (creature->GetMaxHealth() < bench::kDummyMinMaxHealth)
                creature->SetMaxHealth(bench::kDummyMinMaxHealth);
            creature->SetHealth(std::max<uint64>(1, (creature->GetMaxHealth() * 9ull) / 10ull));
            fight.mobArmor = creature->GetArmor();
        }
        if (!creature->IsHostileTo(bot))
            creature->SetFaction(kHostileFaction);
        if (fight.dummy && !fight.fightBack)
        {
            creature->SetReactState(REACT_PASSIVE);
        }
        else
        {
            if (CreatureAI* ai = creature->AI())
                ai->AttackStart(bot);
            if (!creature->GetVictim())
                creature->EngageWithTarget(bot);
        }
        fight.spawns.push_back(creature->GetGUID());
    }
    fight.mobLevel = mobLevel;
    return !fight.spawns.empty();
}

void BeginBench(Player* bot, Fight& fight)
{
    fight.dummyActive = true;
    g_activeBenches.fetch_add(1, std::memory_order_relaxed);
    fight.bench.BeginMana(uint32(bot->GetPower(POWER_MANA)));
    if (fight.check)
        return;
    OrderAttackDummy(bot, SpawnCreature(bot, fight.spawns.front()));
    if (fight.groupBench)
        fight.kit = CombatStrategies(bot);
    TC_LOG_INFO("tortoisebots",
        "[BENCH] start bot={} class={} level={} entry={} mob={} moblevel={} armor={} secs={} fightback={}",
        fight.botName, fight.classId, fight.level, fight.entry, fight.mobName, fight.mobLevel, fight.mobArmor,
        fight.durationMs / 1000, fight.fightBack ? 1 : 0);
}

bool SpawnAndEngage(Player* bot, Fight& fight)
{
    if (!Spawn(bot, fight))
        return false;
    if (fight.dummy)
        BeginBench(bot, fight);
    else
    {
        TC_LOG_INFO("tortoisebots", "[ARENA] start bot={} class={} level={} entry={} mob={} moblevel={} count={}",
            fight.botName, fight.classId, fight.level, fight.entry, fight.mobName, fight.mobLevel, fight.count);
    }
    return true;
}

// Bots on their way home: the pet comes back once the bot has landed (see the resummon on the island).
std::map<uint64, uint32>& Returning()
{
    static std::map<uint64, uint32> returning;
    return returning;
}

void SendHome(Player* bot, Fight const& fight)
{
    if (!bot->IsBeingTeleported() &&
        bot->TeleportTo(WorldLocation(fight.home.mapId, fight.home.x, fight.home.y, fight.home.z, fight.home.o),
            TELE_TO_NOT_UNSUMMON_PET))
        Returning()[fight.botGuid.GetCounter()] = 0;
}

void ReturnBot(Player* bot, Fight const& fight)
{
    if (!bot || fight.movedAway)
        return;
    if (!bot->IsAlive())
    {
        bot->ResurrectPlayer(1.0f);
        bot->SpawnCorpseBones();
    }
    if (bot->IsAlive())
        bot->SetHealth(bot->GetMaxHealth());
    SendHome(bot, fight);
}

// A player other than the requester has the bot: a master (also one that is not in the world right now) or a group mate.
bool TakenByOtherPlayer(Player* bot, ObjectGuid requester)
{
    BotMgr const& mgr = BotMgr::Instance();
    ObjectGuid const master = mgr.MasterOf(bot->GetGUID());
    bool masterOther = !master.IsEmpty() && master != requester && !mgr.IsBot(master);
    if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot); ai && ai->HasRealPlayerMaster())
    {
        Player* live = ai->GetLiveMaster();
        masterOther |= !live || live->GetGUID() != requester;
    }
    bool groupOther = false;
    if (Group* group = bot->GetGroup())
        for (GroupReference const& ref : group->GetMembers())
            if (Player const* member = ref.GetSource(); member && member != bot && member->GetGUID() != requester &&
                !mgr.IsBot(member->GetGUID()))
            {
                groupOther = true;
                break;
            }
    return spellcheck::TakenByPlayer(masterOther, groupOther, false);
}

void Finish(Fight& fight, Outcome arenaOutcome, bench::Outcome benchOutcome = bench::Outcome::Done)
{
    Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
    if (fight.dummyActive)
    {
        fight.dummyActive = false;
        g_activeBenches.fetch_sub(1, std::memory_order_relaxed);
    }
    if (fight.check)
    {
        g_activeChecks.fetch_sub(1, std::memory_order_relaxed);
        spellcheck::Cleanup(*fight.check, bot);
        if (fight.allRun)
        {
            spellcheck::AllTotals const counts = spellcheck::CountsOf(*fight.check);
            AllRun& all = AllState();
            all.totals.pass += counts.pass;
            all.totals.fail += counts.fail;
            all.totals.skip += counts.skip;
            all.totals.noReference += counts.noReference;
        }
        spellcheck::Close(*fight.check, fight.checkEnded);
        std::string const ended = fight.checkEnded;
        if (ended == "taken-by-player" || ended == "in-a-run")
            ReportArena(fight.requesterGuid, spellcheck::TakenLine(spellcheck::ClassName(uint8(fight.classId))));
        if (!fight.movedAway)
            ClearDummyOrder(bot);
        if (fight.allRun)
            AllState().waiting = false;
    }
    else if (fight.dummy)
    {
        if (bot)
            fight.bench.SampleMana(uint32(bot->GetPower(POWER_MANA)));
        bench::ResultMeta meta;
        meta.botName = fight.botName;
        meta.classId = fight.classId;
        meta.level = fight.level;
        meta.entry = fight.entry;
        meta.mobName = fight.mobName;
        meta.mobLevel = fight.mobLevel;
        meta.armor = fight.mobArmor;
        meta.fightBack = fight.fightBack;
        meta.outcome = benchOutcome;
        meta.secs = fight.fightMs / 1000.0;
        meta.pet = fight.pet;
        meta.kit = fight.kit;
        meta.slot = fight.slot;
        meta.resets = fight.resets;

        bench::BenchTally tallyCopy;
        {
            std::lock_guard<std::mutex> lock(FightsMutex());
            tallyCopy = fight.bench;
        }
        TC_LOG_INFO("tortoisebots", "{}", bench::FormatResultLine(meta, tallyCopy));
        for (bench::SpellRow const& row : tallyCopy.SortedRows())
            TC_LOG_INFO("tortoisebots", "{}", bench::FormatSpellLine(fight.botName, row, meta.secs, tallyCopy.TotalDamage()));
        if (!fight.requesterGuid.IsEmpty())
            if (Player* gm = ObjectAccessor::FindPlayer(fight.requesterGuid); gm && gm->GetSession())
                ChatHandler(gm->GetSession()).SendSysMessage(bench::FormatChatSummary(meta, tallyCopy));
        if (!fight.movedAway)
            ClearDummyOrder(bot);
    }
    else
    {
        uint32 alive = 0, mobhp = 0;
        for (ObjectGuid guid : fight.spawns)
            if (Creature* creature = SpawnCreature(bot, guid); creature && creature->IsAlive())
            {
                ++alive;
                mobhp = std::max(mobhp, HealthPct(uint32(creature->GetHealth()), uint32(creature->GetMaxHealth())));
            }
        uint32 const hp = bot ? HealthPct(uint32(bot->GetHealth()), uint32(bot->GetMaxHealth())) : 0;
        uint32 const killed = uint32(fight.spawns.size()) - alive;
        TC_LOG_INFO("tortoisebots",
            "[ARENA] result bot={} class={} level={} entry={} mob={} moblevel={} count={} outcome={} secs={:.1f} hp={} mobhp={} killed={} pet={} kit={} casts={} slot={}",
            fight.botName, fight.classId, fight.level, fight.entry, fight.mobName, fight.mobLevel, fight.count,
            OutcomeName(arenaOutcome), fight.fightMs / 1000.0, hp, mobhp, killed, fight.pet ? 1 : 0, fight.kit,
            CastsText(fight.casts), fight.slot);
    }

    if (!fight.groupBench)
    {
        for (ObjectGuid guid : fight.spawns)
            if (Creature* creature = SpawnCreature(bot, guid); creature && creature->IsAlive())
                creature->DespawnOrUnsummon();
    }
    ReturnBot(bot, fight);
    if (!fight.groupBench)
        FreeSlot(fight.slot);
}

// Every `gone` end says why: the result line alone does not tell the causes apart.
void EndGone(Fight& fight, char const* reason)
{
    Player* const bot = ObjectAccessor::FindConnectedPlayer(fight.botGuid);
    TC_LOG_INFO("tortoisebots", "[ARENA] gone bot={} reason={} phase={} travel_ms={} connected={} inworld={} teleporting={} map={} slot={}",
        fight.botName, reason, uint32(fight.phase), fight.travelMs, bot ? 1 : 0, bot && bot->IsInWorld() ? 1 : 0,
        bot && bot->IsBeingTeleported() ? 1 : 0, bot ? int32(bot->GetMapId()) : -1, fight.slot);
    Finish(fight, Outcome::Gone, bench::Outcome::Gone);
}

bool AtSlot(Player const* bot, Fight const& fight, float radius = kSlotArriveYd)
{
    if (!bot || !bot->IsInWorld() || bot->IsBeingTeleported() || bot->GetMapId() != kIslandMapId)
        return false;
    Slot const& slot = Slots()[std::size_t(fight.slot)];
    return bot->GetExactDistSq(slot.x, slot.y, slot.z) <= radius * radius;
}

char const* TickArrival(Player* bot, Fight& fight, uint32 diff)
{
    fight.travelMs += diff;
    if (!bot)
    {
        // FindPlayer misses a bot until it has answered a far teleport.
        Player* const away = ObjectAccessor::FindConnectedPlayer(fight.botGuid);
        return StillOnTheWay(away != nullptr, away && away->IsBeingTeleported(), fight.travelMs)
            ? nullptr : "bot-not-in-world";
    }
    if (fight.travelMs >= kTravelTimeoutMs)
        return "travel-timeout";
    if (AtSlot(bot, fight))
    {
        fight.phase = Phase::Ready;
        fight.phaseMs = 0;
    }
    return nullptr;
}

void PrepareAtSlot(Player* bot)
{
    bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
    // A far teleport puts the pet away until the client's world-port answer, which a bot session never sends.
    bot->ResummonPetTemporaryUnSummonedIfAny();
    FillHealthAndPower(bot);
}

bench::Outcome TickBench(Player* bot, Fight& fight, Creature* dummy)
{
    fight.bench.SampleMana(uint32(bot->GetPower(POWER_MANA)));
    bool const alive = dummy && dummy->IsAlive();
    if (alive)
    {
        if (!fight.fightBack && dummy->GetVictim())
            dummy->AttackStop();
        // A reset takes every aura and combat reference off the dummy.
        bool const held = dummy->IsInCombat() && !dummy->IsInEvadeMode();
        if (fight.dummyHeld && !held)
            ++fight.resets;
        fight.dummyHeld = held;
        if (bot->IsAlive())
            if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot))
                if (ai::AiObjectContext* ctx = ai->GetAiObjectContext())
                    if (ctx->GetValue<ObjectGuid>("explicit attack target")->Get() != dummy->GetGUID())
                        OrderAttackDummy(bot, dummy);
    }
    return bench::JudgeBench(!bot->IsAlive(), alive, fight.fightMs, fight.durationMs);
}

void TickFight(Fight& fight, uint32 diff, bool& done)
{
    done = false;
    Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
    if (bot && !fight.pet && HasLivingPet(bot))
        fight.pet = true;

    if (fight.phase == Phase::Travel)
    {
        if (char const* reason = TickArrival(bot, fight, diff))
        {
            EndGone(fight, reason);
            done = true;
        }
        else if (fight.phase == Phase::Ready)
            PrepareAtSlot(bot);
        return;
    }
    if (!bot)
    {
        EndGone(fight, "bot-not-in-world");
        done = true;
        return;
    }

    if (fight.phase == Phase::Ready)
    {
        fight.phaseMs += diff;
        if (fight.phaseMs < kReadyMs)
            return;
        // Somebody moved the bot off its island slot in the last second: no dummy is spawned at its new place, and the
        // bot is not sent back (movedAway).
        if (!AtSlot(bot, fight))
        {
            fight.movedAway = true;
            EndGone(fight, "bot-left-the-arena");
            done = true;
            return;
        }
        if (!SpawnAndEngage(bot, fight))
        {
            EndGone(fight, "no-spawn");
            done = true;
            return;
        }
        fight.phase = Phase::Fight;
        fight.fightMs = 0;
        fight.noContactMs = 0;
        return;
    }

    fight.fightMs += diff;
    if (fight.check)
    {
        Creature* dummy = SpawnCreature(bot, fight.spawns.front());
        if (dummy && dummy->IsAlive() && dummy->GetVictim())
            dummy->AttackStop();
        // Before any coordinate or attack: the bot is still here, beside the dummy, and nothing else runs it.
        char const* ended = !dummy || !dummy->IsAlive() ? "dummy-gone"
            : bot->IsBeingTeleported() || bot->GetMap() != dummy->GetMap() || !bot->IsWithinDist(dummy, kDummyLeashYd)
                ? "bot-left-the-arena"
            : run::BotInLiveRun(bot) ? "in-a-run"
            : TakenByOtherPlayer(bot, fight.requesterGuid) ? "taken-by-player"
            : !bot->IsAlive() ? "bot-died"
            : fight.fightMs >= fight.durationMs ? "time-limit" : nullptr;
        fight.movedAway = ended && (std::string(ended) == "bot-left-the-arena" || std::string(ended) == "in-a-run");
        if (!ended && spellcheck::Step(*fight.check, bot, dummy, diff))
            ended = "finished";
        if (ended)
        {
            fight.checkEnded = ended;
            Finish(fight, Outcome::Timeout);
            done = true;
        }
        return;
    }
    if (fight.dummy)
    {
        bench::Outcome const bOutcome = TickBench(bot, fight, SpawnCreature(bot, fight.spawns.front()));
        if (bOutcome != bench::Outcome::Running)
        {
            Finish(fight, Outcome::Timeout, bOutcome);
            done = true;
        }
        return;
    }

    int alive = 0;
    bool contact = false;
    Unit* const victim = bot->GetVictim();
    // A guardian's slot reads through the guid: GetGuardianPet() clears a normal pet's slot it does not recognise.
    Unit* pet = bot->GetPet();
    if (!pet)
        if (ObjectGuid const guid = bot->GetPetGUID(); !guid.IsEmpty())
            if (Creature* minion = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid))
                if (minion->HasUnitTypeMask(UNIT_MASK_GUARDIAN))
                    pet = minion;
    bool const petAlive = pet && pet->IsAlive();
    Unit* const petVictim = petAlive ? pet->GetVictim() : nullptr;
    for (ObjectGuid guid : fight.spawns)
    {
        Creature* creature = SpawnCreature(bot, guid);
        if (!creature || !creature->IsAlive())
            continue;
        ++alive;
        ContactState state;
        state.botVictimIsSpawn = victim == creature;
        state.spawnVictimIsBot = creature->GetVictim() == bot;
        state.petAlive = petAlive;
        state.petVictimIsSpawn = petVictim == creature;
        state.spawnVictimIsPet = petAlive && creature->GetVictim() == pet;
        if (IsFightContact(state))
            contact = true;
    }
    if (contact)
        fight.noContactMs = 0;
    else
        fight.noContactMs += diff;

    Outcome const outcome = Judge(!bot->IsAlive(), alive, fight.fightMs, fight.noContactMs);
    if (outcome != Outcome::Running)
    {
        Finish(fight, outcome);
        done = true;
    }
}

char const* CheckFight(Player* bot)
{
    if (!bot || !bot->IsInWorld())
        return "not-in-world";
    if (!bot->IsAlive())
        return "dead";
    if (bot->IsInCombat())
        return "in-combat";
    Map* map = bot->FindMap();
    if (!map || map->IsDungeon() || map->IsBattlegroundOrArena() || bot->InBattleground())
        return "instance";
    uint64 const key = bot->GetGUID().GetCounter();
    if (bot->IsBeingTeleported() || bot->IsInFlight())
        return "busy";
    std::lock_guard<std::mutex> lock(FightsMutex());
    return Fights().count(key) ? "busy" : nullptr;
}

bool MoveToSlot(Player* bot, Fight&& fight, int slot)
{
    Slot& spot = Slots()[std::size_t(slot)];
    fight.botGuid = bot->GetGUID();
    fight.botName = bot->GetName();
    fight.classId = bot->GetClass();
    fight.level = bot->GetLevel();
    fight.slot = slot;
    if (!fight.groupBench)
        fight.kit = CombatStrategies(bot);
    fight.pet = HasLivingPet(bot);
    fight.home = Home{ bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetOrientation() };

    if (!bot->TeleportTo(WorldLocation(kIslandMapId, spot.x, spot.y, spot.z, bot->GetOrientation()), TELE_TO_NOT_UNSUMMON_PET))
        return false;
    spot.taken = true;
    if (fight.check)
        g_activeChecks.fetch_add(1, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(FightsMutex());
    Fights().emplace(fight.botGuid.GetCounter(), std::move(fight));
    return true;
}

bool LaunchFight(Player* bot, Fight&& fight, int& slot, char const*& why)
{
    if ((why = CheckFight(bot)))
        return false;
    slot = FreeSlot();
    if (slot < 0)
    {
        why = "no-slot";
        return false;
    }
    if (!MoveToSlot(bot, std::move(fight), slot))
    {
        why = "busy";
        return false;
    }
    return true;
}

bool Launch(ChatHandler* handler, Player* bot, Fight&& fight, int& slot)
{
    if (handler && handler->GetSession() && handler->GetSession()->GetPlayer())
        fight.requesterGuid = handler->GetSession()->GetPlayer()->GetGUID();
    char const* why = nullptr;
    if (LaunchFight(bot, std::move(fight), slot, why))
        return true;
    return !Refuse(handler, bot ? bot->GetName() : std::string(), why ? why : "busy");
}

char const* CheckGroupMember(Player* bot, Player const* first)
{
    if (char const* reason = CheckFight(bot))
        return reason;
    ObjectGuid const guid = bot->GetGUID();
    if (Returning().count(guid.GetCounter()))
        return "busy";
    BotMgr const& mgr = BotMgr::Instance();
    if (!mgr.IsFreePoolBot(guid) || !mgr.MasterOf(guid).IsEmpty() || TakenByOtherPlayer(bot, ObjectGuid::Empty) ||
        HireLifecycle::Instance().IsHired(guid) || ClaimLifecycle::Instance().MayBeClaimed(uint32(guid.GetCounter())))
        return "player-bot";
    if (run::BotInLiveRun(bot))
        return "in-a-run";
    if (bot->GetGroup() || bot->GetGroupInvite())
        return "grouped-or-invited";
    WorldSession* const session = bot->GetSession();
    std::string accountName;
    if (!session || !AccountMgr::GetName(session->GetAccountId(), accountName) ||
        !world::CreateAccountAllowed(accountName, tbhost::livekeys::Get().testAccounts))
        return "account-not-allowed";
    return bench::GroupFactionRefusal(!first || first->GetTeam() == bot->GetTeam());
}

Player* OpenBenchParty(GroupBench& benchGroup, std::vector<Player*> const& bots)
{
    Player* leader = bots.front();
    Group* party = new Group();
    party->Create(leader);
    if (!party->IsCreated())
    {
        delete party;
        return leader;
    }
    sGroupMgr->AddGroup(party);
    benchGroup.party = party->GetGUID();
    if (bots.size() > MAX_GROUP_SIZE)
        party->ConvertToRaid();
    for (auto it = std::next(bots.begin()); it != bots.end(); ++it)
        if (!party->AddMember(*it))
            return *it;
    party->BroadcastGroupUpdate();
    tbhost::abandoned::NoteExplicitParty(party, true);
    return nullptr;
}

void CloseBenchParty(GroupBench& group)
{
    if (Group* party = group.party.IsEmpty() ? nullptr : sGroupMgr->GetGroupByGUID(group.party))
    {
        Player* leader = ObjectAccessor::FindConnectedPlayer(party->GetLeaderGUID());
        party->Disband(true);
        if (leader && !leader->GetGroup())
            leader->RemovePlayerFlag(PLAYER_FLAGS_GROUP_LEADER);
    }
    group.party = ObjectGuid::Empty;
    BotMgr& mgr = BotMgr::Instance();
    for (uint64 key : group.members)
    {
        ObjectGuid const guid = Fights().at(key).botGuid;
        ObjectGuid const master = mgr.MasterOf(guid);
        auto const end = group.members.end();
        if (!master.IsEmpty() && std::find(group.members.begin(), end, master.GetCounter()) != end)
            mgr.ReturnToFreeKit(guid);
    }
}

void CloseGroupBench(GroupBench& group, char const* reason)
{
    ReportArena(group.requester, "[BENCH] group end slot=" + std::to_string(group.slot) + " reason=" + reason);
    FreeSlot(group.slot);
    group = GroupBench{};
    g_groupStaging.store(false, std::memory_order_relaxed);
}

void CancelGroupBench(GroupBench& group, std::string const& bot, char const* reason)
{
    ReportArena(group.requester, "[BENCH] group refused bot=" + bot + " reason=" + reason);
    group.cancelling = true;
    CloseBenchParty(group);
}

void ReturnCancelledMembers(GroupBench& group, uint32 diff, bool stopping = false)
{
    for (auto it = group.members.begin(); it != group.members.end();)
    {
        Fight& fight = Fights().at(*it);
        Player* bot = ObjectAccessor::FindConnectedPlayer(fight.botGuid);
        fight.travelMs += diff;
        // A successful outbound teleport may still be waiting for its worldport reply.
        if (!stopping && bot && bot->IsBeingTeleported() && fight.travelMs < kTravelTimeoutMs)
        {
            ++it;
            continue;
        }
        bool const settled = bot && bot->IsInWorld() && !bot->IsBeingTeleported();
        bool const atHome = settled && bot->GetMapId() == fight.home.mapId &&
            bot->GetExactDistSq(fight.home.x, fight.home.y, fight.home.z) == 0.0f;
        bool const claimed = bot && (TakenByOtherPlayer(bot, ObjectGuid::Empty) || run::BotInLiveRun(bot));
        fight.movedAway = claimed || !bench::CanReturnCancelledMember(settled, AtSlot(bot, fight, kDummyLeashYd), atHome);
        ReturnBot(bot, fight);
        std::lock_guard<std::mutex> lock(FightsMutex());
        Fights().erase(*it);
        it = group.members.erase(it);
    }
    if (group.members.empty())
        CloseGroupBench(group, "refused");
}

bool AtBench(Player const* player, Fight const& fight, Creature const* dummy)
{
    if (!dummy)
        return AtSlot(player, fight, kDummyLeashYd);
    return player && player->IsInWorld() && !player->IsBeingTeleported() &&
        player->GetMap() == dummy->GetMap() && player->IsWithinDist(dummy, kDummyLeashYd);
}

bool PlayerAtBench(Player* bot, Fight const& fight, Creature const* dummy)
{
    BotMgr const& mgr = BotMgr::Instance();
    auto const playerNear = [&](ObjectGuid guid)
    {
        return !guid.IsEmpty() && guid != fight.botGuid && !mgr.IsBot(guid) &&
            AtBench(ObjectAccessor::FindPlayer(guid), fight, dummy);
    };
    if (playerNear(mgr.MasterOf(fight.botGuid)))
        return true;
    if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot); ai && ai->HasRealPlayerMaster())
        if (Player* master = ai->GetLiveMaster(); AtBench(master, fight, dummy))
            return true;
    if (Group* party = bot->GetGroup())
        for (Group::MemberSlot const& member : party->GetMemberSlots())
            if (playerNear(member.guid))
                return true;
    return false;
}

void FinishGroupBench(GroupBench& group, char const* reason, uint64 failedKey = 0,
    bench::Outcome failedOutcome = bench::Outcome::Gone)
{
    Creature const* dummy = SpawnCreature(nullptr, group.dummy);
    for (uint64 key : group.members)
    {
        Fight& fight = Fights().at(key);
        Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
        bool const nearArena = AtBench(bot, fight, dummy);
        bool const claimed = bot && TakenByOtherPlayer(bot, ObjectGuid::Empty);
        bool const inRun = bot && run::BotInLiveRun(bot);
        fight.movedAway = bench::GroupMemberMovedAway(nearArena, inRun,
            claimed || (nearArena && PlayerAtBench(bot, fight, dummy)));
        if (bot && !nearArena && !group.dummy.IsEmpty())
        {
            TC_LOG_INFO("tortoisebots", "[BENCH] group bot={} was left where it is", fight.botName);
            if (!claimed && !inRun)
                ClearDummyOrder(bot, group.dummy);
        }
    }
    CloseBenchParty(group);
    for (uint64 key : group.members)
    {
        Fight& fight = Fights().at(key);
        fight.fightMs = group.elapsedMs;
        bench::Outcome const outcome = !failedKey || key == failedKey ? failedOutcome : bench::Outcome::Gone;
        Finish(fight, Outcome::Timeout, outcome);
        std::lock_guard<std::mutex> lock(FightsMutex());
        Fights().erase(key);
    }
    if (Creature* remaining = SpawnCreature(nullptr, group.dummy))
        remaining->DespawnOrUnsummon();
    CloseGroupBench(group, reason);
}

void TickGroupBench(uint32 diff)
{
    GroupBench& group = GroupBenchState();
    if (group.slot < 0)
        return;
    if (group.cancelling)
    {
        ReturnCancelledMembers(group, diff);
        return;
    }
    if (!group.dummy.IsEmpty())
    {
        Creature* dummy = SpawnCreature(nullptr, group.dummy);
        if (!dummy || !dummy->IsAlive())
        {
            FinishGroupBench(group, "dummy-gone");
            return;
        }
        group.elapsedMs += diff;
        for (uint64 key : group.members)
        {
            Fight& fight = Fights().at(key);
            Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
            if (!bot)
            {
                FinishGroupBench(group, "bot-not-in-world", key);
                return;
            }
            if (!AtBench(bot, fight, dummy) || run::BotInLiveRun(bot) || TakenByOtherPlayer(bot, ObjectGuid::Empty) ||
                !bot->GetGroup() || bot->GetGroup()->GetGUID() != group.party)
            {
                FinishGroupBench(group, "bot-left-the-arena", key);
                return;
            }
            fight.pet |= HasLivingPet(bot);
            fight.fightMs = group.elapsedMs;
            bench::Outcome const outcome = TickBench(bot, fight, dummy);
            if (outcome == bench::Outcome::Died)
            {
                FinishGroupBench(group, "bot-died", key, outcome);
                return;
            }
        }
        if (group.elapsedMs >= Fights().at(group.members.front()).durationMs)
            FinishGroupBench(group, "done", 0, bench::Outcome::Done);
        return;
    }

    std::vector<Player*> bots;
    bots.reserve(group.members.size());
    bool allReady = true;
    for (uint64 key : group.members)
    {
        Fight& fight = Fights().at(key);
        Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
        if (fight.phase == Phase::Travel)
        {
            if (char const* reason = TickArrival(bot, fight, diff))
            {
                CancelGroupBench(group, fight.botName, reason);
                return;
            }
            allReady = false;
            continue;
        }
        fight.phaseMs += diff;
        char const* reason = !AtSlot(bot, fight) ? "bot-left-the-arena"
            : !bot->IsAlive() ? "dead"
            : bot->IsInCombat() ? "in-combat"
            : TakenByOtherPlayer(bot, ObjectGuid::Empty) ? "player-bot"
            : run::BotInLiveRun(bot) ? "in-a-run"
            : bot->GetGroup() || bot->GetGroupInvite() ? "grouped-or-invited" : nullptr;
        if (reason)
        {
            CancelGroupBench(group, fight.botName, reason);
            return;
        }
        allReady &= fight.phaseMs >= kReadyMs;
        bots.push_back(bot);
    }
    if (!allReady)
        return;

    if (Player* refused = OpenBenchParty(group, bots))
    {
        CancelGroupBench(group, refused->GetName(), "cannot-form-party");
        return;
    }
    Fight& first = Fights().at(group.members.front());
    if (!Spawn(bots.front(), first))
    {
        CancelGroupBench(group, first.botName, "no-spawn");
        return;
    }
    group.dummy = first.spawns.front();
    ReportArena(group.requester, "[BENCH] group start bots=" + std::to_string(bots.size()) +
        " slot=" + std::to_string(group.slot) + " secs=" + std::to_string(first.durationMs / 1000));
    for (std::size_t i = 0; i < bots.size(); ++i)
    {
        Fight& fight = Fights().at(group.members[i]);
        fight.spawns.assign(1, group.dummy);
        fight.mobLevel = first.mobLevel;
        fight.mobArmor = first.mobArmor;
        PrepareAtSlot(bots[i]);
        fight.phase = Phase::Fight;
    }
    for (std::size_t i = 0; i < bots.size(); ++i)
        BeginBench(bots[i], Fights().at(group.members[i]));
    g_groupStaging.store(false, std::memory_order_relaxed);
}

bool HandleGroupBench(ChatHandler* handler, Args const& parsed)
{
    WorldSession* session = handler->GetSession();
    if (session && session->GetSecurity() < SEC_ADMINISTRATOR)
        return Refuse(handler, "group", "admin-only");
    GroupBench& group = GroupBenchState();
    if (group.slot >= 0)
        return Refuse(handler, "group", "busy");

    std::vector<Player*> bots;
    for (std::string const& name : parsed.groupBots)
    {
        std::string refusal;
        Player* bot = ResolveBot(name, refusal);
        if (!bot)
            return Refuse(handler, name, refusal);
        if (char const* reason = CheckGroupMember(bot, bots.empty() ? nullptr : bots.front()))
            return Refuse(handler, name, reason);
        if (std::find(bots.begin(), bots.end(), bot) != bots.end())
            return Refuse(handler, name, "duplicate-bot");
        bots.push_back(bot);
    }

    Fight fight;
    CreatureTemplate const* tmpl = nullptr;
    if (!FindDummyTemplate(fight.entry, tmpl))
        return Refuse(handler, "group", "no-creature");
    int const slot = FreeSlot();
    if (slot < 0)
        return Refuse(handler, "group", "no-slot");
    fight.requesterGuid = session && session->GetPlayer() ? session->GetPlayer()->GetGUID() : ObjectGuid::Empty;
    fight.mobName = NameWithUnderscores(tmpl->Name);
    fight.levelWanted = parsed.level;
    fight.dummy = true;
    fight.groupBench = true;
    fight.durationMs = parsed.seconds * 1000u;
    group.slot = slot;
    group.requester = fight.requesterGuid;
    g_groupStaging.store(true, std::memory_order_relaxed);
    for (Player* bot : bots)
    {
        uint64 const key = bot->GetGUID().GetCounter();
        if (!MoveToSlot(bot, Fight(fight), slot))
        {
            group.cancelling = true;
            ReturnCancelledMembers(group, 0);
            return Refuse(handler, bot->GetName(), "teleport-refused");
        }
        group.members.push_back(key);
    }
    return Say(handler, "queued group bots=" + std::to_string(bots.size()) + " slot=" + std::to_string(slot));
}

void StartNextAll()
{
    AllRun& run = AllState();
    if (!run.active || run.waiting)
        return;
    while (run.next < run.slots.size())
    {
        spellcheck::AllSlot const choice = run.slots[run.next++];
        ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(choice.guid);
        Player* bot = BotMgr::Instance().FindBot(guid);
        if (!bot)
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, "bot-gone"));
            continue;
        }
        if (run::BotInLiveRun(bot))
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, "in-a-run"));
            continue;
        }
        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(bot);
        if (!ai || !BotMgr::Instance().IsFreePoolBot(guid) || TakenByOtherPlayer(bot, run.requester))
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, "player-bot"));
            continue;
        }
        Fight fight;
        CreatureTemplate const* tmpl = nullptr;
        if (!FindDummyTemplate(fight.entry, tmpl))
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, "no-creature"));
            continue;
        }
        spellcheck::Args args;
        args.ok = true;
        args.bot = bot->GetName();
        args.casts = run.casts;
        fight.check = spellcheck::Open(bot, args, run.requester);
        if (!fight.check)
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, "no-spell"));
            continue;
        }
        fight.mobName = NameWithUnderscores(tmpl->Name);
        fight.levelWanted = bench::kDefaultLevel;
        fight.dummy = true;
        fight.requesterGuid = run.requester;
        fight.durationMs = kSpellCheckMaxMs;
        fight.allRun = true;
        int slot = -1;
        char const* why = nullptr;
        if (!LaunchFight(bot, std::move(fight), slot, why))
        {
            ReportArena(run.requester, spellcheck::ClassSkipLine(choice.className, why ? why : "refused"));
            continue;
        }
        run.waiting = true;
        TC_LOG_INFO("tortoisebots", "spellcheck all bot={} class={} slot={}", bot->GetName(), choice.className, slot);
        return;
    }
    run.active = false;
    run.waiting = false;
    for (std::string const& line : spellcheck::AllDoneLines(run.totals))
        ReportArena(run.requester, line);
}
} // namespace

bool HandleArena(ChatHandler* handler, Trinity::ChatCommands::Tail tail)
{
    Words const args = Split(tail);
    Args const parsed = ParseArgs(args.w);
    if (!parsed.ok || (!parsed.dummy && parsed.level > MAX_LEVEL))
    {
        if (parsed.error[0] && std::string_view(parsed.error) != "usage")
            return Refuse(handler, parsed.bot, parsed.error);
        return Say(handler, "usage: .tb arena <bot> <creature entry> [count 1-5] [level=<n>] | "
            ".tb arena <bot> dummy [seconds=60] [level=63] [fightback=0|1] | "
            ".tb arena group <bot>[,<bot>...] dummy [seconds]");
    }
    if (!parsed.groupBots.empty())
        return HandleGroupBench(handler, parsed);

    std::string refusal;
    Player* bot = ResolveBot(parsed.bot, refusal);
    if (!bot)
        return Refuse(handler, parsed.bot, refusal);

    uint32 entry = parsed.entry;
    CreatureTemplate const* tmpl = nullptr;
    if (parsed.dummy)
        FindDummyTemplate(entry, tmpl);
    else
        tmpl = sObjectMgr->GetCreatureTemplate(entry);

    if (!tmpl)
        return Refuse(handler, bot->GetName(), "no-creature");
    Fight fight;
    fight.entry = entry;
    fight.mobName = NameWithUnderscores(tmpl->Name);
    fight.count = parsed.count;
    fight.levelWanted = parsed.level;
    fight.dummy = parsed.dummy;
    fight.fightBack = parsed.fightBack;
    fight.durationMs = parsed.seconds * 1000u;
    int slot = -1;
    if (!Launch(handler, bot, std::move(fight), slot))
        return true;
    if (parsed.dummy)
        return Say(handler, "started bot=" + bot->GetName() + " mode=dummy seconds=" + std::to_string(parsed.seconds) +
            " level=" + std::to_string(parsed.level) + " slot=" + std::to_string(slot));
    return Say(handler, "started bot=" + bot->GetName() + " slot=" + std::to_string(slot));
}

bool HandleSpellCheck(ChatHandler* handler, Trinity::ChatCommands::Tail tail)
{
    Words const words = Split(tail);
    spellcheck::Args const args = spellcheck::ParseArgs(words.w);
    if (!args.ok)
        return Say(handler, "usage: .tb spellcheck <bot> [spell] [casts=5] | .tb spellcheck all [casts=5] | .tb spellcheck <bot> export [spell]");

    if (args.all)
    {
        if (AllState().active)
            return Refuse(handler, "all", "busy");
        ObjectGuid requester;
        if (handler->GetSession() && handler->GetSession()->GetPlayer())
            requester = handler->GetSession()->GetPlayer()->GetGUID();
        std::vector<spellcheck::FreeCandidate> candidates;
        for (ObjectGuid guid : BotMgr::Instance().BotGuids())
        {
            if (!BotMgr::Instance().IsFreePoolBot(guid))
                continue;
            Player* candidate = BotMgr::Instance().FindBot(guid);
            if (!candidate || !PlayerbotAIStorage::Instance().GetAI(candidate))
                continue;
            spellcheck::FreeCandidate c;
            c.guid = guid.GetCounter();
            c.classId = candidate->GetClass();
            c.level = candidate->GetLevel();
            c.claimed = TakenByOtherPlayer(candidate, requester);
            c.ready = candidate->IsInWorld() && candidate->IsAlive() && !candidate->IsInCombat() &&
                !candidate->IsBeingTeleported() && !candidate->IsInFlight() && !run::BotInLiveRun(candidate);
            candidates.push_back(c);
        }
        std::vector<spellcheck::AllSlot> const plan = spellcheck::PlanAll(candidates);
        AllRun run;
        run.active = true;
        run.requester = requester;
        run.casts = args.casts;
        for (spellcheck::AllSlot const& choice : plan)
        {
            if (!choice.guid)
            {
                ReportArena(requester, spellcheck::ClassSkipLine(choice.className, choice.skipReason));
                continue;
            }
            run.slots.push_back(choice);
        }
        std::size_t const bots = run.slots.size();
        AllState() = std::move(run);
        Say(handler, "spellcheck all started classes=" + std::to_string(plan.size()) + " bots=" + std::to_string(bots) +
            " casts=" + std::to_string(args.casts));
        if (!bots)
        {
            AllState().active = false;
            for (std::string const& line : spellcheck::AllDoneLines(AllState().totals))
                ReportArena(requester, line);
            return true;
        }
        StartNextAll();
        return true;
    }

    std::string refusal;
    Player* bot = ResolveBot(args.bot, refusal);
    if (!bot)
        return Refuse(handler, args.bot, refusal);
    if (args.exportData)
        return Say(handler, spellcheck::Export(bot, args));         // reads spell data only: the bot stays where it is
    if (run::BotInLiveRun(bot))
        return Refuse(handler, bot->GetName(), "in-a-run");
    ObjectGuid requester;
    if (handler->GetSession() && handler->GetSession()->GetPlayer())
        requester = handler->GetSession()->GetPlayer()->GetGUID();
    // A bot that plays with somebody else is never taken.
    if (TakenByOtherPlayer(bot, requester))
        return Refuse(handler, bot->GetName(), "player-bot");

    Fight fight;
    CreatureTemplate const* tmpl = nullptr;
    if (!FindDummyTemplate(fight.entry, tmpl))
        return Refuse(handler, bot->GetName(), "no-creature");
    fight.check = spellcheck::Open(bot, args, requester);
    if (!fight.check)
        return Refuse(handler, bot->GetName(), "no-spell");
    fight.mobName = NameWithUnderscores(tmpl->Name);
    fight.levelWanted = bench::kDefaultLevel;
    fight.dummy = true;
    fight.durationMs = kSpellCheckMaxMs;
    int slot = -1;
    if (Launch(handler, bot, std::move(fight), slot))
        Say(handler, "spellcheck started bot=" + bot->GetName() + " slot=" + std::to_string(slot));
    return true;
}

void OnBotLogin(Player* bot)
{
    if (!bot)
        return;
    BotMgr const& mgr = BotMgr::Instance();
    ObjectGuid const guid = bot->GetGUID();
    LoginHomeFacts facts;
    facts.poolBot = mgr.IsFreePoolBot(guid);
    facts.mapId = bot->GetMapId();
    facts.x = bot->GetPositionX();
    facts.y = bot->GetPositionY();
    facts.hasMaster = !mgr.MasterOf(guid).IsEmpty();
    if (facts.poolBot && OnTrainingIsland(facts.mapId, facts.x, facts.y) && !facts.hasMaster)
    {
        std::lock_guard<std::mutex> lock(FightsMutex());
        facts.fightRunning = Fights().count(guid.GetCounter()) != 0;
    }
    if (!SendHomeAtLogin(facts))
        return;
    if (bot->TeleportTo(bot->m_homebind, TELE_TO_NOT_UNSUMMON_PET))
    {
        Returning()[guid.GetCounter()] = 0;
        TC_LOG_INFO("tortoisebots", "[ARENA] login home bot={} to map={} x={:.1f} y={:.1f}",
            bot->GetName(), bot->m_homebind.GetMapId(), bot->m_homebind.GetPositionX(), bot->m_homebind.GetPositionY());
    }
}

bool HoldsAi(Player* bot)
{
    bool const staging = g_groupStaging.load(std::memory_order_relaxed);
    if (!bot || (!staging && g_activeChecks.load(std::memory_order_relaxed) == 0))
        return false;
    std::lock_guard<std::mutex> lock(FightsMutex());
    auto const it = Fights().find(bot->GetGUID().GetCounter());
    return it != Fights().end() && (it->second.check || (staging && it->second.groupBench));
}

void Update(uint32 diff)
{
    for (auto it = Returning().begin(); it != Returning().end();)
    {
        it->second += diff;
        Player* bot = ObjectAccessor::FindConnectedPlayer(ObjectGuid::Create<HighGuid::Player>(it->first));
        bool const landed = bot && bot->IsInWorld() && !bot->IsBeingTeleported();
        if (landed)
            bot->ResummonPetTemporaryUnSummonedIfAny();
        if (landed || !bot || it->second >= kTravelTimeoutMs)
            it = Returning().erase(it);
        else
            ++it;
    }
    for (auto it = Fights().begin(); it != Fights().end();)
    {
        if (it->second.groupBench)
        {
            ++it;
            continue;
        }
        bool done = false;
        TickFight(it->second, diff, done);
        if (done)
        {
            std::lock_guard<std::mutex> lock(FightsMutex());
            it = Fights().erase(it);
        }
        else
            ++it;
    }
    TickGroupBench(diff);
    if (AllState().active && !AllState().waiting)
        StartNextAll();
}

void Shutdown()
{
    AllRun& run = AllState();
    run.active = false;
    run.waiting = false;
    run.slots.clear();
    GroupBench& group = GroupBenchState();
    if (!group.dummy.IsEmpty())
        FinishGroupBench(group, "server-stop");
    else if (group.slot >= 0)
        ReturnCancelledMembers(group, 0, true);
    for (auto& kv : Fights())
    {
        Fight& fight = kv.second;
        if (!fight.check)
            continue;
        Player* bot = ObjectAccessor::FindPlayer(fight.botGuid);
        spellcheck::Cleanup(*fight.check, bot);
        spellcheck::Close(*fight.check, "server-stop");
        if (bot)
            ClearDummyOrder(bot);
        for (ObjectGuid guid : fight.spawns)
            if (Creature* creature = SpawnCreature(bot, guid); creature && creature->IsAlive())
                creature->DespawnOrUnsummon();
        FreeSlot(fight.slot);
    }
    {
        std::lock_guard<std::mutex> lock(FightsMutex());
        Fights().clear();
    }
    g_activeChecks.store(0, std::memory_order_relaxed);
}

bool Holds(ObjectGuid bot)
{
    std::lock_guard<std::mutex> lock(FightsMutex());
    return Fights().count(bot.GetCounter()) != 0;
}

void OnSpellCast(Player* player, SpellInfo const* spellInfo)
{
    if (!player || !spellInfo)
        return;
    std::lock_guard<std::mutex> lock(FightsMutex());
    auto const it = Fights().find(player->GetGUID().GetCounter());
    if (it == Fights().end() || it->second.phase != Phase::Fight)
        return;
    if (it->second.dummy)
        it->second.bench.RecordCast(spellInfo->Id, TbSpellHelpers::SpellName(spellInfo), false);
    else
        ++it->second.casts[spellInfo->Id];
}

namespace
{
Fight* FindAttackingBenchLocked(Player* owner, ObjectGuid victimGuid)
{
    if (!owner)
        return nullptr;
    auto const it = Fights().find(owner->GetGUID().GetCounter());
    if (it == Fights().end())
        return nullptr;
    Fight& fight = it->second;
    return fight.dummy && fight.phase == Phase::Fight && fight.spawns.front() == victimGuid ? &fight : nullptr;
}

Fight* FindDummyFightLocked(ObjectGuid victimGuid)
{
    for (auto& kv : Fights())
    {
        Fight& f = kv.second;
        if (!f.dummy || f.phase != Phase::Fight)
            continue;
        for (ObjectGuid g : f.spawns)
            if (g == victimGuid)
                return &f;
    }
    return nullptr;
}
} // namespace

void OnHitOutcome(Unit* attacker, Unit* victim, uint32 spellId, uint8 outcome)
{
    if (g_activeBenches.load(std::memory_order_relaxed) == 0 || !victim || !attacker)
        return;
    std::lock_guard<std::mutex> lock(FightsMutex());
    Player* owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
    Fight* f = FindAttackingBenchLocked(owner, victim->GetGUID());
    if (!f)
        return;
    bool const isPet = attacker != owner;
    if (f->check)
    {
        if (!isPet)
            spellcheck::OnHit(*f->check, spellId, outcome);
        return;
    }
    bool const crit = outcome == HIT_OUTCOME_CRIT;
    bool const miss = outcome == HIT_OUTCOME_MISS || outcome == HIT_OUTCOME_DODGE || outcome == HIT_OUTCOME_PARRY ||
        outcome == HIT_OUTCOME_RESIST;
    if (!spellId)
        f->swingMiss.Roll(attacker->GetGUID(), miss);
    if (!crit && !miss)
        return;
    // A proc can miss before it ever hit or was cast, so the row may be new: it needs the spell's name.
    char const* name = spellId ? TbSpellHelpers::SpellName(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE))
        : (isPet ? "pet_melee" : "melee");
    if (crit)
        f->bench.RecordCrit(spellId, name, isPet);
    else
        f->bench.RecordMiss(spellId, name, isPet);
}

void OnDamageSpell(Unit* attacker, Unit* victim, uint32 damage, SpellInfo const* spellInfo)
{
    if (g_activeBenches.load(std::memory_order_relaxed) == 0 || !victim || !attacker)
        return;
    std::lock_guard<std::mutex> lock(FightsMutex());
    Player* owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
    Fight* f = FindAttackingBenchLocked(owner, victim->GetGUID());
    if (!f)
        return;
    bool const isPet = attacker != owner;
    uint32 const spellId = spellInfo ? spellInfo->Id : 0;
    char const* name = spellInfo ? TbSpellHelpers::SpellName(spellInfo) : (isPet ? "pet_melee" : "melee");
    if (f->check && !isPet)
        spellcheck::OnDamage(*f->check, owner, spellId, damage);
    // A missed swing arrives here with 0 damage and is no hit. It is still marked as seen below, so OnDamage does not count it either.
    if (spellInfo || !f->swingMiss.Take(attacker->GetGUID(), damage))
        f->bench.RecordDamage(spellId, name, damage, isPet, false);
    f->pendingSpellDmg = PendingSpellDmg{ attacker->GetGUID(), damage, true };
}

void OnHealOutcome(Unit* healer, Unit* target, uint32 spellId, uint32 raw, uint32 /*effective*/)
{
    if (g_activeChecks.load(std::memory_order_relaxed) == 0 || !healer || !target)
        return;
    std::lock_guard<std::mutex> lock(FightsMutex());
    Player* owner = healer->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (!owner || target != owner)
        return;
    auto const it = Fights().find(owner->GetGUID().GetCounter());
    if (it == Fights().end() || it->second.phase != Phase::Fight || !it->second.check)
        return;
    spellcheck::OnHeal(*it->second.check, spellId, raw);
}

void OnDamage(Unit* attacker, Unit* victim, uint32& damage)
{
    if (g_activeBenches.load(std::memory_order_relaxed) == 0 || !victim)
        return;
    {
        std::lock_guard<std::mutex> lock(FightsMutex());
        if (!FindDummyFightLocked(victim->GetGUID()))
            return;
        if (attacker)
        {
            Player* owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (Fight* f = FindAttackingBenchLocked(owner, victim->GetGUID()))
            {
                bool const consumedSpell = f->pendingSpellDmg.valid &&
                    f->pendingSpellDmg.attackerGuid == attacker->GetGUID() &&
                    f->pendingSpellDmg.damage == damage;
                if (consumedSpell)
                    f->pendingSpellDmg.valid = false;
                else
                    f->bench.RecordDamage(0, attacker != owner ? "pet_melee" : "melee", damage, attacker != owner, false);
            }
        }
    }
    bench::UnkillableHitResult const guard = bench::ResolveUnkillableHit(
        uint64(victim->GetHealth()), uint64(victim->GetMaxHealth()), damage);
    if (guard.setHealth)
        victim->SetHealth(guard.newHealth);
    damage = guard.clampedDamage;
}
} // namespace arena
} // namespace TortoiseBots

#else

#include "host/TbH3.h"

namespace TortoiseBots
{
namespace arena
{
bool HandleArena(ChatHandler* handler, Trinity::ChatCommands::Tail args)
{
    return h3::NotBuilt(handler, args, "arena");
}

bool HandleSpellCheck(ChatHandler* handler, Trinity::ChatCommands::Tail args)
{
    return h3::NotBuilt(handler, args, "spellcheck");
}

bool HoldsAi(Player* /*bot*/) { return false; }

void OnBotLogin(Player* /*bot*/) { }

void Shutdown() { }

void Update(uint32 /*diff*/) { }

bool Holds(ObjectGuid /*bot*/) { return false; }

void OnSpellCast(Player* /*player*/, SpellInfo const* /*spellInfo*/) { }

void OnHitOutcome(Unit* /*attacker*/, Unit* /*victim*/, uint32 /*spellId*/, uint8 /*outcome*/) { }

void OnDamageSpell(Unit* /*attacker*/, Unit* /*victim*/, uint32 /*damage*/, SpellInfo const* /*spellInfo*/) { }

void OnHealOutcome(Unit* /*healer*/, Unit* /*target*/, uint32 /*spellId*/, uint32 /*raw*/, uint32 /*effective*/) { }

void OnDamage(Unit* /*attacker*/, Unit* /*victim*/, uint32& /*damage*/) { }
} // namespace arena
} // namespace TortoiseBots

#endif
