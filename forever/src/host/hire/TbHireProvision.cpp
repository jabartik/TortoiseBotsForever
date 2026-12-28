// A <Mercenary Hire> companion on ForeverCore (issue #298): the gates, the fee, a new character on a
// hire account, its deferred level/spec/gear provisioning, the login bound to the hirer and the party
// intro. Contract: forever/src/host/hire/TbHire.h; decisions: TbHireProvisionPure.h.
//
// Creation is asynchronous (BotMgr::CreateCharacter commits the character on a later tick), so Hire()
// only asks for the character and Update() finishes the job: confirm the row, write the ledger, charge,
// log in, provision, group. Every failure on that road undoes the hire and returns the fee.
#include "host/TbCoreGlue.h"
#include "ai/playerbot/policy/world/ForeverRacePairs.h"
#include "host/hire/TbHire.h"
#include "host/hire/TbHireProvision.h"
#include "host/hire/TbHireProvisionPure.h"
#include "host/hire/TbHireAccessPure.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1


#include "host/hire/TbHireAccounts.h"   // P1: a hire account with room for one more character
#include "host/TbFieldKit.h"
#include "host/TbBackpackSlots.h"
#include "host/TbPoolBags.h"
#include "host/gear/TbGearGen.h"
#include "host/gear/TbGearMode.h"
#include "host/TbTalents.h"

#include "runtime/HireLifecycle.h"
#include "runtime/ReplacedGear.h"
#include "runtime/policy/hire/HirePvpPolicy.h"
#include "runtime/policy/infra/CharacterCreationPolicy.h"
#include "runtime/PlayerbotAIStorage.h"
#include "runtime/BotNameService.h"

#include "host/TbAddonChannel.h"
#include "host/TbAddonInfoPure.h"
#include "host/TbHostTransport.h"
#include "runtime/policy/hire/HireIntroPolicy.h"
#include "runtime/policy/movement/TransportFollowPolicy.h"

#include "TbBotMgr.h"

#include "CharacterCache.h"
#include "Chat.h"
#include "ChatPackets.h"
#include "DB2Stores.h"
#include "DatabaseEnv.h"
#include "Bag.h"
#include "Group.h"
#include "Log.h"
#include "Mail.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Map.h"
#include "Player.h"
#include "SpellMgr.h"
#include "Util.h"
#include "World.h"
#include "WorldSession.h"

#include "playerbot/AiFactory.h"
#include "playerbot/ChatHelper.h"
#include "playerbot/PlayerbotAIConfig.h"

#include <cmath>
#include <cstdint>
#include <ctime>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace hire
{
namespace
{

// Straight to the core logger: the compat shim above replaces the legacy `sLog` the TC_LOG_ macros expand, so they do
// not compile in a file that includes it.
template <typename... Args>
void LogAt(char const* logger, LogLevel level, fmt::format_string<Args...> message, Args&&... args)
{
    Log::instance()->OutMessage(logger, level, message, std::forward<Args>(args)...);
}

// How long a mustering hire may take before it is undone. Creation and login both run on the world
// tick; two minutes covers a slow character commit and a busy login queue without pinning a slot.
constexpr time_t kPendingTimeoutSec = 120;
// #577: a landing this far off the hirer's level is not a place beside it (a close point over a lift shaft resolves to the
// floor below, a docking ledge to the water): land on the hirer's own spot instead.
constexpr float kHireLandingLevelBandYd = 2.5f;
constexpr uint32_t kUpdateStepMs = 250;
constexpr uint32_t kProvisionPerStep = 2;

// The intro prints the pending role through ai::ChatHelper::formatRole, so the
// two role tables must keep the same bits.
static_assert(kHireRoleTank == ai::BOT_ROLE_TANK && kHireRoleHealer == ai::BOT_ROLE_HEALER &&
    kHireRoleDps == ai::BOT_ROLE_DPS, "HireSpecPolicy role bits must match ai::BotRoles");

struct Pending
{
    ObjectGuid master;
    uint32_t ownerAccountId = 0;      // the hirer's game account, the ledger's owner
    uint32_t characterAccountId = 0;  // the hire account P1 made
    std::string name;
    uint8_t classId = 0;
    uint8_t race = 0;
    uint8_t gender = 0;
    uint8_t role = 0;
    int specIndex = -1;
    int specTab = -1;
    bool roleGiven = false;   // a role word or a raid slot: the role's tree is picked at creation (RoleHireSpecIndex)
    uint8_t gearTier = 0;
    uint8_t level = 1;
    bool raidSlot = false;
    uint32_t raidMap = 0;     // the raid of the job this hire is from; 0: none named
    uint32_t raidBatch = 0;   // that job's id
    bool batchStopped = false; // that job stopped before this hire was charged: the character is removed, nothing is said
    uint32_t cost = 0;
    ObjectGuid botGuid;
    bool claimed = false;
    bool charged = false;
    bool provisioned = false;
    bool portalOpened = false;
    bool loginStarted = false;
    uint32_t portalElapsedMs = 0;
    uint32_t portalMapId = 0;
    float portalX = 0.0f;
    float portalY = 0.0f;
    float portalZ = 0.0f;
    time_t started = 0;
    // What the core asks at instance entry and the hirer holds: read when the hirer is charged, given at provisioning.
    std::set<uint32_t> grantItems;
    std::set<uint32_t> grantQuests;
};

constexpr uint32_t kSummonPortalEntry = 179944; // Meeting Stone Summoning Portal
constexpr uint32_t kSummonPortalDelayMs = 5000;

std::vector<Pending> g_pending;
uint32_t g_elapsedMs = 0;

HireFeeConfig FeeConfig()
{
    HireFeeConfig config;
    config.cost.baseCopper = sPlayerbotAIConfig.hireBaseCostCopper;
    config.cost.mult2 = sPlayerbotAIConfig.hirePartyMult2;
    config.cost.mult3 = sPlayerbotAIConfig.hirePartyMult3;
    config.cost.mult4 = sPlayerbotAIConfig.hirePartyMult4;
    config.cost.raidFlatCopper = sPlayerbotAIConfig.hireRaidFlatCostCopper;
    for (uint8_t tier = 0; tier <= kHireGearTierMax; ++tier)
        config.tierMult[tier] = sPlayerbotAIConfig.hireGearTierCostMult[tier];
    return config;
}

bool IsGm(Player const* player)
{
    return player && player->GetSession() && player->GetSession()->GetSecurity() >= SEC_GAMEMASTER;
}

int SecurityOf(Player const* player)
{
    return player && player->GetSession() ? static_cast<int>(player->GetSession()->GetSecurity()) : 0;
}

// Live hires of this master plus the ones still mustering (they hold a slot before they are in world).
uint32_t ActiveHires(ObjectGuid master)
{
    uint32_t count = 0;
    for (ObjectGuid const& guid : BotMgr::Instance().BotGuids())
        if (BotMgr::Instance().MasterOf(guid) == master && HireLifecycle::Instance().IsHired(guid))
            ++count;
    for (Pending const& pending : g_pending)
        if (pending.master == master && (pending.botGuid.IsEmpty() || !BotMgr::Instance().IsBot(pending.botGuid)))
            ++count;
    return count;
}

std::string MoneyText(uint32_t copper)
{
    uint32_t const gold = copper / 10000;
    uint32_t const silver = (copper % 10000) / 100;
    uint32_t const rest = copper % 100;
    std::string text;
    if (gold)
        text += std::to_string(gold) + "g ";
    if (silver || gold)
        text += std::to_string(silver) + "s ";
    text += std::to_string(rest) + "c";
    return text;
}

bool CrossFactionHireEnabled()
{
    return sPlayerbotAIConfig.hireCrossFactionNeutralInns &&
        sWorld->getBoolConfig(CONFIG_ALLOW_TWO_SIDE_INTERACTION_GROUP);
}

void Notify(ObjectGuid master, std::string const& text)
{
    Player* player = ObjectAccessor::FindPlayer(master);
    if (player && player->GetSession() && player->IsInWorld())
        ChatHandler(player->GetSession()).SendSysMessage(text);
}

// The module's own freshly created character, before any ledger row exists: deleting it is the only
// road back. The account is the one the character was made on, so nothing else can be hit.
void DeleteUnclaimed(ObjectGuid guid, uint32_t accountId)
{
    if (guid.IsEmpty() || !accountId)
        return;
    Player::DeleteFromDB(guid, accountId, true, true);
    gear::ForgetGearMode(guid.GetCounter());
    LogAt("tortoisebots", LOG_LEVEL_INFO, "hire: unclaimed companion {} on account {} removed", guid.ToString(), accountId);
}

void Refund(Pending const& pending)
{
    if (!pending.charged || !pending.cost)
        return;
    Player* hirer = ObjectAccessor::FindPlayer(pending.master);
    if (hirer && hirer->IsInWorld() && hirer->GetSession())
    {
        hirer->ModifyMoney(int64_t(pending.cost));
        hirer->SaveToDB();
        return;
    }
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    MailDraft("Your hire fee", "The hire of " + pending.name + " did not complete. Your fee is returned.")
        .AddMoney(pending.cost)
        .SendMailTo(trans, MailReceiver(pending.master.GetCounter()), MailSender(MAIL_NORMAL, 0, MAIL_STATIONERY_GM));
    CharacterDatabase.CommitTransaction(trans);
}

// Undo a hire that cannot finish: dismiss the ledger-owned hire (its deletion is the lifecycle's, with
// the three guards), or delete the unclaimed character directly; refund once.
void Abort(Pending& pending, std::string const& why)
{
    LogAt("tortoisebots", LOG_LEVEL_INFO, "hire: {} of {} aborted: {}", pending.name,
        pending.master.ToString(), why);
    if (DecideHireRollback(pending.claimed) == HireRollback::RefundAndDismiss)
        HireLifecycle::Instance().DismissForRefund(pending.botGuid, "the hire could not be provisioned");
    else
        DeleteUnclaimed(pending.botGuid, pending.characterAccountId);
    Refund(pending);
    Notify(pending.master, "Your hire of " + pending.name + " could not be completed: " + why + "." +
        (pending.charged ? " Your fee was returned." : " No gold was taken."));
}

// The attunement half of the core's access row for this map and difficulty; all zero when nothing is asked. With
// Instance.IgnoreAttunement the core reads no item or quest, only the leader's achievement.
AccessNeed NeedFor(uint32 mapId, Difficulty difficulty)
{
    AccessNeed need;
    AccessRequirement const* const row = sObjectMgr->GetAccessRequirement(mapId, difficulty);
    if (!row)
        return need;
    if (!sWorld->getBoolConfig(CONFIG_INSTANCE_IGNORE_ATTUNEMENT))
    {
        need.item = row->item;
        need.item2 = row->item2;
        need.questAlliance = row->quest_A;
        need.questHorde = row->quest_H;
    }
    need.achievement = row->achievement;
    return need;
}

// What the hirer holds of it, judged as the core judges an entry: a game master passes, the achievement is the group
// leader's.
AccessHeld HeldBy(Player* hirer, AccessNeed const& need)
{
    AccessHeld held;
    if (hirer->IsGameMaster())
    {
        held.item = held.item2 = held.quest = held.achievement = true;
        return held;
    }
    held.item = need.item && hirer->HasItemCount(need.item);
    held.item2 = need.item2 && hirer->HasItemCount(need.item2);
    uint32 const quest = need.TeamQuest(hirer->GetTeam() == ALLIANCE);
    held.quest = !quest || hirer->GetQuestRewardStatus(quest);
    Group const* const group = hirer->GetGroup();
    Player* const leader = group && group->GetLeaderGUID() != hirer->GetGUID()
        ? ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : hirer;
    held.achievement = !need.achievement || (leader && leader->HasAchieved(need.achievement));
    return held;
}

// Every entry row of the realm's own maps the hirer meets: the companion gets the same key item and its team's quest.
void CollectCompanionAccess(Player* hirer, Pending& pending)
{
    bool const alliance = Player::TeamForRace(pending.race) == ALLIANCE;
    for (MapDifficultyEntry const* row : sMapDifficultyStore)
    {
        MapEntry const* const map = sMapStore.LookupEntry(row->MapID);
        if (!map || map->Expansion() != 0)
            continue;
        AccessNeed const need = NeedFor(row->MapID, Difficulty(row->DifficultyID));
        CompanionGrant const grant = GrantFor(need, HeldBy(hirer, need), alliance);
        if (grant.item)
            pending.grantItems.insert(grant.item);
        if (grant.quest)
            pending.grantQuests.insert(grant.quest);
    }
}

// False when the companion does not hold everything afterwards (no room for a key item): the hire is then undone.
bool GrantCompanionAccess(Player* bot, Pending const& pending)
{
    for (uint32_t const quest : pending.grantQuests)
    {
        if (!bot->GetQuestRewardStatus(quest))
            bot->SetRewardedQuest(quest);
        if (!bot->GetQuestRewardStatus(quest))
            return false;
    }
    for (uint32_t const item : pending.grantItems)
        if (!bot->HasItemCount(item) && (!bot->AddItem(item, 1) || !bot->HasItemCount(item)))
        {
            LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: entry item {} could not be given to {}", item, bot->GetName());
            return false;
        }
    return true;
}

bool Provision(Player* bot, Pending const& pending)
{
    if (bot->GetLevel() != pending.level)
    {
        if (pending.level > bot->GetLevel())
            bot->GiveLevel(pending.level);
        else
        {
            bot->SetLevel(pending.level);
            bot->InitStatsForLevel(false);
        }
    }
    bot->SetXP(0);
    // The forced tab (or the role tree) was stored before the login, so the level's own talent sync already spent the
    // points on it; this pass is the idempotent catch-up.
    talents::Sync(bot, "hire");
    // Bags first, at the level just set: the kit, the gear and the field kit then find the slots (#1314). With
    // AiPlayerbot.HireBagsByLevel on they are given once, into empty bag slots only; with it off this is the ordinary bag
    // upkeep, called here because the level's own pass waits for the bot's next think and would come after the kit.
    poolbags::Sync(bot, "hire");
    std::string const specArg = GearSpecWord(bot->GetClass(), pending.specTab, pending.role);
    // A just-created character has no player history behind it: the outfit it arrived in and the levelled kit this
    // pass generates are both throwaway, so the tier kit below does not file them in its bags.
    TortoiseBots::ThrowawayGearScope throwawayGear(bot, true);
    gear::VarietyContext const variety{ sPlayerbotAIConfig.variedCompanionGear, 0, false };
    // The pool pass fills only the slots the kit leaves alone: a slot the kit covers belongs to the kit, and filling it
    // first would leave the levelled piece in the bags with the kit's copy equipped over it.
    uint32 const poolSlots = pending.gearTier > 0
        ? TierKitPoolFillMask(bot, pending.gearTier, pending.specIndex, 0)
        : gear::kGearAllSlots;
    if (poolSlots)
        gear::SetGearForTarget(bot, specArg, pending.level, -1, variety, poolSlots);
    if (pending.gearTier > 0 && !EquipTierSet(bot, pending.gearTier, pending.specIndex, variety))
        LogAt("tortoisebots", LOG_LEVEL_INFO, "hire: no tier {} set for {} ({}); the levelled kit stays",
            pending.gearTier, bot->GetName(), specArg.empty() ? "auto" : specArg);
    gear::RememberGearMode(bot->GetGUID().GetCounter(), GearMode{ pending.gearTier, 0 });
    // A hunter's last bag slot takes the quiver or pouch for the weapon the gear just gave him (#1314).
    if (sPlayerbotAIConfig.hireBagsByLevel)
        poolbags::Sync(bot, "hire-ammo");
    // Field kit after the kit and the tier set: a bag slot the gear pass filled is not taken by a stack, and the
    // reagent/potion/food/bandage/thrown grants are the ones the hourly sweep re-runs.
    fieldkit::Stock(bot);
    if (!GrantCompanionAccess(bot, pending))
        return false;   // before the bind: the key item is as unsellable to the hirer as the rest
    poolbags::BindHireInventory(bot);   // everything it holds came from us: bound, whatever the bag key says
    HireLifecycle::Instance().SetStartMoney(bot->GetGUID(), bot->GetMoney());   // never handed back in a trade
    bot->SetFullHealth();
    if (bot->GetMaxPower(POWER_MANA) > 0)
        bot->SetFullPower(POWER_MANA);
    bot->SaveToDB();
    return true;
}

void SendParty(Group* group, Player* speaker, std::string const& text)
{
    WorldPackets::Chat::Chat packet;
    packet.Initialize(CHAT_MSG_PARTY, LANG_UNIVERSAL, speaker, nullptr, text);
    group->BroadcastPacket(packet.Write(), true);
}

// What the hire is: the live spec and its three talent-point counts. The
// pending entry is dropped as soon as this returns, so the intro posts once.
void SendIntro(Player* bot, Pending const& pending)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;
    uint8_t const role = pending.role ? pending.role : DefaultRoleForClass(bot->GetClass());
    auto const tabs = AiFactory::GetPlayerSpecTabs(bot);
    SendParty(group, bot, ComposeHireSpecLine(ai::ChatHelper::specName(bot),
        ai::ChatHelper::formatClass(bot->GetClass()),
        ai::ChatHelper::formatRole(static_cast<ai::BotRoles>(role)),
        tabs.at(0), tabs.at(1), tabs.at(2)));
}

// One step of a mustering hire. True when the entry is finished (joined or aborted).
bool StepCreate(Pending& pending)
{
    if (BotMgr::Instance().CreationInFlight(pending.name))
        return false;

    ObjectGuid const guid = sCharacterCache->GetCharacterGuidByName(pending.name);
    if (guid.IsEmpty())
    {
        // The character commit failed: nothing was charged yet.
        LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: the character {} was never created on account {}",
            pending.name, pending.characterAccountId);
        Notify(pending.master, "Your companion could not be created. No gold was taken.");
        return true;
    }
    uint32_t const accountId = sCharacterCache->GetCharacterAccountIdByGuid(guid);
    if (accountId != pending.characterAccountId)
    {
        LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: {} exists on account {} instead of the hire account {}; not touched",
            pending.name, accountId, pending.characterAccountId);
        Notify(pending.master, "Your companion could not be created. No gold was taken.");
        return true;
    }
    pending.botGuid = guid;

    if (pending.batchStopped)
    {
        DeleteUnclaimed(guid, pending.characterAccountId);
        return true;
    }

    Player* hirer = ObjectAccessor::FindPlayer(pending.master);
    if (!hirer || !hirer->IsInWorld())
        return false;   // wait for the hirer (the timeout undoes the hire)
    // A raid job hires for minutes: the hirer may have banked the key item or changed since it was accepted.
    if (pending.raidMap)
    {
        std::string const refusal = AttunementRefusal(hirer, pending.raidMap);
        if (!refusal.empty())
        {
            uint32_t tanks = 0, healers = 0, dps = 0;
            uint64_t fee = 0;
            for (Pending& other : g_pending)
                if (other.raidBatch == pending.raidBatch && !other.claimed && !other.batchStopped)
                {
                    other.batchStopped = true;
                    if (other.role == kHireRoleTank)
                        ++tanks;
                    else if (other.role == kHireRoleHealer)
                        ++healers;
                    else
                        ++dps;
                    fee += other.cost;
                }
            DeleteUnclaimed(guid, pending.characterAccountId);
            std::string const why = refusal + " No further companion of this raid hire is made or charged.";
            if (!StopRaidBatch(pending.raidBatch, why, tanks, healers, dps, fee))
                Notify(pending.master, "TortoiseBots: hire raid: stopped: " + why);
            return true;
        }
    }
    if (pending.cost && hirer->GetMoney() < pending.cost)
    {
        DeleteUnclaimed(guid, pending.characterAccountId);
        Notify(pending.master, "You cannot afford that companion (" + MoneyText(pending.cost) + ").");
        return true;
    }
    if (!HireLifecycle::Instance().Claim(guid, pending.master, pending.ownerAccountId, pending.characterAccountId))
    {
        DeleteUnclaimed(guid, pending.characterAccountId);
        Notify(pending.master, "Could not record your hire. No gold was taken.");
        return true;
    }
    pending.claimed = true;
    HireLifecycle::Instance().SetGearTier(guid, pending.gearTier);

    // The brain the login builds reads the forced role and spec tab from the store; the hire's role is the bot's own (the
    // lasting role the talent build reads).
    PlayerbotAIStorage::Instance().SetPlayerForcedRole(guid, pending.role);
    PlayerbotAIStorage::Instance().SetPlayerLastingRole(guid, pending.role);
    if (pending.specTab >= 0)
        PlayerbotAIStorage::Instance().SetPlayerForcedSpecTab(guid, static_cast<int8>(pending.specTab));
    // A role with no spec: the role's tree, picked by the guid among the class's rows for that role. It is the talent sync's
    // starting tree, not a forced spec tab: the sync spends into it until a point sits there (whichever sync spends first, the
    // level-up, the hire's own pass or `.bot talents`), and the kit never reads it, so a later role write (`.tb role`, a run's
    // named tank, the LFG fill) still moves the kit. The row also names the gear below.
    else if (pending.roleGiven)
    {
        int const row = RoleHireSpecIndex(pending.classId, pending.role, static_cast<uint32_t>(guid.GetCounter()));
        int const tab = SpecTabForIndex(pending.classId, row);
        if (tab >= 0)
        {
            pending.specIndex = row;
            pending.specTab = tab;
            talents::SetRoleTree(guid.GetCounter(), tab);
        }
    }

    CollectCompanionAccess(hirer, pending);
    // Charged only now, with the character confirmed and the ledger written.
    if (pending.cost)
    {
        hirer->ModifyMoney(-int64_t(pending.cost));
        hirer->SaveToDB();
        pending.charged = true;
    }
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    hirer->GetClosePoint(px, py, pz, 1.5f);
    float const facing = Position::NormalizeOrientation(std::atan2(hirer->GetPositionY() - py, hirer->GetPositionX() - px));
    hirer->SummonGameObject(kSummonPortalEntry, Position(px, py, pz, facing),
        QuaternionData::fromEulerAnglesZYX(facing, 0.0f, 0.0f), Seconds(6), GO_SUMMON_TIMED_DESPAWN);
    pending.portalOpened = true;
    pending.portalElapsedMs = 0;
    pending.portalMapId = hirer->GetMapId();
    pending.portalX = px;
    pending.portalY = py;
    pending.portalZ = pz;
    return false;
}

// A hire appears where it was hired: beside the hirer, whether that is at a recruiter or out in the world (the authors' intent).
// The character itself is created at its race's start like any new character (BotMgr::CreateCharacter), so it is moved here as
// soon as it is in the world and in the hirer's party. Without this the hire relied on the open-world catch-up in
// BotMgr::Think, which on the same continent waits for 10 s out of line of sight; the core's line of sight sees only loaded
// buildings, never terrain, so a hire made in Dun Morogh for a player in Westfall was "in sight" and walked the whole way.
// This placement must always happen, so it is a plain core teleport with none of the module's own rules (combat, death,
// instance entry, cooldown, landing-spot search). True once the bot stands on the hirer's map (the same instance) within
// 30 yd of it; until then every step sends the teleport again unless one is already under way, because a started teleport can
// still be turned away on arrival.
bool PlaceBesideHirer(Player* bot, Player* master, Pending const& pending)
{
    if (!bot->IsInWorld() || !master->IsInWorld())
        return false;
    // #577 item 4: "beside" is the master's map, within 30 yd AND on its level. The 30 yd radius alone called a hire 5 yd
    // below the master (on a lift landing under the deck) placed, so a started placement was never retried.
    bool const beside = ai::TransportFollowPolicy::BesideHirer(bot->GetMap() == master->GetMap(),
        bot->GetExactDist2d(master), bot->GetPositionZ() - master->GetPositionZ());
    if (beside)
        return true;
    if (bot->IsBeingTeleported() || master->IsBeingTeleported())
        return false;

    // #577 item 3: a hirer riding a moving platform has no walkable ground beside it. A plain teleport lands the hire on a
    // deck the navmesh does not know (or in the shaft) at whatever offset the platform moved during the port. Make it a
    // passenger where it stands when it is already on that deck; a bot teleported to the hirer's own deck point boards on
    // the next step. A vehicle seat has no deck: wait for the hirer to step off.
    if (TransportBase* const deck = master->GetTransport())
    {
        if (WorldObject* const platform = tbhost::ride::PlatformObjectOf(master))
        {
            if (bot->GetTransport() == deck || tbhost::ride::AttachPassengerOnDeck(bot, platform))
                return true;
        }
        else
        {
            LogAt("tortoisebots", LOG_LEVEL_INFO, "hire: {} waits: {} rides a vehicle seat (no deck)", bot->GetName(),
                master->GetName());
            return false;
        }
    }
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (pending.portalOpened && master->GetMapId() == pending.portalMapId
        && master->GetExactDist2d(pending.portalX, pending.portalY) <= 25.0f)
    {
        x = pending.portalX;
        y = pending.portalY;
        z = pending.portalZ;
    }
    else
        master->GetClosePoint(x, y, z, bot->GetCombatReach());
    if (std::fabs(z - master->GetPositionZ()) > kHireLandingLevelBandYd)
    {
        // The point fell off the hirer's level: a beam or a portal Go over a lift shaft resolves to the floor below (the
        // frozen hires at z 79.85/80.51 while the hirer stood at 85.4), so land on the hirer's own spot, which it stands on.
        x = master->GetPositionX();
        y = master->GetPositionY();
        z = master->GetPositionZ();
    }
    float const facing = Position::NormalizeOrientation(std::atan2(master->GetPositionY() - y, master->GetPositionX() - x));
    WorldLocation const landing(master->GetMapId(), x, y, z, facing);
    bool const started = master->GetMap()->Instanceable()
        ? bot->TeleportTo(landing, TELE_TO_NONE, master->GetInstanceId())
        : bot->TeleportTo(landing, TELE_TO_NONE);
    LogAt("tortoisebots", LOG_LEVEL_INFO, "hire: {} {} beside {} (map {} {:.1f},{:.1f},{:.1f})", bot->GetName(),
        started ? "teleported" : "refused by the core:", master->GetName(), master->GetMapId(), x, y, z);
    return false;
}

bool StepLogin(Pending& pending, uint32_t stepMs)
{
    if (!pending.loginStarted)
    {
        pending.portalElapsedMs += stepMs;
        if (pending.portalElapsedMs < kSummonPortalDelayMs)
            return false;
        std::string const error = BotMgr::Instance().Login(pending.botGuid, pending.master, false, false, false, true,
            pending.raidSlot);
        if (!error.empty())
        {
            Abort(pending, error);
            return true;
        }
        pending.loginStarted = true;
        return false;
    }

    Player* bot = BotMgr::Instance().FindBot(pending.botGuid);
    switch (DecideLoginWait(bot != nullptr, BotMgr::Instance().IsBot(pending.botGuid),
        time(nullptr) - pending.started > kPendingTimeoutSec))
    {
        case LoginWait::Failed:
            Abort(pending, "its login did not start");
            return true;
        case LoginWait::TimedOut:
            Abort(pending, "its login did not finish in time");
            return true;
        case LoginWait::Loading:
            return false;
        case LoginWait::InWorld:
            break;
    }
    if (!pending.provisioned)
    {
        if (!Provision(bot, pending))
        {
            Abort(pending, "it could not be given what an instance entry asks of it");
            return true;
        }
        pending.provisioned = true;
    }

    Player* master = ObjectAccessor::FindPlayer(pending.master);
    Group* group = bot->GetGroup();
    bool const grouped = group && master && master->GetGroup() == group;
    // Placed only once grouped: inside a dungeon the copy belongs to the hirer's party, and the core turns away a bot that
    // arrives before it joined.
    bool const beside = grouped && PlaceBesideHirer(bot, master, pending);
    if (grouped && !beside && time(nullptr) - pending.started <= kPendingTimeoutSec)
        return false;                 // joined, not beside the hirer yet: teleport (again) on the next step
    if (grouped && !beside)
        LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: {} could not be put beside {} in time; the catch-up takes over",
            bot->GetName(), master->GetName());
    if (grouped)
    {
        if (master)
            bot->SetFacingToObject(master);
        HireLifecycle::Instance().MarkGrouped(pending.botGuid);
        SendIntro(bot, pending);
        return true;
    }
    if (time(nullptr) - pending.started > kPendingTimeoutSec)
    {
        Abort(pending, "it did not join your party");
        return true;
    }
    return false;
}

bool Step(Pending& pending, uint32_t stepMs)
{
    // Creation is not cancellable: the character commit answers on a later tick. A commit that never
    // answers leaves nothing charged; the character, if it lands afterwards, is on a hire account P1
    // reuses and has no ledger row, so it is never a companion.
    if (!pending.claimed && BotMgr::Instance().CreationInFlight(pending.name))
    {
        if (time(nullptr) - pending.started > kPendingTimeoutSec)
        {
            LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: the character {} did not commit in time; nothing was charged", pending.name);
            return true;
        }
        return false;
    }
    if (time(nullptr) - pending.started > kPendingTimeoutSec)
    {
        Abort(pending, "it did not arrive in time");
        return true;
    }
    return pending.claimed ? StepLogin(pending, stepMs) : StepCreate(pending);
}

} // namespace

bool Enabled()
{
    return BotMgr::Instance().Enabled() && sPlayerbotAIConfig.hireEnabled;
}

bool HireAnywhere()
{
    return sPlayerbotAIConfig.hireAnywhere;
}

uint32_t HiredOrMustering(Player* hirer)
{
    return hirer ? ActiveHires(hirer->GetGUID()) : 0;
}

uint32_t MusteringNotInGroup(Player* hirer, Group* group)
{
    if (!hirer)
        return 0;
    uint32_t count = 0;
    for (Pending const& pending : g_pending)
    {
        if (pending.master != hirer->GetGUID())
            continue;
        if (group && !pending.botGuid.IsEmpty() && group->IsMember(pending.botGuid))
            continue;
        ++count;
    }
    return count;
}

uint32_t QuoteFee(Player* hirer, uint8_t level, uint8_t gearTier)
{
    if (!hirer)
        return 0;
    HireLevelResult const resolved = ResolveHireLevel(hirer->GetLevel(), level,
        sPlayerbotAIConfig.hireMaxLevelAboveHirer, IsGm(hirer));
    uint8_t const tier = EffectiveGearTier(sPlayerbotAIConfig.hireGearTiersEnabled, resolved.level, gearTier);
    uint32_t const quoted = QuoteHireFee(FeeConfig(), ActiveHires(hirer->GetGUID()), resolved.level, tier);
    return ChargeableHireFee(quoted, SecurityOf(hirer), sPlayerbotAIConfig.hireFreeMinSecurity);
}

std::string AttunementRefusal(Player* hirer, uint32_t mapId)
{
    MapEntry const* const entry = hirer ? sMapStore.LookupEntry(mapId) : nullptr;
    if (!entry)
        return std::string();
    Group const* const group = hirer->GetGroup();
    Difficulty const wanted = hirer->GetMapId() == mapId && hirer->GetMap()->Instanceable()
        ? hirer->GetMap()->GetDifficultyID()
        : group ? group->GetDifficultyID(entry) : hirer->GetDifficultyID(entry);
    MapDifficultyEntry const* const difficulty = sDB2Manager.GetDownscaledMapDifficultyData(mapId, wanted);
    if (!difficulty)
        return std::string();
    Difficulty const id = Difficulty(difficulty->DifficultyID);
    AccessNeed const need = NeedFor(mapId, id);
    if (MeetsAccess(need, HeldBy(hirer, need)))
        return std::string();
    AccessRequirement const* const row = sObjectMgr->GetAccessRequirement(mapId, id);
    std::string const why = row && !row->questFailedText.empty() ? row->questFailedText
        : std::string("You cannot enter ") + entry->MapName[sWorld->GetDefaultDbcLocale()] + " yet.";
    return why + " Companions could not follow you there.";
}

Outcome Hire(Player* hirer, Selection const& selection, Creature* recruiter)
{
    Outcome outcome;
    if (char const* refusal = BotMgr::Instance().CharacterCreationRefusal())
    {
        outcome.status = Status::Failed;
        outcome.message = refusal;
        return outcome;
    }
    if (!hirer || !hirer->GetSession() || !hirer->IsInWorld())
    {
        outcome.status = Status::Failed;
        outcome.message = "You must be in-game to hire a companion.";
        return outcome;
    }
    if (BotMgr::Instance().IsBot(hirer->GetGUID()))
    {
        outcome.status = Status::Failed;
        outcome.message = "Only a player can hire a companion.";
        return outcome;
    }

    uint8_t const classId = selection.classId;
    if (!classId || !selection.race || selection.gender > 1)
    {
        outcome.status = Status::InvalidChoice;
        outcome.message = "Choose a class, race, and gender first.";
        return outcome;
    }
    if (!sObjectMgr->GetPlayerInfo(selection.race, classId) ||
        !TortoiseBots::world::IsForeverPair(selection.race, classId))
    {
        outcome.status = Status::InvalidChoice;
        outcome.message = "That race cannot be that class.";
        return outcome;
    }
    Team const hireTeam = Player::TeamForRace(selection.race);
    if (hireTeam != hirer->GetTeam() && !(selection.anyFaction && CrossFactionHireEnabled()))
    {
        outcome.status = Status::InvalidChoice;
        outcome.message = "That race fights for the other faction.";
        return outcome;
    }
    uint8_t const role = selection.role ? selection.role : DefaultRoleForClass(classId);
    if (!ClassCanRole(classId, role))
    {
        outcome.status = Status::InvalidChoice;
        outcome.message = "That class cannot fill that role.";
        return outcome;
    }
    if (classId == kHireClassShaman && role == kHireRoleTank)
    {
        if (!sPlayerbotAIConfig.shamanTankEnabled)
        {
            outcome.status = Status::InvalidChoice;
            outcome.message = "The experimental shaman tank is turned off on this server.";
            return outcome;
        }
        if (hirer->GetLevel() < 10)
        {
            outcome.status = Status::InvalidChoice;
            outcome.message = "Enhancement (Tank) needs level 10 (Earthshaker Slam taunt). Level up and hire again.";
            return outcome;
        }
    }
    int const specTab = SpecTabForIndex(classId, selection.specIndex);

    HireLevelResult const levelChoice = ResolveHireLevel(hirer->GetLevel(), selection.level,
        sPlayerbotAIConfig.hireMaxLevelAboveHirer, IsGm(hirer));
    uint32_t const level = levelChoice.level;
    uint8_t const tier = EffectiveGearTier(sPlayerbotAIConfig.hireGearTiersEnabled, level, selection.gearTier);
    uint8_t highest = 0;
    if (tier > 0)
        highest = HighestUnlockedTier(hirer);

    Group* group = hirer->GetGroup();
    HireGateFacts facts;
    facts.realPlayer = true;
    facts.enabled = Enabled();
    facts.accountAllowed = SecurityOf(hirer) >= static_cast<int>(sPlayerbotAIConfig.hireMinAccountSecurity);
    facts.pvpAllowedNow = MayHireForPvpState(sPlayerbotAIConfig.hireAllowPvP,
        hirer->InBattleground(), hirer->InBattlegroundQueue());
    facts.hasRecruiter = recruiter != nullptr;
    facts.hireAnywhere = HireAnywhere();
    facts.tiersEnabled = sPlayerbotAIConfig.hireGearTiersEnabled;
    facts.requestedTier = tier;
    facts.highestUnlockedTier = highest;
    facts.hireLevel = level;
    facts.activeHires = ActiveHires(hirer->GetGUID());
    facts.maxHires = sPlayerbotAIConfig.hireMaxBotsPerPlayer;
    // The hirer must lead its party, also for a raid-roster seat. A roster seat takes the raid's forty seats
    // (mustering companions included) and every other hire takes the party's five; a raid is still no room for
    // a single hire.
    uint32_t const partyMembers = group ? group->GetMembersCount() : 1;
    uint32_t const mustering = MusteringNotInGroup(hirer, group);
    facts.groupMembers = HireRoomMembers(group != nullptr, partyMembers, mustering);
    facts.groupLimit = HireSeatLimit(selection.raidSlot || (group && group->isRaidGroup()));
    facts.hirerLeadsGroup = !group || group->IsLeader(hirer->GetGUID());
    facts.groupIsRaid = !selection.raidSlot && group && group->isRaidGroup();
    uint32_t const cost = ChargeableHireFee(QuoteHireFee(FeeConfig(), facts.activeHires, level, tier),
        SecurityOf(hirer), sPlayerbotAIConfig.hireFreeMinSecurity);
    facts.canAfford = hirer->GetMoney() >= cost;

    HireGateResult const gate = DecideHireGates(facts);
    if (gate.verdict != HireVerdict::Ok)
    {
        switch (gate.verdict)
        {
            case HireVerdict::Disabled: outcome.status = Status::Disabled; break;
            case HireVerdict::NoPermission: outcome.status = Status::NoPermission; break;
            case HireVerdict::RecruiterRequired: outcome.status = Status::RecruiterRequired; break;
            case HireVerdict::GroupFull: outcome.status = Status::GroupFull; break;
            case HireVerdict::CapReached: outcome.status = Status::CapReached; break;
            case HireVerdict::NotLeader: outcome.status = Status::NotLeader; break;
            case HireVerdict::Poor: outcome.status = Status::Poor; break;
            case HireVerdict::TierLocked: outcome.status = Status::TierLocked; break;
            default: outcome.status = Status::Failed; break;
        }
        outcome.message = gate.message;
        if (gate.verdict == HireVerdict::Poor)
            outcome.message = "You cannot afford that companion (" + MoneyText(cost) + ").";
        if (gate.verdict == HireVerdict::TierLocked)
            outcome.message = "That equipment is not unlocked yet. Your highest available tier is " +
                TierName(highest) + " (tier " + std::to_string(highest) + ").";
        outcome.cost = cost;
        return outcome;
    }

    // Hired from inside an instance the hirer does not meet the entry rule of: the companion could not follow.
    if (hirer->GetMap()->Instanceable())
    {
        std::string const refusal = AttunementRefusal(hirer, hirer->GetMapId());
        if (!refusal.empty())
        {
            outcome.status = Status::Failed;
            outcome.message = refusal + " None was hired and no gold was taken.";
            outcome.cost = cost;
            return outcome;
        }
    }

    std::string accountError;
    uint32_t const characterAccountId = AcquireHireAccount(accountError);
    if (!characterAccountId)
    {
        outcome.status = Status::Failed;
        outcome.message = "No mercenary account is available right now. Try again shortly.";
        LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: no hire account for {} ({}): {}", hirer->GetName(),
            hirer->GetGUID().ToString(), accountError.empty() ? "no reason given" : accountError);
        return outcome;
    }

    std::string name;
    std::string createError = "no usable character name came up";
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        name = PickBotCharacterName(selection.race, classId, selection.gender);
        if (name.empty())
            continue;
        createError = BotMgr::Instance().CreateCharacter(characterAccountId, name, selection.race, classId, selection.gender);
        if (createError.empty())
            break;
        if (createError == creation::kStopping)
        {
            outcome.status = Status::Failed;
            outcome.message = createError;
            return outcome;
        }
        name.clear();
    }
    if (name.empty())
    {
        outcome.status = Status::Failed;
        outcome.message = "No mercenary of that kind is available right now. Try again shortly.";
        LogAt("tortoisebots", LOG_LEVEL_ERROR, "hire: character creation for {} failed: {}", hirer->GetName(), createError);
        return outcome;
    }

    Pending pending;
    pending.master = hirer->GetGUID();
    pending.ownerAccountId = hirer->GetSession()->GetAccountId();
    pending.characterAccountId = characterAccountId;
    pending.name = name;
    pending.classId = classId;
    pending.race = selection.race;
    pending.gender = selection.gender;
    pending.role = role;
    pending.specIndex = selection.specIndex;
    pending.specTab = specTab;
    pending.roleGiven = selection.roleGiven;
    pending.gearTier = tier;
    pending.level = static_cast<uint8_t>(level);
    pending.raidSlot = selection.raidSlot;
    pending.raidMap = selection.raidMap;
    pending.raidBatch = selection.raidBatch;
    pending.cost = cost;
    pending.started = time(nullptr);
    g_pending.push_back(pending);

    outcome.status = Status::Ok;
    outcome.cost = cost;
    outcome.gearTier = tier;
    outcome.botName = name;
    outcome.message = "Hired " + name + " for " + (cost ? MoneyText(cost) : "free") +
        ". Your companion is mustering.";
    if (selection.level)
    {
        outcome.message += " Level " + std::to_string(level) + ".";
        if (levelChoice.clamped)
            outcome.message += " The level you asked for is above your limit (" +
                std::to_string(levelChoice.maxAllowed) + ").";
    }
    return outcome;
}

void Update(uint32_t diff)
{
    UpdateRaid(diff);   // accepted raid jobs hire a couple of slots before the mustering pass
    if (g_pending.empty())
        return;
    g_elapsedMs += diff;
    if (g_elapsedMs < kUpdateStepMs)
        return;
    uint32_t const stepMs = g_elapsedMs;
    g_elapsedMs = 0;

    uint32_t finished = 0;
    for (auto it = g_pending.begin(); it != g_pending.end() && finished < kProvisionPerStep;)
    {
        // The hire ended while mustering (dismissed, collapsed ledger): nothing left to provision.
        if (it->claimed && !HireLifecycle::Instance().IsHired(it->botGuid))
        {
            it = g_pending.erase(it);
            continue;
        }
        if (Step(*it, stepMs))
        {
            it = g_pending.erase(it);
            ++finished;
        }
        else
            ++it;
    }
}

void AdvertiseAddonCaps()
{
    if (Enabled())
        addon::AdvertiseCap("hiring");
    if (HireAnywhere())
        addon::AdvertiseCap("hire-anywhere");
}

bool ShamanTankEnabled()
{
    return sPlayerbotAIConfig.shamanTankEnabled;
}

std::vector<std::string> FeatureLines()
{
    std::vector<std::string> lines;
    lines.push_back(addoninfo::FeatureLine("hiring", Enabled() ? "on" : "off",
        "Companion hiring"));
    lines.push_back(addoninfo::FeatureLine("hire-max",
        std::to_string(sPlayerbotAIConfig.hireMaxBotsPerPlayer), "Hires per player"));
    lines.push_back(addoninfo::FeatureLine("hire-pvp", sPlayerbotAIConfig.hireAllowPvP ? "on" : "off",
        "Hires in battlegrounds"));
    lines.push_back(addoninfo::FeatureLine("hire-anywhere", sPlayerbotAIConfig.hireAnywhere ? "on" : "off",
        "Hire anywhere"));
    lines.push_back(addoninfo::FeatureLine("hire-tier", sPlayerbotAIConfig.hireGearTiersEnabled ? "on" : "off",
        "Gear tiers"));
    return lines;
}

} // namespace hire
} // namespace TortoiseBots

#else

// Without the engine nothing is hired and the add-on hears no capability. The contract's declarations
// exist only for the slice build; no option-OFF translation unit calls them (CMakeLists.txt keeps this
// file out of that build).

#endif
