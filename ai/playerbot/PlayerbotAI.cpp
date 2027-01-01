#include "playerbot/policy/combat/StaleCombatHitLog.h"
#include "playerbot/policy/PerTurnPolicy.h"
#include "playerbot/policy/combat/StaleCombatMobPolicy.h"
#include "playerbot/strategy/actions/ViscidusActions.h"
#include "playerbot/CastCancelLog.h"
#include <vector>
#include "playerbot/strategy/actions/FankrissRaidActions.h"
#include "playerbot/strategy/actions/FankrissFocusActions.h"
#include "playerbot/RaidTankHealing.h"
#include "playerbot/strategy/actions/PatchwerkSoakerActions.h"
#include "playerbot/strategy/actions/PatchwerkSafety.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/TransportSnapPolicy.h"
#include "playerbot/CharmYieldPolicy.h"
#include "runtime/policy/OrderGuardPolicy.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/ReactionCastGuardPolicy.h"
#include "playerbot/policy/combat/AutoCcPolicy.h"
#include "playerbot/policy/combat/MealSleepPolicy.h"
#include "playerbot/policy/combat/ReachArrivalPolicy.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"
#include "playerbot/policy/combat/MealGatePolicy.h"
#include "playerbot/policy/dungeon/ReturnHoldPolicy.h"
#include "playerbot/playerbot.h"
#include "Corpse.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbBackpackSlots.h"
#include "host/TbOnyxiaGround.h"
#include "host/TbPerfGuard.h"
#include "host/TbSwimState.h"
#include "host/TbSpellHelpers.h"
#include "host/run/TbRunHooks.h"
#include "TbBotMgr.h"
#include "playerbot/policy/death/PartyRaisePolicy.h"
#include "playerbot/policy/death/PartyReturnPolicy.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "host/TbSpellTargetingPure.h"
#include "host/TbItemTemplateHelpers.h"
#include "host/TbGridHelpers.h"
#include "host/TbHostIdleTank.h"
#include "host/TbHostSocial.h"
#include "host/TbIdCheck.h"
#include "playerbot/policy/combat/CombatIdlePolicy.h"
#include "playerbot/policy/combat/PetHoldPolicy.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/PerformanceMonitor.h"
#include "../../runtime/CommandedGroupQuery.h"
#include "../../runtime/DungeonRunTuning.h"
#include <stdarg.h>
#include <deque>
#include <iomanip>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include "playerbot/AiFactory.h"
#include "playerbot/BotAreaTriggers.h"

#include "../../runtime/ObservabilityEmitter.h"
#include "../../runtime/WorldPvpPolicy.h"
#include "../../runtime/ReactionWorkPolicy.h"
#include "../../runtime/AltBotPolicy.h"
#include "../../runtime/AltBotService.h"
#include "../../runtime/RunTrace.h"
#include "../../runtime/WhyTrace.h"
#include "../../runtime/BotActivityLease.h"
#include "../../runtime/HireLifecycle.h"
#include "../../runtime/ClaimLifecycle.h"
#include "../../runtime/GuildOrderStore.h"
#include "../../runtime/GuildOrderFishingPolicy.h"
#include "playerbot/GuildOrderSources.h"
#include "../../runtime/HireMasterPolicy.h"
#include "../../runtime/PoolBotTradePolicy.h"
#include "../../runtime/QueuedOrderPolicy.h"
#include "../../runtime/RemoteCommanderTasks.h"
#include "../../runtime/policy/movement/TeleportLandingPolicy.h"
#include "../../runtime/AltBotService.h"
#include "ByteBuffer.h"
#include "ObjectAccessor.h"

#include "MovementGenerator.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "CellImpl.h"
#include "strategy/values/Formations.h"
#include "strategy/values/LastMovementValue.h"
#include "strategy/actions/ChooseTargetActions.h"
#include "strategy/actions/LogLevelAction.h"
#include "strategy/actions/EmoteAction.h"
#include "strategy/values/LastSpellCastValue.h"
#include "strategy/values/TargetValue.h"
#include "LootObjectStack.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "strategy/generic/CombatStrategy.h"
#include "strategy/generic/ThreatStrategy.h"
#include "PlayerbotAI.h"
#include "BotAreaTriggers.h"
#include "playerbot/InterruptCastingPolicy.h"
#include "playerbot/strategy/values/MountValues.h"
#include "playerbot/MountDismountPolicy.h"
#include "../../runtime/RunGivenItemRegistry.h"
#include "host/TbAutoFood.h"
#include "playerbot/CastKeepsRunningPolicy.h"
    // Follow-first (owner report 2026-11-01): seated bots stand when the
    // master pulls away, instead of finishing the meal.
#include "playerbot/FollowDrinkHoldPolicy.h"
#include "playerbot/FollowUrgencyPolicy.h"
#include "playerbot/WandPolicy.h"
#include "playerbot/PortalFollowPolicy.h"
#include "PathGenerator.h"
// The portal walk's verdict (UpdatePortalFollow below).
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/policy/move/BotSwimPolicy.h"
#include "host/TbHostTransport.h"
#include "host/TbGroundFollowWalk.h"
#include "playerbot/strategy/actions/UseMeetingStoneAction.h"
#include "host/TbFreeAmmo.h"
#include "host/run/TbRunPlan.h"
#include "playerbot/PartyFlightPolicy.h"
#include "host/TbHostTaxi.h"
#include "playerbot/TaxiRouteGuard.h"
#include "BotDiagnostics.h"
#include "BotActionLog.h"
#include "playerbot/PlayerbotFactory.h"
#include "PlayerbotSecurity.h"
#include "Group.h"
#include "Pet.h"
#include "CharmInfo.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "PlayerbotDbStore.h"
#include "strategy/values/PositionValue.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/TravelMgr.h"
#include "host/TbHostFishing.h"
#include "playerbot/policy/combat/StealthOpenerPolicy.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/actions/GenericActions.h"
#include "playerbot/SeekWalkoutPolicy.h"
#include "playerbot/DeathClusterPolicy.h"
#include "playerbot/SurvivePolicy.h"
#include "playerbot/MovementModePolicy.h"
#include "../../runtime/AutoToolsKitPolicy.h"
#include "CampMgr.h"
#include "policy/rpg/CampPolicy.h"
#include "strategy/actions/RpgCampAction.h"
#include "../../runtime/PublicNotePolicy.h"
#include "playerbot/Talentspec.h"
#include "../../behavior/PlayerConvenience.h"
#include "MoveSplineInitArgs.h"
#include "MoveSpline.h"
#include "InstanceScript.h"
#include <bitset>
#include <iterator>
#include <initializer_list>
#include "ChatHelper.h"
#include "strategy/values/BudgetValues.h"
#include "SocialMgr.h"
#include "PlayerbotTextMgr.h"
#include "RandomItemMgr.h"
#include "strategy/ItemVisitors.h"
#include "strategy/values/LootValues.h"
#include "strategy/values/AttackersValue.h"
#include "strategy/values/PossibleTargetsValue.h"
#include "Transport.h"
#include "GuildMgr.h"
#include "ChannelMgr.h"
#include "CharacterPackets.h"
#include "ChatPackets.h"
#include "MovementPackets.h"
#include "InstanceScript.h"
#include "InstanceLockMgr.h"
#include "CinematicMgr.h"
#include "RBAC.h"
#include "TerrainMgr.h"
#include "PhasingHandler.h"
#include "host/TbGuidKey.h"
#include "host/TbBehaviourStats.h"

#include <string_view>


#ifdef BUILD_ELUNA
#include "LuaEngine/LuaEngine.h"
#endif
#include "strategy/values/GuildValues.h"
#include "PlayerbotAIPackets.h"
#include "host/TbPetActionHelpers.h"
#include "host/player/TbPlayerCmd.h"
#include "host/player/TbPlayerGmContext.h"
#include "host/TbChatLinkPure.h"

using namespace ai;

namespace
{
// The number a pet keeps over a dismiss and a new summon (its guid is new each time); 0 = none.
std::uint32_t PetNumberOf(Pet* pet)
{
    CharmInfo const* const charm = pet ? pet->GetCharmInfo() : nullptr;
    return charm ? charm->GetPetNumber() : 0;
}
}

std::vector<std::string>& split(const std::string &s, char delim, std::vector<std::string> &elems);
std::vector<std::string> split(const std::string &s, char delim);
char * strstri (std::string str1, std::string str2);
uint64 extractGuid(WorldPacket& packet);
std::string &trim(std::string &s);
bool istarts_with(std::string_view text, std::string_view prefix); // Helpers.cpp


// A quest id typed in chat: a bare decimal number. The chat link forms have no reader here.
static uint32 QuestIdFromText(std::string str)
{
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first != std::string::npos)
    {
        size_t last = str.find_last_not_of(" \t\r\n");
        std::string trimmed = str.substr(first, last - first + 1);
        if (!trimmed.empty() && trimmed.size() <= 9 &&
            std::all_of(trimmed.begin(), trimmed.end(), [](unsigned char c) { return std::isdigit(c); }))
        {
            unsigned long const value = std::strtoul(trimmed.c_str(), nullptr, 10);
            if (value > 0 && value <= std::numeric_limits<uint32>::max())
                return static_cast<uint32>(value);
        }
    }
    return 0;
}

uint32 PlayerbotChatHandler::extractQuestId(std::string str)
{
    return QuestIdFromText(str);
}

uint32 PlayerbotChatHandler::extractSpellId(std::string str)
{
    return TortoiseBots::chatlink::SpellId(str);
}

void PacketHandlingHelper::AddHandler(uint16 opcode, std::string handler, bool shouldDelay)
{
    handlers[opcode] = handler;
    delay[opcode] = shouldDelay;
}

void PacketHandlingHelper::Handle(ExternalEventHelper &helper)
{
    if (!m_botPacketMutex.try_lock()) //Packets do not have to be handled now. Handle them later.
        return;
    std::lock_guard<std::mutex> const unlock(m_botPacketMutex, std::adopt_lock);

    // queue holds unique_ptr<WorldPacket> due to Penqle's move-only WorldPacket.
    std::stack<std::unique_ptr<WorldPacket>> delayed;

    while (!queue.empty())
    {
        // Taken off the queue before it is handled: a packet that throws is not handled again.
        std::unique_ptr<WorldPacket> packet = std::move(queue.top());
        queue.pop();
        if (!helper.HandlePacket(handlers, *packet))
            if (delay[packet->GetOpcode()])
                delayed.push(std::move(packet));
    }

    queue = std::move(delayed);
}

bool PlayerbotAI::HandlesBotOutgoingOpcode(uint16 opcode)
{
    // HandleBotOutgoingPacket also reads these directly, outside the
    // PacketHandlingHelper queue.
    static OpcodeSet const set = BuildOpcodeSet(kBotOutgoingPacketHandlers, kBotOutgoingPacketHandlerCount,
        { uint16(SMSG_SPELL_FAILURE), uint16(SMSG_SPELL_DELAYED), uint16(SMSG_MESSAGECHAT), uint16(SMSG_MOVE_KNOCK_BACK),
          uint16(SMSG_FORCE_WALK_SPEED_CHANGE), uint16(SMSG_FORCE_RUN_BACK_SPEED_CHANGE), uint16(SMSG_FORCE_SWIM_SPEED_CHANGE),
          uint16(SMSG_FORCE_SWIM_BACK_SPEED_CHANGE), uint16(SMSG_FORCE_TURN_RATE_CHANGE) });
    return set.test(opcode);
}

bool PlayerbotAI::HandlesMasterIncomingOpcode(uint16 opcode)
{
    static OpcodeSet const set = BuildOpcodeSet(kMasterIncomingPacketHandlers, kMasterIncomingPacketHandlerCount, {});
    return set.test(opcode);
}

bool PlayerbotAI::HandlesMasterOutgoingOpcode(uint16 opcode)
{
    static OpcodeSet const set = BuildOpcodeSet(kMasterOutgoingPacketHandlers, kMasterOutgoingPacketHandlerCount, {});
    return set.test(opcode);
}

PlayerbotAI::PlayerbotAI() : PlayerbotAIBase(), bot(NULL), aiObjectContext(NULL),
    currentEngine(NULL), chatHelper(this), chatFilter(this), accountId(0), security(NULL), master(NULL), currentState(BotState::BOT_STATE_NON_COMBAT), faceTargetUpdateDelay(0), jumpTime(0), fallAfterJump(false)
{
    for (uint8 i = 0 ; i < (uint8)BotState::BOT_STATE_ALL; i++)
        engines[i] = NULL;

    for (int i = 0; i < MAX_ACTIVITY_TYPE; i++)
    {
        allowActiveCheckTimer[i] = time(nullptr);
        allowActive[i] = false;
    }
}

PlayerbotAI::PlayerbotAI(Player* bot) :
    PlayerbotAIBase(), chatHelper(this), chatFilter(this), security(bot), master(NULL), faceTargetUpdateDelay(0), jumpTime(0), fallAfterJump(false)
{
    this->bot = bot;
    if (!bot->isTaxiCheater() && HasCheat(BotCheatMask::taxi))
        bot->SetTaxiCheater(true);

    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
        engines[i] = NULL;

    for (int i = 0; i < MAX_ACTIVITY_TYPE; i++)
    {
        allowActiveCheckTimer[i] = time(nullptr);
        allowActive[i] = false;
    }

    // Jitter the first public-note refresh across the window, so a mass
    // login does not recompute every guilded bot's note on the same tick.
    // A nonzero seed makes the throttle due only after a random share of
    // the window has passed (unsigned wrap-safe).
    m_lastPublicNoteMs = WorldTimer::getMSTime() -
        (TortoiseBots::kPublicNoteSkillRefreshSec * 1000 - (urand(0, TortoiseBots::kPublicNoteSkillRefreshSec * 1000 - 1)));

	accountId = sCharacterCache->GetCharacterAccountIdByGuid(bot->GetGUID());

    aiObjectContext = AiFactory::createAiObjectContext(bot, this);

    UpdateTalentSpec();

    engines[(uint8)BotState::BOT_STATE_COMBAT] = AiFactory::createCombatEngine(bot, this, aiObjectContext);
    engines[(uint8)BotState::BOT_STATE_NON_COMBAT] = AiFactory::createNonCombatEngine(bot, this, aiObjectContext);
    engines[(uint8)BotState::BOT_STATE_DEAD] = AiFactory::createDeadEngine(bot, this, aiObjectContext);
    engines[(uint8)BotState::BOT_STATE_REACTION] = reactionEngine = AiFactory::createReactionEngine(bot, this, aiObjectContext);

    for (uint8 e = 0; e < (uint8)BotState::BOT_STATE_ALL; e++)
    {
        engines[e]->initMode = false;
        engines[e]->Init();
    }

    currentEngine = engines[(uint8)BotState::BOT_STATE_NON_COMBAT];
    currentState = BotState::BOT_STATE_NON_COMBAT;

    RegisterPacketHandlers(masterIncomingPacketHandlers, kMasterIncomingPacketHandlers, kMasterIncomingPacketHandlerCount);
    RegisterPacketHandlers(botOutgoingPacketHandlers, kBotOutgoingPacketHandlers, kBotOutgoingPacketHandlerCount);
    RegisterPacketHandlers(masterOutgoingPacketHandlers, kMasterOutgoingPacketHandlers, kMasterOutgoingPacketHandlerCount);

    // Free talent points have no source on this core, so no bot auto-spends talents at creation.
}

bool PlayerbotAI::IsOwnedBot() const
{
    return bot && TortoiseBots::BotManager::Instance().IsBot(bot->GetGUID()) &&
        !TortoiseBots::BotManager::Instance().IsRandomBot(bot->GetGUID());
}

PlayerbotAI::~PlayerbotAI()
{
    if (bot && m_campState.phase != CampPhase::Idle)
        AbandonCamp("shutdown");

    for (uint8 i = 0 ; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        if (engines[i])
            delete engines[i];
    }

    if (aiObjectContext)
        delete aiObjectContext;
}

Player* PlayerbotAI::GetLiveMaster()
{
    if (!master)
        return nullptr;

    Player* live = !masterGuid.IsEmpty() ? ObjectAccessor::FindPlayer(masterGuid) : nullptr;
    if (live != master)
    {
        master = nullptr;
        return nullptr;
    }
    return master;
}

Player* PlayerbotAI::GetLiveMaster() const
{
    if (!master)
        return nullptr;

    Player* const live = !masterGuid.IsEmpty() ? ObjectAccessor::FindPlayer(masterGuid) : nullptr;
    return live == master ? master : nullptr;
}

Player* PlayerbotAI::GetGroupMaster()
{
    if (bot->InBattleground())
        return master;

    Group* group = bot->GetGroup();
    if (group)
    {
        uint32 const ownerBnet = tbhost::social::PartyMasterOwnerAccount(bot, *group);
        // 1. If the bot already has an active real player master in this group,
        // that master takes supreme authority.
        Player* liveMaster = GetLiveMaster();
        if (liveMaster && IsRealPlayer(liveMaster) && liveMaster->IsInWorld() &&
            group->IsMember(liveMaster->GetGUID()))
            return liveMaster;

        // 2. If the group leader is a real player, that leader takes authority.
        Player* leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID());
        if (!ownerBnet && leader && leader->IsInWorld() && IsRealPlayer(leader))
            return leader;

        // 3. If the group leader is a bot, look for any real player in the group.
        // A human player in the party always takes authority over a bot leader.
        // Iterate the Group's own member slots (ObjectGuids) and resolve each
        // through the ObjectAccessor: a Player* from the GroupReference list can
        // outlive the Player object during a headless bot's relogin window, and
        // dereferencing it reads freed memory (issue #225).
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            Player* member = ObjectAccessor::FindPlayer(slot.guid);
            if (member && member->IsInWorld() && IsRealPlayer(member) &&
                (!ownerBnet || member->GetSession()->GetBattlenetAccountId() == ownerBnet))
                return member;
        }
        if (ownerBnet)
            return nullptr;

        // 4. No real player in the group: fall back to the bot group leader.
        if (leader)
            return leader;
    }

    return master;
}

ai::BotPartyFacts PlayerbotAI::BuildBotPartyFacts()
{
    ai::BotPartyFacts facts;
    if (!bot)
        return facts;

    Group* group = bot->GetGroup();
    facts.inGroup = group != nullptr;
    facts.isLeader = group && group->IsLeader(bot->GetGUID());
    facts.freeBot = sRandomBotFacade.IsFreeBot(bot);
    facts.hasRealPlayerMaster = HasRealPlayerMaster();
    facts.inBattleground = bot->InBattleground();
    facts.dungeonCrew =
        TortoiseBots::BotActivityLeaseManager::Instance().GetActivity(bot->GetGUID().GetCounter()) ==
        TortoiseBots::BotActivity::Dungeon;
    facts.inCommandedGroup = TortoiseBots::BotCommands::IsInCommandedGroup(bot);

    if (group)
    {
        ObjectGuid const leaderGuid = group->GetLeaderGUID();
        if (Player* leader = ObjectAccessor::FindPlayer(leaderGuid))
            facts.leaderIsBot = !IsRealPlayer(leader);
        else
            facts.leaderIsBot = TortoiseBots::BotManager::Instance().IsBot(leaderGuid);

        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (Player* member = ObjectAccessor::FindPlayer(slot.guid))
            {
                if (IsRealPlayer(member))
                {
                    facts.groupHasRealPlayer = true;
                    break;
                }
            }
            else if (!TortoiseBots::BotManager::Instance().IsBot(slot.guid))
            {
                facts.groupHasRealPlayer = true;
                break;
            }
        }
    }

    return facts;
}

bool PlayerbotAI::IsFreeBotLeadingBotParty()
{
    return ai::IsFreeBotLeadingBotParty(BuildBotPartyFacts());
}

bool PlayerbotAI::IsInBotLedBotParty()
{
    return ai::IsInBotLedBotParty(BuildBotPartyFacts());
}

// A food or drink aura, by the core's own test (SpellEntry food/drink
// specific): the aura's spell is removed by standing up. That covers the
// cheat meal spells (24005/24355, aura types 20/21) and real food and drink
// items (433/430 and their kin, aura types 84/85) alike.
static bool HasSeatedAura(Player* bot)
{
    for (auto const& applied : bot->GetAppliedAuras())
    {
        Aura* aura = applied.second ? applied.second->GetBase() : nullptr;
        SpellInfo const* spell = aura ? aura->GetSpellInfo() : nullptr;
        if (spell && (spell->AuraInterruptFlags.AsUnderlyingType() & uint32(SpellAuraInterruptFlags::Standing)))
            return true;
    }

    return false;
}

// Drink restores mana, food health; read from the spell's own effects, since
// the by-name aura lookup misses some meal auras.
void PlayerbotAI::NoteMealSleep(uint32 durationMs)
{
    uint32 const nowMs = WorldTimer::getMSTime();
    mealSleepSinceMs = nowMs ? nowMs : 1;
    mealSleepUntilMs = mealSleepSinceMs + durationMs;
}

bool PlayerbotAI::HasSeatedMeal(bool drink) const
{
    for (auto const& applied : bot->GetAppliedAuras())
    {
        Aura* aura = applied.second ? applied.second->GetBase() : nullptr;
        SpellInfo const* spell = aura ? aura->GetSpellInfo() : nullptr;
        if (!spell || !(spell->AuraInterruptFlags.AsUnderlyingType() & uint32(SpellAuraInterruptFlags::Standing)))
            continue;
        for (size_t i = 0; i < std::min<size_t>(MAX_EFFECT_INDEX, spell->GetEffects().size()); ++i)
        {
            uint32 const auraName = spell->GetEffects()[i].ApplyAuraName;
            if (drink ? (auraName == SPELL_AURA_OBS_MOD_POWER || auraName == SPELL_AURA_MOD_POWER_REGEN) :
                (auraName == SPELL_AURA_OBS_MOD_HEALTH || auraName == SPELL_AURA_MOD_REGEN))
                return true;
        }
    }

    return false;
}

// #1296 point 9: a creature in combat with the bot that has had no victim for 10 s (a water mob that cannot reach anybody)
// and that nothing happened to is sent home, so the party's combat flag drops and it can rest (StaleCombatMobPolicy.h).
void PlayerbotAI::UpdateStaleCombatMobs(uint32 elapsed)
{
    if (staleCombatCheckMs > elapsed)
    {
        staleCombatCheckMs -= elapsed;
        return;
    }
    staleCombatCheckMs = ai::kStaleCombatCheckMs;
    if (!bot->IsInWorld() || !bot->IsAlive() || !bot->IsInCombat() || TortoiseBots::run::WalkingPastHeldFight(bot))
    {
        staleCombatNoVictimSince.clear();
        return;
    }
    uint32 const now = WorldTimer::getMSTime();
    std::vector<Creature*> stale;
    std::unordered_map<ObjectGuid, ai::StaleCombatLook> seen;
    for (auto const& [guid, ref] : bot->GetCombatManager().GetPvECombatRefs())
    {
        Unit* other = ref ? ref->GetOther(bot) : nullptr;
        Creature* creature = other ? other->ToCreature() : nullptr;
        if (!creature || !creature->IsInWorld())
            continue;
        ai::StaleCombatMobFacts f;
        f.alive = creature->IsAlive();
        f.inCombat = creature->IsInCombat();
        f.hasVictim = creature->GetVictim() != nullptr;
        f.crowdControlled = creature->HasUnitState(UNIT_STATE_CONFUSED | UNIT_STATE_STUNNED) ||
            creature->HasBreakableByDamageCrowdControlAura();
        // #1265: the flee state, or the run for help and the wait after it (they set no unit state of their own). Asked of
        // the whole movement stack: a knock-back on top does not end the flight.
        f.fleeing = creature->HasUnitState(UNIT_STATE_FLEEING) ||
            creature->GetMotionMaster()->HasMovementGenerator([](MovementGenerator const* gen)
            {
                MovementGeneratorType const type = gen->GetMovementGeneratorType();
                return type == ASSISTANCE_MOTION_TYPE || type == ASSISTANCE_DISTRACT_MOTION_TYPE;
            });
        f.boss = creature->IsDungeonBoss() || creature->isWorldBoss();
        f.immuneToPc = creature->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC) || creature->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ||
            creature->HasUnitFlag(UNIT_FLAG_UNINTERACTIBLE);
        f.evading = creature->IsInEvadeMode();
        f.passive = creature->HasReactState(REACT_PASSIVE);
        f.searchedAssistance = creature->HasSearchedAssistance();
        f.scripted = creature->GetScriptId() != 0;
        // A party that walked away ends a scripted creature's fight as before (the core may hold it for ever). So does a
        // long quiet: the clock runs only while nothing attacks a member near it (the script's own waves).
        if (Group* const group = f.passive && f.scripted ? bot->GetGroup() : nullptr)
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                if (Player* const member = ObjectAccessor::FindPlayer(slot.guid))
                    if (member->IsAlive() && member->IsWithinDistInMap(creature, ai::kStaleScriptedNearYd))
                    {
                        f.partyNear = true;
                        f.partyAttacked = f.partyAttacked || !member->getAttackers().empty() ||
                            (member->GetPet() && !member->GetPet()->getAttackers().empty());
                    }
        if (!ai::StaleCombatMobCandidate(f))
            continue;
        // Something happened to it since the last look (a hit on it or by it): the clock starts again.
        auto const it = staleCombatNoVictimSince.find(creature->GetGUID());
        ai::StaleCombatLook look = it != staleCombatNoVictimSince.end() ? it->second : ai::StaleCombatLook();
        ai::StaleCombatLookAgain(f, look, ai::StaleHits().Watch(creature->GetInstanceId(),
            TortoiseBots::guid::Key(creature->GetGUID()), now), now);
        seen[creature->GetGUID()] = look;
        if (ai::StaleCombatMobEvades(f))
            stale.push_back(creature);
    }
    staleCombatNoVictimSince.swap(seen);
    for (Creature* creature : stale)
    {
        sLog.outString("[1296] stale-combat-evade bot=%s mob=%s entry=%u pos=%.1f,%.1f,%.1f", bot->GetName().c_str(),
            creature->GetName().c_str(), creature->GetEntry(), creature->GetPositionX(), creature->GetPositionY(),
            creature->GetPositionZ());
        staleCombatNoVictimSince.erase(creature->GetGUID());
        if (creature->IsAIEnabled() && creature->AI())
        {
            // Read before the evade: the walk home clears the searched-for-help flag. Before it too, so a script's reset
            // on evade has the last word.
            ai::StaleCombatMobFacts react;
            react.passive = creature->HasReactState(REACT_PASSIVE);
            react.searchedAssistance = creature->HasSearchedAssistance();
            if (ai::StaleCombatMobRestoresReact(react))
                creature->InitializeReactState();
            creature->AI()->EnterEvadeMode(EvadeReason::NoHostiles);
        }
    }
}

void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)
{
    if (healerReturn_)
        PartyRaiseCanCome();

    if (!groupStrategyChanges.empty())
    {
        Group* group = bot->GetGroup();
        Group* original = bot->GetOriginalGroup();
        if ((!group || group->GetGUID() != groupStrategyGroup) &&
            (!original || original->GetGUID() != groupStrategyGroup))
            ClearGroupStrategyChanges();
    }

    // The fight scan's one-slot cache lives for this update only: an explicit command runs outside it, on the same
    // thread and the same tick, after the maps may have despawned an add of the cached scan.
    ai::BossTacticsScanScope bossTacticsScan;
    ai::ReleaseWalkoutPet(bot);
    ++aiUpdateTick;
    AiObjectContext* context = aiObjectContext;
    std::unique_ptr<PerformanceMonitorOperation> pmo;
    if (sPlayerbotAIConfig.perfMonEnabled)
    {
        std::string mapString = WorldPosition(bot).isInstance() ? "I" : std::to_string(bot->GetMapId());
        pmo = sPerformanceMonitor.start(PERF_MON_TOTAL, "PlayerbotAI::UpdateAI " + mapString, nullptr, bot->GetMapId(), bot->GetInstanceId());
    }

    SC_PHASE("UpdateAI.entry", bot ? bot->GetName().c_str() : "(null)");

    // Before every engine and before any early return: a pet that reacted to the charmed member on its own, or kept
    // an attack from before the charm, is stood down even while this bot's AI is throttled or yielding.
    SettlePetStance();
    UpdateCharmedAllyPetHold();
    UpdateCharmedAllyAttackHold();
    ai::UpdateThreatWipeHold(this);
    ai::GuideStopHeld(this);

    // One line when a creature takes this bot (Possess 17244, any creature charm) and one when it lets it go. Logging only.
    ObjectGuid const takenBy = bot->GetCharmerGUID();
    if ((!takenBy.IsEmpty() && !takenBy.IsPlayer()) != creatureCharmed)
    {
        creatureCharmed = !creatureCharmed;
        if (creatureCharmed)
            sLog.outString("TortoiseBots: %s is possessed by creature %u (health %u%%)", bot->GetName().c_str(),
                takenBy.GetEntry(), uint32(bot->GetHealthPct()));
        else
            sLog.outString("TortoiseBots: %s is released (health %u%%)", bot->GetName().c_str(), uint32(bot->GetHealthPct()));
    }

    // The mage area-spell clock runs on the group's fight, on every update (at most every 250 ms): not tied to action
    // selection (a long channel skips the decision turns) and not to attack or pull orders (OnCombatStarted runs on
    // those before any fight, while the bot is still walking up).
    ObserveMageFightClock();

    // AiPlayerbot.ReactionMetrics (#1281): the stay in a harmful ground effect, one look per 250 ms, also while the AI sleeps.
    if (sPlayerbotAIConfig.reactionMetrics)
        TickReactionHazard();

    // TEMP JUMP HACK (jump tests only, disabled): uncomment to make a running bot near a real player, in combat or not, jump
    // at every AI turn.
    // if (bot->IsInWorld() && bot->IsAlive() && !bot->IsInFlight() && !IsJumping() && HasPlayerNearby() &&
    //     !bot->movespline->Finalized())
    //     DoSpecificAction("jump", ai::Event("jump hack", "random"), true);

    // A player's `jump` order that got no search time (JumpAction::Execute), tried again for kJumpOrderKeepMs.
    if (keptJumpOrder.armed && !IsJumping())
    {
        Player* const owner = keptJumpOrder.Due(WorldTimer::getMSTime(), bot->IsInCombat()) ? ObjectAccessor::FindPlayer(keptJumpOwner)
            : nullptr;
        if (!owner)
            keptJumpOrder.armed = false;
        else if (bot->IsInWorld() && bot->IsAlive() && !bot->IsInFlight())
        {
            // A jump that throws is not tried again.
            bool returned = false;
            TortoiseBots::orderguard::AtExit const drop([this, &returned] { if (!returned) keptJumpOrder.armed = false; });
            DoSpecificAction("jump", ai::Event("jump order", keptJumpAsked, owner), true);
            returned = true;
        }
    }

    // The next jump of a series of random running jumps (JumpAction::Execute), once the previous one has landed. A bot that
    // stopped, fights or cannot jump ends the series.
    if (GetJumpChainLeft() && !IsJumping())
    {
        if (!bot->movespline->Finalized() && bot->IsInWorld() && bot->IsAlive() && !bot->IsInFlight() && !bot->IsInCombat())
        {
            SetJumpChainLeft(GetJumpChainLeft() - 1);
            if (!DoSpecificAction("jump", ai::Event("jump chain", "random"), true))
                SetJumpChainLeft(0);
        }
        else
            SetJumpChainLeft(0);
    }

    // Action log scope (AiPlayerbot.ActionLogScope = commanded): re-read at most
    // every 15 s per bot, here because the group, binding and hire lookups are
    // world-thread state. One branch while the log is off.
    botdiag::BotActionLog::RefreshScope(this);

    // A Headless bot has no client to finish a cinematic
    // (CMSG_COMPLETE_CINEMATIC), so any cinematic started mid-session - e.g.
    // a camera game object used before RpgUseTrigger excluded the type -
    // would leave it untargetable (Unit::IsTargetable) until logout. Member
    // read only, no DB/scan; the OnPlayerLogin call keeps owning first login.
    if (CinematicMgr* cinematic = bot->GetCinematicMgr(); cinematic && cinematic->IsOnCinematic())
        cinematic->EndCinematic();

    // Issue #984: a Headless bot never sends CMSG_AREATRIGGER, so a scripted
    // area trigger (Zum'rah's at_zumrah) never fired for an all-bot party. Run
    // the script of a trigger the bot just walked into, as the client would
    // (dungeons only, not raids).
    // A few position tests against the bot's map's index, twice a second: the listed
    // triggers, and those the bot's dungeon run has armed (its move steps' triggers until they fired).
    if (areaTriggerCheckDelay > elapsed)
        areaTriggerCheckDelay -= elapsed;
    else
    {
        areaTriggerCheckDelay = ai::kBotAreaTriggerCheckMs;
        std::vector<uint32_t> const* runArmed = TortoiseBots::BotCommands::RunArmedAreaTriggers(bot);
        if (!sPlayerbotAIConfig.botAreaTriggerIds.empty() || runArmed)
            ai::UpdateBotAreaTriggers(bot, areaTriggerState, runArmed);
    }

    // revalidate the
    // cached master pointer against ObjectAccessor BEFORE any code
    // path can deref it. If the master Player was destroyed since
    // SetMaster() was called (typical when master logs out /
    // disconnects), FindPlayer returns nullptr or a different live
    // pointer. We null `master` defensively. The masterGuid shadow
    // (set in SetMaster, see PlayerbotAI.h) is the safe lookup key —
    // we never deref the cached `master` pointer in this check.
    if (master)
    {
        Player* live = !masterGuid.IsEmpty() ? ObjectAccessor::FindPlayer(masterGuid) : nullptr;
        if (live != master)
        {
            master = nullptr;
        }
    }

    // A bound master whose player is between maps is still connected but out of
    // the world, so the check above dropped the pointer; put it back for every
    // bot once the player is in the world again. Never keep an out-of-world
    // pointer.
    Player* const boundMaster = masterGuid.IsEmpty() ? nullptr : ObjectAccessor::FindConnectedPlayer(masterGuid);
    bool const boundMasterBetweenMaps = boundMaster && !boundMaster->IsInWorld();
    if (!master && boundMaster && !boundMasterBetweenMaps)
        master = boundMaster;

    // Issue #846: after the master check, so the gate sees the live master.
    PublishChatGate();
    // Player-led drink hold (FollowDrinkHoldPolicy.h): a healer (below 60 %
    // mana) or another mana user (below 40 %) who is drinking finishes the
    // drink to 90 % while the real player stays within 60 yd on the same map,
    // nobody in the party fights and nobody is below 60 % health. A fight, a
    // wound, the player walking past 60 yd or a new map stands the bot at
    // once; reaching 90 % or the drink's end only releases the hold and the
    // meal runs to its end. An explicit order of the real player who leads
    // breaks the hold at once and holds drinks and food off for 20 s unless
    // the bot has arrived, the player has stood still for 5 s and nobody
    // fights; rest, drink, eat and stay clear that stamp. Bot-led runs and
    // raids keep their old rules.
    {
        uint32 const nowMs = WorldTimer::getMSTime();
        // The leading player's stand clock: the arrival quiet of an order's hold-off.
        if (master && master != bot && master->IsInWorld() && master->IsAlive() && bot && bot->IsInWorld())
        {
            bool const moved = master->isMoving() || !masterStillSeen ||
                masterStillGuid != master->GetGUID() ||
                std::fabs(master->GetPositionX() - masterStillX) > 0.5f ||
                std::fabs(master->GetPositionY() - masterStillY) > 0.5f;
            if (moved)
            {
                masterStillSeen = true;
                masterStillGuid = master->GetGUID();
                masterStillX = master->GetPositionX();
                masterStillY = master->GetPositionY();
                masterStillSinceMs = nowMs ? nowMs : 1;
            }
        }
        else if (!master || !master->IsInWorld() || !master->IsAlive())
        {
            masterStillSeen = false;
            masterStillGuid = ObjectGuid();
            masterStillSinceMs = 0;
        }
        bool const seatedMeal = bot && bot->IsInWorld() && bot->IsSitState() &&
            (HasSeatedMeal(true) || HasSeatedMeal(false));
        ai::FollowDrinkHoldInput in;
        bool lostMaster = false;
        bool const validMaster = master && master != bot;
        bool const orderMaybe = orderedMs != 0 && nowMs - orderedMs < ai::kDrinkHoldOrderGapMs;
        bool const watchMeal = followDrinkHold || seatedMeal || orderMaybe;
        Map* const map = bot && bot->IsInWorld() ? bot->FindMap() : nullptr;
        bool const dungeon = map && map->IsNonRaidDungeon();
        in.masterOnSameMap = (watchMeal || dungeon) && validMaster && map && master->IsInWorld() &&
            master->IsAlive() && master->GetMap() == map;
        in.masterDistanceYd = in.masterOnSameMap ? bot->GetDistance(master) : 0.0f;
        in.followingDungeonMaster = dungeon && in.masterDistanceYd > ai::kDrinkHoldNearYd && context &&
            HasStrategy("follow", BOT_STATE_NON_COMBAT) && !HasStrategy("stay", BOT_STATE_NON_COMBAT) &&
            !HasStrategy("guard", BOT_STATE_NON_COMBAT) && AI_VALUE(Unit*, "follow target") == master;
        if (bot && bot->IsInWorld() && (watchMeal || in.followingDungeonMaster))
        {
            in.playerLed = validMaster && ai::FollowDrinkHoldPlayerLed(HasRealPlayerMaster(),
                TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed);
            if (in.playerLed)
            {
                Group* const group = bot->GetGroup();
                in.raid = (group && group->isRaidGroup()) || (map && map->IsRaid());
                if (!in.raid)
                {
                    bool const drinkingNow = bot->IsSitState() && HasSeatedMeal(true);
                    if (drinkingNow)
                        followDrinkHoldDrinkSeenMs = nowMs ? nowMs : 1;
                    in.usesMana = bot->GetMaxPower(POWER_MANA) > 0;
                    in.drinkingNow = drinkingNow;
                    in.msSinceDrinkAura = drinkingNow ? 0 :
                        (bot->IsSitState() && followDrinkHoldDrinkSeenMs ?
                            nowMs - followDrinkHoldDrinkSeenMs : ai::kDrinkHoldAuraGapMs + 1);
                    in.healer = ContainsStrategy(STRATEGY_TYPE_HEAL);
                    in.restToFull = context && AI_VALUE(bool, "rest to full");
                    in.manaPct = GetManaPercent();
                    in.anyoneInCombat = sServerFacade.IsInCombat(bot) || IsGroupMemberNearInCombat();
                    in.anyoneBelowHealth = bot->GetHealthPct() < ai::kDrinkHoldMemberHealthPct;
                    if (group && (!in.anyoneInCombat || !in.anyoneBelowHealth))
                        for (Player* member : LiveGroupMembers(group))
                        {
                            if (!member || member == bot || !member->IsInWorld() || !member->IsAlive() ||
                                member->GetMapId() != bot->GetMapId())
                                continue;
                            in.anyoneInCombat = in.anyoneInCombat || (sServerFacade.IsInCombat(member) &&
                                (member->GetVictim() || !member->getAttackers().empty()));
                            in.anyoneBelowHealth = in.anyoneBelowHealth ||
                                member->GetHealthPct() < ai::kDrinkHoldMemberHealthPct;
                            if (in.anyoneInCombat && in.anyoneBelowHealth)
                                break;
                        }
                    in.msSincePlayerOrder = orderedMs ? nowMs - orderedMs : ai::kDrinkHoldOrderGapMs + 1;
                    in.msPlayerStill = masterStillSeen ? nowMs - masterStillSinceMs : 0;
                }
            }
            else if (followDrinkHold && (!validMaster || !master->IsInWorld() || !master->IsAlive()))
                lostMaster = true;
        }
        in.msPlayerFar = ai::FollowDrinkHoldFarMs(in, nowMs, followDrinkHoldFarSinceMs, followDrinkHoldFarSeenMs);
        bool const newHold = ai::FollowDrinkHoldNext(followDrinkHold, in);
        bool const breakHold = lostMaster || ai::FollowDrinkHoldBreaks(in);
        followDrinkHoldOrderOff = ai::FollowDrinkHoldOrderBlocks(in);
        bool const healNow = seatedMeal && HasSeatedMeal(true) && !isWaiting && !HasStrategy("stay", GetState()) &&
            ai::HealSightTarget(this, bot, true);
        if (seatedMeal && (healNow || ai::FollowDrinkHoldDungeonBreak(in) || (followDrinkHold && breakHold) ||
            followDrinkHoldOrderOff))
        {
            bot->SetStandState(UNIT_STAND_STATE_STAND);
            ResetAIInternalUpdateDelay();
        }
        followDrinkHold = newHold && !healNow;
        followDrinkHoldSeat = !healNow &&
            ai::FollowDrinkHoldStaysSeated(in.playerLed, in.raid, seatedMeal, newHold, breakHold);
    }

    // Sample the leader's path on every AI tick, because the follow action is
    // not called while the core follow runs: a straggler needs the points from
    // before it fell behind, and a back-off needs the ground the group came from.
    UpdateLeadTrail();
    UpdatePlayerSwimTrail();
    UpdateOwnerShoreTrail();
    bool const trackedShoreWalking = KeepTrackedShore();
    if (deferredFollow && !ai::UnderwaterClimbHolds(this, bot))
    {
        Event const event = *deferredFollow;
        deferredFollow.reset();
        if (bot->IsInWorld() && bot->IsAlive() && !bot->IsBeingTeleported() && !bot->IsInFlight())
            DoSpecificAction("follow chat shortcut", event, true);
    }
    UpdateOwnTrail();
    // The player's own way, his jumps included, and the catch-up that brings a bot beside him when it still cannot follow
    // (AiPlayerbot.FollowOwnerSteps, AiPlayerbot.CatchUpToOwner).
    if (trackedShoreWalking || OwnerShoreReady())
        ownerSteps.ResetWalk();
    else
        UpdateOwnerSteps();
    if (ai::UpdatePlayerFollowWalk(this))
        ResetAIInternalUpdateDelay();

    // An attack order, damage taken or a fight in the group ends a meal sleep at
    // once unless a spell is being cast; the bot stands so the meal cannot re-sleep.
    if (aiInternalUpdateDelay > 0 && (mealSleepSinceMs != 0 ||
        (aiInternalUpdateDelay > sPlayerbotAIConfig.globalCoolDown && HasSeatedAura(bot))))
    {
        bool const casting = bot->IsNonMeleeSpellCast(true);
        bool const botFighting = sServerFacade.IsInCombat(bot) || bot->GetVictim() != nullptr ||
            !bot->getAttackers().empty();
        bool const attackOrdered = !context->GetValue<ObjectGuid>("explicit attack target")->Get().IsEmpty();
        // Who needs mana first drinks on while the others fight; only an order or an enemy on himself gets him up.
        bool const needsMana = bot->GetPowerType() == POWER_MANA &&
            GetManaPercent() < sPlayerbotAIConfig.mediumMana;
        bool const groupFighting = !botFighting && !attackOrdered && !needsMana && (IsGroupMemberNearInCombat() ||
            RunFightHolds((uint32)context->GetValue<int32>("manual int", "run fight until ms")->Get(),
                WorldTimer::getMSTime()));
        if (ai::MealSleepEndsOnFight(true, isWaiting, casting, botFighting, attackOrdered, groupFighting))
        {
            if (bot->IsSitState())
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            ResetAIInternalUpdateDelay();
            mealSleepSinceMs = 0;
            context->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
            context->GetValue<std::list<ObjectGuid>>("attackers")->Reset();
            context->GetValue<bool>("has attackers")->Reset();
        }
    }

    if(aiInternalUpdateDelay > elapsed)
    {
        aiInternalUpdateDelay -= elapsed;
    }
    else
    {
        aiInternalUpdateDelay = 0;
        isWaiting = false;
    }

    // #1296: a channel that ends early (Drain Soul on a mob that died, a broken Mind Flay) left the AI asleep for the
    // channel's full duration: a warlock stood idle 15 s. The sleep ends once nothing is cast or channelled any more.
    if (channelWaitSpellId)
    {
        if (!aiInternalUpdateDelay)
            channelWaitSpellId = 0;
        else if (!bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) && !bot->IsNonMeleeSpellCast(false, false, true))
        {
            channelWaitSpellId = 0;
            if (aiInternalUpdateDelay > sPlayerbotAIConfig.reactDelay)
                aiInternalUpdateDelay = sPlayerbotAIConfig.reactDelay;
        }
    }

    // A melee reach sleeps the walk it measured at its start, and the enemy comes to meet the bot.
    if (!arrivalTarget_.IsEmpty())
    {
        if (!aiInternalUpdateDelay || arrivalSleepSerial_ != sleepSerial)
            arrivalTarget_.Clear();
        else if (aiInternalUpdateDelay > sPlayerbotAIConfig.reactDelay)
        {
            Unit* const enemy = GetUnit(arrivalTarget_);
            ai::ReachArrivalFacts facts;
            facts.sameSleep = true;
            facts.hostileAlive = enemy && sServerFacade.IsAlive(enemy) && !sServerFacade.IsFriendlyTo(bot, enemy);
            facts.inMelee = facts.hostileAlive && bot->IsWithinMeleeRange(enemy) &&
                bot->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS);
            facts.waiting = isWaiting;
            facts.casting = bot->IsNonMeleeSpellCast(true);
            uint32 const delay = ai::DelayAfterArrival(facts, aiInternalUpdateDelay, sPlayerbotAIConfig.reactDelay);
            if (delay != aiInternalUpdateDelay)
            {
                aiInternalUpdateDelay = delay;
                arrivalTarget_.Clear();
            }
        }
    }

    UpdateStaleCombatMobs(elapsed);

    // cancel logout in combat
    if (bot->GetSession()->isLogingOut())
    {
        if (sServerFacade.IsInCombat(bot) || (master && sServerFacade.IsInCombat(master) && sServerFacade.GetDistance2d(bot, master) < 30.0f))
        {
            WorldPackets::Character::LogoutCancel cancel{ WorldPacket(CMSG_LOGOUT_CANCEL) };
            bot->GetSession()->HandleLogoutCancelOpcode(cancel);
            if (std::string const text = BOT_TEXT("logout_cancel"); !text.empty())   // no text table: say nothing, never the raw key
                TellPlayer(GetMaster(), text);
        }
    }

    // Leontiesh - fix movement desync
    bool botMoving = false;
    if (!bot->IsStopped() || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE)
        botMoving = true;
    if (!bot->GetMotionMaster()->Empty())
        botMoving = true;


    if (botMoving && !bot->IsBeingTeleported() && bot->IsInWorld())
    {
        isMoving = true;
    }
    else if (isMoving)
    {
        if (!bot->IsInFlight())
            StopMoving();

        isMoving = false;
    }


    // wake up if in combat
    bool isCasting = bot->IsNonMeleeSpellCast(true);
    if (sServerFacade.IsInCombat(bot))
    {
        if (!inCombat && tbhost::fishing::StopForCombat(this))
            isCasting = bot->IsNonMeleeSpellCast(true);
        if (!inCombat && !isCasting && !isWaiting)
        {
            ResetAIInternalUpdateDelay();
            // REACT_ACTIVITY has its own cache slot (separate from ALL_ACTIVITY above) that
            // can still be holding a stale "inactive" verdict from just before combat started -
            // force a fresh check now instead of waiting up to 5s for it to expire on its own.
            AllowActivity(REACT_ACTIVITY, true);
        }
        else if (!AllowActivity())
        {
            if (AllowActivity(ALL_ACTIVITY, true))
                ResetAIInternalUpdateDelay();
        }

        inCombat = true;
    }
    else
    {
        if (inCombat && !isCasting && !isWaiting)
            ResetAIInternalUpdateDelay();

        inCombat = false;

        // Wake up a resting bot when its group starts fighting (#133). A meal
        // puts the AI to sleep for up to 27 s and the bot's own combat flag
        // only rises once it hits something, so a caster sitting behind the
        // tank kept eating through the pull and its CC order. Cheap checks
        // first: only a bot that is asleep, seated and has a food or drink
        // aura looks at its group. The run leader's mark wakes it wherever it
        // sits, the member test seeing nobody on the ticks between kills and
        // beyond sight distance. Standing drops the aura, so this fires once;
        // the fresh attackers make "combat start" fire on the next tick.
        if (aiInternalUpdateDelay > 0 && !isWaiting && bot->IsSitState() &&
            HasSeatedAura(bot) &&
            (IsGroupMemberNearInCombat() ||
                RunFightHolds((uint32)aiObjectContext->GetValue<int32>("manual int", "run fight until ms")->Get(),
                    WorldTimer::getMSTime())))
        {
            bot->SetStandState(UNIT_STAND_STATE_STAND);
            aiObjectContext->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
            aiObjectContext->GetValue<bool>("has attackers")->Reset();
            ResetAIInternalUpdateDelay();
        }

        // Follow-first: a seated bot whose master walks out of follow range
        // stands at once instead of finishing the meal. Same shape as the
        // combat wake-up above: cheap checks first, fires once (standing
        // drops the aura), the follow row owns the next tick.
        if (aiInternalUpdateDelay > 0 && !isWaiting && bot->IsSitState() &&
            HasSeatedAura(bot) && master && master->IsInWorld() && master->isMoving() &&
            (HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)) &&
            !followDrinkHold &&
            ai::FollowOverridesDowntime(sServerFacade.GetDistance2d(bot, master), GetRange("follow")))
        {
            bot->SetStandState(UNIT_STAND_STATE_STAND);
            ResetAIInternalUpdateDelay();
        }

        if (mealSleepSinceMs != 0)
        {
            uint32 const nowMs = WorldTimer::getMSTime();
            if (aiInternalUpdateDelay == 0 || ai::MealSleepOver(mealSleepSinceMs, mealSleepUntilMs, nowMs))
                mealSleepSinceMs = 0;
            else if (!isWaiting && ai::MealSleepBroken(mealSleepSinceMs, mealSleepUntilMs, nowMs,
                         bot->IsSitState() && HasSeatedAura(bot)))
            {
                mealSleepSinceMs = 0;
                ResetAIInternalUpdateDelay();
            }
        }

        // A meal's sleep is only a guess at the time to full: stand once
        // every meal the bot has is done instead of sitting on full bars.
        if (aiInternalUpdateDelay > 0 && !isWaiting && bot->IsSitState() && HasSeatedAura(bot))
        {
            bool const drinking = HasSeatedMeal(true);
            bool const eating = HasSeatedMeal(false);
            bool const manaFull = bot->GetPowerType() != POWER_MANA ||
                bot->GetPower(POWER_MANA) >= bot->GetMaxPower(POWER_MANA);
            if ((drinking || eating) && (!drinking || manaFull) &&
                (!eating || bot->GetHealth() >= bot->GetMaxHealth()))
            {
                bot->SetStandState(UNIT_STAND_STATE_STAND);
                ResetAIInternalUpdateDelay();
            }
        }
    }

    // force stop if moving but should not
    // The magma latch can outlive its spline. During the reclaim wait, the escape itself is checked by spline ID.
    if (!bot->IsStopped() && !IsJumping() && !CanMove(false, CurrentReclaimWalkPurpose()) &&
        (!ai::ExitLatchBlocks(this, bot) || PartyReclaimHeld()) &&
        !bot->IsInFlight() && !bot->HasUnitFlag(UNIT_FLAG_FLEEING) &&
        !bot->HasUnitFlag(UNIT_FLAG_CONFUSED))
    {
        StopMoving();
    }

    // The dungeon strategy does not run the breath watchdog for a companion reclaiming outdoors.
    if (partyReclaimHold_.Started() && reclaimBreath_.NeedsUpdate(bot->IsUnderWater()) && PartyReclaimHeld())
        ai::SurfaceForBreath(this, bot);

    // land after knockback/jump
    uint32 curTime = WorldTimer::getMSTime();
    if (jumpTime && (jumpTime < curTime || (jumpTime + 10000 < curTime)))
    {
        // might be not needed
        if (GetJumpDestination())
        {
            bot->Relocate(jumpDestination.getX(), jumpDestination.getY(), jumpDestination.getZ());
        }

        // normal landing
        if (!fallAfterJump)
        {
            auto const flags = bot->m_movementInfo.GetMovementFlags() & MOVEMENTFLAG_SWIMMING;
            bot->m_movementInfo.SetMovementFlags(static_cast<MovementFlags>(flags));
            bot->m_movementInfo.jump = MovementInfo::JumpInfo();
            sLog.outDetail("%s: Jump: Landed, landTime: %u", bot->GetName().c_str(), curTime);

            // Turtle's Player::IsFalling() reads the fall start (m_fallStartZ), which only the core's own
            // CMSG_MOVE_FALL_LAND handling clears; an AI-synthesized land packet is unreliable there. A ForeverCore
            // flight is landed by the host watcher, which leaves the same bookkeeping. Clear the start here on both,
            // so a landing never leaves the bot stuck on a fall it already finished.
            bot->SetFallInformation(0, 0.0f);
            jumpTime = 0;
            fallAfterJump = false;
            ResetJumpDestination();

            // A move the core resumed after a moving jump is running already: the bot runs on instead of stopping.
            if (bot->movespline->Finalized())
                bot->StopMoving();
            TortoiseBots::swim::Update(bot);
        }
        // falling after hitting something
        else
        {
            //bot->SetFallInformation(0, bot->m_movementInfo.pos.GetPositionZ());
            bot->m_movementInfo.AddMovementFlag(MOVEMENTFLAG_FALLING);
            // simulate falling
            float landingHeight = bot->m_movementInfo.pos.GetPositionZ();
            bot->UpdateAllowedPositionZ(bot->m_movementInfo.pos.GetPositionX(), bot->m_movementInfo.pos.GetPositionY(), landingHeight);
            // A long way down is not always a fall. Where the map's floor lookup misses the
            // structure the bot stands on - a WMO deck over terrain: a custom cave 180yd over
            // its terrain, Stormwind's streets 36yd over theirs - UpdateAllowedPositionZ answers
            // with the terrain beneath, and the bot "falls" through the floor onto ground that
            // has no way back up (seen: a dungeon tank that hopped once in a chase, and the
            // random bots that collect under Stormwind). The navmesh knows better: a walkable
            // polygon AT OR UNDER the feet means the bot has landed. Failing that, a fall
            // deeper than AiPlayerbot.JumpHeightLimit is refused - the bot stays at the
            // height the jump ended on.
            if (bot->m_movementInfo.pos.GetPositionZ() - landingHeight > 5.0f)
            {
                // ClosestCorrectPoint's box spans kFeetProbeDepth either side of its query
                // point; centering the query kFeetProbeDepth below the feet puts the top of
                // the box AT the feet, so only floor at or under the bot can be found. A deck
                // over the head (a canal bridge) must not count as landing ground - it would
                // snap the landing above where the jump ended.
                WorldPosition feet(bot->GetMapId(), bot->m_movementInfo.pos.GetPositionX(), bot->m_movementInfo.pos.GetPositionY(), bot->m_movementInfo.pos.GetPositionZ() - ai::TeleportLandingPolicy::kFeetProbeDepth);
                if (feet.isMmapLoaded(bot->GetInstanceId()) && feet.ClosestCorrectPoint(ai::TeleportLandingPolicy::kFeetProbeRange, ai::TeleportLandingPolicy::kFeetProbeDepth, bot->GetInstanceId()))
                    landingHeight = std::min(feet.getZ(), bot->m_movementInfo.pos.GetPositionZ());
                else if (bot->m_movementInfo.pos.GetPositionZ() - landingHeight > sPlayerbotAIConfig.jumpHeightLimit)
                    landingHeight = bot->m_movementInfo.pos.GetPositionZ();
            }

            SetJumpTime(curTime + ai::TeleportLandingPolicy::SimulatedFallMs(bot->m_movementInfo.pos.GetPositionZ() - landingHeight) + 1000);
            fallAfterJump = false;
            jumpDestination = WorldPosition(bot->GetMapId(), bot->m_movementInfo.pos.GetPositionX(), bot->m_movementInfo.pos.GetPositionY(), landingHeight);
            sLog.outDetail("%s: Jump: Falling simulated, height: %f, timeToLand %u", bot->GetName().c_str(), landingHeight, jumpTime);
            TortoiseBots::swim::Update(bot);
        }
    }

    // cheat options
    if (bot->IsAlive() && ((uint32)GetCheat() > 0 || (uint32)sPlayerbotAIConfig.botCheatMask > 0 || (uint32)sPlayerbotAIConfig.rndBotCheatMask > 0))
    {
        if (HasCheat(BotCheatMask::health))
            bot->SetHealth(bot->GetMaxHealth());
        if (HasCheat(BotCheatMask::mana) && bot->GetPowerType() == POWER_MANA)
            bot->SetPower(POWER_MANA, bot->GetMaxPower(POWER_MANA));
        if (HasCheat(BotCheatMask::power) && bot->GetPowerType() != POWER_MANA)
            bot->SetPower(bot->GetPowerType(), bot->GetMaxPower(bot->GetPowerType()));
        if (HasCheat(BotCheatMask::cooldown))
            bot->GetSpellHistory()->ResetAllCooldowns();
        if (HasCheat(BotCheatMask::repair))
        {
            // The "repair" cheat is meant to mean gear never actually breaks, but nothing
            // ever called PlayerbotAI::DurabilityLoss() (the only place that checked this
            // cheat before applying durability loss) - normal combat/death durability loss
            // goes through the core engine directly and bypasses it entirely. Left
            // unrepaired, a broken (0-durability) weapon makes every spell that needs it
            // fail CanCastSpell with SPELL_FAILED_EQUIPPED_ITEM_CLASS forever, regardless of
            // range, since that failure has nothing to do with distance - this is what was
            // permanently soft-locking hunters on their current target. Only pay for the
            // repair scan when something is actually below full durability.
            bool needsRepair = false;
            for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
            {
                Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
                if (item && *item->m_itemData->MaxDurability &&
                    *item->m_itemData->Durability < *item->m_itemData->MaxDurability)
                {
                    needsRepair = true;
                    break;
                }
            }
            if (needsRepair)
                bot->DurabilityRepairAll(false, 0.0f, false);
        }
        if (HasCheat(BotCheatMask::movespeed))
        {
            bot->SetSpeedRate(MOVE_WALK, 10.0f);
            bot->SetSpeedRate(MOVE_RUN, 10.0f);
            bot->SetSpeedRate(MOVE_SWIM, 10.0f);
        }
        if (HasCheat(BotCheatMask::breath))
        {
            // The camp/breath cheat has no ForeverCore counterpart.
        }
        if (HasCheat(BotCheatMask::item) && (bot->GetClass() == CLASS_HUNTER || bot->GetClass() == CLASS_ROGUE || bot->GetClass() == CLASS_WARRIOR))
        {
            // The item cheat's guarded stacks (host/TbFreeAmmo.cpp): its own new CheatAmmo stack for the weapon and
            // level, never an existing stack; nothing for a player's own character or while the party rule serves it.
            TortoiseBots::freeammo::RefillCheatAmmo(bot);
            // The item cheat also hands a rogue or warrior the level's thrown
            // weapon; a bow/gun holder keeps its ammo instead.
            TortoiseBots::freeammo::EnsureCheatThrown(bot);
        }
        // Never-empty kit rations (owner addendum): pool-only sibling of the
        // ammo refill above. The cheat eat/drink runs on spells, so the stack
        // only shrinks through sharing/selling/destroying - top it back up
        // every tick, same as ammo. One stack each; bags fit (3x14 now).
        RefillPoolRations();
        // Owner rule (auto-tools kit): same cheat block, same tick. Rogues
        // keep max lockpicking + Thieves' Tools; Bronze carriers in BWL get
        // one Hourglass Sand; MC visitors get one Quintessence.
        EnsureAutoToolsKit();
    }

    // Spec/talent/profession line in the guild public note: talent changes
    // refresh at once (ApplyTalents); this picks up skill-ups, throttled.
    RefreshPublicNote();

    // Alt level sync - level up non-random bots to match master level
    if (sPlayerbotAIConfig.syncAltLevelToMaster && bot->IsAlive() && master && !sRandomBotFacade.IsRandomBot(bot)
        && bot->GetGroup() && master->GetGroup() && IsSafe(master) && bot->GetGroup()->GetLeaderGUID() == master->GetGUID())
    {
        uint32 botLevel = bot->GetLevel();
        uint32 masterLevel = master->GetLevel();
        uint32 maxLevel = sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL);

        if (botLevel < masterLevel && botLevel < maxLevel)
        {
            bot->GiveLevel(botLevel + 1);

            if (sPlayerbotAIConfig.hasLog("bot_events.csv"))
            {
                sPlayerbotAIConfig.logEvent(this, "AltLevelSync", ObjectGuid(),
                    "Leveled from " + std::to_string(botLevel) + " to " + std::to_string(bot->GetLevel()) +
                    " (master: " + std::to_string(masterLevel) + ")");
            }
        }
    }

    // Viscidus (opt-in "viscidus glob focus", map 531 only): sample the encounter.
    UpdateViscidus(this);

    // Update facing
    SC_PHASE("UpdateAI.UpdateFaceTarget", bot ? bot->GetName().c_str() : "(null)");
    UpdateFaceTarget(elapsed, minimal);

    // Opt-in Fankriss roles: a healer able to heal from where it stands stops
    // walking, and the raid's shared Spawn hand-off and the no-AoE rule run
    // before a long cast or action delay could postpone them.
    UpdateFankrissHealing(this);
    UpdateFankrissFocus(this);

    // Opt-in Patchwerk roles (Naxxramas only, so no other map pays for them).
    if (bot->GetMapId() == 533)
    {
        AiObjectContext* context = aiObjectContext;
        if (UpdatePatchwerkSafety(this))
            return;
        // Interrupt only offensive filler, before a long cast or action delay
        // can postpone reacting to a Patchwerk tank's falling health.
        if (StopUnsafeRaidHealerFiller(this))
            SetAIInternalUpdateDelay(0);

        // Keep one shared opening clock on the assigned main, including while
        // the raid is waiting outside combat. Never restart it for late DPS joins.
        if (HasStrategy("patchwerk main", BotState::BOT_STATE_COMBAT))
            aiObjectContext->GetValue<PatchwerkOpeningWindow>("patchwerk opening window")->Get();
        if (PatchwerkDpsOpeningHold(this))
        {
            if (bot->GetVictim() && bot->GetVictim()->GetEntry() == 16028)
                bot->AttackStop();
            for (uint32 slot : {uint32(CURRENT_GENERIC_SPELL), uint32(CURRENT_CHANNELED_SPELL), uint32(CURRENT_AUTOREPEAT_SPELL), uint32(CURRENT_MELEE_SPELL)})
                if (Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot)))
                    if (spell->m_spellInfo && PatchwerkOpeningBlocksSpell(this, spell->m_spellInfo->Id,
                        aiObjectContext->GetValue<Unit*>("current target")->Get()))
                    {
                        ai::LogCastCancel(this, "patchwerk_opening", CurrentSpellTypes(slot));
                        bot->InterruptSpell(CurrentSpellTypes(slot));
                    }
            if (Pet* pet = bot->GetPet())
                if (pet->GetVictim() && pet->GetVictim()->GetEntry() == 16028)
                    pet->AttackStop();
        }

        // Do not leave the main on the ordinary pull-end action delay while its
        // rendezvoused soakers start swinging. The action consumes only a landed,
        // explicit Patchwerk main pull and never cancels an unlanded shot.
        if (HasStrategy("patchwerk main", BotState::BOT_STATE_COMBAT))
        {
            PatchwerkMainEngageAction opening(this);
            Event event("patchwerk main opening");
            opening.Execute(event);
        }

        // A player-ordered Patchwerk pull stages the soakers beside its main
        // tank before combat. Never erase stay/follow or let staging arm an attack.
        bool const soakStaging = GetPatchwerkSoakPuller(this) != nullptr;
        bool const soakWasStaging = AI_VALUE2(bool, "manual bool", "patchwerk soak staging");
        SET_AI_VALUE2(bool, "manual bool", "patchwerk soak staging", soakStaging);
        if (soakWasStaging && !soakStaging)
        {
            StopMoving();
            ResetAIInternalUpdateDelay();
        }
        if (soakStaging)
        {
            if (!soakWasStaging)
            {
                ai::LogCastCancelNonMelee(this, "patchwerk_soak_stage", false);
                bot->InterruptNonMeleeSpells(false);
                ResetAIInternalUpdateDelay();
                if (sPlayerbotAIConfig.hasLog("bot_events.csv"))
                    sPlayerbotAIConfig.logEvent(this, "PatchwerkSoakStage", ObjectGuid(), "joining main before pull");
            }
            if (CanUpdateAIInternal())
            {
                PatchwerkSoakStageAction staging(this);
                Event event("patchwerk soak staging");
                staging.Execute(event);
                if (GetAIInternalUpdateDelay() < 250)
                    SetAIInternalUpdateDelay(250);
            }
            return;
        }

        // Assigned soakers must not wait for their own combat flag or a
        // non-combat buff/rest delay. Orders and anchors stay intact: the
        // exception lasts only while the encounter is active.
        bool const soakActive = GetPatchwerkSoakBoss(this) != nullptr;
        bool const soakWasActive = AI_VALUE2(bool, "manual bool", "patchwerk soak active");
        SET_AI_VALUE2(bool, "manual bool", "patchwerk soak active", soakActive);
        if (soakActive)
        {
            if (!soakWasActive)
            {
                WakePatchwerkPullMain(this);
                ai::LogCastCancelNonMelee(this, "patchwerk_soak_engage", false);
                bot->InterruptNonMeleeSpells(false);
                ResetAIInternalUpdateDelay();
                if (sPlayerbotAIConfig.hasLog("bot_events.csv"))
                    sPlayerbotAIConfig.logEvent(this, "PatchwerkSoakEngage", ObjectGuid(), "group engaged; preparing stance and melee");
            }
            PatchwerkSoakEngageAction opening(this);
            if (opening.isUseful())
            {
                if (CanUpdateAIInternal() && opening.isPossible())
                {
                    Event event("patchwerk soak opening");
                    opening.Execute(event);
                    // Respect a stance GCD or movement delay; bound failed retries.
                    if (GetAIInternalUpdateDelay() < 250)
                        SetAIInternalUpdateDelay(250);
                }
                return;
            }
        }
    }

    bool const hadOpening = !inCombat && !playerPullEnded_ && !playerPullTarget_.IsEmpty() && IsTank(bot) &&
        ai::PlayerOpeningPriorityActive(playerPullStartedMs_, WorldTimer::getMSTime());
    UpdatePlayerPull();
    StartPlayerPullSwing();
    UpdateOrderedRogueOpener();

    if (aiInternalUpdateDelay > ai::kRetargetDelayMs && (inCombat || hadOpening) && TortoiseBots::aoe::PlayerLedDungeon(bot))
    {
        Unit* const target = AI_VALUE(Unit*, "current target");
        aiInternalUpdateDelay = ai::DelayAfterTargetLoss(aiInternalUpdateDelay,
            !target || !target->IsAlive() || !bot->IsValidAttackTarget(target),
            retargetableCombatSleep_ && arrivalSleepSerial_ == sleepSerial, isWaiting,
            bot->IsNonMeleeSpellCast(false, false, true));
    }
    bool doMinimalReaction = minimal || !AllowActivity(REACT_ACTIVITY);

#ifdef PLAYERBOT_ELUNA
    // used by eluna
    if (Eluna* e = bot->GetEluna())
        e->OnUpdateAI(this, bot->GetName());
#endif

    // Only update the internal ai when no reaction is running and the internal ai can be updated
    SC_PHASE("UpdateAI.UpdateAIReaction", bot ? bot->GetName().c_str() : "(null)");
    if (!UpdateAIReaction(elapsed, doMinimalReaction, bot->IsInFlight()) && !trackedShoreWalking && CanUpdateAIInternal())
    {
        // Update the delay with the spell cast time
        Spell* currentSpell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (currentSpell && (currentSpell->getState() == SPELL_STATE_CHANNELING) && (currentSpell->GetTimer() > 0U))
        {
            SetAIInternalUpdateDelay(currentSpell->GetTimer() + sPlayerbotAIConfig.reactDelay);

            // Cancel the update if the new delay increased
            if (!CanUpdateAIInternal())
            {
                return;
            }
        }

        SC_PHASE("UpdateAI.UpdateAIInternal", bot ? bot->GetName().c_str() : "(null)");
        UpdateAIInternal(elapsed, minimal);

        bool min = minimal;
        // test fix lags because of BG
        if (!inCombat)
            min = true;

        if (bot && HasRealPlayerMaster())
            min = false;

        SC_PHASE("UpdateAI.YieldAIInternalThread", bot ? bot->GetName().c_str() : "(null)");
        YieldAIInternalThread(min);
    }
    SC_PHASE("UpdateAI.exit", bot ? bot->GetName().c_str() : "(null)");
}

// The reaction cast guard's heal read (ReactionCastGuardPolicy.h): the spell heals outright (Flash Heal, Holy
// Light, Regrowth's direct part) or over time (Renew, a Regrowth's bloom), by its effects. The bot role read
// (IsHealSpell) also carries class-icon shortcuts and the max-health heal; the guard wants the heal itself.
static bool ReactionCastIsHeal(SpellInfo const* entry)
{
    if (!entry)
        return false;
    for (size_t i = 0; i < std::min<size_t>(MAX_EFFECT_INDEX, entry->GetEffects().size()); ++i)
    {
        SpellEffectInfo const& eff = entry->GetEffects()[i];
        if (eff.Effect == SPELL_EFFECT_HEAL || eff.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL)
            return true;
    }
    return false;
}

bool PlayerbotAI::UpdateAIReaction(uint32 elapsed, bool minimal, bool isStunned)
{
    if (bot)
    {
        ObjectGuid const charmer = bot->GetCharmerGUID();
        bool const damageBreakCharm = !charmer.IsEmpty() && !charmer.IsPlayer() &&
            ai::HeldCharmBreakBelowPct([this](std::uint32_t spellId) { return bot->HasAura(spellId); }) != 0;
        if (ai::CreatureCharmYields(sPlayerbotAIConfig.dungeonRunCharmYield ||
                (charmer.IsCreatureOrVehicle() && PlayerLedCharmProtection()), !charmer.IsEmpty(),
                charmer.IsPlayer(), damageBreakCharm))
        {
            reactionEngine->Reset();
            return false;
        }
    }
    bool reactionFound;
    std::unique_ptr<PerformanceMonitorOperation> pmo;
    if (sPlayerbotAIConfig.perfMonEnabled)
    {
        std::string mapString = WorldPosition(bot).isInstance() ? "I" : std::to_string(bot->GetMapId());
        pmo = sPerformanceMonitor.start(PERF_MON_TOTAL, "PlayerbotAI::UpdateAIReaction " + mapString, nullptr, bot->GetMapId(), bot->GetInstanceId());
    }
    const bool reactionInProgress = reactionEngine->Update(elapsed, minimal, isStunned, reactionFound);
    pmo.reset();

    if(reactionFound)
    {
        // If new reaction found force stop current actions (if required)
        const Reaction* reaction = reactionEngine->GetReaction();
        if(reaction)
        {
            // The pick decides the break, before the action's Execute can find it has nothing to do. A positioning
            // reaction that ends in a no-op more often than not (`boss tactics seek`, `raid spread`) therefore leaves
            // a healer's heal alone once it is under way (ReactionCastGuardPolicy.h, AiPlayerbot.ReactionHealCastGuardPct).
            const bool interruptCast = reaction->ShouldInterruptCast();
            ReactionCastRead cast;
            if (interruptCast)
            {
                // The generic slot as the core counts it: a cast bar counts down in PREPARING, the channel phase is
                // CASTING (this core has no separate channeling state). Any other state is a spell left behind after
                // its cast finished, not a heal under way, and stays 0 so the break goes ahead.
                if (Spell* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL))
                {
                    cast.state = spell->getState();
                    cast.remainingMs = spell->GetTimer();
                    // A channel counts its duration down, while GetCastTime() holds the pre-channel cast time
                    // (usually 0); a cast bar counts its cast time down.
                    cast.totalMs = cast.state == SPELL_STATE_CHANNELING && spell->m_spellInfo
                        ? spell->m_spellInfo->CalcDuration(bot) : spell->GetCastTime();
                    cast.isHeal = ReactionCastIsHeal(spell->m_spellInfo);
                }
            }

            if (!reaction->DefersCastBreak() && ReactionCastBreakDue(interruptCast, reaction->YieldsToHealCast(),
                    sPlayerbotAIConfig.reactionHealCastGuardPct, IsHeal(bot), &cast) &&
                reactionEngine->CastBreakAllowed(reaction->GetAction()))
            {
                // The reaction engine's own cancel: the label splits it from the target picks and the walks, and
                // names the reaction that broke the cast.
                std::string const site = "reaction_cast:" + reaction->GetAction()->getName();
                InterruptSpell(true, site.c_str());
            }

            if (reaction->ShouldInterruptMovement())
            {
                StopMoving();
            }
        }
    }

    return reactionInProgress;
}

// The leader's recent positions for the raid/dungeon trail catch-up and the
// cleared-ground back-off (FollowTrailPolicy.h), plus the bot's own steps when
// the leader adds nothing. Per follower, dropped as soon as the pair leaves an
// instance group, so it never carries a stale route.
void PlayerbotAI::UpdateLeadTrail()
{
    Map* map = bot ? bot->FindMap() : nullptr;
    bool const followingDock = !std::get<0>(followDock).IsEmpty();
    Unit* const guide = map && aiObjectContext && (bot->GetGroup() || followingDock) ?
        aiObjectContext->GetValue<Unit*>("follow target")->Get() : nullptr;
    if (followingDock && (!guide || !guide->GetTransport() || guide->FindMap() != map))
    {
        if (std::get<2>(followDock) == bot->movespline->GetId() && !bot->movespline->Finalized())
            StopMoving(false);
        followDock = {};
        followGround = {};
    }
    if (guide && bot->GetGroup() && guide->IsPlayer() && guide->FindMap() == map &&
        guide->GetTransGUID().IsEmpty() && ai::GroundStopOnFoot(guide->ToPlayer()))
        followGround = {guide->GetGUID(), map, guide->GetPosition()};
    if (!bot || !map || !bot->GetGroup() || !(map->IsDungeon() || map->IsRaid()) || !aiObjectContext)
    {
        leadTrail.clear();
        return;
    }

    Unit* followTarget = aiObjectContext->GetValue<Unit*>("follow target")->Get();
    if (!followTarget || followTarget == bot || !followTarget->IsPlayer() || !bot->IsAlive() ||
        !followTarget->IsAlive() || !IsSafe(followTarget) || bot->GetMapId() != followTarget->GetMapId() ||
        bot->GetTransport() || followTarget->GetTransport())
    {
        leadTrail.clear();
        return;
    }
    // When the leader camps (at the entrance, on a boss seat) he adds no new
    // points, so bots walking in would record nothing to go back along. Fall
    // back to the bot's own recent steps: out of combat it only walks cleared
    // ground, and the 2 yd sample keeps it to one record per AI tick.
    if (FollowTrailRecord(leadTrail, followTarget->GetPositionX(), followTarget->GetPositionY(),
        followTarget->GetPositionZ()))
        return;
    if (!bot->IsInCombat() && !followTarget->IsInCombat())
        FollowTrailRecord(leadTrail, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
}

ai::PlayerSwimTrail* PlayerbotAI::GetPlayerSwimTrail(Unit* target, bool active)
{
    if (!target || playerSwimTarget != target->GetGUID() || playerSwimMap != bot->GetMapId() ||
        playerSwimInstance != bot->GetInstanceId() ||
        (active && (!PlayerDungeonSwimFollow(target) || (!ai::PlayerSwimInLiquid(target) &&
            TortoiseBots::aoe::PlayerLedDungeon(bot) && !playerSwimTrail.HasPendingWet() &&
            !playerSwimTrail.swimWaypoint && !playerSwimTrail.breathReturn &&
            playerSwimTrail.swimSpline != bot->movespline->GetId()))))
        return nullptr;
    return &playerSwimTrail;
}

void PlayerbotAI::UpdatePlayerSwimTrail()
{
    Map const* const map = bot->FindMap();
    if (!map || !map->IsDungeon() || map->IsRaid())
    {
        if (!playerSwimTarget.IsEmpty())
        {
            playerSwimTrail.Clear();
            playerSwimTarget = ObjectGuid();
        }
        return;
    }

    Unit* const target = aiObjectContext->GetValue<Unit*>("follow target")->Get();
    Player* const leader = target && target != bot && IsRealPlayer(target) ? target->ToPlayer() : nullptr;
    bool const mixed = leader && TortoiseBots::aoe::PlayerLedDungeon(bot);
    bool const wet = ai::PlayerSwimInLiquid(leader);
    if (!leader || !bot->IsAlive() || !leader->IsAlive() || !leader->IsInWorld() || leader->GetVehicle() ||
        (mixed && (leader->GetTransport() || leader->IsFlying() || leader->IsInFlight())) ||
        bot->IsBeingTeleported() || leader->IsBeingTeleported() || bot->FindMap() != leader->FindMap() ||
        (mixed ? !wet && !GetPlayerSwimTrail(leader) :
            !ai::InSwimmableWater(leader) && !(GetPlayerSwimTrail(leader) && InWaterForApproach(leader))) ||
        TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed)
    {
        playerSwimTrail.Clear();
        playerSwimTarget = ObjectGuid();
        return;
    }

    if (!GetPlayerSwimTrail(leader))
    {
        playerSwimTrail.Clear();
        playerSwimTarget = leader->GetGUID();
        playerSwimMap = bot->GetMapId();
        playerSwimInstance = bot->GetInstanceId();
    }
    if (mixed && playerSwimTrail.Last() && bot->movespline->Finalized() && !playerSwimTrail.breathReturn &&
        bot->GetExactDist(leader) <= GetRange("follow") + bot->GetCombatReach() + leader->GetCombatReach() &&
        bot->IsWithinLOSInMap(leader, LINEOFSIGHT_ALL_CHECKS))
    {
        auto const shortcut = playerSwimTrail.directSwimStart;
        auto const spline = playerSwimTrail.swimSpline;
        playerSwimTrail.Clear();
        if (!wet)
        {
            // A swimmer whose shortcut just ended still needs it for the way ashore to a player who waits on the bank.
            if (shortcut && ai::InSwimmableWater(bot))
            {
                playerSwimTrail.directSwimStart = shortcut;
                playerSwimTrail.swimSpline = spline;
            }
            return;
        }
    }
    playerSwimTrail.Record({leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ()},
        WorldTimer::getMSTime(), !mixed || wet, mixed);
    if (auto const& p = playerSwimTrail.breathReturn;
        p && bot->GetExactDist(p->x, p->y, p->z) > ai::kPlayerSwimBreathReturnYd)
        playerSwimTrail.breathReturn.reset();
    // A shore leg owns its spline before the bot reaches swimmable water.
    if (playerSwimTrail.failedSince &&
        (bot->IsInCombat() || IsStateActive(BotState::BOT_STATE_COMBAT) ||
            HasStrategy("stay", GetState()) || !CanMove() ||
            (!ai::InSwimmableWater(bot, true) && !bot->movespline->Finalized() &&
                playerSwimTrail.swimSpline != bot->movespline->GetId())))
        playerSwimTrail.ResetProgress();
}

bool PlayerbotAI::TrackedShoreRunning() const
{
    return trackedShore.spline && !bot->movespline->Finalized() && *trackedShore.spline == bot->movespline->GetId();
}

bool PlayerbotAI::TrackedDiveFighting(Player* guide)
{
    if (RecentHostileDamager())
        return true;
    auto const inReach = [&](Unit* target)
    {
        return target && target->IsAlive() && target->FindMap() == bot->FindMap() && bot->IsValidAttackTarget(target) &&
            (bot->IsWithinMeleeRange(target) || (IsRanged(bot) && bot->GetDistance(target) <= GetRange("spell"))) &&
            bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
    };
    auto const& attackers = bot->getAttackers();
    return inReach(bot->GetVictim()) || inReach(aiObjectContext->GetValue<Unit*>("current target")->Get()) ||
        (guide && inReach(guide->GetVictim())) || std::any_of(attackers.begin(), attackers.end(), inReach);
}

bool PlayerbotAI::TrackedDiveFinishing()
{
    Map* const map = bot->FindMap();
    if (!trackedShoreDiving || trackedDiveApproaching || !TrackedShoreRunning() || !map ||
        bot->GetMapId() != trackedShoreMap || bot->GetInstanceId() != trackedShoreInstance ||
        !bot->IsInWorld() || !bot->IsAlive() || bot->IsBeingTeleported())
        return false;

    if (!trackedDivePastEdge)
    {
        float const z = bot->GetPositionZ();
        float const floor = map->GetHeight(bot->GetPhaseShift(), bot->GetPositionX(), bot->GetPositionY(),
            z + 0.5f, true, 2.5f);
        trackedDivePastEdge = floor <= INVALID_HEIGHT || floor > z + 0.5f || z - floor > 2.0f;
    }
    return trackedDivePastEdge;
}

bool PlayerbotAI::KeepTrackedShore()
{
    auto const release = [&]
    {
        if (TrackedShoreRunning())
            StopMoving();
        if (trackedShore.spline)
            ResetAIInternalUpdateDelay();
        trackedShore.spline.reset();
        trackedShore.accepted = false;
        trackedShoreDiving = false;
        trackedDiveApproaching = false;
        trackedDivePastEdge = false;
        return false;
    };
    if (trackedShoreDiving && trackedShoreGuide.IsEmpty())
        return TrackedDiveFinishing() || release();

    auto const canTrack = [](Player* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsBeingTeleported() &&
            !player->GetTransport() && !player->GetVehicle() && !player->IsInFlight() && !player->IsFlying();
    };
    char const* const anchor = HasStrategy("stay", BOT_STATE_NON_COMBAT) ? "stay" :
        (HasStrategy("guard", BOT_STATE_NON_COMBAT) ? "guard" : nullptr);
    Group* const group = bot->GetGroup();
    Player* guide = group ? GetLiveMaster() : nullptr;
    if (group && (!guide || guide->GetGroup() != group || !IsRealPlayer(guide)))
        guide = ObjectAccessor::FindPlayer(group->GetLeaderGUID());
    Map* const map = bot->FindMap();
    bool const stopTracking = (!anchor && !HasStrategy("follow", BOT_STATE_NON_COMBAT)) ||
        HasStrategy("wander", BOT_STATE_NON_COMBAT) || HasStrategy("runaway", BOT_STATE_NON_COMBAT) ||
        !group || !canTrack(bot) || !canTrack(guide) || !map || guide->FindMap() != map ||
        guide == bot || guide->GetGroup() != group || !IsRealPlayer(guide) || IsRealPlayer();
    if (stopTracking || trackedShoreMap != bot->GetMapId() || trackedShoreInstance != bot->GetInstanceId() ||
        trackedShoreGuide != guide->GetGUID())
    {
        trackedShore.lastWet.reset();
        trackedShore.firstDry.reset();
        trackedDive = {};
        trackedShoreWhy = nullptr;
        trackedShoreGuide.Clear();
        if (TrackedDiveFinishing())
            return true;
        release();
        if (stopTracking)
            return false;

        trackedShoreMap = bot->GetMapId();
        trackedShoreInstance = bot->GetInstanceId();
        trackedShoreGuide = guide->GetGUID();
    }

    bool const dungeon = map->IsDungeon() && !map->IsRaid();
    Unit* const followTarget = dungeon ? aiObjectContext->GetValue<Unit*>("follow target")->Get() : nullptr;
    bool const followingOther = followTarget && followTarget != guide;
    if (followingOther)
    {
        trackedDive = {};
        if (trackedShoreDiving)
            return TrackedDiveFinishing() || release(); // the new order starts when he has landed
    }

    uint32 const now = WorldTimer::getMSTime();
    FollowTrailPoint const lead{guide->GetPositionX(), guide->GetPositionY(), guide->GetPositionZ()};
    auto const* swimTrail = followTarget == guide && TortoiseBots::aoe::PlayerLedDungeon(bot) ?
        GetPlayerSwimTrail(guide, true) : nullptr;
    bool const guideSwimming = swimTrail && ai::PlayerSwimInLiquid(guide);
    bool const guideWet = guideSwimming || ai::InWaterForApproach(guide);
    bool const guideInLiquid = guideSwimming || guide->IsInWater() || guide->IsUnderWater() ||
        (trackedDive.firstWet && ai::InSwimmableWater(guide));
    // Above the surface is not ashore yet: the way out ends where he has ground under his feet.
    // Looked at every tick while he climbs out, else four times a second (his last dry point is what a dive starts from).
    bool const climbingOut = trackedShore.AwaitingDry(now);
    bool const lookAtGround = climbingOut || (dungeon && now - trackedGroundMs >= 250);
    bool const grounded = lookAtGround && !guideInLiquid && !guide->IsFalling() && [&]
    {
        trackedGroundMs = now;
        float const ground = map->GetHeight(guide->GetPhaseShift(), lead.x, lead.y, lead.z + 2.0f, true, 4.0f);
        if (ground <= INVALID_HEIGHT || std::fabs(ground - lead.z) > 1.0f)
            return false;
        LiquidData liquid{};
        bool const hasLiquid = map->GetLiquidStatus(guide->GetPhaseShift(), lead.x, lead.y, ground, {}, &liquid) !=
            LIQUID_MAP_NO_WATER;
        return ai::TrackedShoreEntry::DryFloor(ground, hasLiquid ? std::optional<float>{liquid.level} : std::nullopt);
    }();
    if ((!guideInLiquid && trackedDive.firstWet) || (guideWet && !trackedDive.firstWet))
        trackedShoreWhy = nullptr;
    if (dungeon && !followingOther && (guideInLiquid || grounded))
        trackedDive.Record(lead, guideInLiquid, now);
    bool const diving = guideInLiquid && trackedDive.firstWet;
    bool const ashore = !guideWet && !guide->IsFalling() && (grounded || trackedShore.firstDry);
    if (guideWet || ashore)
        trackedShore.Record(lead, guideWet, now);
    else
        trackedShore.RecordAir(lead, now);
    if (swimTrail && ((guideSwimming && ai::PlayerSwimInLiquid(bot)) ||
        (swimTrail->swimSpline == bot->movespline->GetId() && !bot->movespline->Finalized())))
        return release();
    bool const finishedApproach = trackedDiveApproaching && bot->movespline->Finalized() &&
        trackedShore.spline == bot->movespline->GetId();
    if (trackedShoreDiving)
    {
        if (!TrackedShoreRunning() && !trackedDiveApproaching)
            return release();
        if (finishedApproach)
            trackedDive.lastCheck.reset();
        // Stopping the spline over open water leaves the bot in midair.
        if (TrackedDiveFinishing())
            return true;
    }
    if (trackedShore.spline && diving != trackedShoreDiving)
        release();
    bool const underwater = bot->IsUnderWater();
    bool const wet = underwater || ai::InWaterForApproach(bot);
    auto const& shore = diving ? trackedDive.lastDry : trackedShore.firstDry;
    if (!shore)
        return release();
    if (!TrackedShoreRunning())
    {
        if (diving ? (!trackedDive.Recent(now) || bot->IsInWater() || underwater || ai::InSwimmableWater(bot)) :
                (!wet || !trackedShore.Recent(now)))
            return release();
    }
    auto const refuse = [&](char const* why)
    {
        if (why && trackedShoreWhy != why)
            ai::NoteFollowPlace(bot, guide, shore->x, shore->y, shore->z, why);
        trackedShoreWhy = why;
        return release();
    };
    FollowTrailPoint const here{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    bool const early = diving && trackedDive.Early(now, here) && ai::InSwimmableWater(guide);
    // Asked at the launch only: he walks on while the last bots still climb out behind him.
    if (!early && !TrackedShoreRunning() && !(diving ? trackedDive.Nearby(here, lead) : trackedShore.Nearby(here, lead)))
        return refuse(diving ? "dive refused: far" : "shore refused: far");
    if (diving && !bot->movespline->Finalized())
    {
        auto const* avoid = dynamic_cast<AvoidAoeAction*>(aiObjectContext->GetAction("avoid aoe"));
        if (avoid && avoid->OwnsHazardWalk())
            return release();
    }
    if (diving ? TrackedDiveFighting(guide) : (bot->IsInCombat() || guide->IsInCombat() || IsStateActive(BOT_STATE_COMBAT)))
        return refuse(diving ? "dive refused: combat" : "shore refused: combat");
    if (ai::SurfacingForBreath(this) || LiquidEscapeRunning())
        return refuse(diving ? "dive refused: surfacing or escaping" : "shore refused: surfacing or escaping");
    if (!ai::OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot)) || tbhost::ride::HoldsMovement(bot) ||
        IsJumping() || !CanMove() || PartyHoldFollow(guide) || ai::StandLeashHoldsMember(this, bot) ||
        !aiObjectContext->GetValue<ObjectGuid>("explicit attack target")->Get().IsEmpty())
        return refuse(diving ? "dive refused: held" : "shore refused: held");

    if (diving && HasStrategy("stay", BOT_STATE_NON_COMBAT))
        return refuse("dive refused: stay");
    if (anchor)
    {
        auto const& positions = aiObjectContext->GetValue<PositionMap&>("position")->Get();
        auto const at = positions.find(anchor);
        if (at == positions.end() || !at->second.valueSet || at->second.mapId != bot->GetMapId())
            return diving ? refuse("dive refused: held") : release();
        FollowTrailPoint const goal{at->second.x, at->second.y, at->second.z};
        if (TrackedShoreExit::Distance(here, goal) <= GetRange("follow") ||
            TrackedShoreExit::Distance(lead, goal) > TrackedShoreExit::kGuideDriftYd)
            return diving ? refuse("dive refused: held") : release();
    }

    LastMovement const& movement = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
    bool const reachedDiveEdge = finishedApproach && movement.plannedRouteEndFull;
    int32 const breath = bot->GetMirrorTimerLeft(BREATH_TIMER);
    if (ai::BreathWatchEnabled(bot, movement.breathSurfaceSinceMs != 0) && HasStrategy("dungeon", BOT_STATE_NON_COMBAT) &&
        !(breath < 0 && bot->HasAuraType(SPELL_AURA_WATER_BREATHING)) &&
        BotSwimPolicy::BreathWatchDue(underwater, breath, now, movement.breathUnderwaterSinceMs,
            movement.breathSurfaceSinceMs, movement.breathRetrySinceMs))
        return refuse(diving ? "dive refused: breath" : "shore refused: breath");
    if (TrackedShoreRunning())
        return true;
    // Another step (a hazard, a dodge) took the swim's place: it is not ours to stop.
    if (trackedShore.spline && *trackedShore.spline != bot->movespline->GetId())
        trackedShore.accepted = false;
    trackedShore.spline.reset();
    if (diving)
    {
        auto const holdEdge = [&]
        {
            if (!early)
                return false;
            if (!bot->movespline->Finalized() ||
                bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
                StopMoving(false);
            return true;
        };
        if (!trackedDive.Try(now, early && trackedDive.PastEdge(lead)))
            return holdEdge();
        MovementAction dive(this, "follow tracked dive");
        char const* why = nullptr;
        bool approaching = false;
        if (!dive.LaunchTrackedDive(guide, trackedDive, early || reachedDiveEdge, approaching, why))
        {
            refuse(why);
            return holdEdge();
        }
        trackedShoreWhy = nullptr;
        trackedShoreDiving = true;
        trackedDiveApproaching = approaching;
        trackedShore.spline = bot->movespline->GetId();
        ResetAIInternalUpdateDelay();
        return true;
    }
    if (!trackedShore.Try(wet, now))
    {
        if (trackedShore.accepted && !bot->movespline->Finalized())
            StopMoving();
        return trackedShore.accepted;
    }

    MovementAction climb(this, "follow tracked shore");
    char const* why = nullptr;
    trackedShore.accepted = climb.LaunchTrackedShore(guide, trackedShore, why);
    if (!trackedShore.accepted && why && trackedShoreWhy != why)
        ai::NoteFollowPlace(bot, guide, trackedShore.firstDry->x, trackedShore.firstDry->y, trackedShore.firstDry->z, why);
    trackedShoreWhy = why;
    if (!trackedShore.accepted)
        return false;
    trackedShore.spline = bot->movespline->GetId();
    ResetAIInternalUpdateDelay();
    return true;
}

void PlayerbotAI::UpdateOwnerShoreTrail()
{
    if (!sPlayerbotAIConfig.followPlayerWaterTrack && !ownerShoreMap)
        return;
    Map const* const map = bot->FindMap();
    bool const dungeon = map && map->IsDungeon() && !map->IsRaid();
    bool const watch = dungeon && ai::DungeonRunSwimOn(bot->GetMapId()) && HasStrategy("dungeon", BOT_STATE_NON_COMBAT);
    Unit* const target = watch ? aiObjectContext->GetValue<Unit*>("follow target")->Get() : nullptr;
    Player* const guide = target && target != bot && IsRealPlayer(target) ? target->ToPlayer() : nullptr;
    bool const grouped = guide && !IsRealPlayer() && bot->GetGroup() && guide->GetGroup() == bot->GetGroup() &&
        guide->FindMap() == map;
    bool const live = ownerShore.spline == bot->movespline->GetId() && !bot->movespline->Finalized();
    bool const escaping = LiquidEscapeRunning();
    auto const stop = [&]
    {
        if (live && !escaping)
            StopMoving();
    };
    if (!ai::OwnerShoreEnabled(sPlayerbotAIConfig.followPlayerWaterTrack, dungeon, watch, grouped) ||
        !bot->IsAlive() || !guide->IsAlive() || !guide->IsInWorld() || !bot->IsInWorld() ||
        guide->IsBeingTeleported() || bot->IsBeingTeleported() || guide->GetTransport() || guide->GetVehicle() ||
        guide->IsFlying() || guide->IsInFlight() || !ai::OwnerFollowRoleAllowed(TortoiseBots::run::RunRoleOf(bot)))
    {
        stop();
        if (ownerShoreMap)
        {
            ownerShore = {};
            ownerShoreMap = nullptr;
        }
        return;
    }
    if (map != ownerShoreMap || guide->GetGUID() != ownerShorePlayer)
    {
        stop();
        ownerShore = {};
        ownerShoreMap = map;
        ownerShorePlayer = guide->GetGUID();
    }

    bool const wet = ai::InWaterForApproach(guide);
    uint32 const now = WorldTimer::getMSTime();
    if (ownerShore.Record({guide->GetPositionX(), guide->GetPositionY(), guide->GetPositionZ()}, wet, now))
    {
        stop();
        return;
    }
    ai::FollowTrailPoint const position{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
    if (escaping)
    {
        ownerShore.resume |= ownerShore.spline && ownerShore.Distance(ownerShore.goal, position) > 1.0f;
        ownerShore.surfaces = 0;
        ownerShore.spline.reset();
        ownerShore.ready = false;
        ownerShore.UpdateStall(now, position);
        return;
    }
    bool const botWet = bot->IsInWater() || bot->IsUnderWater() || ai::InSwimmableWater(bot, wet);
    bool const following = HasStrategy("follow", BOT_STATE_NON_COMBAT) && !HasStrategy("stay", BOT_STATE_NON_COMBAT);
    bool const fighting = bot->IsInCombat() || guide->IsInCombat();
    bool const blocked = !CanMove() || bot->GetTransport() || bot->GetVehicle() || bot->IsFlying() ||
        PartyHoldFollow(guide) || ai::StandLeashHoldsMember(this, bot) ||
        !aiObjectContext->GetValue<ObjectGuid>("explicit attack target")->Get().IsEmpty();
    ownerShore.Interrupt(following, fighting, blocked, live, stop);
    if (!following || fighting || blocked)
    {
        ownerShore.UpdateStall(now, position);
        return;
    }

    bool const breath = ai::SurfacingForBreath(this);
    if (wet && breath)
    {
        if (ownerShore.spline)
            stop();
        ownerShore.lastProbe.reset();
        ownerShore.fallbackSince.reset();
    }
    if (ownerShore.spline && (!live || (wet && breath)))
    {
        ownerShore.resume |= ownerShore.Distance(ownerShore.goal, position) > 1.0f;
        ownerShore.spline.reset();
    }
    ownerShore.ready = ownerShore.Ready(botWet, now, position);
    if (wet && breath)
        ownerShore.ResetStall();
    else
        ownerShore.UpdateStall(now, position);
}

ai::OwnerTrail const* PlayerbotAI::GetRecentFollowTrail() const
{
    auto const& steps = recentFollowTrail.steps;
    auto* const group = bot->GetGroup();
    if (steps.size() < 2 || WorldTimer::getMSTime() - steps.front().ms > 10000u || !group ||
        group->GetLeaderGUID() != recentFollowLeader || group->GetGUID() != recentFollowGroup ||
        bot->FindMap() != recentFollowMap)
        return nullptr;
    return &recentFollowTrail;
}

// The bot's own recent steps: the way back for a step out of a ground effect when no heading is free of packs
// (AiPlayerbot.AvoidAoePackGuard). A leader records no lead trail, so his own is the only one. Nothing with the key off.
void PlayerbotAI::UpdateOwnTrail()
{
    auto const* map = bot ? bot->FindMap() : nullptr;
    auto* const group = bot ? bot->GetGroup() : nullptr;
    if (map && map->IsNonRaidDungeon() && group)
    {
        uint32 const now = WorldTimer::getMSTime();
        if (!recentFollowSampleMs || now - *recentFollowSampleMs >= 250u)
        {
            recentFollowSampleMs = now;
            Player* const leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID());
            if (leader && leader != bot && IsRealPlayer(leader) && leader->FindMap() == map &&
                ai::GroundFollowOnFoot(bot) && !bot->IsInCombat() &&
                TortoiseBots::run::RunRoleOf(bot) != ai::OwnerRunRole::BotLed)
            {
                if (map != recentFollowMap || group->GetGUID() != recentFollowGroup ||
                    group->GetLeaderGUID() != recentFollowLeader)
                    recentFollowTrail.Clear();
                recentFollowMap = map;
                recentFollowGroup = group->GetGUID();
                recentFollowLeader = group->GetLeaderGUID();
                auto& steps = recentFollowTrail.steps;
                while (!steps.empty() && now - steps.front().ms > 10000u)
                    steps.pop_front();
                TrailRecord(recentFollowTrail, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    bot->IsFalling(), true, now);
            }
            else
                recentFollowTrail.Clear();
        }
    }
    else if (recentFollowSampleMs)
    {
        recentFollowTrail.Clear();
        recentFollowSampleMs.reset();
    }

    if (!sPlayerbotAIConfig.avoidAoePackGuard || !bot || !bot->FindMap() || !bot->IsAlive() || bot->GetTransport())
    {
        ownTrail.clear();
        return;
    }
    if (ownTrailMap != bot->GetMapId() || ownTrailInstance != bot->GetInstanceId())
    {
        ownTrail.clear();
        ownTrailMap = bot->GetMapId();
        ownTrailInstance = bot->GetInstanceId();
    }
    FollowTrailRecord(ownTrail, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
}

// The player's way for the jumps a follower cannot walk (AiPlayerbot.FollowOwnerSteps) and the catch-up for a bot that still cannot
// get to him (AiPlayerbot.CatchUpToOwner). Karrz's rules (policy/move/OwnerTrailPolicy.h, OwnerCatchUpPolicy.h; Upper Blackrock Spire: a
// run up a chain, a jump to the next, a jump onto the ledge, no route on the navmesh); the world reads and the moves are ours.
//
// Every AI tick the bot copies his steps and jumps (a step every 3 yd, a jump with its take-off, landing and air time). Once a second,
// while he is away and his way has a jump in it, the bot asks the navmesh for a route to him; two looks in a row with none and it
// joins his way at the step it stands by (one it can walk to), and FollowAction::FollowOwnerSteps walks the steps and makes the
// jumps. A bot that fell off or cannot do it is left to the catch-up, which sets it down beside him after 15 s of no way closer.
// Free follow and the followers of a player-led run only; a bot-led run keeps its own summons (ai::OwnerFollowRoleAllowed).
void PlayerbotAI::UpdateOwnerSteps()
{
    Map* map = bot ? bot->FindMap() : nullptr;
    Group* group = bot ? bot->GetGroup() : nullptr;
    // With the dungeon's hold-before-packs follow on, neither half may carry a bot past the pack it holds the bot short of.
    bool const inDungeon = map && map->IsDungeon();
    bool const gapTrail = map && (map->IsDungeon() || map->IsRaid());
    bool stepsOn = OwnerStepsWanted(sPlayerbotAIConfig.followOwnerSteps, sPlayerbotAIConfig.dungeonFollowHoldBeforePacks, inDungeon);
    bool catchUpOn = OwnerCatchUpWanted(sPlayerbotAIConfig.catchUpToOwner, sPlayerbotAIConfig.dungeonFollowHoldBeforePacks, inDungeon);
    if ((!gapTrail && !stepsOn && !catchUpOn) ||
        !map || !group || !aiObjectContext || !bot->IsInWorld() || bot->InBattleground())
    {
        ownerSteps.Reset();
        return;
    }

    OwnerRunRole runRole = OwnerRunRole::None;
    Unit* followTarget = aiObjectContext->GetValue<Unit*>("follow target")->Get();
    Player* owner = followTarget && followTarget != bot && IsRealPlayer(followTarget) ? followTarget->ToPlayer() : nullptr;
    if (!owner)
    {
        // The follow target can be another bot (a line formation hands each bot the one before it): the bot still has the player it
        // answers to. Only an order to follow a given unit (the manual follow target) is that order's, and the bot is left to it.
        bool const ordered = aiObjectContext->GetValue<GuidPosition>("manual follow target")->Get().GetUnit(bot->GetInstanceId()) != nullptr;
        Player* const master = ordered ? nullptr : GetMaster();
        owner = master && master != bot && IsRealPlayer(master) ? master : nullptr;
        if (!owner && !ordered && gapTrail)
            if (Player* const lead = ObjectAccessor::FindPlayer(group->GetLeaderGUID()); lead && IsRealPlayer(lead))
                owner = lead;
    }
    if (!owner || !owner->IsInWorld() || owner->GetGroup() != group || owner->FindMap() != map ||
        !OwnerFollowRoleAllowed(runRole = TortoiseBots::run::RunRoleOf(bot)))
    {
        ownerSteps.Reset();
        return;
    }
    // The modes: the steps need the follow mode, the catch-up only that the player has not parked or freed the bot (stay, guard, free).
    stepsOn = stepsOn && OwnerStepsModeOk(HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT));
    bool const recordSteps = stepsOn || gapTrail;
    catchUpOn = catchUpOn && OwnerCatchUpModeOk(HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT),
        HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT), HasStrategy("free", BotState::BOT_STATE_NON_COMBAT),
        HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT));
    if (!recordSteps && !catchUpOn)
    {
        ownerSteps.Reset();
        return;
    }

    uint32 const nowMs = WorldTimer::getMSTime();
    uint64 const ownerKey = owner->GetGUID().GetCounter();
    if (ownerSteps.ownerKey != ownerKey || ownerSteps.mapId != map->GetId() || ownerSteps.instanceId != map->GetInstanceId())
    {
        if (gapTrail)
        {
            auto& move = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
            move.ClearFollowRefusal();
        }
        ownerSteps.Reset();
        ownerSteps.ownerKey = ownerKey;
        ownerSteps.mapId = map->GetId();
        ownerSteps.instanceId = map->GetInstanceId();
    }

    // #577 (live round 3): the catch-up's landing is his own world position for 30 s after he stood on a platform, not
    // the near point (which resolves to the floor under the tram or into the water beside a pier).
    if (owner->GetTransport())
        ownerSteps.lastAboardMs = nowMs;

    // Water breaks the foot trail unless the swim trail records that part of the same player's route.
    auto const carried = [](Player* p)
    {
        return p->IsInFlight() || p->GetTransport() || p->GetVehicle() || p->IsBeingTeleported() || p->IsInWater() || p->IsFlying();
    };
    bool const ownerGone = !owner->IsAlive() || owner->HasPlayerFlag(PLAYER_FLAGS_GHOST);
    bool const ownerUsable = !ownerGone && !carried(owner);
    float const gap = bot->GetDistance(owner);
    if (gapTrail && ownerUsable && gap <= GetRange("follow"))
    {
        auto& move = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
        if (!move.gapFloorBlocked || move.gapBlocked != owner->GetGUID())
            move.ClearFollowRefusal();
    }
    if (recordSteps && !ownerUsable && !ownerGone && ai::PlayerSwimInLiquid(owner) &&
        GetPlayerSwimTrail(owner) && TortoiseBots::aoe::PlayerLedDungeon(bot))
        ownerSteps.trail.has_last = ownerSteps.trail.has_ground = ownerSteps.trail.falling = false;
    else if (recordSteps)
    {
        auto const x = owner->GetPositionX(), y = owner->GetPositionY(), z = owner->GetPositionZ();
        TrailRecord(ownerSteps.trail, x, y, z, owner->IsFalling(), ownerUsable, nowMs);
        if (!sPlayerbotAIConfig.followOwnerSteps && !owner->IsFalling())
            TrimOwnerGapTrail(ownerSteps.trail, x, y, z);
    }
    else
        ownerSteps.trail.Clear();

    bool const botFree = bot->IsAlive() && !bot->IsInCombat() && !bot->IsInFlight() && !bot->GetTransport() && !bot->IsBeingTeleported() &&
        !bot->IsFalling() && !bot->IsInWater();

    // The walk: it ends when he is in a fight or off his feet, or the bot is in one or something else carries it (its own jump is no reason).
    bool const botCarried = !bot->IsAlive() || bot->IsInCombat() || bot->IsInFlight() || bot->GetTransport() || bot->IsBeingTeleported();
    if (ownerSteps.walk.active && (!stepsOn || !ownerUsable || owner->IsInCombat() || botCarried))
    {
        sLog.outString("TortoiseBots: owner steps: %s leaves %s's way, reason: %s", bot->GetName().c_str(), owner->GetName().c_str(),
            !ownerUsable || owner->IsInCombat() ? "the player fights or is not on foot" : "the bot fights or is carried");
        ownerSteps.ResetWalk();
    }

    // Not walking: ask the navmesh for a route to him, at most once a second, and only with a reason (see OwnerProbeWanted) and a jump in his way.
    if (stepsOn && !ownerSteps.walk.active && botFree && ownerUsable && !owner->IsInCombat() && CanMove() && !IsJumping() &&
        int32(nowMs - ownerSteps.probeMs) >= 0)
    {
        ownerSteps.probeMs = nowMs + kOwnerStepsProbeMs;
        LastMovement const& lastMove = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
        bool const lastMoveFailed = lastMove.moveFailReason == MOVE_FAIL_NO_LAND_PATH || lastMove.moveFailReason == MOVE_FAIL_DISPATCH_SHORT ||
            lastMove.moveFailReason == MOVE_FAIL_EMPTY_ROUTE;
        if (!OwnerStepsProbeWorth(ownerSteps.trail, gap) ||
            !OwnerProbeWanted(gap, bot->GetPositionZ() - owner->GetPositionZ(), lastMoveFailed))
            ownerSteps.noRoute = 0;
        else
        {
            PathGenerator path(bot);
            WorldPosition::ExcludeSteepSlopes(path);
            TortoiseBots::perfguard::PathSearchClock const searchClock;
            path.CalculatePath(owner->GetPositionX(), owner->GetPositionY(), owner->GetPositionZ(), false);
            searchClock.Done(path, bot->GetMapId());
            uint32 const type = static_cast<uint32>(path.GetPathType());
            G3D::Vector3 const end = path.GetActualEndPosition();
            float const endGap = owner->GetDistance(end.x, end.y, end.z);
            bool const missing = OwnerRouteMissing((type & PATHFIND_NOPATH) != 0, (type & PATHFIND_SHORTCUT) != 0,
                (type & PATHFIND_INCOMPLETE) != 0, endGap);
            if (OwnerStepsRouteLook(ownerSteps, missing))
            {
                // Pick the step of his way to start from: one near the bot that the navmesh lets it walk to, so steps on the ledge above
                // it are passed over.
                int const join = TrailJoin(ownerSteps.trail, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    [this](TrailStep const& step)
                    {
                        PathGenerator stepPath(bot);
                        WorldPosition::ExcludeSteepSlopes(stepPath);
                        TortoiseBots::perfguard::PathSearchClock const stepClock;
                        stepPath.CalculatePath(step.x, step.y, step.z, false);
                        stepClock.Done(stepPath, bot->GetMapId());
                        uint32 const stepType = static_cast<uint32>(stepPath.GetPathType());
                        G3D::Vector3 const stepEnd = stepPath.GetActualEndPosition();
                        float const dx = stepEnd.x - step.x, dy = stepEnd.y - step.y, dz = stepEnd.z - step.z;
                        return !(stepType & (PATHFIND_NOPATH | PATHFIND_SHORTCUT)) &&
                            !((stepType & PATHFIND_INCOMPLETE) && std::sqrt(dx * dx + dy * dy + dz * dz) > kOwnerRouteEndGapYd);
                    });
                ownerSteps.noRoute = 0;
                TrailBegin(ownerSteps.trail, ownerSteps.walk, join, nowMs);
                if (ownerSteps.walk.active)
                {
                    ownerSteps.nextStepMs = ownerSteps.trail.steps[ownerSteps.walk.next].ms;
                    ownerSteps.joinStepMs = ownerSteps.nextStepMs;
                    ownerSteps.issuedStepMs = 0;
                    sLog.outString("TortoiseBots: owner steps: %s found no walking route to %s (%.0f yd off, %.0f yd %s) and starts on his way at step %d of %d",
                        bot->GetName().c_str(), owner->GetName().c_str(), gap, std::fabs(bot->GetPositionZ() - owner->GetPositionZ()),
                        bot->GetPositionZ() < owner->GetPositionZ() ? "below" : "above", join, int(ownerSteps.trail.steps.size()));
                }
            }
        }
    }

    // The catch-up: 15 looks with no way closer while he is far off or on another level. It never works across maps (the dungeon entry
    // and the run's summons own that) and stands down while he or the bot is fighting, falling, carried or teleporting.
    if (catchUpOn)
    {
        bool const ownerSettled = !ownerGone && !carried(owner) && !owner->IsInCombat() && !owner->IsFalling();
        bool eligible = ownerSettled && bot->IsAlive() &&
            !bot->IsInCombat() && !bot->IsInFlight() && !bot->GetTransport() &&
            !bot->IsFalling() && !bot->IsBeingTeleported() && !bot->GetVehicle() && !IsJumping() &&
            // A movement ban (a run's revive hold, a root, a stun, a fear) means someone else owns the bot: no looks count.
            CanMove();
        // The far rule's limits: not while the bot keeps setting a new best gap, never in a dungeon for a player-led run's follower.
        if (gap > kCatchUpFarYards)
            ownerSteps.closingIn = OwnerFarClosingIn(ownerSteps.farTrack, gap, nowMs);
        else
        {
            ownerSteps.farTrack = OwnerFarTrack();
            ownerSteps.closingIn = false;
        }
        if (gap > kCatchUpFarYards && !OwnerCatchUpFarAllowed(inDungeon, runRole, ownerSteps.closingIn))
            eligible = false;
        if (CatchUpDue(ownerSteps.catchUp, nowMs) &&
            CatchUpUpdate(ownerSteps.catchUp, eligible, false, gap, bot->GetPositionZ() - owner->GetPositionZ(), nowMs))
        {
            // #577 (live rounds 2 and 3): just after the tram, a lift or a boat, the spot beside him is not trustworthy:
            // the core's near-point search resolved to the floor under the tram's station and into the water beside the
            // pier. While he stood on a platform in the last 30 s, land on his own world position. Otherwise the spot
            // beside him is the core's own near-point search. The summon helper is not used: the slice build links a
            // stand-in for it that always answers "no spot" (SliceLinkStubs.cpp), which kept the first live check's far
            // bot where it was.
            float x = owner->GetPositionX(), y = owner->GetPositionY(), z = owner->GetPositionZ();
            if (!OwnerCatchUpOwnSpot(ownerSteps.lastAboardMs, nowMs))
            {
                float nx = x, ny = y, nz = z;
                GetNearPointCompat(owner, bot, nx, ny, nz, 0.0f, std::min(GetRange("follow"), 5.0f), owner->GetOrientation() + float(M_PI));
                float const floorZ = map->GetHeight(PhasingHandler::GetEmptyPhaseShift(), nx, ny, nz + 2.0f);
                bool const inSight = owner->IsWithinLOS(nx, ny, nz, LINEOFSIGHT_ALL_CHECKS);
                if (OwnerBesideSpotSane(owner->GetPositionZ(), nz, floorZ > INVALID_HEIGHT, floorZ, inSight) && OwnerCatchUpLevelOk(owner->GetPositionZ(), nz))
                    x = nx, y = ny, z = nz;
            }
            {
                float const fromX = bot->GetPositionX(), fromY = bot->GetPositionY(), fromZ = bot->GetPositionZ();
                bot->GetMotionMaster()->Clear();
                // A rescue, not a fight change: the core's same-map teleport drops combat and the pet unless told not to.
                bool const moved = bot->TeleportTo(bot->GetMapId(), x, y, z, bot->GetOrientation(),
                    TELE_TO_NOT_LEAVE_COMBAT | TELE_TO_NOT_UNSUMMON_PET);
                if (moved)
                {
                    TortoiseBots::BotCommands::NoteRunBotMoved(bot, "catch-up", fromX, fromY, fromZ, x, y, z,
                        "no headway toward the player it follows");
                    Pet* const pet = bot->GetPet();
                    if (pet && pet->IsInWorld() && pet->IsAlive() && pet->GetMapId() == bot->GetMapId())
                        pet->NearTeleportTo(x, y, z, pet->GetOrientation());
                    ownerSteps.ResetWalk();
                }
                sLog.outString("TortoiseBots: catch-up: %s made no headway toward %s in %u s (%.0f yd off, %.0f yd %s, at %.0f %.0f %.0f): %s",
                    bot->GetName().c_str(), owner->GetName().c_str(), uint32(kCatchUpStrikes * kCatchUpCheckMs / 1000u), gap,
                    std::fabs(fromZ - owner->GetPositionZ()), fromZ < owner->GetPositionZ() ? "below" : "above", fromX, fromY, fromZ,
                    moved ? "teleported next to him" : "teleport refused");
            }
        }
    }
}

void PlayerbotAI::UpdateFaceTarget(uint32 elapsed, bool minimal)
{
    faceTargetUpdateDelay = faceTargetUpdateDelay > elapsed ? faceTargetUpdateDelay - elapsed : 0U;
    if (faceTargetUpdateDelay <= 0U)
    {
        // Only update the target facing when in combat
        if (IsStateActive(BotState::BOT_STATE_COMBAT))
        {
            // Don't update facing if bot is moving
            if (!sServerFacade.isMoving(bot) && !bot->isMoving())
            {
                AiObjectContext* context = GetAiObjectContext();
                Unit* target = AI_VALUE(Unit*, "current target");
                if(target)
                {
                    // Do not update the facing while pulling, nor for the live, unshot Hakkar walk-out puller, which
                    // faces its Son, not its current target (DungeonRunSeekWalkoutFaceCast)
                    Unit* pullTarget = AI_VALUE(Unit*, "pull target");
                    bool const faceCastOn = sPlayerbotAIConfig.dungeonRunSeekWalkoutFaceCast;
                    if (pullTarget == nullptr &&
                        !ai::WalkoutFaceTargetYields(faceCastOn, faceCastOn && ai::IsLiveWalkoutPuller(bot)))
                    {
                        if (!AI_VALUE2(bool, "facing", "current target"))
                        {
                            if (!sServerFacade.UnitIsDead(bot) &&
                                !sServerFacade.IsFrozen(bot) &&
                                !sServerFacade.IsCharmed(bot) &&
                                !bot->IsPolymorphed() &&
                                !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST) &&
                                !bot->IsBeingTeleported() &&
                                !bot->HasAuraType(SPELL_AURA_MOD_CONFUSE) &&
                                !bot->HasAuraType(SPELL_AURA_MOD_STUN) &&
                                !bot->IsInFlight() &&
                                !bot->HasUnitState(UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL))
                            {
                                sServerFacade.SetFacingTo(bot, target);
                                bot->SetInFront(target);
                            }
                        }
                    }
                }
            }
        }

        faceTargetUpdateDelay = minimal ? sPlayerbotAIConfig.reactDelay * 10 : sPlayerbotAIConfig.reactDelay * 5;
    }
}

void PlayerbotAI::SetActionDuration(Action* action, bool playerOrdered)
{
    if (action)
    {
        if(action->IsReaction())
        {
            reactionEngine->SetReactionDuration(action);
        }
        else
        {
            SetAIInternalUpdateDelay(action->GetDuration());
            arrivalTarget_ = action->ArrivalTarget();
            arrivalSleepSerial_ = sleepSerial;
            retargetableCombatSleep_ = false;
            if (!playerOrdered && GetState() == BOT_STATE_COMBAT)
            {
                Unit* const reachTarget = dynamic_cast<ReachTargetAction*>(action) &&
                    TortoiseBots::aoe::PlayerLedDungeon(bot) ? action->GetTarget() : nullptr;
                Unit* const spellTarget = dynamic_cast<CastSpellAction const*>(action) ? action->GetTarget() : nullptr;
                retargetableCombatSleep_ = dynamic_cast<AttackAction const*>(action) ||
                    (spellTarget && bot->IsHostileTo(spellTarget)) || (reachTarget && bot->IsHostileTo(reachTarget));
            }
        }
    }
}

void PlayerbotAI::SetActionDuration(uint32 duration)
{
    SetAIInternalUpdateDelay(duration);
}

std::string const& PlayerbotAI::GetLastExecutedTrigger(BotState state) const
{
    static std::string const empty;
    const Engine* engine = engines[(uint8)state];
    return engine ? engine->GetLastExecutedTrigger() : empty;
}

const Action* PlayerbotAI::GetLastExecutedAction(BotState state) const
{
    const Engine* engine = engines[(uint8)state];
    if(engine)
    {
        return engine->GetLastExecutedAction();
    }

    return nullptr;
}

bool PlayerbotAI::IsImmuneToSpell(uint32 spellId) const
{
    for (std::list<uint32>::iterator i = sPlayerbotAIConfig.immuneSpellIds.begin(); i != sPlayerbotAIConfig.immuneSpellIds.end(); ++i)
    {
        if (spellId == (*i))
        {
            return true;
        }
    }

    return false;
}

bool PlayerbotAI::IsInPve()
{
    return !IsInPvp() && !IsInRaid();
}

bool PlayerbotAI::IsInPvp()
{
    if (IsSafe(bot))
    {
        const bool inDuel = bot->duel && bot->duel->Opponent;
        if (!inDuel)
        {
            const bool inBattleground = bot->InBattleground();
            if (!inBattleground)
            {
                AiObjectContext* context = aiObjectContext;
                const bool isPlayerNear = AI_VALUE(bool, "has enemy player targets");
                if (!isPlayerNear)
                {
                    return false;
                }
            }
        }

        return true;
    }

    return false;
}

bool PlayerbotAI::IsInRaid()
{
    bool inRaidFight = false;
    if (IsSafe(bot))
    {
        const Map* map = bot->FindMap();
        if (map && (map->IsDungeon() || map->IsRaid()))
        {
            inRaidFight = true;
        }
        else if (!IsInPvp() && GetState() == BotState::BOT_STATE_COMBAT)
        {
            AiObjectContext* context = GetAiObjectContext();
            const std::list<ObjectGuid>& attackers = AI_VALUE(std::list<ObjectGuid>, "attackers");
            for (const ObjectGuid& attackerGuid : attackers)
            {
                Creature* creature = GetCreature(attackerGuid);
                if (creature)
                {
                    const CreatureTemplate* creatureInfo = creature->GetCreatureTemplate();
                    if (creatureInfo)
                    {
                        if (creature->isWorldBoss())
                        {
                            inRaidFight = true;
                            break;
                        }
                    }
                }
            }
        }
    }

    return inRaidFight;
}

PlayerTalentSpec PlayerbotAI::GetTalentSpec()
{
    return aiObjectContext->GetValue<PlayerTalentSpec>("talent spec")->Get();
}

void PlayerbotAI::UpdateTalentSpec(PlayerTalentSpec spec)
{
    if(spec == PlayerTalentSpec::TALENT_SPEC_INVALID)
    {
        int talentsTab = 0;
        if(bot->GetLevel() < 10)
        {
            switch (bot->GetClass())
            {
                case CLASS_MAGE:
                {
                    talentsTab = 1;
                    break;
                }

                case CLASS_PALADIN:
                {
                    talentsTab = 0;
                    break;
                }

                case CLASS_PRIEST:
                {
                    talentsTab = 1;
                    break;
                }

                case CLASS_WARRIOR:
                {
                    talentsTab = 2;
                    break;
                }

                case CLASS_ROGUE:
                {
                    talentsTab = 1;
                    break;
                }
            }
        }
        else
        {
            talentsTab = AiFactory::GetPlayerSpecTab(bot);
        }

        spec = PlayerTalentSpec(((bot->GetClass() * 3) - 2) + talentsTab);
    }

    aiObjectContext->GetValue<PlayerTalentSpec>("talent spec")->Set(spec);
}

bool PlayerbotAI::CanEnterArea(const AreaTrigger* area)
{
    if (!sRandomBotFacade.IsRandomBot(GetBot()))
        return false;

    if (!bot || !area)
        return false;

    uint32 const mapId = area->GetMapId();
    MapEntry const* mapEntry = sMapStore.LookupEntry(mapId);
    if (!mapEntry)
        return false;

    // The instance the bot would enter: its own lock, its group's, or the group's recent one.
    Map* map = sMapMgr->FindMap(mapId, sMapMgr->FindInstanceIdForPlayer(mapId, bot));
    if (!map || !map->IsDungeon())
        return true;

    // must not check when teleporting around the same map
    if (bot->GetMapId() == mapId)
        return true;

    // The instance's own admission answers: the capacity the config may have raised (Instance.MaxPlayers.Dungeon/Raid),
    // and the encounter check that also asks the scripts (OnInstanceEncounterCheck).
    InstanceMap* instance = map->ToInstanceMap();
    if (instance->GetPlayersCountExceptGMs() >= instance->GetPlayerCapacity())
        return false;

    if (instance->IsEncounterInProgress())
        return false;

    // A player locked to another instance of the same map may not join this one.
    if (InstanceLock const* lock = instance->GetInstanceLock())
        if (sInstanceLockMgr.CanJoinInstanceLock(bot->GetGUID(), MapDb2Entries(mapEntry, map->GetMapDifficulty()), lock) != TRANSFER_ABORT_NONE)
            return false;

    return true;
}

void PlayerbotAI::Unmount()
{
    if ((bot->IsMounted() || bot->GetMountDisplayId()) && !bot->IsInFlight())
    {
        bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
        bot->Dismount();
        bot->UpdateSpeed(MOVE_RUN);

        if (bot->IsFlying())
        {
            bot->StopMoving();
        }
    }
}

bool PlayerbotAI::IsStateActive(BotState state) const
{
    return currentEngine == engines[(uint8)state];
}

time_t PlayerbotAI::GetCombatStartTime() const
{
    return aiObjectContext->GetValue<time_t>("combat start time")->Get();
}

bool PlayerbotAI::IsGroupMemberNearInCombat()
{
    // Battlegrounds keep their own rhythm: the attackers value does not pool
    // a battleground raid either.
    Group* group = bot->GetGroup();
    if (!group || bot->InBattleground())
        return false;

    for (Player* member : LiveGroupMembers(group))
    {
        if (member == bot || !IsSafe(member) || !member->IsInWorld() || !sServerFacade.IsAlive(member))
            continue;

        // A combat flag alone can be a stuck flag; a real fight has a victim
        // or something attacking the member. A duel is not the group's fight.
        bool const memberDuel = member->duel && member->duel->Opponent && member->GetVictim() &&
            member->GetVictim()->GetGUID() == member->duel->Opponent->GetGUID();
        bool const memberFight = !memberDuel && sServerFacade.IsInCombat(member) &&
            (member->GetVictim() || !member->getAttackers().empty());
        if (memberFight && sServerFacade.GetDistance2d(bot, member) <= sPlayerbotAIConfig.sightDistance)
            return true;

        // A member's pet or guardian in a real fight counts too: the member
        // itself can stand out of combat while its pet holds the aggro or
        // takes hits while passive.
        bool nearPetFight = false;
        Player* const duelOpponent = member->duel && member->duel->Opponent ? member->duel->Opponent : nullptr;
        bool const ownerInDuel = duelOpponent != nullptr;
        TortoiseBots::units::ForEachControlledUnit(member, [&](Unit* controlled)
        {
            if (nearPetFight || !controlled || controlled == member || !controlled->IsInWorld() ||
                controlled->GetMapId() != bot->GetMapId() || !sServerFacade.IsAlive(controlled))
                return;
            TortoiseBots::ControlledFightFacts facts;
            facts.petOrGuardian = controlled->IsPet() ||
                (controlled->HasUnitTypeMask(UNIT_MASK_GUARDIAN) && !controlled->IsTotem());
            facts.inCombat = sServerFacade.IsInCombat(controlled);
            facts.inSight = sServerFacade.GetDistance2d(bot, controlled) <= sPlayerbotAIConfig.sightDistance;
            facts.isPet = controlled->IsPet();
            if (!facts.petOrGuardian || !facts.inCombat || !facts.inSight)
                return;
            auto targetCounts = [&](Unit* target)
            {
                TortoiseBots::ControlledTargetFacts t;
                t.exists = target != nullptr;
                t.isPlayer = target && target->IsPlayer();
                t.isFriendly = target && sServerFacade.IsFriendlyTo(bot, target);
                t.isDuelOpponentSide = target && duelOpponent &&
                    (target == duelOpponent || target->GetControllingPlayer() == duelOpponent);
                if (!TortoiseBots::ControlledTargetCandidate(ownerInDuel, t))
                    return false;
                t.validAttacker = AttackersValue::IsValid(target, member, bot);
                return TortoiseBots::ControlledTargetCounts(ownerInDuel, t);
            };
            facts.victimCounts = targetCounts(controlled->GetVictim());
            // A passive pet does not retaliate (the core blocks an uncommanded
            // passive pet's attack), but its incoming attackers are valid
            // targets when the attacker list validates them.
            if (!facts.victimCounts && facts.isPet)
            {
                for (Unit* attacker : controlled->getAttackers())
                {
                    if (targetCounts(attacker))
                    {
                        facts.attackerCounts = true;
                        break;
                    }
                }
            }
            if (TortoiseBots::ControlledFightCounts(facts))
                nearPetFight = true;
        });
        if (nearPetFight)
            return true;
    }

    return false;
}

void PlayerbotAI::ObserveMageFightClock()
{
    // Only mages read the clock: nobody else looks through his group for it.
    if (!bot || bot->GetClass() != CLASS_MAGE || !bot->IsInWorld() || !sServerFacade.IsAlive(bot) ||
        !mageFightObserveGate_.Due(WorldTimer::getMSTime()))
        return;

    bool fight = sServerFacade.IsInCombat(bot);
    Group* group = fight ? nullptr : bot->GetGroup();
    if (group && !bot->InBattleground())
    {
        for (Player* member : LiveGroupMembers(group))
        {
            if (member == bot || !IsSafe(member) || !member->IsInWorld())
                continue;
            ai::MageFightMemberFacts facts;
            facts.alive = sServerFacade.IsAlive(member);
            facts.sameMap = member->GetMapId() == bot->GetMapId() && member->GetInstanceId() == bot->GetInstanceId();
            facts.inCombat = sServerFacade.IsInCombat(member);
            if (!facts.alive || !facts.sameMap || !facts.inCombat)
                continue;
            facts.distance = sServerFacade.GetDistance2d(bot, member);
            if (facts.distance > ai::kMageFightMemberRange)
                continue;
            for (Unit* attacker : member->getAttackers())
            {
                if (attacker && sServerFacade.IsAlive(attacker))
                {
                    facts.enemyAttacksMember = true;
                    break;
                }
            }
            if (!facts.enemyAttacksMember)
            {
                Unit* victim = member->GetVictim();
                facts.enemyAttacksMember = victim && sServerFacade.IsAlive(victim) && victim->GetVictim() == member;
            }
            if (ai::MageFightObserved(false, &facts, 1))
            {
                fight = true;
                break;
            }
        }
    }
    if (fight)
        mageFightClock_.Touch(time(0));
}

void PlayerbotAI::NotePlayerPull(Player* leader, Unit* target)
{
    if (isWaiting || !bot->IsAlive() || !IsTank(bot) || !bot->IsWithinDistInMap(target, sPlayerbotAIConfig.sightDistance) ||
        !bot->IsValidAttackTarget(target) || !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty() ||
        PlayerPullTarget() || (!playerPullTarget_.IsEmpty() && (playerPullTarget_ == target->GetGUID() ||
            ai::PlayerOpeningPriorityActive(playerPullStartedMs_, WorldTimer::getMSTime()))))
        return;

    playerPullLeader_ = leader->GetGUID();
    playerPullTarget_ = target->GetGUID();
    playerPullStartedMs_ = WorldTimer::getMSTime();
    playerPullEnded_ = false;
    playerPullBossFight_ = false;
    playerPullChanged_ = true;
}

void PlayerbotAI::NotePlayerPullHit(Unit* target, bool melee)
{
    if (playerPullTarget_ == target->GetGUID() && (!melee || !playerPullBossFight_))
        EndPlayerPull();
}

void PlayerbotAI::EndPlayerPull()
{
    if (!playerPullEnded_ && !playerPullTarget_.IsEmpty())
        playerPullChanged_ = playerPullEnded_ = true;
}

Unit* PlayerbotAI::PlayerPullTarget()
{
    if (playerPullTarget_.IsEmpty())
        return nullptr;

    Group* const group = bot->GetGroup();
    Unit* const unit = GetUnit(playerPullTarget_);
    Creature* const target = unit ? unit->ToCreature() : nullptr;
    // Keep a spent opener until the enemy drops combat so another hit cannot restart the lock.
    if (playerPullEnded_ && (!target || !target->IsAlive() || !target->IsInCombat() || target->IsInEvadeMode()))
        playerPullTarget_.Clear();
    if (playerPullEnded_)
        return nullptr;

    PullStrategy const* const pull = PullStrategy::Get(this);
    if (!group || !group->IsLeader(playerPullLeader_) || !bot->IsAlive() || !target || !target->IsAlive() ||
        target->IsInEvadeMode() || target->IsCharmed() || isWaiting || !TortoiseBots::aoe::PlayerLedDungeon(bot) ||
        !ai::PlayerOpeningPriorityActive(playerPullStartedMs_, WorldTimer::getMSTime()) ||
        (pull && (pull->IsCommandActive() || (pull->IsPullPlayerOrdered() && pull->HasTarget())) &&
            pull->GetTarget() != target) ||
        !bot->IsWithinDistInMap(target, sPlayerbotAIConfig.sightDistance))
    {
        EndPlayerPull();
        return nullptr;
    }

    ai::TankWatchFacts watch;
    watch.tank = IsTank(bot);
    watch.stay = HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) || HasStrategy("stay", BotState::BOT_STATE_COMBAT);
    watch.passive = HasStrategy("passive", BotState::BOT_STATE_NON_COMBAT) ||
        HasStrategy("passive", BotState::BOT_STATE_COMBAT) || HasStrategy("passive", BotState::BOT_STATE_REACTION);
    if (ai::TankWatchesPlayers(watch))
        return target;
    EndPlayerPull();
    return nullptr;
}

void PlayerbotAI::UpdatePlayerPull()
{
    if (!playerPullChanged_)
        return;

    playerPullChanged_ = false;
    aiObjectContext->GetValue<Unit*>("tank target")->Reset();
    if (!PlayerPullTarget())
        return;

    aiObjectContext->GetValue<std::list<ObjectGuid>>("attackers")->Reset();
    aiObjectContext->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
    aiObjectContext->GetValue<bool>("has attackers")->Reset();
    aiObjectContext->GetValue<std::list<ObjectGuid>>("possible attack targets")->Reset();
    // The tank's core combat flag may stay off until it reaches the player's enemy.
    if (!isWaiting && !bot->IsNonMeleeSpellCast(true))
        ResetAIInternalUpdateDelay();
}

Unit* PlayerbotAI::PlayerPullPriorityTarget(bool lockOnly)
{
    Unit* const opened = PlayerPullTarget();
    return opened && aiObjectContext->GetValue<Unit*>("tank target")->Get() == opened && !playerPullEnded_ &&
        (!lockOnly || !playerPullBossFight_) ? opened : nullptr;
}

void PlayerbotAI::StartPlayerPullSwing()
{
    Unit* const target = PlayerPullTarget();
    if (!target || !bot->IsWithinMeleeRange(target) || !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS) ||
        WaitForAttackStrategy::ShouldWait(this))
        return;

    bool const facing = sServerFacade.isInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT);
    if (bot->GetVictim() == target && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && facing &&
        bot->GetTarget() == target->GetGUID() &&
        aiObjectContext->GetValue<Unit*>("current target")->Get() == target)
        return;

    // A spell turn can take the first decision after a reach, even though it never starts the swing.
    TankAssistAction attack(this);
    if (!attack.isPossible() || PlayerPullPriorityTarget(false) != target)
        return;

    Event event("player pull arrival");
    if (!attack.AttackAction::Execute(event) || bot->GetVictim() != target ||
        !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        return;

    if (!facing && CanMove(true))
        sServerFacade.SetFacingTo(bot, target, true);
    aiObjectContext->GetValue<bool>("invalid target", "current target")->Reset();
}

bool PlayerbotAI::IsOrderedRogueTarget(Unit const* target) const
{
    return bot->GetClass() == CLASS_ROGUE && target &&
        aiObjectContext->GetValue<ObjectGuid>("explicit attack target")->Get() == target->GetGUID();
}

bool PlayerbotAI::OrderedRogueTargetInReach(Unit* target) const
{
    return IsOrderedRogueTarget(target) && bot->IsValidAttackTarget(target) && bot->IsWithinMeleeRange(target) &&
        bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
}

void PlayerbotAI::BeginOrderedRogueOpener(ObjectGuid const& target)
{
    if (orderedRogueOpenerTarget_ == target)
        return;
    orderedRogueOpenerTarget_ = target;
    orderedRogueOpenerStartedMs_ = WorldTimer::getMSTime();
}

bool PlayerbotAI::OrderedRogueOpenerExpired(ObjectGuid const& target) const
{
    return !target.IsEmpty() && orderedRogueOpenerTarget_ == target &&
        WorldTimer::getMSTime() - orderedRogueOpenerStartedMs_ >= ai::kStealthHoldTimeoutMs;
}

void PlayerbotAI::UpdateOrderedRogueOpener()
{
    if (orderedRogueOpenerTarget_.IsEmpty())
        return;

    Unit* const target = aiObjectContext->GetValue<Unit*>("current target")->Get();
    if (!IsOrderedRogueTarget(target) || target->GetGUID() != orderedRogueOpenerTarget_ || !bot->IsAlive() ||
        (bot->GetVictim() == target && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)))
    {
        orderedRogueOpenerTarget_.Clear();
        return;
    }
    // The ordinary melee row can be filtered out by the stealthed strategy or delayed by a positioning move.
    if (!OrderedRogueOpenerExpired(target->GetGUID()) || WaitForAttackStrategy::ShouldWait(this) ||
        ai::GuideHoldsTarget(this) || ai::ThreatWipeHolds(bot, target) ||
        aiObjectContext->GetValue<bool>("invalid target", "current target")->Get())
        return;

    MeleeAction attack(this);
    if (HasStrategy("threat", BotState::BOT_STATE_COMBAT) && ThreatMultiplier(this).GetValue(&attack) == 0.0f)
        return;
    Event event("ordered rogue opener timeout");
    if (attack.isPossible() && attack.Execute(event) && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
    {
        orderedRogueOpenerTarget_.Clear();
        ClearActionClock();
    }
}

void PlayerbotAI::OnCombatStarted()
{
    if (TortoiseBots::run::WalkingPastHeldFight(bot) && !TortoiseBots::run::ActiveRunPull(this) &&
        !SelfDefenceTarget())
        return;
    AbandonCamp("combat");
    if(!IsStateActive(BotState::BOT_STATE_COMBAT))
    {
        // Reset the combat start timestamp
        aiObjectContext->GetValue<time_t>("combat start time")->Set(time(0));

        // Update stay position on location when combat starts
        // An assigned Patchwerk soaker keeps its saved stay position: it leaves
        // it only for this encounter and returns to it afterwards.
        if (HasStrategy("stay", BotState::BOT_STATE_COMBAT) && !HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) &&
            !GetPatchwerkSoakBoss(this))
        {
            aiObjectContext->GetValue<PositionEntry>("pos", "stay")->Set(PositionEntry(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId()));
        }

        // Stop follow movement on combat start
        if (!(HasStrategy("follow", BotState::BOT_STATE_COMBAT) || HasStrategy("wander", BotState::BOT_STATE_COMBAT)) &&
            (HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)) &&
            !(RunFollowSplineRunning() && !bot->IsInCombat()) &&
            !TrackedDiveFinishing() &&
            !(trackedShoreDiving && TrackedShoreRunning() &&
                !TrackedDiveFighting(ObjectAccessor::FindPlayer(trackedShoreGuide))))
        {
            StopMoving();
        }

        aiObjectContext->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
        aiObjectContext->GetValue<bool>("has attackers")->Reset();

        ChangeEngine(BotState::BOT_STATE_COMBAT);
        aiObjectContext->GetValue<bool>("drink unfinished")->Set(false);
        aiObjectContext->GetValue<bool>("rest to full")->Set(false);
        if (bot->GetStandState() == UNIT_STAND_STATE_SIT)
        {
            ResetAIInternalUpdateDelay();
        }
    }
}
void PlayerbotAI::StartFightStartHold()
{
    if (!bot || !aiObjectContext)
        return;
    ai::FightStartHoldFacts facts;
    facts.runningRun = TortoiseBots::BotCommands::IsInRunningDungeonRun(bot);
    facts.pullWindow = HasPullWindow();
    facts.isTank = IsTank(bot, true);
    facts.isHealer = IsHeal(bot, true);
    std::vector<ai::FightStartMember> members;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member)
            continue;
        ai::FightStartMember described;
        described.self = member == bot;
        described.alive = member->IsAlive();
        described.inWorld = member->IsInWorld();
        described.sameMap = member->GetMapId() == bot->GetMapId();
        described.tank = IsTank(member, true);
        described.realPlayer = IsRealPlayer(member);
        members.push_back(described);
    }
    ai::FillFightStartGroupFacts(facts, members);
    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !attacker->IsAlive())
            continue;
        if (attacker->GetVictim() == bot)
        {
            facts.botIsVictim = true;
            break;
        }
    }
    Unit* ccMark = nullptr;
    if (auto* ccValue = aiObjectContext->GetValue<Unit*>("rti cc target"))
        ccMark = ccValue->Get();
    facts.ccMark = ccMark != nullptr;
    const char* skip = ai::FightStartHoldSkipReason(facts);
    if (skip == nullptr)
    {
        StartPullWindow(ai::kFightStartHoldSeconds, true, ai::kFightStartMinSeconds, true);
        RestampPullWindow(true);
        sLog.outBasic("[BOT] fight-start-hold open %s", bot->GetName().c_str());
    }
    else if (facts.runningRun)
        sLog.outBasic("[BOT] fight-start-hold skip %s reason=%s", bot->GetName().c_str(), skip);
}

void PlayerbotAI::OnCombatEnded()
{
    rogueStrike = {};
    orderedRogueOpenerTarget_.Clear();
    recoveringPets.clear();
    playerChaseHits.clear();
    playerChaseRunners.clear();
    if (!IsStateActive(BotState::BOT_STATE_NON_COMBAT))
    {
        // The command-only priority is scoped to one combat engagement. The
        // normal combat-end reaction can run without a full Reset(), so clear
        // it here when the target dies or otherwise becomes invalid.
        if (aiObjectContext)
        {
            if (auto* explicitAttackTarget = aiObjectContext->GetValue<ObjectGuid>("explicit attack target"))
                explicitAttackTarget->Reset();

            // The combat engine's orders were just dropped: a cached list
            // would still name them and re-enter combat on a stale guid
            // (CombatStartTrigger reads it) for the next few ticks.
            aiObjectContext->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
            aiObjectContext->GetValue<bool>("has attackers")->Reset();
        }

        // Failure evidence belongs to this engagement only.
        LastMovement& movement = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
        movement.playerChaseWait = {};
        movement.fleeFailures.Clear();
        movement.spreadFailures.Clear();

        // Reset the combat start timestamp
        aiObjectContext->GetValue<time_t>("combat start time")->Set(0);

        // Stop following on combat end
        if ((HasStrategy("follow", BotState::BOT_STATE_COMBAT) || HasStrategy("wander", BotState::BOT_STATE_COMBAT)) &&
            !(HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) || HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
        {
            StopMoving();
        }

        // A chase generator outlives the fight that started it: the core keeps
        // it current while its target is alive, so a bot that gave up a mob
        // still fighting a third party stood with a CHASE motion and nothing
        // to chase (issue #1190). Movement the non-combat engine really wants
        // is re-issued on its next tick.
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
            StopMoving();

        // The combat engine drops the "pull anchor done" trigger with it: a
        // pullback parks the tank on stay at the anchor for the fight it brings
        // in, and that hold is over the moment the fight is. Releasing it here
        // (rather than from a trigger in one engine) is what makes the release
        // engine-independent - without it the tank kept the stay in
        // BOT_STATE_NON_COMBAT, where no pull trigger exists, and never
        // followed the party again.
        ReleasePullHold();

        ChangeEngine(BotState::BOT_STATE_NON_COMBAT);
    }
}

void PlayerbotAI::NoteFightAttackers()
{
    // Sampled from DoNextAction while the fight is live: at death time the
    // attacker set is already drained (SetDeathState -> CombatStop), so the
    // death writer reads this snapshot instead. Cheap by design: one copy
    // of the live set per tick, dead creatures filtered out, capped at 8.
    if (!bot || !bot->IsInWorld() || !sServerFacade.IsInCombat(bot))
        return;
    deathAttackers_.clear();
    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || !sServerFacade.IsAlive(attacker))
            continue;
        ai::DeathAttackerEntry entry;
        entry.name = attacker->GetName();
        entry.level = attacker->GetLevel();
        deathAttackers_.push_back(entry);
        if (deathAttackers_.size() >= ai::kDeathAttackerListCap)
            break;
    }
    deathAttackersMs_ = WorldTimer::getMSTime();
}

void PlayerbotAI::RefillPoolRations()
{
    // Never-empty kit food/drink (owner addendum): the cheat-block sibling of
    // the ammo refill. Cheat-bot eat/drink runs on spells (24005/24355), so
    // stacks only shrink through sharing, selling or destroying - but the
    // theft paths exist (mage sharing, vendor churn), so top the level-tier
    // stack back up every tick like ammo. Pool-only (random record + item
    // cheat); owned/hired bots without the cheat keep the earned restock
    // path (RestockCompanion/OutOfRations vendor errand).
    if (!bot || !bot->IsAlive() || !bot->IsInWorld())
        return;
    if (!HasCheat(BotCheatMask::item) || !sRandomBotFacade.IsRandomBot(bot))
        return;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (m_lastRationRefillMs && nowMs - m_lastRationRefillMs < 30 * 1000)
        return;
    m_lastRationRefillMs = nowMs;
    uint32 categories[] = { 11, 59 };
    for (int i = 0; i < 2; ++i)
    {
        uint32 category = categories[i];
        if (category == 59 && !ai::ShouldSeedDrink(bot->GetPowerType() == POWER_MANA))
            continue;
        uint32 wantId = sRandomItemMgr.GetFood(bot->GetLevel(), category, bot->GetGUID().GetCounter());
        if (!wantId)
            continue;
        ItemTemplate const* wantTpl = sObjectMgr->GetItemTemplate(wantId);
        if (!wantTpl)
            continue;
        // Stale lower tier in the bags: drop it so the current tier is the
        // only food/drink the bot carries (no bag clutter, same rule as the
        // seed). Anything at or above the tier stays - player gifts, raid
        // drops and the mage's own conjured stack are never touched.
        FindFoodVisitor visitor(bot, category);
        InventoryIterateItems(&visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
        for (Item* foodItem : visitor.GetResult())
        {
            ItemTemplate const* foodTpl = foodItem ? foodItem->GetTemplate() : nullptr;
            if (!foodTpl || foodItem->GetEntry() == wantId ||
                (TortoiseBots::RunGivenItems::Has(foodItem->GetGUID().GetCounter()) &&   // a run's loan stays
                    !TortoiseBots::RunGivenItems::IsRation(foodItem->GetGUID().GetCounter())))
                continue;
            if (foodTpl->GetBaseItemLevel() < wantTpl->GetBaseItemLevel())
            {
                TortoiseBots::RunGivenItems::Remove(foodItem->GetGUID().GetCounter());
                bot->DestroyItem(foodItem->GetBagSlot(), foodItem->GetSlot(), true);
            }
        }
        TortoiseBots::autofood::GiveRation(bot, wantId, tbhost::GetItemStackable(wantTpl));
    }
}

bool PlayerbotAI::EnsureCheatItem(uint32 itemId, uint32 count, bool requireCheat)
{
    // Generic cheat-gated mint the KIT_TASK brief asks for: #578's sand use
    // (and any future behaviour item) calls this instead of reimplementing
    // the cheat gate. No-op without the item cheat or with the item held;
    // returns true when the bot holds (or now holds) the item.
    if (!bot || !bot->IsAlive() || !bot->IsInWorld() || !itemId || !count)
        return false;
    if (bot->HasItemCount(itemId, count))
        return true;
    if (requireCheat && !HasCheat(BotCheatMask::item))
        return false;
    if (!sObjectMgr->GetItemTemplate(itemId))
        return false;
    uint32 have = bot->GetItemCount(itemId);
    if (have >= count)
        return true;
    ItemPosCountVec dest;
    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, itemId, count - have) != EQUIP_ERR_OK)
        return false;
    bot->StoreNewItem(dest, itemId, true, 0);
    return bot->HasItemCount(itemId, count);
}

void PlayerbotAI::EnsureAutoToolsKit()
{
    // Owner rule (auto-tools kit), inside the cheat block: the bot carries
    // what its behaviours need. Two speeds: the Bronze/sand branch is
    // combat-critical and runs every tick (cheap when unafflicted: map +
    // aura checks short-circuit before any bag count); the rest is
    // throttled to one pass per 30 s per bot since those ensures walk the
    // bags and nothing there drains faster than that.
    if (!bot || !bot->IsAlive() || !bot->IsInWorld())
        return;
    if (!HasCheat(BotCheatMask::item))
        return;
    uint32 const mapId = bot->GetMapId();
    // Chromaggus Bronze (PR #578): a bot carrying the affliction gets sand
    // if it holds none, then the fight strategy uses it. Before the
    // throttle: Bronze re-applies through the fight, so a bot afflicted
    // just after a kit pass must not wait out stun ticks for the next one.
    if (mapId == TortoiseBots::BWL_MAP_ID &&
        HasAura(TortoiseBots::BRONZE_AFFLICTION_SPELL_ID, bot) &&
        TortoiseBots::ShouldEnsureHourglassSand(true, bot->GetItemCount(TortoiseBots::HOURGLASS_SAND_ITEM_ID)))
    {
        EnsureCheatItem(TortoiseBots::HOURGLASS_SAND_ITEM_ID, 1);
    }
    uint32 const nowMs = WorldTimer::getMSTime();
    if (m_lastAutoToolsKitMs && nowMs - m_lastAutoToolsKitMs < 30 * 1000)
        return;
    m_lastAutoToolsKitMs = nowMs;
    // Rogues: lockpicking at max-for-level plus Thieves' Tools in the bags,
    // so UnlockItemAction and PR #614 trade unlocks never fail on kit.
    // Pure value: enchant/racial bonuses must not mask a low base skill.
    // Pick Lock 1804 rides along: its ability row has learn_on_get_skill =
    // 0, so the skill alone never teaches it (verified in core).
    if (TortoiseBots::RogueWantsLockpickSkill(bot->GetClass(), bot->GetLevel()))
    {
        if (!bot->HasSpell(TortoiseBots::PICK_LOCK_SPELL_ID))
            bot->LearnSpell(TortoiseBots::PICK_LOCK_SPELL_ID, false);
        EnsureCheatItem(TortoiseBots::THIEVES_TOOLS_ITEM_ID, 1);
    }
    // MC rune douse: map gate first so open-world bots skip the bag counts;
    // one Quintessence while inside Molten Core so the rune actions never
    // silently skip for lack of the item.
    if (mapId == TortoiseBots::MC_MAP_ID &&
        TortoiseBots::ShouldEnsureQuintessence(mapId,
        bot->GetItemCount(TortoiseBots::ETERNAL_QUINTESSENCE_ITEM_ID),
        bot->GetItemCount(TortoiseBots::AQUAL_QUINTESSENCE_ITEM_ID)))
    {
        EnsureCheatItem(TortoiseBots::QuintessenceEnsureId(bot->GetLevel()), 1);
    }
    // Guild fishing orders: the plan counts the best pole and lure, so the
    // bot carries what the plan assumed. Real items, not cheats: the grant
    // mints the cheapest pole that reaches the planned zone and a stack of
    // lures, then stops - the fishing action equips and reapplies them.
    if (bot->GetGuildId() && bot->HasSkill(SKILL_FISHING))
    {
        std::optional<TortoiseBots::GuildOrders::OrderRecord> order =
            TortoiseBots::GuildOrders::Find(bot->GetGUID().GetCounter());
        if (order && order->type == TortoiseBots::GuildOrders::OrderType::Farm &&
            order->state == TortoiseBots::GuildOrders::OrderState::Working &&
            order->farmZoneId)
        {
            bool fishes = false;
            uint32_t zoneSkill = 0;
            for (ai::GuildOrderEntrySource const& source : ai::GuildOrderSourcesFor(order->itemId))
            {
                if (source.flag != TortoiseBots::GuildOrders::SourceFish)
                    continue;
                uint32_t fishZone = uint32_t(-(source.entry + ai::kFishingZoneEntryBias));
                if (AreaTableEntry const* fishArea = sAreaTableStore.LookupEntry(fishZone))
                    if (uint32_t const areaZone = fishArea->ParentAreaID)
                        fishZone = areaZone;
                if (fishZone != order->farmZoneId)
                    continue;
                fishes = true;
                zoneSkill = std::max(zoneSkill, source.reqSkill);
            }
            if (fishes)
            {
                uint32_t fishingSkill = bot->GetSkillValue(SKILL_FISHING);
                uint32_t pole = TortoiseBots::GuildOrders::FishingPoleFor(int32_t(zoneSkill), fishingSkill);
                bool needLure = int32_t(zoneSkill) > int32_t(fishingSkill) &&
                    TortoiseBots::GuildOrders::FishingZoneReachable(int32_t(zoneSkill), fishingSkill);
                if (pole && !bot->HasItemCount(pole, 1))
                {
                    ItemPosCountVec dest;
                    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, pole, 1) == EQUIP_ERR_OK)
                        bot->StoreNewItem(dest, pole, true, 0);
                }
                if (needLure)
                    EnsureCheatItem(TortoiseBots::GuildOrders::kBestFishingLureItemId,
                        TortoiseBots::GuildOrders::kFishingLureGrantCount);
            }
        }
    }
}

bool PlayerbotAI::IsAutonomousCampEligible()
{
    if (!bot || !bot->IsInWorld())
        return false;

    bool hasRealPlayerInGroup = false;
    if (Group* group = bot->GetGroup())
    {
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            Player* member = ObjectAccessor::FindPlayer(slot.guid);
            if (member && member->IsInWorld() && IsRealPlayer(member))
            {
                hasRealPlayerInGroup = true;
                break;
            }
        }
    }

    return TortoiseBots::IsBotEligibleForCamp(
        sPlayerbotAIConfig.campEnabled,
        sRandomBotFacade.IsFreeBot(bot),
        HasRealPlayerMaster(),
        TortoiseBots::HireLifecycle::Instance().IsHired(bot->GetGUID()),
        hasRealPlayerInGroup,
        bot->GetLevel(),
        sPlayerbotAIConfig.campMinLevel,
        bot->GetMap() && bot->GetMap()->IsDungeon(),
        bot->InBattleground());
}

void PlayerbotAI::AbandonCamp(char const* reason)
{
    if (m_campState.phase == CampPhase::Idle)
        return;

    bool const litOwnFire = !m_campState.isJoiner && !m_campState.fireGuid.IsEmpty();
    if (bot)
    {
        sLog.outDetail("TortoiseBots: [Camp] %s: camp ended (%s) at spot %u (%s).",
            bot->GetName().c_str(),
            reason ? reason : "unknown",
            m_campState.spotId,
            m_campState.spotName.c_str());

        if (m_campState.phase == CampPhase::Camping)
        {
            bot->HandleEmoteCommand(EMOTE_ONESHOT_NONE);
            if (bot->IsAlive() && bot->GetStandState() != UNIT_STAND_STATE_STAND)
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            if (bot->HasAura(TortoiseBots::CAMP_SPELL_REST))
                if (WorldSession* session = bot->GetSession())
                    session->UpdateCampfireRest(UNIT_STAND_STATE_STAND);
        }

        sCampMgr.ClearActiveCamp(bot->GetGUID().GetCounter());
        sCampMgr.SetLastEndReason(bot->GetGUID().GetCounter(), reason);
        // Only a camp that was at a cast has one to stop: a fight that ends a sit must not cost the bot its first spell.
        uint32 const guidKey = uint32(bot->GetGUID().GetCounter());
        if (!sCampMgr.HasOrderPlaceJob(guidKey) &&
            (m_campState.phase == CampPhase::WaitingFireCast || sCampMgr.GetPlaceJob(guidKey)))
            ai::camp::DropPlacement(bot);
    }

    uint32 const lastCampEndMs = litOwnFire ? std::max<uint32>(1, WorldTimer::getMSTime()) : m_campState.lastCampEndMs;
    uint32 const lastScanMs = m_campState.lastScanMs;
    uint32 const cooldownUntilMs = m_campState.cooldownUntilMs;
    uint32 const lastGreetMs = m_campState.lastGreetMs;
    m_campState = CampSessionState();
    m_campState.lastCampEndMs = lastCampEndMs;
    m_campState.lastScanMs = lastScanMs;
    m_campState.cooldownUntilMs = cooldownUntilMs;
    m_campState.lastGreetMs = lastGreetMs;
}

void PlayerbotAI::RefreshPublicNote()
{
    if (!sPlayerbotAIConfig.talentsInPublicNote || !bot || !bot->GetGuildId())
        return;
    uint32 const nowMs = WorldTimer::getMSTime();
    if (!TortoiseBots::PublicNoteRefreshDue(m_lastPublicNoteMs, nowMs))
        return;
    m_lastPublicNoteMs = nowMs;
    // Cheap change gate before the talent scan: primary skill values only.
    // Talent changes refresh at once via ApplyTalents; this tick path only
    // needs to notice skill-ups, so an unchanged skill pair skips the scan.
    static uint16 const kPrimary[] = { SKILL_ALCHEMY, SKILL_BLACKSMITHING, SKILL_ENCHANTING, SKILL_ENGINEERING,
                                       SKILL_HERBALISM, SKILL_LEATHERWORKING, SKILL_MINING, SKILL_SKINNING, SKILL_TAILORING };
    uint32_t seen = 0;
    TortoiseBots::PublicNoteInputs inputs;
    inputs.classId = bot->GetClass();
    for (uint16 id : kPrimary)
    {
        if (seen >= 2 || !bot->HasSkill(id))
            continue;
        if (seen == 0)
        {
            inputs.skillId0 = id;
            inputs.skillValue0 = bot->GetSkillValue(id);
        }
        else
        {
            inputs.skillId1 = id;
            inputs.skillValue1 = bot->GetSkillValue(id);
        }
        ++seen;
    }
    if (m_publicNoteSkillsSeeded && inputs.skillId0 == m_lastPublicNote.skillId0 &&
        inputs.skillValue0 == m_lastPublicNote.skillValue0 &&
        inputs.skillId1 == m_lastPublicNote.skillId1 &&
        inputs.skillValue1 == m_lastPublicNote.skillValue1)
        return;
    TalentSpec::SetPublicNote(bot);
    m_publicNoteSkillsSeeded = true;
    m_lastPublicNote = inputs;
}

void PlayerbotAI::NoteDamager(Unit* damager)
{
    if (!damager)
        return;
    if (damager == bot)
    {
        // Falling, lava, drowning and fatigue all reach DealDamage as self-damage.
        // Clear the remembered attacker so a later death the hook reports with no
        // killer is not credited to whichever unit hit the bot before the fall.
        lastDamager_ = LastKillerInfo();
        lastDamager_.isEnvironment = true;
        lastDamager_.time = WorldTimer::getMSTime();
        return;
    }
    lastDamager_.name = damager->GetName();
    lastDamager_.level = damager->GetLevel();
    lastDamager_.isEnvironment = false;
    lastDamager_.time = WorldTimer::getMSTime();
    lastDamager_.entry = damager->IsCreature() ? damager->GetEntry() : 0;
    lastDamager_.healthPct = damager->GetHealthPct();

    // Self-defence memory: the hit itself, not an attacker scan, is what proves
    // the unit is fighting the bot. The core drops an evading/unreachable
    // creature from getAttackers() (combat stop) long before it stops hurting the
    // bot, and every "attackers" read then comes back empty while the bot dies.
    RecentDamager& slot = recentDamagers_[recentDamagerNext_];
    slot.guid = damager->GetGUID();
    slot.ms = lastDamager_.time;
    recentDamagerNext_ = (recentDamagerNext_ + 1) % kRecentDamagerSlots;
}

void PlayerbotAI::ClearRecentDamagers()
{
    for (RecentDamager& damager : recentDamagers_)
        damager = RecentDamager();
    recentDamagerNext_ = 0;
    noAnswerLogGuid_ = ObjectGuid();
    noAnswerLogMs_ = 0;
    noAnswerSeenGuid_ = ObjectGuid();
    noAnswerSeenMs_ = 0;
}

bool PlayerbotAI::WalkIgnoresUnattackable(Unit* target)
{
    if (!bot || !target)
        return false;
    if (PossibleTriggersValue::IsHazardOnly(target) || TortoiseBots::run::AvoidHeldTarget(bot, target))
        return true;
    if (!TortoiseBots::DungeonRun::Tuning().ignoreUnattackable)
        return false;
    if (!TortoiseBots::BotCommands::IsInRunWalk(bot))
        return false;
    return !ai::SelfDefenceTargetAllowed(true, true, bot->IsValidAttackTarget(target));
}

bool PlayerbotAI::AvoidsHeldTarget(Unit const* target)
{
    return TortoiseBots::run::AvoidHeldTarget(bot, target);
}

bool PlayerbotAI::HeldRunTargetNear(float x, float y, float z, float radius)
{
    if (!bot || !bot->IsInWorld() || !bot->GetMap()->IsDungeon() ||
        (TortoiseBots::run::BotLedRunLeadOfParty(bot).IsEmpty() &&
            !TortoiseBots::BotMgr::Instance().MasterAway(bot->GetGUID())))
        return false;
    auto const& possible = aiObjectContext->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    for (ObjectGuid const& guid : possible)
        if (Unit* unit = GetUnit(guid); unit && unit->IsAlive() && unit->GetDistance(x, y, z) <= radius &&
            TortoiseBots::run::AvoidHeldTarget(bot, unit))
            return true;
    return false;
}

static bool IdleRunBoss(Player* bot, Unit* unit)
{
    // A passive aura can hurt the party before the boss starts fighting.
    if (!unit->IsCreature() || unit->GetVictim() || unit->IsInCombat() ||
        !TortoiseBots::BotCommands::IsInRunningDungeonRun(bot))
        return false;
    if (unit->ToCreature()->IsDungeonBoss() || unit->ToCreature()->isWorldBoss())
        return true;
    ai::DungeonPlan const* const plan = TortoiseBots::run::PlanOfMember(bot);
    return plan && std::any_of(plan->steps.begin(), plan->steps.end(), [entry = unit->GetEntry()](const ai::PlanStep& s)
    {
        return s.kind == ai::PlanStepKind::Boss && s.entry == entry;
    });
}

void PlayerbotAI::NotePlayerChaseHit(ObjectGuid target, ObjectGuid member)
{
    playerChaseHits[target] = {member, WorldTimer::getMSTime()};
}

Player* PlayerbotAI::RecentPlayerChaseVictim(Unit const* target)
{
    auto const hit = playerChaseHits.find(target->GetGUID());
    if (hit == playerChaseHits.end() || WorldTimer::getMSTime() - hit->second.second > 5000)
        return nullptr;
    return ObjectAccessor::FindPlayer(hit->second.first);
}

bool PlayerbotAI::HoldPlayerRunner(ObjectGuid target, bool fleeing, float targetYd, float endYd)
{
    if (ai::PlayerChaseHoldsRunner(playerChaseRunners.count(target) != 0, fleeing, targetYd, endYd))
    {
        playerChaseRunners.insert(target);
        return true;
    }
    if (targetYd <= ai::kPlayerRunnerReturnYd && bot->GetVictim() && bot->GetVictim()->GetGUID() == target)
        playerChaseRunners.erase(target);
    return false;
}

bool PlayerbotAI::WasRecentlyDamagedBy(Unit* unit)
{
    if (!unit || !unit->IsInWorld() || !unit->IsAlive())
        return false;
    uint32 const now = WorldTimer::getMSTime();
    for (RecentDamager const& damager : recentDamagers_)
    {
        if (!damager.guid.IsEmpty() && damager.guid == unit->GetGUID() &&
            ai::AttackedBotRecently(WorldTimer::getMSTimeDiff(damager.ms, now)))
            return !IdleRunBoss(bot, unit);
    }
    return false;
}

Unit* PlayerbotAI::RecentHostileDamager()
{
    if (!bot || !bot->IsInWorld())
        return nullptr;
    uint32 const now = WorldTimer::getMSTime();
    // Newest slot first: the ring is filled in damage order, so walk backwards
    // from the last written slot.
    for (uint8 i = 0; i < kRecentDamagerSlots; ++i)
    {
        uint8 const index = (recentDamagerNext_ + kRecentDamagerSlots - 1 - i) % kRecentDamagerSlots;
        RecentDamager const& damager = recentDamagers_[index];
        if (damager.guid.IsEmpty() || !ai::AttackedBotRecently(WorldTimer::getMSTimeDiff(damager.ms, now)))
            continue;
        Unit* unit = GetUnit(damager.guid);
        if (!unit || unit == bot || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId() ||
            !unit->IsAlive() || sServerFacade.IsFriendlyTo(bot, unit))
            continue;
        if (WalkIgnoresUnattackable(unit) || IdleRunBoss(bot, unit) || AttackersValue::PlayerLedCharmedAlly(unit, bot))
            continue;
        return unit;
    }
    return nullptr;
}

Unit* PlayerbotAI::SelfDefenceTarget()
{
    if (!bot || !bot->IsInWorld())
        return nullptr;

    // A unit that holds the bot as its victim is attacking it right now; prefer
    // that over the damage memory (a second attacker that hit seconds ago).
    for (Unit* attacker : bot->getAttackers())
    {
        if (!attacker || attacker == bot || !attacker->IsInWorld() ||
            attacker->GetMapId() != bot->GetMapId() || !attacker->IsAlive() ||
            sServerFacade.IsFriendlyTo(bot, attacker))
            continue;
        if (WalkIgnoresUnattackable(attacker) || AttackersValue::PlayerLedCharmedAlly(attacker, bot))
            continue;
        if (attacker->GetVictim() == bot)
            return attacker;
    }
    if (Unit* damager = RecentHostileDamager())
        return damager;

    // A hostile fighting a unit the bot controls is fighting the bot's fight,
    // but it is in neither getAttackers() nor the damage memory: a mob chews a
    // totem while the owner stands flagged, targetless and idle. Answer it
    // only from where the bot stands - a totem left behind on a travel must
    // not walk the bot back.
    Unit* controlledFight = nullptr;
    TortoiseBots::units::ForEachControlledUnit(bot, [&](Unit* controlled)
    {
        if (controlledFight || !controlled || controlled == bot || !controlled->IsInWorld() ||
            !controlled->IsAlive() || controlled->GetMapId() != bot->GetMapId())
            return;
        for (Unit* attacker : controlled->getAttackers())
        {
            if (!attacker || attacker == bot || attacker == controlled || !attacker->IsInWorld() ||
                attacker->GetMapId() != bot->GetMapId() || !attacker->IsAlive() ||
                !attacker->IsCreature() || sServerFacade.IsFriendlyTo(bot, attacker))
                continue;
            Creature* creature = static_cast<Creature*>(attacker);
            if (creature->IsInEvadeMode() || creature->CanNotReachTarget())
                continue;
            if (!bot->IsWithinDistInMap(attacker, sPlayerbotAIConfig.reactDistance))
                continue;
            if (WalkIgnoresUnattackable(attacker) || AttackersValue::PlayerLedCharmedAlly(attacker, bot))
                continue;
            controlledFight = attacker;
            return;
        }
    });
    return controlledFight;
}

void PlayerbotAI::NoteNoAnswer(Unit* attacker, char const* gate)
{
    if (!bot || !attacker || !gate)
        return;
    uint32 const now = WorldTimer::getMSTime();
    ObjectGuid const guid = attacker->GetGUID();
    if (guid == noAnswerLogGuid_ && WorldTimer::getMSTimeDiff(noAnswerLogMs_, now) < 10000)
        return;
    noAnswerLogGuid_ = guid;
    noAnswerLogMs_ = now;
    // bot_events.csv row: this TU sees the module's BotLog as sLog, not the core logger.
    sPlayerbotAIConfig.logEvent(this, "NoAnswer", gate,
        std::to_string(attacker->IsCreature() ? attacker->GetEntry() : 0));
}

// Observation only: the damage hook proves the bot was hit; after the engine has
// had its tick, if the bot still has neither attacker as victim nor target, name
// the state that blocks it. Two seconds of sustained non-answer keeps the one-tick
// engine flip (reaction -> combat engine) out of the log.
void PlayerbotAI::UpdateSelfDefenceProbe()
{
    if (!bot || !bot->IsInWorld() || !bot->IsAlive())
    {
        noAnswerSeenGuid_ = ObjectGuid();
        return;
    }

    uint32 const now = WorldTimer::getMSTime();
    if (lastSelfDefenceProbeMs_ && WorldTimer::getMSTimeDiff(lastSelfDefenceProbeMs_, now) < 2000)
        return;
    lastSelfDefenceProbeMs_ = now;

    Unit* attacker = RecentHostileDamager();
    if (!attacker)
    {
        noAnswerSeenGuid_ = ObjectGuid();
        return;
    }

    if (bot->GetVictim() == attacker || bot->GetTarget() == attacker->GetGUID())
    {
        noAnswerSeenGuid_ = ObjectGuid();
        return;
    }

    if (noAnswerSeenGuid_ != attacker->GetGUID())
    {
        noAnswerSeenGuid_ = attacker->GetGUID();
        noAnswerSeenMs_ = now;
        return;
    }
    if (WorldTimer::getMSTimeDiff(noAnswerSeenMs_, now) < 2000)
        return;

    char const* gate = "unanswered";
    if (IsStateActive(BotState::BOT_STATE_DEAD))
        gate = "engine-dead";
    else if (attacker->IsCreature() && static_cast<Creature*>(attacker)->IsInEvadeMode())
        gate = "evading";
    else if (attacker->IsCreature() && static_cast<Creature*>(attacker)->CanNotReachTarget())
        gate = "unreachable";
    else if (!IsStateActive(BotState::BOT_STATE_COMBAT))
        gate = "no-combat";
    else if (AiObjectContext* context = GetAiObjectContext();
        context && AI_VALUE(Unit*, "current target") != attacker &&
        AI_VALUE(ObjectGuid, "attack target") != attacker->GetGUID())
        gate = "no-target";
    NoteNoAnswer(attacker, gate);
}

void PlayerbotAI::SetLastKiller(Unit* killer)
{
    lastKiller_.time = WorldTimer::getMSTime();
    // A periodic tick whose caster left the map reaches Unit::Kill with no
    // attacker, so the death hook names nobody: credit the last unit that hit
    // the bot within 30 s. Environmental self-damage clears that memory in
    // NoteDamager, so a fall or lava bath keeps the Environment label.
    if (!killer && !lastDamager_.name.empty() && !lastDamager_.isEnvironment &&
        WorldTimer::getMSTimeDiff(lastDamager_.time, lastKiller_.time) <= 30000)
    {
        lastKiller_ = lastDamager_;
        lastKiller_.time = WorldTimer::getMSTime();
        return;
    }
    if (!killer || killer == bot)
    {
        lastKiller_.name = "Environment";
        lastKiller_.level = 0;
        lastKiller_.isEnvironment = true;
        lastKiller_.entry = 0;
        lastKiller_.healthPct = 100.0f;
    }
    else
    {
        lastKiller_.name = killer->GetName();
        lastKiller_.level = killer->GetLevel();
        lastKiller_.isEnvironment = false;
        lastKiller_.entry = killer->IsCreature() ? killer->GetEntry() : 0;
        lastKiller_.healthPct = killer->GetHealthPct();
    }
}

bool PlayerbotAI::ShouldAvoidPlayerKiller(std::string const& name) const
{
    // 10-minute window; empty name or expired window never avoids.
    if (name.empty() || avoidPlayerKiller_.empty() || name != avoidPlayerKiller_)
        return false;
    return WorldTimer::getMSTime() - avoidPlayerKillerMs_ <= 10 * MINUTE * IN_MILLISECONDS;
}

void PlayerbotAI::NotePvpKill(Player* victim)
{
    if (!bot || !victim || bot->InBattleground() || !sPlayerbotAIConfig.worldPvpSeek)
        return;
    if (!HasStrategy("world pvp", BotState::BOT_STATE_COMBAT) &&
        !HasStrategy("world pvp", BotState::BOT_STATE_NON_COMBAT))
        return;

    uint32 const nowMs = WorldTimer::getMSTime();
    worldPvpIgnoreGuidLow_ = victim->GetGUID().GetCounter();
    worldPvpIgnoreStartMs_ = nowMs;
    worldPvpPursuitGuidLow_ = 0;
    worldPvpPursuitStartMs_ = 0;

    sObservabilityEmitter.EmitBotActivity("WorldPvpKill", victim->GetName(), std::to_string(victim->GetLevel()), bot);
}

void PlayerbotAI::NotePvpDeath(Player* killer)
{
    if (!bot || !killer || bot->InBattleground() || !sPlayerbotAIConfig.worldPvpSeek)
        return;

    worldPvpPursuitGuidLow_ = 0;
    worldPvpPursuitStartMs_ = 0;

    sObservabilityEmitter.EmitBotActivity("WorldPvpDeath", killer->GetName(), std::to_string(killer->GetLevel()), bot);
}

bool PlayerbotAI::WorldPvpGapAccepted(uint32 targetGuidLow, uint32 nowSec, bool& known) const
{
    for (WorldPvpGapDecision const& slot : worldPvpGapDecisions_)
    {
        if (slot.targetGuidLow != targetGuidLow)
            continue;
        if (!TortoiseBots::WorldPvpLevelGapDecisionFresh(slot.decidedAtSec, nowSec))
            break;
        known = true;
        return slot.accept;
    }
    known = false;
    return false;
}

void PlayerbotAI::WorldPvpNoteGapDecision(uint32 targetGuidLow, uint32 nowSec, bool accept)
{
    WorldPvpGapDecision* oldest = &worldPvpGapDecisions_[0];
    for (WorldPvpGapDecision& slot : worldPvpGapDecisions_)
    {
        if (slot.targetGuidLow == targetGuidLow || slot.targetGuidLow == 0)
        {
            slot.targetGuidLow = targetGuidLow;
            slot.decidedAtSec = nowSec;
            slot.accept = accept;
            return;
        }
        if (slot.decidedAtSec < oldest->decidedAtSec)
            oldest = &slot;
    }
    oldest->targetGuidLow = targetGuidLow;
    oldest->decidedAtSec = nowSec;
    oldest->accept = accept;
}

bool PlayerbotAI::IsDeathSpotAvoided(uint32 mapId, float x, float y, uint32 nowMs) const
{
    return ai::IsDeathPositionAvoided(mapId, x, y, nowMs, deathAvoidSpots_, ai::kDeathAvoidSpots);
}

void PlayerbotAI::MarkDeathSpotAvoided(uint32 mapId, float x, float y, uint32 nowMs)
{
    if (!bot)
        return;
    uint32 const botLevel = bot->GetLevel();
    ai::AddDeathAvoidSpot(deathAvoidSpots_, ai::kDeathAvoidSpots, mapId, x, y, nowMs,
        ai::DeathAvoidDurationMs(botLevel), ai::DeathAvoidRadiusYd(botLevel));
}

namespace
{
    // Drops a travel search that is spread over turns: the bot died. A full Reset drops it with the other travel state.
    // A partial Reset (teleport ack, chat order) leaves the target in PREPARE, so the search stays.
    void ClearResumableTravelSearch(AiObjectContext* context)
    {
        if (!context)
            return;
        if (Value<FutureDestinations*>* holder = context->GetValue<FutureDestinations*>("future travel destinations"))
            if (FutureDestinations* destinations = holder->Get())
                destinations->ClearResumable();
    }
}

// Death-cluster escape (OnDeath): how many deaths inside one hunting ground,
// within how long, before the bot leaves it, and for how long the
// destination/kind stays blacklisted. Calibrated on the cycle-3 pool's 769
// deaths: a bot's consecutive deaths sit a median 142 s and 142 yd apart (p90
// 492 yd), so a tight camp radius catches almost nothing (60 yd: 6 clusters) -
// 300 yd is the hunting-ground size that matters, where 3 deaths in 15 minutes
// covers 109 of the 769 deaths (14%) across 25 bots. Half an hour off matches
// the lethal-kind rule's cooldown.
static constexpr uint32 kDeathClusterDeaths = 3;
static constexpr uint32 kDeathClusterWindowMs = 15 * MINUTE * IN_MILLISECONDS;
static constexpr float kDeathClusterRadiusYd = 300.0f;
static constexpr uint32 kDeathClusterBlacklistMs = 30 * MINUTE * IN_MILLISECONDS;

void PlayerbotAI::OnDeath()
{
    if (!IsStateActive(BotState::BOT_STATE_DEAD) && !sServerFacade.IsAlive(bot))
    {
        playerPullTarget_.Clear();
        // A bot that already has a corpse AND the ghost flag did not just die — it died
        // earlier and is corpse-running. The engine transiently leaves DEAD state during
        // the corpse run (e.g. on the graveyard teleport), so DeathTrigger
        // (!inDeadState && !isAlive) re-fires and OnDeath would otherwise log/count the
        // same death a second time — the "killer=none phantom death at the graveyard"
        // that inflated every death metric ~2x. A genuine fresh death always has no corpse
        // and no ghost flag yet (both spawn/set only after death, during release-spirit).
        // Restore the DEAD engine state so the corpse run continues, then bail without
        // re-logging or re-incrementing the death count.
        if (bot->GetCorpse() && bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))
        {
            ChangeEngine(BotState::BOT_STATE_DEAD);
            return;
        }

        // Whatever the corpse and the ghost flag say, one death is logged and counted once:
        // the mark below is cleared only when the bot is seen alive again (OnResurrected).
        // What re-fires here in between - the graveyard teleport, a spirit-healer revive in
        // flight, bones already spawned - is the same death; it was logged as "killer=none"
        // at the graveyard up to six times a second apart, and the death count, the
        // hopeless-relocation threshold and the BOT_DEATH telemetry counted every one.
        if (deathHandled_)
        {
            ChangeEngine(BotState::BOT_STATE_DEAD);
            return;
        }
        deathHandled_ = true;
        ++deathSerial_;
        if (healerReturn_)
            healerReturn_->Died(deathSerial_);
        ClearPartyReclaimHold();
        ClearResumableTravelSearch(aiObjectContext);

        // A death inside a dungeon or raid gets the open-world [W1] line's facts plus the killer and the tank's
        // health: the server log is the only death record inside an instance (#1288).
        Map* const deadMap = bot->GetMap();
        if (deadMap && (deadMap->IsDungeon() || deadMap->IsRaid()) && !bot->InBattleground())
        {
            std::string killer = lastKiller_.isEnvironment ? "Environment" : lastKiller_.name;
            if (killer.empty()) killer = "none";
            uint32 const killerEntry = lastKiller_.isEnvironment ? 0 : lastKiller_.entry;
            Player* tank = nullptr;
            if (Group* group = bot->GetGroup())
                for (Player* member : LiveGroupMembers(group))
                {
                    if (!member || member == bot || !member->IsAlive() || member->GetMap() != deadMap) continue;
                    if (IsTank(member)) { tank = member; break; }
                }
            if (tank)
                sLog.outString("[W1] death bot=%s level=%u map=%u killer=%s killer_entry=%u tank_hp=%.0f%%",
                    bot->GetName().c_str(), bot->GetLevel(), deadMap->GetId(), killer.c_str(), killerEntry, tank->GetHealthPct());
            else
                sLog.outString("[W1] death bot=%s level=%u map=%u killer=%s killer_entry=%u tank_hp=none",
                    bot->GetName().c_str(), bot->GetLevel(), deadMap->GetId(), killer.c_str(), killerEntry);
        }

        // Counted here because lastKiller_ is still set: it is cleared at the end of this block.
        {
            bool const counted = !HasActivePlayerMaster() && !bot->InBattleground();
            Map* const map = bot->GetMap();
            tbhost::behaviour::NoteDeath(counted, lastKiller_.isEnvironment, !lastKiller_.name.empty(),
                !lastKiller_.isEnvironment && lastKiller_.entry == 0 && !lastKiller_.name.empty(),
                map && (map->IsDungeon() || map->IsRaid()));
        }

        StopMoving();

        Player* master = GetMaster();
        AiObjectContext* context = aiObjectContext;
        if (!HasActivePlayerMaster() && !bot->InBattleground())
        {
            SET_AI_VALUE(uint32, "death count", AI_VALUE(uint32, "death count") + 1);
            TortoiseBots::GuildOrders::NoteDeath(bot->GetGUID().GetCounter());

            // Two deaths in a row to the same kind of creature within fifteen minutes: the bot
            // leaves that kind alone for half an hour - it is not picked as a target and the
            // grind destinations for it drop (the same per-bot list the unreachable give-up
            // uses) - instead of walking back into it. Measured before: one mage died seven
            // times in 37 minutes to Razormane Thornweavers, a hunter five times to Prairie
            // Stalkers; 18 of 83 dead bots had three or more deaths in 22 minutes.
            if (lastKiller_.entry && context)
            {
                uint32 const nowMs = WorldTimer::getMSTime();
                if (lastKiller_.entry == prevKillerEntry_ && nowMs - prevKillerMs_ <= 15 * MINUTE * IN_MILLISECONDS)
                {
                    context->GetValue<std::map<uint32, uint32>&>("unreachable entries")->Get()[lastKiller_.entry] = nowMs + 30 * MINUTE * IN_MILLISECONDS;
                    TellDebug(GetMaster(), "Leaving " + lastKiller_.name + " alone for a while - it killed me twice", "debug move");
                    if (sPlayerbotAIConfig.hasLog("unreachable_targets.csv"))
                    {
                        time_t const nowLethal = time(nullptr);
                        char stampLethal[32];
                        strftime(stampLethal, sizeof(stampLethal), "%Y-%m-%d %H:%M:%S", localtime(&nowLethal));
                        std::ostringstream outLethal;
                        outLethal << stampLethal << "," << bot->GetName() << "," << bot->GetLevel() << ",LETHAL " << lastKiller_.name << "," << lastKiller_.level << ",lethal";
                        sPlayerbotAIConfig.log("unreachable_targets.csv", outLethal.str().c_str());
                    }
                }
                prevKillerEntry_ = lastKiller_.entry;
                prevKillerMs_ = nowMs;
            }
            // Errand death park: a second death inside fifteen minutes while
            // pursuing the same non-grind destination (hand-in, quest giver or
            // objective, node, trainer, vendor...) parks that destination for
            // half an hour and drops the target, so the next pick goes
            // elsewhere instead of walking the same deadly route again. Runs
            // before the cluster escape below, which may drop the target.
            // Pool bots without a real player master only; a forced target
            // (an explicit order) is never counted or parked.
            if (context && !HasRealPlayerMaster() && sRandomBotFacade.IsFreeBot(bot))
            {
                TravelTarget* errandTarget = AI_VALUE(TravelTarget*, "travel target");
                TravelDestination* errandDest = errandTarget ? errandTarget->GetDestination() : nullptr;
                uint32 const errandPurpose = errandDest ? (uint32)errandDest->GetPurpose() : 0;
                int32 const errandEntry = errandDest ? errandDest->GetEntry() : 0;
                // An explicit guild order owns its own trip: its leg counts
                // its own zone deaths and moves on, so a death on the way
                // must not park the destination for half an hour and leave
                // the order without the walk it re-armed.
                bool const orderErrand = errandTarget && errandTarget->IsGuildOrderTrip();
                if (errandDest && !orderErrand && !errandTarget->IsForced() && errandEntry != 0 &&
                    errandPurpose != (uint32)TravelDestinationPurpose::None &&
                    errandPurpose != (uint32)TravelDestinationPurpose::Grind &&
                    typeid(*errandDest) != typeid(NullTravelDestination))
                {
                    uint32 const nowErrandMs = WorldTimer::getMSTime();
                    errandDeathCount_ = ai::NextErrandDeathCount(errandDeathCount_, errandDeathPurpose_,
                        errandDeathEntry_, errandPurpose, errandEntry, nowErrandMs, errandDeathMs_);
                    errandDeathPurpose_ = errandPurpose;
                    errandDeathEntry_ = errandEntry;
                    errandDeathMs_ = nowErrandMs;
                    if (errandDeathCount_ >= ai::kErrandDeathsToPark)
                    {
                        errandDeathCount_ = 0; // the next death on it starts a fresh streak
                        ai::AddErrandPark(errandParks_, ai::kErrandParkSlots, errandPurpose, errandEntry, nowErrandMs);
                        sPlayerbotAIConfig.logEvent(this, "ErrandParked", errandDest->GetTitle(), WorldPosition(bot).GetAreaName());
                        TellDebug(GetMaster(), "Giving up on " + errandDest->GetTitle() + " for a while - I died on the way twice", "debug travel");
                        sTravelMgr.SetNullTravelTarget(errandTarget);
                        errandTarget->SetStatus(TravelStatus::TRAVEL_STATUS_EXPIRED);
                        errandTarget->SetExpireIn(1000);
                    }
                }
            }
            // Death-cluster escape: kDeathClusterDeaths deaths inside one small area
            // within a window mean the bot is looping on a camp it cannot survive
            // there, whatever the killer kind is. The per-kind rule above only trips
            // on two consecutive deaths to the same creature, so a camp whose mobs
            // rotate as they kill the bot slips through it (cycle-3 measurement: a
            // third of all deaths arrive within two kills of the previous death).
            // Blacklist the grind destination the bot was working - the same per-bot
            // list the unreachable give-up and the lethal-kind rule use - so its
            // travel target drops and the destination picker sends the bot elsewhere.
            if (context)
            {
                uint32 const nowClusterMs = WorldTimer::getMSTime();
                float const dxCluster = bot->GetPositionX() - deathClusterX_;
                float const dyCluster = bot->GetPositionY() - deathClusterY_;
                bool const sameSpot = deathClusterCount_ > 0 &&
                    bot->GetMapId() == deathClusterMapId_ &&
                    nowClusterMs - deathClusterMs_ <= kDeathClusterWindowMs &&
                    dxCluster * dxCluster + dyCluster * dyCluster <= kDeathClusterRadiusYd * kDeathClusterRadiusYd;

                if (sameSpot)
                    deathClusterCount_++;
                else
                {
                    deathClusterCount_ = 1;
                    deathClusterMs_ = nowClusterMs;
                    deathClusterMapId_ = bot->GetMapId();
                    deathClusterX_ = bot->GetPositionX();
                    deathClusterY_ = bot->GetPositionY();
                }

                if (deathClusterCount_ >= kDeathClusterDeaths)
                {
                    deathClusterCount_ = 0; // the next death starts a fresh cluster

                    uint32 clusterEntry = 0;
                    TravelTarget* clusterTarget = AI_VALUE(TravelTarget*, "travel target");
                    GrindTravelDestination* clusterGrind = clusterTarget
                        ? dynamic_cast<GrindTravelDestination*>(clusterTarget->GetDestination()) : nullptr;
                    if (clusterGrind)
                        clusterEntry = clusterGrind->GetEntry();
                    else if (lastKiller_.entry)
                        clusterEntry = lastKiller_.entry; // no Grind destination: leave the kind that kills here

                    if (clusterEntry)
                    {
                        context->GetValue<std::map<uint32, uint32>&>("unreachable entries")->Get()[clusterEntry] = nowClusterMs + kDeathClusterBlacklistMs;
                        sPlayerbotAIConfig.logEvent(this, "DeathClusterEscape", std::to_string(clusterEntry), WorldPosition(bot).GetAreaName());
                        TellDebug(GetMaster(), "Leaving this hunting ground for a while - it killed me " + std::to_string(kDeathClusterDeaths) + " times", "debug move");
                    }
                    // Rotating killers defeat the kind blacklist above (issue
                    // #398: median 7 killer kinds per loop bot), so the escape
                    // escalates to the spot itself at once: grind and
                    // quest-objective picks inside the camp are refused for
                    // a while and the bot walks elsewhere. The spot needs no
                    // killer kind - an Environment death loop has none to
                    // name - so it is avoided even when clusterEntry is 0.
                    // Lowbies (<= 5, stuck in their starter valley) avoid a
                    // smaller camp for a shorter while; a ding clears the
                    // list. Owned bots and bots with a real player master
                    // stay out - their player decides where to hunt.
                    if (!HasRealPlayerMaster())
                    {
                        deathEscapeCount_ = ai::NextDeathEscapeCount(deathEscapeCount_, nowClusterMs, deathLastEscapeMs_);
                        deathLastEscapeMs_ = nowClusterMs;
                        if (ai::DeathAvoidanceEscalated(deathEscapeCount_))
                        {
                            uint32 const botLevel = bot->GetLevel();
                            ai::AddDeathAvoidSpot(deathAvoidSpots_, ai::kDeathAvoidSpots, bot->GetMapId(),
                                bot->GetPositionX(), bot->GetPositionY(), nowClusterMs,
                                ai::DeathAvoidDurationMs(botLevel), ai::DeathAvoidRadiusYd(botLevel));
                            sPlayerbotAIConfig.logEvent(this, "DeathSpotAvoided", WorldPosition(bot).GetAreaName());
                            // The bot is standing in the camp it must leave:
                            // drop the current target now so the corpse run
                            // and the next pick start from a clean slate
                            // instead of walking back to the same point.
                            // SetBestTarget's per-point filter (not the
                            // whole-destination IsActive gates) decides
                            // where the next pick lands.
                            TravelTarget* escapeTarget = AI_VALUE(TravelTarget*, "travel target");
                            if (escapeTarget && escapeTarget->GetDestination() &&
                                typeid(*escapeTarget->GetDestination()) != typeid(NullTravelDestination))
                            {
                                WorldPosition* escapePoint = escapeTarget->getPosition();
                                if (escapePoint && IsDeathSpotAvoided(escapePoint->GetMapId(), escapePoint->getX(),
                                    escapePoint->getY(), nowClusterMs))
                                {
                                    sTravelMgr.SetNullTravelTarget(escapeTarget);
                                    escapeTarget->SetStatus(TravelStatus::TRAVEL_STATUS_EXPIRED);
                                    escapeTarget->SetExpireIn(1000);
                                }
                            }
                        }
                    }
                }
            }
            // Hostile-town death loop: a bot killed by the guards of an enemy town
            // revives at the nearest spirit healer, often just outside that town
            // (Horde at the Redridge graveyard beside Lakeshire: 25 Lakeshire Guard
            // kills in 16 minutes, one rogue 12 times), and the travel target it
            // still holds walks it straight back through the guards - the route
            // check only covers named route nodes, never the graveyard leg or a
            // short hop. Count deaths within 120 yd of hostile guards (neutral-town
            // bruisers excluded); the post-rez rescue moves the bot away at
            // kHostileTownLoopDeaths (the host's relocation).
            if (sPlayerbotAIConfig.avoidHostileTowns && WorldPosition(bot).IsGuardedHostileTownFor(bot, 120.0f, false))
            {
                uint32 const nowTownMs = WorldTimer::getMSTime();
                if (!GetRecentHostileTownDeaths())
                    hostileTownDeathCount_ = 0;
                ++hostileTownDeathCount_;
                hostileTownDeathMs_ = nowTownMs;
            }
            // Killed by a player (entry == 0, not the environment): avoid that
            // named killer for a while so two masterless random bots grinding the
            // same spot stop trading kills every ~60 s. Same shape as the
            // lethal-kind rule above, keyed on the killer name instead of the
            // creature entry. Retaliation still works: an actual attacker stays
            // a valid target through the threat/victim path.
            if (!lastKiller_.entry && !lastKiller_.isEnvironment && !lastKiller_.name.empty())
            {
                SetAvoidPlayerKiller(lastKiller_.name);
                TellDebug(GetMaster(), "Leaving " + lastKiller_.name + " alone for a while - it killed me", "debug move");
            }

            // Determine accurate killer name & level
            std::string killerName;
            uint32 killerLevel = 0;
            if (!lastKiller_.name.empty())
            {
                killerName = lastKiller_.name;
                killerLevel = lastKiller_.level;
            }
            else
            {
                // Fallback: check attackers set
                for (Unit* attacker : bot->getAttackers())
                {
                    if (attacker)
                    {
                        killerName = attacker->GetName();
                        killerLevel = attacker->GetLevel();
                        break;
                    }
                }
                if (killerName.empty())
                {
                    Unit* deathTarget = AI_VALUE(Unit*, "current target");
                    if (deathTarget)
                    {
                        killerName = deathTarget->GetName();
                        killerLevel = deathTarget->GetLevel();
                    }
                }
            }

            if (sObservabilityEmitter.IsEnabled())
            {
                std::ostringstream deathDetails;
                deathDetails << "Died (death #" << AI_VALUE(uint32, "death count") << ")";
                if (lastKiller_.isEnvironment)
                    deathDetails << " to Falling / Environment";
                else if (!killerName.empty())
                    deathDetails << " to " << killerName << " (" << killerLevel << ")";

                sObservabilityEmitter.EmitAnomaly("BOT_DEATH", "INFO", bot, deathDetails.str(),
                    killerName, "", "death", killerLevel);
            }

            // Death gets its own bot_events.csv row: logEvent also records the
            // position and the bot's level, info1/info2 carry the killer and its
            // level. RepopAction only says a stuck rescue ran, so a dead bot and a
            // teleported live bot are otherwise identical in the event stream and a
            // death is visible only in deaths.csv.
            sPlayerbotAIConfig.logEvent(this, "BotDeath",
                !killerName.empty() ? killerName : (lastKiller_.isEnvironment ? "Environment" : "none"),
                std::to_string(killerLevel));

            if (sPlayerbotAIConfig.hasLog("deaths.csv"))
            {
                WorldPosition botPos(bot);

                std::ostringstream out;
                out << sPlayerbotAIConfig.GetTimestampStr() << "+00,";
                out << bot->GetName() << ",";
                out << std::fixed << std::setprecision(2);

                out << std::to_string(bot->GetRace()) << ",";
                out << std::to_string(bot->GetClass()) << ",";
                float subLevel = ((float)bot->GetLevel() + ((float)bot->GetXP() / (float)bot->GetXPForNextLevel()));

                out << subLevel << ",";

                botPos.printWKT(out);

                // Killer health is read at the killing blow (death hook), not
                // from "current target" here: the old read wrote 100 for 92%
                // of deaths, even for bots seen fighting ~36 s before dying
                // (Oct 2026 roster poll), so the target no longer matches by
                // the time the AI handles the death.
                float killerHealth = 100.0f;
                if (!lastKiller_.name.empty() && lastKiller_.name == killerName)
                    killerHealth = lastKiller_.healthPct;
                else
                {
                    Unit* ctarget = AI_VALUE(Unit*, "current target");
                    if (ctarget && (!killerName.empty() && ctarget->GetName() == killerName))
                        killerHealth = ctarget->GetHealthPct();
                }

                if (!killerName.empty())
                {
                    out << "\"" << killerName << "\"," << killerLevel << "," << killerHealth << ",";
                }
                else
                    out << "\"none\",0,100,";

                // Multi-attacker count from the live snapshot (NoteFightAttackers):
                // the old victim-filtered "all targets" loop was structurally
                // always 0 here - SetDeathState drains the attacker set and
                // clears victim pointers before OnDeath runs. A stale (>30 s)
                // or empty snapshot writes 0, same as before.
                std::string addsText;
                uint32 adds = 0;
                if (ai::IsDeathAttackerSnapshotFresh(WorldTimer::getMSTime(), deathAttackersMs_))
                {
                    auto formatted = ai::FormatDeathAttackers(deathAttackers_, killerName);
                    addsText = formatted.first;
                    adds = formatted.second;
                }
                out << "\"" << addsText << "\"," << std::to_string(adds);

                TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
                std::string travelInfo = "none";
                if (travelTarget && travelTarget->GetDestination())
                    travelInfo = travelTarget->GetDestination()->GetTitle();
                out << ",\"" << travelInfo << "\"";

                sPlayerbotAIConfig.log("deaths.csv", out.str().c_str());
            }
        }

        ClearLastKiller();
        deathAttackers_.clear();
        deathAttackersMs_ = 0;

        SET_AI_VALUE(Unit*, "current target", nullptr);
        SET_AI_VALUE(Unit*, "enemy player target", nullptr);
        SET_AI_VALUE(Unit*, "pull target", nullptr);
        SET_AI_VALUE(ObjectGuid, "attack target", ObjectGuid());
        SET_AI_VALUE(ObjectGuid, "explicit attack target", ObjectGuid());
        SET_AI_VALUE(LootObject, "loot target", LootObject());
        SET_AI_VALUE(time_t, "combat start time", 0);
        // A corpse cannot hold an anchor, and the dead engine is no place to
        // keep one: the tank would come back from the spirit healer still
        // parked on the stay that pull placed it on, instead of following.
        ReleasePullHold();
        ChangeEngine(BotState::BOT_STATE_DEAD);
    }
}

void PlayerbotAI::OnResurrected()
{
    if (sServerFacade.IsAlive(bot))
    {
        deathHandled_ = false; // alive again: the next death is a new one
        if (healerReturn_ && healerReturn_->releaseDeath != deathSerial_)
            healerReturn_.reset();
        partyPlayerComingToRaise_ = false;
        // The corpse run is over whichever path revived the bot: a "corpse run" left set would make the next death skip the
        // wait-for-master gate via the manual override.
        if (aiObjectContext)
            aiObjectContext->GetValue<bool>("corpse run")->Set(false);
        // 60 s full-rate scan grace after revive (spawn-camp guard): the revive
        // lands at 50% HP on the death spot and re-dies fast live, so the first
        // minute runs the full scan. Teleport grace stays 15 s (HandleTeleportAck).
        m_reviveGraceUntilMs = WorldTimer::getMSTime() + PlayerbotAI::kReviveGraceMs;
    }

    if (IsStateActive(BotState::BOT_STATE_DEAD) && sServerFacade.IsAlive(bot))
    {
        // Stop following on resurrected
        if ((HasStrategy("follow", BotState::BOT_STATE_COMBAT) || HasStrategy("wander", BotState::BOT_STATE_COMBAT)) &&
            !(HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) || HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
        {
            StopMoving();
        }

        ClearLastKiller();
        ChangeEngine(BotState::BOT_STATE_NON_COMBAT);
    }
}

ChatCommandHolder::ChatCommandHolder(std::string command, Player* owner, uint32 type, time_t time, bool linked,
    bool playerOrder)
    : command(std::move(command)), ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty), type(type), time(time),
      linked(linked), playerOrder(playerOrder)
{
}

void PlayerbotAI::HandleCommands()
{
    ExternalEventHelper helper(aiObjectContext);
    std::list<ChatCommandHolder> delayed;
    // The delayed orders go back on every way out, a throw included.
    struct Requeue
    {
        decltype(chatCommands)& to;
        std::list<ChatCommandHolder>& held;
        ~Requeue()
        {
            for (ChatCommandHolder const& order : held)
                to.push(order);
        }
    } const requeue{ chatCommands, delayed };
    while (!chatCommands.empty())
    {
        // Taken off the queue before it runs: an order that throws does not come again.
        ChatCommandHolder holder = chatCommands.front();
        chatCommands.pop();
        time_t checkTime = holder.GetTime();
        if (checkTime && time(0) < checkTime)
        {
            delayed.push_back(holder);
            continue;
        }

        std::string command = holder.GetCommand();
        // The sender is looked up now. One who has logged out since takes his command with him.
        ObjectGuid const ownerGuid = holder.GetOwnerGuid();
        Player* owner = ownerGuid.IsEmpty() ? nullptr : ObjectAccessor::FindConnectedPlayer(ownerGuid);
        if (!ownerGuid.IsEmpty() && !owner)
            continue;

        auto* const session = owner ? owner->GetSession() : nullptr;
        bool const realSender = owner && owner != bot && session && !session->IsBot();
        if (realSender && holder.IsPlayerOrder() && !CheckQueuedChatCommand(*owner, command, holder.GetType()))
            continue;

        lastOrderWord = TortoiseBots::orderguard::FirstWord(command);
        if (realSender && holder.IsPlayerOrder() && !groupStrategyChanges.empty() &&
            command.find_first_of("+-~") != std::string::npos &&
            (lastOrderWord == "co" || lastOrderWord == "nc" || lastOrderWord == "de" ||
             lastOrderWord == "react" || lastOrderWord == "all"))
            ClearGroupStrategyChanges();
        if (holder.IsLinked() && command.compare(0, 3, "do ") == 0)
        {
            if (realSender && holder.IsPlayerOrder()) ClearHealerReturn();
            if (realSender)
                ClearPartyReclaimHold();
            DoSpecificAction(command.substr(3), Event("do", "", owner));
        }
        else if (bool chatCommand = false; helper.ParseChatCommand(command, owner, holder.IsLinked(), chatCommand,
            healerReturn_ && realSender && holder.IsPlayerOrder()
                ? TortoiseBots::RemoteCommander::LowerAscii(command) : command))
        {
            if (realSender && (holder.GetType() != CHAT_MSG_RAID_WARNING || command != "warning"))
                ClearPartyReclaimHold();
            if (realSender && holder.IsPlayerOrder() && chatCommand &&
                (holder.GetType() != CHAT_MSG_RAID_WARNING || command != "warning")) ClearHealerReturn();
        }
        else if (holder.GetType() == CHAT_MSG_WHISPER)
        {
            // A real player's unrecognized whisper answers; bot-to-bot orders and
            // party chatter stay quiet.
            if (realSender)
                TellPlayer(owner, "I do not understand that command.");
        }
    }
}

void PlayerbotAI::UpdateAIInternal(uint32 elapsed, bool minimal)
{
    SC_PHASE("UpdateAIInternal.entry", bot ? bot->GetName().c_str() : "(null)");
    if (bot->IsBeingTeleported() || !bot->IsInWorld())
        return;
    partyWays_.NewTick(); // the path searches of a party walk are capped per tick

    // A creature that charms the bot (Hakkar's Cause Insanity 24327, or Anastari's Possess 17244) is driving it:
    // the core calls SetControlledBy and keeps this AI installed, so anything this AI decided would fight the charmer's
    // control or heal the possessed enemy side. Yield the whole update; a damage-break charm yields key on or off.
    // A player charmer keeps the old behaviour (the core gives it a PlayerControlledAI of its own).
    ObjectGuid const charmer = bot->GetCharmerGUID();
    bool const damageBreakCharm = !charmer.IsEmpty() && !charmer.IsPlayer() &&
        ai::HeldCharmBreakBelowPct([this](std::uint32_t spellId) { return bot->HasAura(spellId); }) != 0;
    if (ai::CreatureCharmYields(sPlayerbotAIConfig.dungeonRunCharmYield ||
            (charmer.IsCreatureOrVehicle() && PlayerLedCharmProtection()), !charmer.IsEmpty(),
            charmer.IsPlayer(), damageBreakCharm))
        return;

    if (!partyRaiseWalkGoal_.IsEmpty())
    {
        Player* const member = ObjectAccessor::FindPlayer(partyRaiseWalkGoal_);
        if (!bot->IsAlive() || bot->IsInCombat() || !InPlayerLedDungeon() || !member ||
            member->GetGroup() != bot->GetGroup() || member->IsAlive() || member->IsResurrectRequested() ||
            !PartyRaiseBody(member))
            ClearPartyRaiseWalkGoal();
    }

    if (raiseCompanyOrder_.first || raiseCompanyBody_.first || raiseCompanyWait_.Started() || partyRaiseSpline_)
    {
        if (Player* const player = GetLiveMaster(); player && player->IsAlive())
        {
            NotePartyRaiseMemberState(player);
            raiseCompanyBody_ = raiseCompanyOrder_ = {};
            raiseCompanyWait_.Reset();
        }
        // A dead healer holds no claim, also one who releases and is gone from the map when another takes over.
        if (!bot->IsAlive())
            raiseCompanyBody_ = {};
        PartyRaiseStallCheck();
        if (partyRaiseSpline_)
        {
            Player* const player = PartyRaiseCompanyPlayer();
            bool const solo = player && raiseCompanyOrder_ == PartyRaiseDeathKey(player);
            if (bot->movespline->GetId() != partyRaiseSpline_ || bot->movespline->Finalized() || bot->IsInCombat() ||
                (partyRaiseWalkGoal_.IsEmpty() && !InPlayerLedOutdoors() && !solo && !PartyRaiseCompanyHealer()))
                StopPartyRaiseMove();
        }
    }

    // Observation only (see BotDiagnostics.h): no action, value or movement is touched.
    UpdateEvadeProbe();
    TickCastEvents();
    // A bot raised into a running fight goes from the dead engine straight to the combat one (OnCombatStarted) and never passes
    // the "resurrect" trigger: its death stayed marked as handled, and the next one was not logged, counted or given a clock of
    // its own (it released at once). Alive with the dead engine left behind = that death is over.
    if (deathHandled_ && sServerFacade.IsAlive(bot) && !IsStateActive(BotState::BOT_STATE_DEAD))
        OnResurrected();
    // Self-heal for the "alive but engine DEAD" mismatch: a bot the core reports
    // alive while the engine still sits in DEAD runs only the dead strategy, so it
    // never travels, never grinds, and reads dead on the dashboard for minutes.
    // The normal flip lives in OnResurrected (engine flip + 60 s revive grace +
    // follow/stay stop), which the reaction engine fires every tick via the
    // "resurrect" trigger - but the flip is missed when the alive transition
    // lands outside the resurrect path (teleport while dead, instance-entrance
    // revive, core/AI ordering). If the core has reported alive for a full 5 s
    // window and the engine is still DEAD, call OnResurrected() directly - same
    // path as the trigger, not a parallel flip, so grace and the follow/stay
    // stop apply too.
    if (sServerFacade.IsAlive(bot) && IsStateActive(BotState::BOT_STATE_DEAD))
    {
        uint32 nowMs = WorldTimer::getMSTime();
        if (!m_aliveWhileDeadSinceMs)
            m_aliveWhileDeadSinceMs = nowMs;
        else if (WorldTimer::getMSTimeDiff(m_aliveWhileDeadSinceMs, nowMs) >= 5000)
        {
            sLog.outDetail("[BOT CORPSE] %s: alive for 5s+ while engine DEAD, running OnResurrected", bot->GetName().c_str());
            m_aliveWhileDeadSinceMs = 0;
            OnResurrected();
        }
    }
    else
        m_aliveWhileDeadSinceMs = 0;

    std::unique_ptr<PerformanceMonitorOperation> pmo;
    if (sPlayerbotAIConfig.perfMonEnabled)
    {
        std::string mapString = WorldPosition(bot).isInstance() ? "I" : std::to_string(bot->GetMapId());
        pmo = sPerformanceMonitor.start(PERF_MON_TOTAL, "PlayerbotAI::UpdateAIInternal " + mapString, nullptr, bot->GetMapId(), bot->GetInstanceId());
    }

    ExternalEventHelper helper(aiObjectContext);

    // logout if logout timer is ready or if instant logout is possible
    if (bot->GetSession()->isLogingOut())
    {
        WorldSession* botWorldSessionPtr = bot->GetSession();
        bool logout = botWorldSessionPtr->ShouldLogOut(time(nullptr));
        if (!master || master->GetSession()->PlayerLoading())
            logout = true;

        if (bot->HasPlayerFlag(PLAYER_FLAGS_RESTING) || bot->IsInFlight() ||
            botWorldSessionPtr->HasPermission(rbac::RBAC_PERM_INSTANT_LOGOUT))
        {
            logout = true;
        }

        if (master && (master->HasPlayerFlag(PLAYER_FLAGS_RESTING) || master->IsInFlight() ||
            (master->GetSession() && master->GetSession()->HasPermission(rbac::RBAC_PERM_INSTANT_LOGOUT))))
        {
            logout = true;
        }

        if (logout && !bot->GetSession()->ShouldLogOut(time(nullptr)))
        {
            TortoiseBots::BotManager::Instance().RemoveBot(bot->GetGUID(), true);
            return;
        }

        SetAIInternalUpdateDelay(sPlayerbotAIConfig.reactDelay);
        return;
    }

    SC_PHASE("UpdateAIInternal.botOutgoingPackets", bot ? bot->GetName().c_str() : "(null)");
    botOutgoingPacketHandlers.Handle(helper);
    SC_PHASE("UpdateAIInternal.masterIncomingPackets", bot ? bot->GetName().c_str() : "(null)");
    masterIncomingPacketHandlers.Handle(helper);
    SC_PHASE("UpdateAIInternal.masterOutgoingPackets", bot ? bot->GetName().c_str() : "(null)");
    masterOutgoingPacketHandlers.Handle(helper);

    // A bot that joined a commanded summoning ritual stays a participant only while its helper channel
    // runs, and any cast, drink or step of its own ends it: its engine waits until the order lets it go.
    if (TortoiseBots::RemoteCommander::RitualHolds().Holds(tbhost::GuidKey(bot->GetGUID())))
    {
        SetAIInternalUpdateDelay(sPlayerbotAIConfig.reactDelay);
        return;
    }

    // A bot placing a fire or a camp feature for its player's `campfire` order (the world tick drives the walk and the cast) waits
    // for it; a fight or a newer order from the player ends the placement (ai::camp::TickPartyOrders).
    if (bot && sCampMgr.HasOrderPlaceJob(uint32(bot->GetGUID().GetCounter())) && !sServerFacade.IsInCombat(bot))
    {
        SetAIInternalUpdateDelay(500);
        return;
    }

    // A free bot lighting its fire (a ten second cast) or sitting at one does nothing else: any other action would move it, change
    // its form or cast over the fire. Combat ends the camp first (OnCombatStarted), and only free bots camp, so no order waits here.
    if ((m_campState.phase == CampPhase::SettingUp || m_campState.phase == CampPhase::WaitingFireCast ||
            m_campState.phase == CampPhase::Camping) && !sServerFacade.IsInCombat(bot))
    {
        DoSpecificAction("rpg camp", Event("camp hold"), true);
        if (m_campState.phase != CampPhase::Idle)
        {
            SetAIInternalUpdateDelay(500);
            return;
        }
    }

    if (!bot->IsAlive())
    {
        buffTargets.clear();
        buffRetryMember = ObjectGuid::Empty;
    }
    if (!buffTargets.empty() && !sServerFacade.IsInCombat(bot) &&
        (SpellGlobalCooldownRemainingMs() || bot->IsNonMeleeSpellCast(false, true, true) || PartyBuffOrder()))
        return;
    SC_PHASE("UpdateAIInternal.DoNextAction", bot ? bot->GetName().c_str() : "(null)");
	DoNextAction(minimal);
    if (sPlayerbotAIConfig.reactionMetrics)
        TickReactionMetrics();
    // After the engine has had its tick: a damaged bot that still is not
    // answering gets the throttled `NoAnswer` bot_events row (diagnostics only).
    UpdateSelfDefenceProbe();
    SC_PHASE("UpdateAIInternal.exit", bot ? bot->GetName().c_str() : "(null)");
}

void PlayerbotAI::NoteTeleportAcked()
{
    ++transitionGeneration;
    ownerSteps.trail.ground = {};
    deferredFollow.reset();
    playerChasePackTick.reset();
    openingRead = {};
    playerSwimTrail.Clear();
    ownerShore = {};
    // A stay a teleport breaks off is not counted: it is neither a walk out nor an ended effect; an exit already
    // ordered counts apart as a teleport.
    if (sPlayerbotAIConfig.reactionMetrics)
        NoteReactionHazardTeleport();
    // SharedEnemyScan: nothing calculated after the landing reads the departure's scan.
    m_enemyScan.stamp = {};
}

void PlayerbotAI::HandleTeleportAck()
{
    // Issue #84 (P2): the single choke point every BotManager-driven ack
    // flows through (UpdateBots skips AI updates this tick). Engines compare
    // this counter to drain stale queues on arrival, however short the hop.
    NoteTeleportAcked();
    // Phase 2: 15s full-rate scan grace after any teleport (spawn-camp guard).
    m_teleportGraceUntilMs = WorldTimer::getMSTime() + PlayerbotAI::kReviveTeleportGraceMs;
    if (IsRealPlayer() && bot->IsBeingTeleportedFar())
        return;

    StopMoving();
    // The stored leg was planned from the old position, and StopMoving clears the spline but not the leg: the next
    // travel or loot turn would replay it from the landing (ResolveMovePath checks only the leg's end), walking the bot
    // away. Invalidate it before the reset/fight decision below.
    ForgetStoredRoute();

    // A near teleport in a live fight is the bot's own Blink (TrinityCore moves the caster with a near
    // teleport) or an encounter moving it: keep the fight. The full reset dropped the target and froze the
    // bot 1-2 s, so a mage blinked away, stood still, re-picked its target and was caught again.
    bool const keepFight = bot->IsBeingTeleportedNear() && sServerFacade.IsAlive(bot) && sServerFacade.IsInCombat(bot);

	if (bot->IsBeingTeleportedNear())
	{
        bot->GetMotionMaster()->InterruptOnTeleport();

		WorldPackets::Movement::MoveTeleportAck ack{ WorldPacket(CMSG_MOVE_TELEPORT_ACK) };
		ack.MoverGUID = bot->GetGUID();
		bot->GetSession()->HandleMoveTeleportAck(ack);

        // Every acknowledged near teleport drops a fall or knockback still in flight, with the landing key off too:
        // its pending destination would Relocate the bot back to where it fell before the teleport when its time
        // expires.
        jumpTime = 0;
        fallAfterJump = false;
        ResetJumpDestination();

        // A near teleport can end in mid-air: Jin'do's Banish 24466 lands a bot 12 yd over the ZG pit floor, and
        // with no client nothing makes it fall, so it hovers there and never paths back. Land it the way the jump
        // landing does: the feet probe and the map's floor (the higher walkable floor wins; a map-only floor only
        // within the jump limit, so a deck over it is never a landing), then the same simulated fall: the bot
        // hovers for the fall time plus a second, then lands on the floor.
        if (sPlayerbotAIConfig.teleportLandingFall)
        {
            float const destZ = bot->GetPositionZ();
            float mapFloorZ = destZ;
            bot->UpdateAllowedPositionZ(bot->GetPositionX(), bot->GetPositionY(), mapFloorZ);
            bool probeFound = false;
            float probeZ = destZ;
            if (destZ - mapFloorZ > ai::TeleportLandingPolicy::kLandingYd)
            {
                WorldPosition feet(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                    destZ - ai::TeleportLandingPolicy::kFeetProbeDepth);
                if (feet.isMmapLoaded(bot->GetInstanceId()) &&
                    feet.ClosestCorrectPoint(ai::TeleportLandingPolicy::kFeetProbeRange,
                        ai::TeleportLandingPolicy::kFeetProbeDepth, bot->GetInstanceId()))
                {
                    probeZ = feet.getZ();
                    probeFound = true;
                }
            }
            ai::TeleportLandingPolicy::JumpState const jump = ai::TeleportLandingPolicy::NearTeleportJumpState(destZ,
                probeFound, probeZ, mapFloorZ, sPlayerbotAIConfig.jumpHeightLimit, WorldTimer::getMSTime());
            if (jump.hasDestination)
            {
                SetJumpDestination(WorldPosition(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                    jump.destinationZ));
                SetJumpTime(jump.jumpTimeMs);
                sLog.outDetail("%s: Teleport landing: falling from %f to %f", bot->GetName().c_str(), destZ,
                    jump.destinationZ);
            }
        }

        // add delay to simulate teleport delay
        if (!keepFight)
            SetAIInternalUpdateDelay(urand(1000, 2000));
	}
	else if (bot->IsBeingTeleportedFar())
	{
        bot->GetSession()->HandleMoveWorldportAck();

        // add delay to simulate teleport delay
        SetAIInternalUpdateDelay(urand(2000, 5000));
	}

    if (!keepFight)
        Reset();
}

void PlayerbotAI::ForgetStoredRoute()
{
    // ResolveMovePath reuses a stored leg whenever its end still matches the destination, with no check of where the
    // leg starts, so a teleport leaves a route leading away from the landing point. The route only: no reset, because a
    // near teleport in a fight (Blink, an encounter moving the bot) must keep its targets.
    aiObjectContext->GetValue<LastMovement&>("last movement")->Get().ClearRoute();
}

void PlayerbotAI::Reset(bool full)
{
    deferredFollow.reset();
    buffTargets.clear();
    buffRetryMember = ObjectGuid::Empty;
    recoveringPets.clear();
    TortoiseBots::perfguard::ScopedStep perfStep("reset");
    AiObjectContext* context = aiObjectContext;

    if (bot->IsInFlight())
        return;

    // A stale MOVEFLAG_ONTRANSPORT (flag set, no transport) freezes all later
    // bot movement: core Transport::RemovePassenger unregisters the passenger
    // but leaves the move flag behind (issue #216). Drop stale state here so
    // reset/unstuck can always break the lock. Never touches a bot that is
    // legitimately riding a transport.
    if (!bot->GetTransport() && !bot->m_movementInfo.transport.guid.IsEmpty())
        bot->m_movementInfo.transport.Reset();

    if (!HasActivePlayerMaster() && currentEngine == engines[(uint8)BotState::BOT_STATE_COMBAT] &&
        sServerFacade.IsInCombat(bot) && time(0) - AI_VALUE(time_t,"combat start time") > 5 * MINUTE &&
        !TortoiseBots::run::ResetWaterDropBlocked(bot))
    {
        bot->CombatStop();
    }

    // A dead bot stays in the dead engine: the spirit healer's graveyard teleport ends in
    // HandleTeleportAck -> Reset(), and a ghost dropped into non-combat travelled and
    // grinded as a ghost instead of going for its corpse, for hours.
    BotState const resetState = sServerFacade.IsAlive(bot) ? BotState::BOT_STATE_NON_COMBAT : BotState::BOT_STATE_DEAD;

    // The reset drops the combat order below, and its chase generator goes
    // with it: the core keeps a chase on a live target current even when the
    // engine has given the fight up, and no non-combat action owns that
    // motion (issue #1190). Only the combat engine starts a chase.
    if (currentEngine == engines[(uint8)BotState::BOT_STATE_COMBAT] &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        StopMoving();

    currentEngine = engines[(uint8)resetState];
    currentState = resetState;
    ResetAIInternalUpdateDelay();
    reactionEngine->Reset();
    whispers.clear();

    PullStrategy* strategy = PullStrategy::Get(this);
    if (strategy)
        strategy->OnPullEnded();

    context->GetValue<Unit*>("old target")->Set(nullptr);
    context->GetValue<Unit*>("current target")->Set(nullptr);
    context->GetValue<Unit*>("pull target")->Set(nullptr);
    context->GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());
    context->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());
    orderedRogueOpenerTarget_.Clear();
    RESET_AI_VALUE(GuidPosition,"rpg target");
    RESET_AI_VALUE(LootObject,"loot target");
    RESET_AI_VALUE(time_t,"combat start time");
    bot->SetSelection(ObjectGuid());

    LastMovement& movement = AI_VALUE(LastMovement&, "last movement");
    movement.fleeFailures.Clear();
    movement.spreadFailures.Clear();

    LastSpellCast & lastSpell = AI_VALUE(LastSpellCast&,"last spell cast");
    lastSpell.Reset();
    m_reactionGcd.Reset();
    if (sPlayerbotAIConfig.reactionMetrics)
        m_reactionKick.Reset();

    if (bot->GetTradeData())
        bot->TradeCancel(true);

    if (full)
    {
        RESET_AI_VALUE(LastMovement&,"last movement");
        RESET_AI_VALUE(LastMovement&,"last area trigger");
        RESET_AI_VALUE(LastMovement&,"last taxi");
        m_partyFlightStartMs = 0;
        m_partyFlightMoveMs = 0;
        m_partyFlightBoardedEnd = 0;

        TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
        if (target && target->IsTbPinned())
            target->FinishTbTravel("given-up", "reset");
        else
            sTravelMgr.SetNullTravelTarget(target);
        target->SetStatus(TravelStatus::TRAVEL_STATUS_EXPIRED);
        target->SetExpireIn(1000);

        *AI_VALUE(FutureDestinations*, "future travel destinations") = FutureDestinations();
        RESET_AI_VALUE2(std::string, "manual string", "future travel purpose");
        RESET_AI_VALUE2(int, "manual int", "future travel relevance");

        InterruptSpell(true, "ai_reset");

        StopMoving();

        jumpTime = 0;
        fallAfterJump = false;
        ResetJumpDestination();

        WorldSession* botWorldSessionPtr = bot->GetSession();
        bool logout = botWorldSessionPtr->ShouldLogOut(time(nullptr));

        // cancel logout
        if (!logout && bot->GetSession()->isLogingOut())
        {
            WorldPackets::Character::LogoutCancel cancel{ WorldPacket(CMSG_LOGOUT_CANCEL) };
            bot->GetSession()->HandleLogoutCancelOpcode(cancel);
            if (std::string const text = BOT_TEXT("logout_cancel"); !text.empty())   // no text table: say nothing, never the raw key
                TellPlayer(GetMaster(), text);
        }
    }

    AI_VALUE(std::set<ObjectGuid>&,"ignore rpg target").clear();

    if (bot->IsInFlight())
    {
#ifdef MANGOS
        bot->GetTaxi().ClearTaxiDestinations();
#endif
        bot->StopMoving();    }

    if (full)
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
        {
            engines[i]->Init();
        }
    }
}

std::map<std::string,ChatMsg> chatMap;

bool PlayerbotAI::IsAllowedCommand(std::string const& text)
{
    constexpr std::string_view allowed[] = {
        "who", "where", "wts", "sendmail", "invite", "leave", "join", "lfg", "guild invite", "guild leave",
    };
    for (std::string_view word : allowed)
        if (text.compare(0, word.size(), word) == 0 &&
            (text.size() == word.size() || std::isspace(static_cast<unsigned char>(text[word.size()]))))
            return true;

    return false;
}

namespace
{
struct ChatOrder
{
    std::string text;
    bool queued = false;
    bool linked = false;
};

std::optional<ChatOrder> ResolveChatOrder(std::string text, uint32 type)
{
    ChatOrder order;
    for (;;)
    {
        text = trim(text);
        if (text.empty() || text == "queue")
            return std::nullopt;
        if (text.compare(0, 6, "queue ") == 0)
        {
            if (type == CHAT_MSG_WHISPER)
                return std::nullopt;
            order.queued = true;
            text.erase(0, 6);
        }
        else if (size_t const link = text.find("Hvalue:command:"); link != std::string::npos)
        {
            size_t const close = text.find('|', link);
            if (link == 0 || text[link - 1] != '|' || close == std::string::npos ||
                text.compare(close, 2, "|h") != 0 || text.find("|h", close + 2) == std::string::npos)
                return std::nullopt;
            text = ChatHelper::parseValue("command", text);
            order.linked = true;
        }
        else
        {
            order.text = std::move(text);
            return order;
        }
    }
}
}
PlayerbotAI::BotCommandAuthTier PlayerbotAI::AuthTierForCommand(std::string const& command) const
{
    size_t begin = command.find_first_not_of(" \t");
    if (begin == std::string::npos)
        return BotCommandAuthTier::Tactical;
    std::string lower = command.substr(begin);
    for (char& c : lower)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t end = lower.find_first_of(" \t");
    std::string word = lower.substr(0, end);
    // GM-only: admin/debug surface. The bot's owner is deliberately not
    // included (issue #294 owner decision).
    if (word == "cheat" || word == "debug" || word == "cdebug" || word == "cs" ||
        word == "log" || word == "teleport" ||
        (word == "set" && lower.compare(0, 9, "set value") == 0) ||
        ((word == "load" || word == "save" || word == "list" || word == "reset") &&
            (lower.find(" ai") != std::string::npos || lower.find(" strat") != std::string::npos ||
                lower.find(" value") != std::string::npos)))
        return BotCommandAuthTier::GmOnly;
    // Owner-or-GM: account/inventory affecting commands and durable AI
    // configuration (mail, bank, AH, trade, guild, craft, strategy edits).
    // Listed explicitly so the mapping is auditable; anything unlisted
    // below falls through to OwnerOrGm (fail closed).
    if (word == "sendmail" || word == "mail" ||
        word == "bank" || word == "gb" || word == "gbank" ||
        word == "ah" ||
        word == "t" || word == "trade" || word == "nt" ||
        word == "s" || word == "sell" || word == "b" || word == "buy" || word == "bb" ||
        word == "repair" || word == "destroy" || word == "drop" ||
        word == "e" || word == "equip" || word == "ue" || word == "unequip" || word == "keep" ||
        word == "u" || word == "use" ||
        word == "craft" ||
        word == "guild" || word == "gi" || word == "gk" || word == "gl" || word == "gp" ||
        word == "ginvite" || word == "gremove" || word == "gleave" || word == "gleader" ||
        word == "gpromote" || word == "gdemote" ||
        word == "invite" || word == "join" || word == "lfg" || word == "leave" ||
        word == "summon" || word == "taxi" ||
        word == "co" || word == "nc" || word == "de" || word == "react" || word == "all" ||
        word == "talents" || word == "reset" ||
        word == "release" || word == "revive" || word == "corpse" || word == "trainer" ||
        word == "skill" || word == "faction" || word == "outfit" ||
        word == "go" || word == "range" || word == "flag" || word == "speak" ||
        word == "cast" || word == "castnc" || word == "spell" || word == "portal" ||
        word == "pet" || word == "buff" || word == "share" || word == "accept" || word == "talk" ||
        word == "roll" || word == "ll" || word == "ss" || word == "chat" || word == "home" ||
        word == "logout" || word == "r" || word == "reward" ||
        word == "d" || word == "do" || word == "doquest" || word == "grind" ||
        word == "bg" || word == "move" || word == "focus" || word == "boost" ||
        word == "self" || word == "give" || word == "ra")
        return BotCommandAuthTier::OwnerOrGm;
    // Tactical/info surface (group members): combat movement and read-only
    // queries that never move money/items or rewrite AI configuration.
    // `hire` stays tactical: HireAction self-gates to random bots (level and
    // cost checks) and hiring is how a stranger becomes an owner.
    if (word == "follow" || word == "stay" || word == "guard" || word == "free" ||
        word == "wander" || word == "flee" || word == "runaway" || word == "grind" ||
        word == "attack" || word == "pull" || word == "tank" || word == "rti" ||
        word == "formation" || word == "stance" || word == "save" || word == "max" ||
        word == "possible" || word == "attackers" || word == "position" ||
        word == "who" || word == "where" || word == "wts" || word == "stats" ||
        word == "c" || word == "items" || word == "inv" || word == "inventory" ||
        word == "spells" || word == "hire" ||
        word == "emote" || word == "help" || word == "warning" || word == "ready" || word == "rebuff" ||
        word == "los" ||
        word == "wait" || word == "jump")
        return BotCommandAuthTier::Tactical;
    // Unknown commands default to owner-or-GM so new debug/economy surface
    // fails closed.
    return BotCommandAuthTier::OwnerOrGm;
}
bool PlayerbotAI::IsBotOwnerOrGm(Player& fromPlayer) const
{
    WorldSession const* session = fromPlayer.GetSession();
    if (!session)
        return false;
    if (TortoiseBots::player::CallerIsGameMaster(&fromPlayer))
        return true;
    // A guild bot the sender claimed, or one of the sender's guild whose rank may edit officer notes: `.bot` and
    // PlayerbotSecurity::LevelFor already grant that player the same control, so the whisper tier reads it too.
    if (bot && TortoiseBots::ClaimLifecycle::Instance().MayControl(uint32(bot->GetGUID().GetCounter()), &fromPlayer))
        return true;
    uint32 senderAccount = session->GetAccountId();
    if (!senderAccount)
        return false;
    TortoiseBots::BotManager& manager = TortoiseBots::BotManager::Instance();
    if (TortoiseBots::BotRecord* record = manager.FindBot(bot->GetGUID()))
    {
        uint32 ownerAccount = record->ownerAccountId ? record->ownerAccountId : record->accountId;
        if (ownerAccount != 0 && ownerAccount == senderAccount)
            return true;
        // Issue #872: a stranger's group binds them as the alt-bot's master
        // (AcceptInvitationAction), but only the owner's account owns it.
        if (!record->masterGuid.IsEmpty() && record->masterGuid == fromPlayer.GetGUID() &&
            !TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID()) &&
            TortoiseBots::player::MasterOwnsBotForChat(fromPlayer, *bot))
            return true;
    }
    TortoiseBots::OwnedCharacter owned;
    if (manager.GetOwnedCharacter(bot->GetGUID(), owned) &&
        owned.ownerAccountId != 0 && owned.ownerAccountId == senderAccount)
        return true;
    // Pre-ownership records: ownership is the sender's Battle.net account against the bot's game account, read fresh the way
    // the `.bot` commands read it.
    return bot && TortoiseBots::player::CallerOwnsBotForChat(fromPlayer, *bot);
}
bool PlayerbotAI::CheckBotCommandAuth(Player& fromPlayer, std::string const& command, bool silentDeny)
{
    BotCommandAuthTier tier = AuthTierForCommand(command);
    if (tier == BotCommandAuthTier::Tactical)
        return true;
    if (tier == BotCommandAuthTier::GmOnly)
    {
        if (TortoiseBots::player::CallerIsGameMaster(&fromPlayer))
            return true;
        if (!silentDeny)
            TellPlayer(&fromPlayer, "That command is restricted to GameMasters.");
        return false;
    }
    if (IsBotOwnerOrGm(fromPlayer))
        return true;
    // Issue #872: an autonomous alt-bot in another player's group takes
    // combat orders (follow, attack, ...) from strangers, but only the
    // owner's account (or a GM) may touch anything outside combat. The
    // master binding alone must not grant it: joining the stranger's group
    // is what put the stranger's guid in the record.
    if (TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID()) &&
        TortoiseBots::CheckAltBotStrangerCommand(command) == TortoiseBots::AltBotStrangerVerdict::Allowed)
        return true;
    if (!silentDeny)
        TellPlayer(&fromPlayer, "Only this bot's owner (or a GameMaster) may do that.");
    return false;
}

bool PlayerbotAI::CheckQueuedChatCommand(Player& sender, std::string const& command, uint32 type)
{
    if (type == CHAT_MSG_PARTY || type == CHAT_MSG_PARTY_LEADER)
    {
        Group* group = bot->GetGroup();
        Group* original = bot->GetOriginalGroup();
        if (!(group && group->SameSubGroup(sender.GetGUID(), bot->GetGUID())) &&
            !(original && original->SameSubGroup(sender.GetGUID(), bot->GetGUID())))
            return false;
    }
    bool const silent = type != CHAT_MSG_WHISPER;
    return CheckBotCommandAuth(sender, command, silent) && (IsAllowedCommand(command) ||
        GetSecurity()->CheckLevelFor(PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, silent, &sender));
}

void PlayerbotAI::HandleCommand(uint32 type, const std::string& text, Player& fromPlayer, const uint32 lang)
{
    std::string filtered = text;
    StripGmBadgeColor(filtered);

    if (type == CHAT_MSG_ADDON)
        return;

    if (filtered.find("BOT\t") == 0) //Mangosbot has BOT prefix so we remove that.
        filtered = filtered.substr(4);
    else if (lang == LANG_ADDON) //Other addon messages should not command bots.
        return;

    if (type == CHAT_MSG_SYSTEM)
        return;

    // `.bot why`: an order this bot received (whisper/party/raid chat,
    // run-leader or commander included), recorded for the trace.
    TortoiseBots::WhyTraceService::Instance().NoteOrder(this, &fromPlayer, filtered);

    if (!sPlayerbotAIConfig.commandSeparator.empty() &&
        filtered.find(sPlayerbotAIConfig.commandSeparator) != std::string::npos)
    {
        std::vector<std::string> commands;
        split(commands, filtered, sPlayerbotAIConfig.commandSeparator.c_str());
        for (std::vector<std::string>::iterator i = commands.begin(); i != commands.end(); ++i)
        {
            HandleCommand(type, *i, fromPlayer);
        }
        return;
    }

    if (!sPlayerbotAIConfig.commandPrefix.empty())
    {
        if (filtered.find(sPlayerbotAIConfig.commandPrefix) != 0)
            return;

        filtered = filtered.substr(sPlayerbotAIConfig.commandPrefix.size());
    }

    if (chatMap.empty())
    {
        chatMap["#w "] = CHAT_MSG_WHISPER;
        chatMap["#p "] = CHAT_MSG_PARTY;
        chatMap["#r "] = CHAT_MSG_RAID;
        chatMap["#a "] = CHAT_MSG_ADDON;
        chatMap["#g "] = CHAT_MSG_GUILD;
    }
    currentChat = std::pair<ChatMsg, time_t>(CHAT_MSG_WHISPER, 0);
    for (std::map<std::string,ChatMsg>::iterator i = chatMap.begin(); i != chatMap.end(); ++i)
    {
        if (filtered.find(i->first) == 0)
        {
            filtered = filtered.substr(3);
            currentChat = std::pair<ChatMsg, time_t>(i->second, time(0) + 3);
            break;
        }
    }

    filtered = chatFilter.Filter(trim((std::string&)filtered));
    auto order = ResolveChatOrder(std::move(filtered), type);
    if (!order)
        return;
    filtered = std::move(order->text);
    if (!order->queued && !order->linked && type == CHAT_MSG_RAID_WARNING &&
        filtered.find(bot->GetName()) != std::string::npos && filtered.find("award") == std::string::npos)
        filtered = "warning";
    bool const silentDeny = type != CHAT_MSG_WHISPER;
    if (!IsAllowedCommand(filtered) &&
        !GetSecurity()->CheckLevelFor(PlayerbotSecurityLevel::PLAYERBOT_SECURITY_INVITE, silentDeny, &fromPlayer))
        return;

    // R2 wipe override: a dead bot waits for the player only when he types a
    // stay or wait word saying that he is coming to raise them.
    if (!order->queued && &fromPlayer != bot && fromPlayer.GetSession() && !fromPlayer.GetSession()->IsBot() &&
        bot && !bot->IsAlive() && InPlayerLedDungeon() &&
        TortoiseBots::player::CallerVerdict(&fromPlayer, bot, TortoiseBots::player::Tier::Tactical) ==
            TortoiseBots::player::Verdict::Allowed)
    {
        std::string first = filtered.substr(0, filtered.find(' '));
        for (char& c : first)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (first == "stay" || (first == "wait" && filtered.compare(0, 15, "wait for attack") != 0))
            NotePartyPlayerComingToRaise();
    }

    // A fresh command must always get its answer, even one identical to a
    // reply the repeat guards just suppressed.
    if (&fromPlayer != bot)
    {
        whispers.clear();
        errorTells.clear();
    }

    if (!order->queued && !order->linked && filtered.compare(0, 6, "debug ") == 0)
    {
        // `debug <remote>` diagnostics stay GM-only; refusals keep the exact
        // addon packet shape so TBM parsers never see a second line.
        if (&fromPlayer != bot && !CheckBotCommandAuth(fromPlayer, filtered, false))
            return;
        if (HandleRemoteCommand(filtered.substr(6)).rfind("invalid command: ", 0) != 0 &&
            &fromPlayer != bot && fromPlayer.GetSession() && !fromPlayer.GetSession()->IsBot())
            ClearHealerReturn();
        return;
    }
    // Issue #294 single choke-point gate: tiered authorization for every
    // queued/action command from a real player. Internal self-commands and
    // commands from other bots (headless sessions, e.g. a bot group leader
    // ordering its members) bypass it; the existing security level below
    // still applies to them.
    WorldSession* const fromSession = fromPlayer.GetSession();
    bool const fromRealPlayer = &fromPlayer != bot && fromSession && !fromSession->IsBot();
    if (fromRealPlayer)
    {
        if (!CheckBotCommandAuth(fromPlayer, filtered, silentDeny))
        {
            return;
        }
        // A player's order to a bot of a party a run leader drives: the commander's whisper pauses the run;
        // party chat is chatting (dropped as an order while the run runs); another player's whisper is refused.
        if (!TortoiseBots::BotCommands::NoteHumanChatOrder(bot, fromPlayer, filtered, type == CHAT_MSG_WHISPER))
            return;
        HearJumpOrder(true, false); // a newer order: a kept jump is not tried again (a new `jump` keeps itself when it runs)
    }
    if (!IsAllowedCommand(filtered) &&
        !GetSecurity()->CheckLevelFor(PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, silentDeny, &fromPlayer))
        return;
    if (fromRealPlayer && TortoiseBots::IsMovementChatOrder(filtered)) ClearFollowShipLanding();
    if (order->queued)
    {
        int index = 1;
        Group* group = bot->GetGroup();
        if (group)
        {
            for (Player* member : LiveGroupMembers(group))
            {
                if (member == master)
                    continue;

                if (member == bot)
                    break;

                index++;
            }
        }
        ChatCommandHolder cmd(filtered, &fromPlayer, type, time(0) + index, order->linked);
        chatCommands.push(cmd);
        return;
    }

    if (filtered.compare(0, 3, "do ") == 0 || (!order->linked && filtered.compare(0, 2, "d ") == 0))
    {
        if (fromRealPlayer && aiObjectContext->GetAction(filtered.substr(filtered.find(' ') + 1))) ClearHealerReturn();
        if (fromRealPlayer)
            ClearPartyReclaimHold();
        DoSpecificAction(filtered.substr(filtered.find(' ') + 1), Event("do", "", &fromPlayer));
        if (order->linked)
            return;
    }
    if (order->linked)
        chatCommands.emplace(filtered, &fromPlayer, type, 0, true);
    else if (filtered == "reset")
    {
        if (fromRealPlayer) ClearHealerReturn();
        if (fromRealPlayer)
            ClearPartyReclaimHold();
        Reset(true);
    }
    else if (filtered == "logout")
    {
        if (fromRealPlayer) ClearHealerReturn();
        if (fromRealPlayer)
            ClearPartyReclaimHold();
        if (!bot->GetSession()->isLogingOut())
        {
            if (type == CHAT_MSG_WHISPER)
                if (std::string const text = BOT_TEXT("logout_start"); !text.empty())
                    TellPlayer(&fromPlayer, text);

            if (master && TortoiseBots::BotManager::Instance().IsBot(bot->GetGUID()))
                SetShouldLogOut(true);
        }
    }
    else if (filtered == "logout cancel")
    {
        if (fromRealPlayer) ClearHealerReturn();
        if (fromRealPlayer)
            ClearPartyReclaimHold();
        if (bot->GetSession()->isLogingOut())
        {
            if (type == CHAT_MSG_WHISPER)
                if (std::string const text = BOT_TEXT("logout_cancel"); !text.empty())
                    TellPlayer(&fromPlayer, text);

            WorldPackets::Character::LogoutCancel cancel{ WorldPacket(CMSG_LOGOUT_CANCEL) };
            bot->GetSession()->HandleLogoutCancelOpcode(cancel);
            SetShouldLogOut(false);
        }
    }
    else if ((filtered.size() > 5) && (filtered.substr(0, 5) == "wait ") && (filtered.find("wait for attack") == std::string::npos))
    {
        std::string remaining = filtered.substr(filtered.find(" ") + 1);
        char* end;
        uint32 delay = std::strtod(remaining.c_str(), &end) * static_cast<uint32>(IN_MILLISECONDS);
        if (fromRealPlayer && end != remaining.c_str() && *end == '\0') ClearHealerReturn();
        if (delay > 20000)
        {
            TellPlayer(&fromPlayer, "Max wait time is 20 seconds!");
            return;
        }

        if (fromRealPlayer)
            ClearPartyReclaimHold();
        IncreaseAIInternalUpdateDelay(delay);
        isWaiting = true;
        TellPlayer(&fromPlayer, "Waiting for " + remaining + " seconds!");
        return;
    }
    else
    {
        SC_LOG("chat-cmd queued bot=%s from=%s type=%u text='%s'",
               bot ? bot->GetName().c_str() : "(null)",
               fromPlayer.GetName().c_str(),
               (unsigned)type,
               filtered.c_str());
        ChatCommandHolder cmd(filtered, &fromPlayer, type);
        chatCommands.push(cmd);

        // The queue is read on the bot's next AI step, which a meal or another downtime may hold back for half a
        // minute: a real player's command acts now instead.
        if (fromRealPlayer && !isWaiting)
        {
            std::string const verb = filtered.substr(0, filtered.find(' '));
            if (ai::OrderStandsBot(verb) && bot->IsSitState() && !bot->IsInCombat())
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            ClearActionClock();
        }
    }
}

void PlayerbotAI::PublishChatGate()
{
    // What the SMSG_MESSAGECHAT case of HandleBotOutgoingPacket reads, for the
    // packet hook to apply before copying a line (runtime/BotChatGate.h).
    // Republished on change, and every 30 s so a re-registered AI cannot keep
    // the storage default.
    bool const ignoreAll = !AllowActivity();
    bool const onlyOrders = !m_recordIncommingMessages;
    time_t const now = time(nullptr);
    if (m_chatGatePublished && ignoreAll == m_chatGateIgnoreAll && onlyOrders == m_chatGateOnlyOrders &&
        now < m_chatGatePublishedAt + 30)
        return;

    TortoiseBots::BotChatGate gate;
    gate.ignoreAllChat = ignoreAll;
    gate.onlyOrders = onlyOrders;
    PlayerbotAIStorage::Instance().SetBotChatGate(bot, gate);
    m_chatGatePublished = true;
    m_chatGateIgnoreAll = ignoreAll;
    m_chatGateOnlyOrders = onlyOrders;
    m_chatGatePublishedAt = now;
}

void PlayerbotAI::SpellInterrupted(uint32 spellid)
{
    if (sPlayerbotAIConfig.reactionMetrics)
        m_reactionGcd.Reset();
    // Run trace (opt-in): the bot's own cast was cancelled.
    if (TortoiseBots::RunTraceService::Instance().Active())
        TortoiseBots::RunTraceService::Instance().NoteSpellInterrupted(this, spellid);

    // OnSpellCast writes the held stance back before CheckCast runs; if Dismiss Pet is then refused or fails, reinstate the hold.
    if (SpellInfo const* spellInfo = spellid ? sSpellMgr->GetSpellInfo(spellid, DIFFICULTY_NONE) : nullptr;
        spellInfo && spellInfo->HasEffect(SPELL_EFFECT_DISMISS_PET))
    {
        if (Pet* pet = bot && bot->IsAlive() ? bot->GetPet() : nullptr;
            pet && pet->IsAlive() && pet->GetReactState() != REACT_PASSIVE)
        {
            ObjectGuid const guid = pet->GetGUID();
            if ((standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == guid) ||
                PullHoldOwnsPet(pet) ||
                (charmHoldActive_ && charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid) ||
                TortoiseBots::onyxia::GroundPetStance(bot, pet, this) != kNoSavedStance)
            {
                owedPetStance_.Parked(PetNumberOf(pet));
                pet->SetReactState(REACT_PASSIVE);
            }
        }
    }

    LastSpellCast& lastSpell = aiObjectContext->GetValue<LastSpellCast&>("last spell cast")->Get();
    if (!spellid || lastSpell.id != spellid)
        return;

    time_t now = time(0);
    if (now <= lastSpell.time)
        return;

    uint32 castTimeSpent = 1000 * (now - lastSpell.time);
    uint32 globalCooldown = CalculateGlobalCooldown(lastSpell.id);
    if (castTimeSpent < globalCooldown)
        SetAIInternalUpdateDelay(globalCooldown - castTimeSpent);
    else
        SetAIInternalUpdateDelay(sPlayerbotAIConfig.reactDelay);

    lastSpell.id = 0;
}

void PlayerbotAI::NoteSpellDelayed(uint32 delayMs)
{
    if (!delayMs)
        return;
    IncreaseAIInternalUpdateDelay(delayMs);
    if (sPlayerbotAIConfig.reactionMetrics)
        m_reactionGcd.OnCastDelayed(delayMs);
}

void PlayerbotAI::TickReactionMetrics()
{
    ai::reaction::Role const role = IsTank(bot) ? ai::reaction::Role::Tank
        : (IsHeal(bot) ? ai::reaction::Role::Healer : ai::reaction::Role::Dps);
    m_reactionGcd.OnTurnEnd(WorldTimer::getMSTime(), bot->IsInCombat(), bot->IsAlive(),
        bot->IsNonMeleeSpellCast(true), role, ai::reaction::GlobalReactionAggregator());
    TickReactionKicks(role);
}

void PlayerbotAI::NoteSpellGlobalCooldown(SpellInfo const* spellInfo)
{
    // Mirrors Spell::TriggerGlobalCooldown for category 133
    // (SPELLCATEGORY_GLOBAL): a 1.0-1.5 s GCD scales with cast speed and
    // stays inside that range.
    if (!spellInfo || spellInfo->StartRecoveryCategory != SPELLCATEGORY_GLOBAL || !spellInfo->StartRecoveryTime)
        return;
    int32 gcd = spellInfo->StartRecoveryTime;
    if (gcd >= 1000 && gcd <= 1500)
        gcd = std::min(1500, std::max(1000, int32(float(gcd) * (*bot->m_unitData->ModCastingSpeed))));
    spellGcdStartMs_ = WorldTimer::getMSTime();
    spellGcdDurationMs_ = uint32(gcd);
}

uint32 PlayerbotAI::SpellGlobalCooldownRemainingMs() const
{
    if (!spellGcdDurationMs_)
        return 0;
    return CooldownRemainingMs(spellGcdStartMs_, spellGcdDurationMs_, WorldTimer::getMSTime());
}

int32 PlayerbotAI::CalculateGlobalCooldown(uint32 spellid)
{
    if (!spellid)
        return 0;

    int32 globalCooldown = 0;
    SpellInfo const* spellEntry = sSpellMgr->GetSpellInfo(spellid, DIFFICULTY_NONE);
    if (spellEntry)
    {
        globalCooldown = spellEntry->StartRecoveryTime;
    }

    return globalCooldown > 0 ? globalCooldown : sPlayerbotAIConfig.reactDelay;
}

void PlayerbotAI::ChangeEngine(BotState type)
{
    Engine* engine = engines[(uint8)type];

    if (currentEngine != engine)
    {
        if (type == BotState::BOT_STATE_COMBAT || type == BotState::BOT_STATE_DEAD)
        {
            runFollowUnstick_.ResetWindow();
            auto& stand = aiObjectContext->GetValue<LastMovement&>("last movement")->Get().formationStand;
            stand.placed = stand.steppedAside = false;
        }
        currentEngine = engine;
        currentState = type;
        ReInitCurrentEngine();

        switch (type)
        {
        case BotState::BOT_STATE_COMBAT:
            sLog.outDebug( "=== %s COMBAT ===", bot->GetName().c_str());
            break;
        case BotState::BOT_STATE_NON_COMBAT:
            sLog.outDebug( "=== %s NON-COMBAT ===", bot->GetName().c_str());
            break;
        case BotState::BOT_STATE_DEAD:
            sLog.outDebug( "=== %s DEAD ===", bot->GetName().c_str());
            break;
        case BotState::BOT_STATE_REACTION:
            sLog.outDebug("=== %s REACTION ===", bot->GetName().c_str());
            break;
        default: break;
        }
    }
}


uint32 PlayerbotAI::HumanLikeHold(uint32& untilMs, ai::humanlike::Pace const& pace) const
{
    if (!HumanLikeOpenWorld() || bot->IsInCombat()) return 0;
    uint32 const now = WorldTimer::getMSTime();
    return ai::humanlike::HoldUntil(now, untilMs, bot->GetGUID().GetCounter(), pace, urand(0, 0xffffffffu))
        ? untilMs - now : 0;
}

uint32 PlayerbotAI::HumanFollowStartWaitMs() const
{
    if (!HumanLikeOpenWorld() || !humanMasterMoving || !humanMasterMoveSerial || bot->IsInCombat() ||
        (master && master->IsInCombat()) || bot->IsInWater() || bot->IsUnderWater() ||
        sServerFacade.isMoving(bot)) return 0;
    uint32 const now = WorldTimer::getMSTime(), wait = ai::humanlike::DelayMs(bot->GetGUID().GetCounter(),
        ai::humanlike::kFollow, humanMasterMoveSerial * 2654435761u);
    uint32 const elapsed = WorldTimer::getMSTimeDiff(humanMasterMoveAtMs, now);
    return elapsed < wait ? wait - elapsed : 0;
}

void PlayerbotAI::DoNextAction(bool min, bool forceActivity)
{
    SC_PHASE("DoNextAction.entry", bot ? bot->GetName().c_str() : "(null)");
    // `.bot why`: closes the tick line on every return path, and does nothing
    // unless this bot is the one being traced.
    TortoiseBots::WhyTraceService::TickScope whyScope(this);
    const bool previousActivityOverride = explicitActivityOverride;
    explicitActivityOverride = previousActivityOverride || forceActivity;
    TortoiseBots::orderguard::AtExit const restoreActivity([this, previousActivityOverride]
    {
        explicitActivityOverride = previousActivityOverride;
    });

    if (!bot->IsInWorld() || bot->IsBeingTeleported() || (GetMaster() && GetMaster()->IsBeingTeleported()))
    {
        LastMovement& movement = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
        movement.fleeFailures.Clear();
        movement.spreadFailures.Clear();
        explicitActivityOverride = previousActivityOverride;
        SetAIInternalUpdateDelay(sPlayerbotAIConfig.globalCoolDown);
        return;
    }

    Group* const party = bot->GetGroup();
    bool const ownerWait = party && tbhost::social::PartyMasterOwnerAccount(bot, *party) && !GetGroupMaster();
    if (!std::exchange(waitingForOwner_, ownerWait) && ownerWait)
    {
        StopMoving();
        static TortoiseBots::partyghost::PartyLines lines;
        if (bot->GetMap()->IsDungeon() && lines.Take(party->GetGUID().GetCounter(), 0, time(nullptr)))
            SayToParty("I am waiting for my owner.");
    }
    // Sample actual separation before another flee/spread can replace its
    // pending observation. A new heading is never bad merely for being used.
    LastMovement& movement = aiObjectContext->GetValue<LastMovement&>("last movement")->Get();
    if (movement.fleeFailures.IsPending() || movement.spreadFailures.IsPending())
    {
        for (FleeFailureMemory* memory : { &movement.fleeFailures, &movement.spreadFailures })
        {
            if (!memory->IsPending())
                continue;
            // The anchor is a legacy 64-bit guid with no ForeverCore form, so a pending observation is dropped.
            memory->Clear();
        }
    }

    // if in combat but stuck with old data - clear targets
    SC_PHASE("DoNextAction.staleTargetCheck", bot ? bot->GetName().c_str() : "(null)");
    if (currentEngine == engines[(uint8)BotState::BOT_STATE_NON_COMBAT] && sServerFacade.IsInCombat(bot) &&
        !TortoiseBots::run::WalkingPastHeldFight(bot) && !TortoiseBots::run::ResetWaterDropBlocked(bot))
    {
        if (aiObjectContext->GetValue<Unit*>("current target")->Get() != NULL ||
            aiObjectContext->GetValue<ObjectGuid>("attack target")->Get() != ObjectGuid() ||
            aiObjectContext->GetValue<ObjectGuid>("explicit attack target")->Get() != ObjectGuid() ||
            aiObjectContext->GetValue<Unit*>("dps target")->Get() != NULL)
        {
            staleCombatSinceMs_ = 0;
            unfightableCombatSinceMs_ = 0;
            Reset();
        }
        else
        {
            // Nothing is fighting the bot but the core flag still stands: a
            // mob only holds it on its threat list, or fights its totem. Every
            // IsInCombat waiter (travel, host order, movement) then parks the
            // bot. A live attacker is answered by self defence; past the
            // window the stale flag is ended the way a normal combat end does.
            // Only unfightable holders keep the flag (UnfightableCombatHolder, CombatIdlePolicy.h): end their
            // references after a short window, in dungeons too. A hidden holder (the intro Arugal of Shadowfang
            // Keep) is taken out of combat altogether, which also frees the real player and every other member it
            // holds; a visible one immune to players only loses its reference to this bot. Read before realFight:
            // the members it holds all read as "in combat" to IsGroupMemberNearInCombat.
            {
                bool const selfFight = bot->GetVictim() != nullptr || SelfDefenceTarget() != nullptr;
                std::vector<std::pair<Unit*, CombatReference*>> holders;
                bool allUnfightable = true;
                bool allHidden = true;
                std::size_t references = 0;
                for (auto const& ref : bot->GetCombatManager().GetPvECombatRefs())
                {
                    ++references;
                    Unit* other = ref.second ? ref.second->GetOther(bot) : nullptr;
                    if (!other || !ai::UnfightableCombatHolder(other->IsCreature(), other->IsAlive(),
                            other->GetVictim() != nullptr, !other->IsVisible(),
                            other->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC), bot->IsValidAttackTarget(other),
                            other->IsCreature() && (other->ToCreature()->IsDungeonBoss() || other->ToCreature()->isWorldBoss())))
                    {
                        allUnfightable = false;
                        break;
                    }
                    allHidden = allHidden && !other->IsVisible();
                    holders.emplace_back(other, ref.second);
                }
                uint32 const nowMs = WorldTimer::getMSTime();
                if (!references || !allUnfightable || selfFight)
                    unfightableCombatSinceMs_ = 0;
                else if (!unfightableCombatSinceMs_)
                    unfightableCombatSinceMs_ = nowMs;
                uint32 const heldSeconds = unfightableCombatSinceMs_
                    ? WorldTimer::getMSTimeDiff(unfightableCombatSinceMs_, nowMs) / 1000 : 0;
                if (ai::UnfightableCombatDropDue(references, allUnfightable, allHidden, selfFight, heldSeconds))
                {
                    // Hidden holders first (CombatStop ends their every reference, this bot's included), then the
                    // references of the visible ones; the pointers of the second loop are re-read, never reused.
                    std::vector<ObjectGuid> visible;
                    for (auto const& holder : holders)
                    {
                        if (!holder.first->IsVisible())
                            holder.first->CombatStop(true);
                        else
                            visible.push_back(holder.first->GetGUID());
                    }
                    for (ObjectGuid const& guid : visible)
                    {
                        auto const& refs = bot->GetCombatManager().GetPvECombatRefs();
                        auto it = refs.find(guid);
                        if (it != refs.end() && it->second)
                            it->second->EndCombat();
                    }
                    unfightableCombatSinceMs_ = 0;
                }
            }
            bool const realFight = bot->GetVictim() != nullptr || SelfDefenceTarget() != nullptr ||
                IsGroupMemberNearInCombat();
            bool const combatHeld = bot->IsInFlight() || bot->HasUnitState(UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL) ||
                (bot->GetMap() && bot->GetMap()->IsDungeon()) ||
                bot->InBattleground() || (bot->duel && bot->duel->Opponent);
            uint32 const now = WorldTimer::getMSTime();
            if (realFight || combatHeld)
                staleCombatSinceMs_ = 0;
            else if (!staleCombatSinceMs_)
                staleCombatSinceMs_ = now;
            uint32 const staleSeconds = staleCombatSinceMs_
                ? WorldTimer::getMSTimeDiff(staleCombatSinceMs_, now) / 1000
                : 0;
            if (ai::StaleCombatFlagDropDue(sServerFacade.IsInCombat(bot),
                    IsStateActive(BotState::BOT_STATE_COMBAT), realFight, combatHeld, staleSeconds))
            {
                bot->CombatStop();
                staleCombatSinceMs_ = 0;
            }
        }
    }
    else
    {
        staleCombatSinceMs_ = 0;
        unfightableCombatSinceMs_ = 0;   // out of combat or in the combat engine: the holder window starts over
    }

    bool minimal = !AllowActivity();

    // Live attacker snapshot for the deaths.csv 'adds' column (telemetry
    // fix): the victim-filtered "all targets" loop at death time sees an
    // already-drained attacker set, so sample here while the fight is live.
    // One GetAttackers() copy per tick, dead creatures filtered, capped at
    // 8; the death writer reads it only if fresh (30 s window).
    NoteFightAttackers();

    // A leftover walk flag would both walk this tick's splines and leave the
    // client's walking view of the bot stuck (the core sends a launch's
    // walk/run change with the pre-launch mode restored last, so a run spline
    // launched on walk flags leaves watching clients walking until they
    // reload). Clear it before any move of the new tick is dispatched.
    if (bot->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_WALKING))
        bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_WALKING);

    if (sPlayerbotAIConfig.humanLike)
    {
        bool const moving = master && master != bot && master->IsInWorld() && master->GetMap() == bot->GetMap() &&
            (sServerFacade.isMoving(master) || (master->movespline && !master->movespline->Finalized()));
        if (moving && !humanMasterMoving) humanMasterMoveAtMs = WorldTimer::getMSTime(), ++humanMasterMoveSerial;
        humanMasterMoving = moving;
    }
    else humanMasterMoving = false;
    SC_PHASE("DoNextAction.engineDoNextAction", bot ? bot->GetName().c_str() : "(null)");
    if (sPlayerbotAIConfig.turnCostLog)
    {
        ai::turncost::TurnScope turnCost(aiObjectContext->TurnCostSlot());
        currentEngine->DoNextAction(NULL, 0, (minimal || min), bot->IsInFlight());
    }
    else
        currentEngine->DoNextAction(NULL, 0, (minimal || min), bot->IsInFlight());
    SC_PHASE("DoNextAction.afterEngine", bot ? bot->GetName().c_str() : "(null)");
    idleTankSinceMs_ = (minimal || min || !bot->IsInWorld()) ? 0 : tbhost::WalkIdleTank(this, idleTankSinceMs_);

    if (!bot->IsInWorld()) //Teleport out of bg
    {
        explicitActivityOverride = previousActivityOverride;
        return;
    }

    healerDiagnostics.Sample(this);

    if (minimal)
    {
        if (!MovementAction::MinimalMove(this) && !bot->isAFK() && !bot->InBattleground() && !HasRealPlayerMaster())
            bot->ToggleAFK();

        SetAIInternalUpdateDelay(sPlayerbotAIConfig.passiveDelay);
        explicitActivityOverride = previousActivityOverride;
        return;
    }
    else if (bot->isAFK())
        bot->ToggleAFK();


    Group *group = bot->GetGroup();

    // A bot leased to another module's dungeon crew keeps its master state as it is:
    // no strip, no adoption of the bot group leader. Both would rebuild the strategies
    // mid-fight and, through the BotManager (ClaimForMaster / ReleaseMaster), replace
    // the Dungeon lease that keeps the random-bot services off the crew.
    bool const dungeonCrew = TortoiseBots::BotActivityLeaseManager::Instance().GetActivity(bot->GetGUID().GetCounter()) == TortoiseBots::BotActivity::Dungeon;
    // A bot of a group a remote commander bound keeps its master and its group's leader as the binding has them: no
    // master strip below, no hand-over of the lead to a real player of the group and no adoption of a real player as
    // master (`.bot commander bind ... inparty` keeps players in the group; the lead bot leads it, and another player
    // must never become the bots' master, even while the commander is offline or gone until the binding is released;
    // the release then takes the bots out of that party, BotCommands ReleaseBinding).
    bool const commanded = TortoiseBots::BotCommands::IsInCommandedGroup(bot);

    // Issue #1014: a hire keeps its hirer. While the hirer changes maps it is out
    // of the world; UpdateAI restores the master pointer once it is in the world
    // again, for any bot. The hire rule below still refuses adoption while the
    // hirer or a bound master is between maps.
    bool const hired = TortoiseBots::HireLifecycle::Instance().IsHired(bot->GetGUID());
    ObjectGuid const hirerGuid = hired ? TortoiseBots::HireLifecycle::Instance().GetMaster(bot->GetGUID()) : ObjectGuid();
    Player* const hirer = hirerGuid.IsEmpty() ? nullptr : ObjectAccessor::FindConnectedPlayer(hirerGuid);
    bool const hirerBetweenMaps = hirer && !hirer->IsInWorld();
    // A bound master between maps is still connected but out of the world: the
    // bot keeps that master, with no strip and no adoption to another player.
    Player* const boundMaster = masterGuid.IsEmpty() ? nullptr : ObjectAccessor::FindConnectedPlayer(masterGuid);
    bool const boundMasterBetweenMaps = boundMaster && !boundMaster->IsInWorld();

    //Remove bot masters not in our group.
    if (!dungeonCrew && !commanded && !boundMasterBetweenMaps && master && master != bot && !HasActivePlayerMaster() &&
        (!group || group->GetLeaderGUID() != master->GetGUID()))
    {
        Player* replacementMaster = IsRealPlayer() ? bot : nullptr;
        if (TortoiseBots::BotManager::Instance().IsBot(bot->GetGUID()))
        {
            bool transitioned = replacementMaster
                ? TortoiseBots::BotManager::Instance().BindBotMaster(
                    bot->GetGUID(), replacementMaster->GetGUID())
                : TortoiseBots::BotManager::Instance().ClearBotMaster(bot->GetGUID());
            if (!transitioned)
                sLog.outError("TortoiseBots: durable master transition failed for %s; retaining the existing ownership state",
                    bot->GetName().c_str());
            else
                master = replacementMaster;
        }
        else
        {
            master = replacementMaster;
            SetMaster(master);
        }
        if (master == replacementMaster)
            ResetStrategies();
    }

    // test BG master set
    if (!dungeonCrew && group && !IsRealPlayer())
    {
        auto const& bots = TortoiseBots::BotMgr::Instance();
        bool const owned = bots.IsOwnedBot(bot->GetGUID());
        uint32 const ownerBnet = owned ? bots.OwnerBnetOf(bot->GetGUID()) : 0;
        auto mayAdopt = [&](Player* member)
        {
            if (hired)
                return IsRealPlayer(member) && member->GetGUID() == hirerGuid;
            return !owned || (ownerBnet && IsRealPlayer(member) &&
                member->GetSession()->GetBattlenetAccountId() == ownerBnet);
        };
        // If this bot is group leader and there is a real player in the group, yield leadership to the real player.
        // (Not in a commanded group, see `commanded`: handing the lead over would end the binding.)
        if (group->IsLeader(bot->GetGUID()) && !commanded)
        {
            // Resolve the new leader through the Group's member slots before any
            // change: the GroupReference list can hand out a Player* that is
            // already freed during a headless bot's relogin window (issue #225),
            // and mutating the group mid-iteration is unsafe regardless.
            ObjectGuid realPlayerGuid;
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                Player* member = ObjectAccessor::FindPlayer(slot.guid);
                if (member && member->IsInWorld() && IsRealPlayer(member) && (!ownerBnet || mayAdopt(member)))
                {
                    realPlayerGuid = slot.guid;
                    break;
                }
                if (realPlayerGuid.IsEmpty() && member && member->IsInWorld() && IsRealPlayer(member))
                    realPlayerGuid = slot.guid;
            }
            if (!realPlayerGuid.IsEmpty())
                group->ChangeLeader(realPlayerGuid);
        }

        if (!master || !HasActivePlayerMaster())
        {
            // Ideally we want to have the real player in the group as master.
            Player* newMaster = GetGroupMaster();

            // Are there any non-bot players in the group?
            if (!newMaster || !IsRealPlayer(newMaster) || !mayAdopt(newMaster))
                for (Player* member : LiveGroupMembers(group))
                {

                    if (!member)
                        continue;

                    if (member == bot)
                        continue;

                    if (member == newMaster)
                        continue;

                    if (!member->IsInWorld())
                        continue;

                    if (!IsInGroup_Helper(member, bot, true))
                        continue;

                    // Do not make bots your master if they are not a real player.
                    if (!IsRealPlayer(member) && !bot->InBattleground())
                        continue;

                    if (bot->InBattleground() || !mayAdopt(member))
                        continue;

                    newMaster = member;
                    break;
                }

        // Issue #1014: never hand a hire to a bot, nor to anyone while its hirer
        // is only between maps. A bot whose bound master is between maps keeps
        // that master and adopts nobody.
        // A commanded bot never takes a real player of its group as master (see `commanded`).
        if (newMaster && mayAdopt(newMaster) && (!master || master != newMaster) && bot != newMaster &&
            !(commanded && IsRealPlayer(newMaster)) && !commanded &&
            TortoiseBots::BoundMasterAllowsAdoption(boundMasterBetweenMaps, hired, hirerBetweenMaps,
                IsRealPlayer(newMaster)))
        {
            bool const restored = !masterGuid.IsEmpty() && masterGuid == newMaster->GetGUID();
            if (restored)
                SetMaster(newMaster);
            bool masterChanged = true;
            if (!restored)
            {
                if (TortoiseBots::BotManager::Instance().IsBot(bot->GetGUID()))
                {
                    masterChanged = TortoiseBots::BotManager::Instance().BindBotMaster(
                        bot->GetGUID(), newMaster->GetGUID());
                    if (!masterChanged)
                        sLog.outError("TortoiseBots: durable master adoption failed for bot %s; "
                            "leaving its current master unchanged", bot->GetName().c_str());
                }
                else
                    SetMaster(newMaster);
            }

            if (masterChanged)
            {
                master = newMaster;
                if (!restored)
                {
                    // Bot members were skipped above, so a changed master here is a
                    // real player taking ownership: halt autonomous loops now. Full
                    // reset purges travel/grind targets; StopMoving cancels the
                    // current path so the bot tethers to its owner immediately.
                    Reset(true);
                    bot->StopMoving();
                    ResetStrategies();

                    if (sRandomBotFacade.IsFreeBot(bot))
                    {
                        std::string defaultMovementStrategy = GetDefaultMovementStrategy();
                        ChangeStrategy("+" + defaultMovementStrategy, BotState::BOT_STATE_NON_COMBAT);
                    }

                    if (GetMaster() != GetGroupMaster())
                        if (std::string const text = BOT_TEXT("hello"); !text.empty())
                            TellPlayer(master, text);
                }
            }
        }
    }
}

    // fix bots in BG not having proper strategies
    if (bot->InBattleground() && !HasStrategy("battleground", BotState::BOT_STATE_NON_COMBAT))
        ResetStrategies();
    // A free bot that left a match keeps the battleground kit until its strategies are rebuilt once: match end, timeout, a
    // leave or a teleport out do not always rebuild it. Combat and a pending teleport wait for the next update; a rebuild
    // outside a match does not add "battleground" back, so this runs once per stay.
    else if (!bot->InBattleground() && bot->IsInWorld() && !bot->IsInCombat() && !bot->IsBeingTeleported() &&
        sRandomBotFacade.IsFreeBot(bot) && HasStrategy("battleground", BotState::BOT_STATE_NON_COMBAT))
        ResetStrategies();

    if (master && master->IsInWorld())
	{
        // Mirror the master sitting only out of combat. Live H11 (Patchwerk):
        // the player sat after eating, so every fire mage within 10 yd was
        // re-seated each tick, the cast path stood it up and deferred the
        // cast - Fireball failed ~350 times a minute per mage.
        if (master->GetStandState() == UNIT_STAND_STATE_SIT && aiInternalUpdateDelay < 1000 && !bot->IsInCombat())
        {
            humanStandUntilMs = 0;
            if (!sServerFacade.isMoving(bot) && sServerFacade.GetDistance2d(bot, master) < 10.0f)
            {
                bool const wasSitting = bot->GetStandState() == UNIT_STAND_STATE_SIT;
                bool const holdSit = !wasSitting && HumanLikeHold(humanSitUntilMs, ai::humanlike::kSit) > 0;
                if (!holdSit) humanSitUntilMs = 0;
                if (!holdSit) bot->SetStandState(UNIT_STAND_STATE_SIT);
                // The core starts the camp rest only from a sit it is told about: a master resting at a fire rests the
                // party that sits with it (checked on the sit and whenever the master rests and the bot does not).
                if (!holdSit && (!wasSitting || master->HasAura(TortoiseBots::CAMP_SPELL_REST)) &&
                    !bot->HasAura(TortoiseBots::CAMP_SPELL_REST))
                    if (WorldSession* session = bot->GetSession())
                        session->UpdateCampfireRest(UNIT_STAND_STATE_SIT);
            }
        }
        else if (aiInternalUpdateDelay < 1000 && m_campState.phase != CampPhase::Camping &&
            !followDrinkHoldSeat)
        {
            humanSitUntilMs = 0;
            bool const holdStand = bot->GetStandState() == UNIT_STAND_STATE_SIT &&
                HumanLikeHold(humanStandUntilMs, ai::humanlike::kStand) > 0;
            if (!holdStand) humanStandUntilMs = 0;
            if (!holdStand) bot->SetStandState(UNIT_STAND_STATE_STAND);
            if (!holdStand && bot->HasAura(TortoiseBots::CAMP_SPELL_REST))
                if (WorldSession* session = bot->GetSession())
                    session->UpdateCampfireRest(UNIT_STAND_STATE_STAND);
        }

        // A live bot-led run's lead never follows its master: no summon into the dungeon with it, no mage-portal walk and
        // no party flight. The binding's commander only gives the run's orders; the run's plan map is where the lead belongs.
        ObjectGuid const runLead = TortoiseBots::BotCommands::BotLedRunLead(bot);
        bool const runLeadHeld = !runLead.IsEmpty() && runLead == bot->GetGUID();

        // Issue #644: following bots often miss the dungeon entrance, and a
        // bot cannot path to a master on another map, so it would wait outside
        // forever (first entry, or after reviving outside from a wipe).
        // Bring it in like the summon on leaving a dungeon brings it out.
        bool const exitHeld = bot->GetMap()->IsDungeon() && bot->GetMap() != master->GetMap() &&
            TortoiseBots::BotMgr::Instance().HoldsDungeonExit(bot);
        // A bot the player just added and has not placed yet is brought in by BotMgr::Think once per login (with its own
        // refusal line and party-fight/bench checks): the engine's 20 s retry stays out of it.
        if (!runLeadHeld && !exitHeld && group && group == master->GetGroup() && master->GetMap()->IsDungeon() &&
            bot->GetMapId() != master->GetMapId() && HasActivePlayerMaster() &&
            HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) &&
            time(nullptr) >= m_dungeonCatchUpAt && TortoiseBots::BotMgr::AutomaticCatchUp(bot).allowCatchUp &&
            !TortoiseBots::BotMgr::Instance().AddedBotNotPlaced(bot->GetGUID()))
        {
            m_dungeonCatchUpAt = time(nullptr) + 20;
            if (TortoiseBots::PlayerConvenience::Instance().RequestSummon(master, bot))
                sLog.outString("TortoiseBots: bringing bot %s into the dungeon after master %s",
                    bot->GetName().c_str(), master->GetName().c_str());
        }

        if (!runLeadHeld && !exitHeld)
        {
            UpdatePortalFollow(master, group);
            UpdatePartyFlight(master, group);
        }

        if (!group && sRandomBotFacade.IsFreeBot(bot) && !IsRealPlayer())
        {
            if (TortoiseBots::BotManager::Instance().IsBot(bot->GetGUID()) &&
                !TortoiseBots::BotManager::Instance().ClearBotMaster(bot->GetGUID()))
                sLog.outError("TortoiseBots: failed to clear durable master for %s after leaving its group",
                    bot->GetName().c_str());
        }
	}
	else if ((aiInternalUpdateDelay < 1000) && bot->GetStandState() == UNIT_STAND_STATE_SIT && m_campState.phase != CampPhase::Camping) bot->SetStandState(UNIT_STAND_STATE_STAND);


    if (bot->IsInFlight())
    {
        explicitActivityOverride = previousActivityOverride;
        return;
    }

    explicitActivityOverride = previousActivityOverride;
}

// Mage-portal follow: a bot whose real-player master stepped through a party mage's portal walks to the portal and uses
// it, so a master-led party keeps together without being walked through or summoned by hand. The rules are the pure ones
// in PortalFollowPolicy.h; this function only reads the world and issues the walk, the use and the fallback summon.
void PlayerbotAI::UpdatePortalFollow(Player* master, Group* group)
{
    uint32 const nowMs = WorldTimer::getMSTime();

    bool const followStrategy = HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) &&
        !HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) &&
        !HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT);
    bool const masterAway = master && master->IsInWorld() && !master->IsBeingTeleported();
    bool const crossMap = masterAway && bot->GetMapId() != master->GetMapId();
    float const masterDistance = masterAway && !crossMap ? sServerFacade.GetDistance2d(bot, master) : 0.0f;
    bool const masterGone = masterAway && ai::PortalFollowMasterGone(crossMap, masterDistance);
    bool const atMaster = masterAway && ai::PortalFollowAtMaster(crossMap, masterDistance);
    // The one gate both paths share: the master is away and this bot may follow it of its own accord.
    bool const leading = bot->IsInWorld() && masterAway && group && group == master->GetGroup() &&
        HasActivePlayerMaster() && ai::PortalFollowEligible(IsRealPlayer(master), masterGone, bot->IsAlive(),
            bot->IsInCombat(), followStrategy, TortoiseBots::BotManager::Instance().IsRandomBot(bot->GetGUID()));

    // A portal belongs to the bot or to a member of its group; any other portal is not a party portal.
    auto ownerInGroup = [this, group](GameObject* go)
    {
        if (!go)
            return false;
        ObjectGuid const owner = go->GetOwnerGUID();
        if (owner.IsEmpty())
            return false;
        return owner == bot->GetGUID() || (group && group->IsMember(owner));
    };
    // The summon that brings a bot its master is the server-side convenience service; it may refuse (its binding, a
    // fight, the destination), so a refusal is logged with the service's own words as the miss.
    auto summonAfterMiss = [this, master, masterGone](char const* reason)
    {
        if (!masterGone || !bot->IsAlive() || bot->IsInCombat())
            return;
        TortoiseBots::PlayerConvenience::SummonOutcome const outcome =
            TortoiseBots::PlayerConvenience::Instance().RequestSummon(master, bot);
        if (outcome)
            sLog.outString("TortoiseBots: bringing bot %s to master %s %s", bot->GetName().c_str(),
                master->GetName().c_str(), reason);
        else
            sLog.outString("TortoiseBots: bot %s missed the mage portal and was not summoned to master %s (%s)",
                bot->GetName().c_str(), master->GetName().c_str(),
                outcome.text.empty() ? outcome.code.c_str() : outcome.text.c_str());
    };

    if (!m_portalFollowGuid.IsEmpty())
    {
        uint32 const elapsed = nowMs - m_portalFollowStartMs;
        bool const windowExpired = ai::PortalFollowWindowExpired(elapsed);
        if (!leading || atMaster || windowExpired)
        {
            // Only a follow that ran out of time asks for the summon; a bot that stopped following, or that is back
            // with the master, ends the episode quietly.
            if (leading && windowExpired)
                summonAfterMiss("after missing the mage portal");
            m_portalFollowGuid.Clear();
            return;
        }

        Map* map = bot->GetMap();
        GameObject* portal = map ? map->GetGameObject(m_portalFollowGuid) : nullptr;
        uint32 spellId = 0;
        if (!portal || !portal->IsInWorld() || !portal->isSpawned() || portal->GetMapId() != m_portalFollowMap ||
            portal->GetGoState() != GO_STATE_READY || portal->getLootState() == GO_ACTIVATED ||
            GameObjectNoInteractCompat(portal) || !ownerInGroup(portal) ||
            !PartyPortalSpellOfObjectCompat(portal, spellId))
        {
            summonAfterMiss("after the mage portal closed");
            m_portalFollowGuid.Clear();
            return;
        }

        // The caster goes last: it waits while another eligible follower is not yet with the master, and then the short
        // delay after the last of them settled there.
        if (bot->GetClass() == CLASS_MAGE && portal->GetOwnerGUID() == bot->GetGUID())
        {
            bool othersPending = false;
            for (Player* member : LiveGroupMembers(group))
            {
                if (!member || member == bot || member == master || !member->IsInWorld() ||
                    member->IsInCombat() || !member->IsAlive())
                    continue;
                PlayerbotAI* memberAi = PlayerbotAIStorage::Instance().GetAI(member);
                if (!memberAi || memberAi->IsRealPlayer())
                    continue;
                bool const memberCrossMap = member->GetMapId() != master->GetMapId();
                if (ai::PortalFollowAtMaster(memberCrossMap,
                        memberCrossMap ? 0.0f : sServerFacade.GetDistance2d(member, master)))
                    continue;
                othersPending = true;
                break;
            }
            if (othersPending)
                m_portalFollowMageClearMs = 0;
            else if (!m_portalFollowMageClearMs)
                m_portalFollowMageClearMs = nowMs;
            uint32 const settledMs = m_portalFollowMageClearMs ? nowMs - m_portalFollowMageClearMs : 0;
            if (ai::PortalFollowMageWaits(othersPending, settledMs))
                return;
        }

        // The core measures its own interact range differently from the distance to the object: a bot that stopped at
        // the edge of the reach keeps walking to the portal's centre until the core lets it use the portal.
        if (ai::PortalFollowReached(bot->GetDistance(portal)) && GameObjectCanInteractCompat(bot, portal))
        {
            if (!ai::PortalFollowMayUse(nowMs, m_portalFollowUsedMs))
                return;
            m_portalFollowUsedMs = nowMs;
            UsePortalObjectCompat(bot, portal);
            return;
        }

        if (!CanMove())
            return;
        if (!bot->isMoving() || nowMs - m_portalFollowMoveMs >= ai::kPortalFollowMoveIntervalMs)
        {
            m_portalFollowMoveMs = nowMs;
            MovementAction::LaunchLandWalk(bot, WorldPosition(portal->GetMapId(),
                portal->GetPositionX(), portal->GetPositionY(), portal->GetPositionZ()),
                false, nullptr, "portal follow");
        }
        return;
    }

    // No episode: scan the ground around the bot for a party portal, at most every couple of seconds while the master
    // is away. The grid visit is the only expensive step; an episode only re-reads its stored portal.
    if (!leading || (m_portalFollowScanMs && nowMs - m_portalFollowScanMs < ai::kPortalFollowScanIntervalMs))
        return;
    m_portalFollowScanMs = nowMs;

    float const range = sPlayerbotAIConfig.sightDistance;
    std::list<GameObject*> objects;
    Trinity::GameObjectInRangeCheck rangeCheck(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), range, 0);
    Trinity::GameObjectListSearcher<Trinity::GameObjectInRangeCheck> searcher(bot, objects, rangeCheck);
    Cell::VisitGridObjects(bot, searcher, range);

    GameObject* portal = nullptr;
    float bestDistance = range + 1.0f;
    for (GameObject* candidate : objects)
    {
        uint32 spellId = 0;
        if (!candidate || !candidate->isSpawned() || !candidate->InSamePhase(bot) ||
            candidate->GetGoState() != GO_STATE_READY || candidate->getLootState() == GO_ACTIVATED ||
            GameObjectNoInteractCompat(candidate) || !ownerInGroup(candidate) ||
            !PartyPortalSpellOfObjectCompat(candidate, spellId))
            continue;
        float const distance = bot->GetDistance(candidate);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            portal = candidate;
        }
    }
    if (!portal)
        return;

    m_portalFollowGuid = portal->GetGUID();
    m_portalFollowMap = portal->GetMapId();
    m_portalFollowStartMs = nowMs;
    m_portalFollowUsedMs = 0;
    m_portalFollowMoveMs = 0;
    m_portalFollowMageClearMs = 0;
}

void PlayerbotAI::StartPartyFlight()
{
    m_partyFlightStartMs = WorldTimer::getMSTime();
}

bool PlayerbotAI::PartyFlightActive() const
{
    if (!m_partyFlightStartMs || !aiObjectContext)
        return false;
    return !aiObjectContext->GetValue<LastMovement&>("last taxi")->Get().taxiNodes.empty();
}

void PlayerbotAI::UpdatePartyFlight(Player* master, Group* group)
{
    if (m_partyFlightBoardedEnd && (!master || !master->IsInFlight() ||
        master->m_taxi.GetTaxiSource() == m_partyFlightBoardedEnd))
        m_partyFlightBoardedEnd = 0;

    if (!m_partyFlightStartMs && (!master || !master->IsInFlight()))
        return;

    uint32 const nowMs = WorldTimer::getMSTime();

    if (!m_partyFlightStartMs && master && master->IsInFlight() && !m_partyFlightBoardedEnd)
    {
        m_partyFlightStartMs = nowMs;
        LastMovement& movement = aiObjectContext->GetValue<LastMovement&>("last taxi")->Get();
        if (movement.taxiNodes.empty())
        {
            auto const& path = master->m_taxi.GetPath();
            if (path.size() >= 2)
                movement.taxiNodes.assign(path.begin(), path.end());
        }
    }

    if (!m_partyFlightStartMs)
        return;

    uint32 const elapsed = nowMs - m_partyFlightStartMs;
    bool const crossMap = master && master->IsInWorld() && !master->IsBeingTeleported() &&
        bot->GetMapId() != master->GetMapId();
    float const masterDistance = master && !crossMap ? sServerFacade.GetDistance2d(bot, master) : 0.0f;

    bool const followStrategy = HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) &&
        !HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) &&
        !HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT);

    bool const eligible = master && master->IsInWorld() && group && group == master->GetGroup() &&
        ai::PartyFlightEligible(HasActivePlayerMaster(), bot->IsInWorld() && !bot->IsBeingTeleported() && bot->IsAlive(),
            bot->IsInCombat(), followStrategy);

    if (!eligible)
    {
        if (bot->IsInCombat() && master && master->IsInFlight())
            return;

        m_partyFlightStartMs = 0;
        aiObjectContext->GetValue<LastMovement&>("last taxi")->Get().taxiNodes.clear();
        return;
    }

    if (ai::PartyFlightEpisodeExpired(elapsed))
    {
        m_partyFlightStartMs = 0;
        aiObjectContext->GetValue<LastMovement&>("last taxi")->Get().taxiNodes.clear();
        return;
    }

    if (bot->IsInFlight())
        return;

    if (crossMap || (ai::PartyFlightAtMaster(crossMap, masterDistance) && !master->IsInFlight()))
    {
        m_partyFlightStartMs = 0;
        aiObjectContext->GetValue<LastMovement&>("last taxi")->Get().taxiNodes.clear();
        return;
    }

    LastMovement& movement = aiObjectContext->GetValue<LastMovement&>("last taxi")->Get();

    if (!movement.taxiNodes.empty())
    {
        if (!master->IsInFlight() || master->IsBeingTeleported() || ai::PartyFlightBoardExpired(elapsed) ||
            master->m_taxi.GetPath().empty() || movement.taxiNodes.back() != master->m_taxi.GetPath().back())
        {
            movement.taxiNodes.clear();
            movement.taxiMaster.Clear();
        }
        else
        {
            uint32 fromMapId = 0;
            float fromX = 0.0f, fromY = 0.0f, fromZ = 0.0f;
            if (!tbhost::taxi::FlightMasterAtNode(bot, movement.taxiNodes.front(), fromMapId, fromX, fromY, fromZ) &&
                !tbhost::taxi::NodePosition(bot, movement.taxiNodes.front(), fromMapId, fromX, fromY, fromZ))
            {
                movement.taxiNodes.clear();
                movement.taxiMaster.Clear();
            }
            else
            {
                Creature* flightMaster = nullptr;
                if (!movement.taxiMaster.IsEmpty())
                    flightMaster = FlightMasterIfCanInteractCompat(bot, movement.taxiMaster);
                if (!flightMaster)
                {
                    std::list<ObjectGuid> npcs = aiObjectContext->GetValue<std::list<ObjectGuid>>("nearest npcs")->Get();
                    for (ObjectGuid guid : npcs)
                    {
                        flightMaster = FlightMasterIfCanInteractCompat(bot, guid);
                        if (flightMaster)
                            break;
                    }
                }

                if (flightMaster && tbhost::taxi::NodeOfFlightMaster(bot, flightMaster) == movement.taxiNodes.front())
                {
                    RemoveShapeshift();
                    Unmount();
                    if (bot->GetStandState() != UNIT_STAND_STATE_STAND)
                        bot->SetStandState(UNIT_STAND_STATE_STAND);

                    bot->GetSession()->SendLearnNewTaxiNode(flightMaster);

                    bool const routeAllowed = ai::BotTaxiRouteAllowed(movement.taxiNodes);
                    // The master already flew this route, so a companion follows it
                    // without gold or learned stops: the core check is satisfied for
                    // the call and the purse is put back to what it was.
                    bool activated = false;
                    if (routeAllowed)
                    {
                        bool const wasCheater = bot->isTaxiCheater();
                        uint64_t const purse = bot->GetMoney();
                        bot->SetTaxiCheater(true);
                        bot->SetMoney(std::max<uint64_t>(purse, 500000));
                        activated = bot->ActivateTaxiPathTo(movement.taxiNodes, flightMaster, 0);
                        bot->SetTaxiCheater(wasCheater);
                        bot->SetMoney(purse);
                    }
                    if (activated)
                    {
                        tbhost::taxi::RememberCompanionFlight(bot);
                        ClearFollowShipLanding();
                        // No behaviour flight here: this branch is reached only with an active player master (the
                        // eligibility gate above requires it), and a master-led bot is not a counted one.
                        ai::BotInstantFlightFinish(bot, movement.taxiNodes);
                        m_partyFlightBoardedEnd = movement.taxiNodes.back();
                        m_partyFlightStartMs = 0;
                        movement.taxiNodes.clear();
                        movement.taxiMaster.Clear();
                        return;
                    }
                    else
                    {
                        movement.taxiNodes.clear();
                        movement.taxiMaster.Clear();
                    }
                }
                else
                {
                    if (!CanMove())
                        return;

                    float destX = fromX;
                    float destY = fromY;
                    float destZ = fromZ;
                    if (!movement.taxiMaster.IsEmpty())
                    {
                        if (Creature* c = bot->GetMap()->GetCreature(movement.taxiMaster))
                        {
                            destX = c->GetPositionX();
                            destY = c->GetPositionY();
                            destZ = c->GetPositionZ();
                        }
                    }

                    if (!bot->isMoving() || nowMs - m_partyFlightMoveMs >= 1000)
                    {
                        m_partyFlightMoveMs = nowMs;
                        // The flight-master walk, checked like the portal walk
                        // above: no navmesh path means hold, not a shortcut.
                        MovementAction::LaunchLandWalk(bot, WorldPosition(fromMapId, destX, destY, destZ),
                            false, nullptr, "party flight");
                    }
                    return;
                }
            }
        }
    }

    if (!master->IsInFlight() && (crossMap || masterDistance > ai::kPartyFlightAtMasterYd))
    {
        if (TortoiseBots::PlayerConvenience::Instance().RequestSummon(master, bot))
        {
            sLog.outString("TortoiseBots: bringing bot %s to master %s after flight path",
                bot->GetName().c_str(), master->GetName().c_str());
            m_partyFlightStartMs = 0;
            return;
        }
    }
}

void PlayerbotAI::ReInitCurrentEngine()
{
    InterruptSpell(true, "engine_reinit");
    currentEngine->Init();
}

void PlayerbotAI::ChangeStrategy(const std::string& names, BotState type)
{
    std::string normalized;
    std::string const* editPtr = &names;
    if (names.find("auto cc") != std::string::npos)
    {
        normalized = ai::autocc::NormalizeAutoCcStrategyEdit(names,
            HasStrategy("auto cc", BotState::BOT_STATE_COMBAT));
        editPtr = &normalized;
    }
    std::string const& edit = *editPtr;
    // The wait window is the hold's own guard, so it must not outlive it:
    // whichever path drops "wait for attack" - a bot's own release, a party
    // release, or a player's ".bot co -wait for attack" - frees the anchor hold
    // with it. One rule here beats repeating the release at every caller; a
    // hold left without its guard would keep the bot on stay for good.
    if (edit.find("-wait for attack") != std::string::npos)
        ReleasePullHold();

    // A movement mode set through a strategy command (`co +stay`, `nc +follow`, the chat form and the `.tb order` one
    // alike) is the player's own hold, or its release: the run ceases to own the bot's stay, so a fight never lifts it as
    // the run's (#846).
    bool const namesMovementMode = ai::StrategyListNamesMovementMode(edit);
    if (namesMovementMode)
    {
        ClearFollowShipLanding();
        deferredFollow.reset();
        runHoldActive_ = false;
        ++movementEpoch_;   // a newer owner of the bot's movement: a deferred cleanup that read an older epoch is not its to run (MovementEpoch)
        // The engines a hold's owed movement lives in: an edit of the combat engine alone leaves that debt standing (a player's `co +stay` is no word on
        // the follow the straggler was walking on), so the debt has its own count.
        if (type != BotState::BOT_STATE_COMBAT && type != BotState::BOT_STATE_DEAD)
            ++sightHoldEdits_;
    }

    // #1248: an installed sight hold yields to every edit of a movement mode, the combat engine's included, and the edit is applied ONCE, to the bot's
    // own state: the hold's stay goes and what it took is put back in its engines BEFORE the edit, so a removal (`-follow`) or a toggle (`~follow`) sees
    // the modes the bot really has, and a combat-only `-stay` never strands the non-combat and reaction stays the hold wrote. Nothing is restored after
    // the edit: the final state is the edit's, as it would be with no hold.
    bool const yieldsHold = namesMovementMode && !sightHoldWriting_ && sightHold_ == SightHoldState::Installed;
    if (yieldsHold)
    {
        StripSightHoldStay();
        sightHold_ = SightHoldState::None;
        RestoreSightHoldModes(true);
    }

    if(type == BotState::BOT_STATE_ALL)
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
        {
            Engine* engine = engines[i];
            if (engine)
            {
                engine->ChangeStrategy(edit);
            }
        }
    }
    else
    {
        Engine* engine = engines[(uint8)type];
        if (engine)
        {
            engine->ChangeStrategy(edit);
        }
    }


    // "+", "-" and the "~" toggle alike: read back what the engines hold now.
    if (edit.find("wait for attack") != std::string::npos)
        SyncPullWindow(type);
}

bool PlayerbotAI::ChangeGroupStrategy(std::string const& change)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;
    if (groupStrategyGroup != group->GetGUID())
        ClearGroupStrategyChanges();
    groupStrategyGroup = group->GetGUID();

    std::vector<std::string> before[static_cast<uint8>(BotState::BOT_STATE_ALL)];
    for (uint8 i = 0; i < static_cast<uint8>(BotState::BOT_STATE_ALL); ++i)
    {
        BotState const state = static_cast<BotState>(i);
        auto const live = GetStrategies(state);
        before[i].assign(live.begin(), live.end());
        GroupStrategySnapshot(state, before[i]);
    }

    auto const rememberChanges = [this, &before]
    {
        std::vector<GroupStrategyChange> changes;
        for (uint8 i = 0; i < static_cast<uint8>(BotState::BOT_STATE_ALL); ++i)
        {
            BotState const state = static_cast<BotState>(i);
            auto const live = GetStrategies(state);
            for (std::string const& name : before[i])
                if (std::find(live.begin(), live.end(), name) == live.end())
                    changes.push_back({state, name, true});
            for (std::string_view name : live)
                if (std::find(before[i].begin(), before[i].end(), name) == before[i].end())
                    changes.push_back({state, std::string(name), false});
        }
        groupStrategyChanges = std::move(changes);
    };
    try
    {
        ChangeStrategy(change, BotState::BOT_STATE_ALL);
    }
    catch (...)
    {
        rememberChanges();
        throw;
    }
    rememberChanges();
    return true;
}

void PlayerbotAI::GroupStrategySnapshot(BotState state, std::vector<std::string>& names) const
{
    for (GroupStrategyChange const& change : groupStrategyChanges)
    {
        if (change.state != state)
            continue;
        auto const found = std::find(names.begin(), names.end(), change.name);
        if (change.wasEnabled && found == names.end())
            names.push_back(change.name);
        else if (!change.wasEnabled && found != names.end())
            names.erase(found);
    }
    if (!groupStrategyChanges.empty())
        std::sort(names.begin(), names.end());
}

void PlayerbotAI::ClearGroupStrategyChanges()
{
    for (uint8 i = 0; i < static_cast<uint8>(BotState::BOT_STATE_ALL) && !groupStrategyChanges.empty(); ++i)
    {
        BotState const state = static_cast<BotState>(i);
        std::string edit;
        for (bool const restore : {false, true})
        {
            for (GroupStrategyChange const& change : groupStrategyChanges)
            {
                if (change.state != state || change.wasEnabled != restore || HasStrategy(change.name, state) == restore)
                    continue;
                if (!edit.empty())
                    edit += ',';
                edit += restore ? '+' : '-';
                edit += change.name;
            }
        }
        if (!edit.empty())
            ChangeStrategy(edit, state);
    }
    groupStrategyChanges.clear();
    groupStrategyGroup = ObjectGuid::Empty;
}

void PlayerbotAI::ChangeStrategyWithoutStayStop(std::string const& names, BotState type)
{
    // Engine::addStrategy calls the strategy's OnStrategyAdded, whose stop cancels any motion generator (a point move, a chase) the hold must leave
    // alone: the caller stops the follow walk itself. One bot's change runs on the world thread, so the per-bot flag covers the two engine calls.
    bool const wasActive = stayStopOnAdd_;
    stayStopOnAdd_ = false;
    ChangeStrategy(names, type);
    stayStopOnAdd_ = wasActive;
}

void PlayerbotAI::StripSightHoldStay()
{
    // Only the engines the hold wrote: the combat engine never got its stay.
    bool const wasWriting = sightHoldWriting_;
    sightHoldWriting_ = true;
    ChangeStrategy("-stay", BotState::BOT_STATE_REACTION);
    ChangeStrategy("-stay", BotState::BOT_STATE_NON_COMBAT);
    sightHoldWriting_ = wasWriting;
}

void PlayerbotAI::ForgetSightHold()
{
    sightHold_ = SightHoldState::None;
    sightHoldTaken_[0].clear();
    sightHoldTaken_[1].clear();
}

void PlayerbotAI::RestoreSightHoldModes(bool force)
{
    // A mode the bot has meanwhile is someone else's order (a player's edit, a newer movement order) and is left alone; a strategy edit that is about to
    // apply (`force`) is applied to the bot's own modes instead, so they go back first whatever the engines hold now.
    if (force || !HasActiveMovementStrategy())
    {
        bool const wasWriting = sightHoldWriting_;
        bool const wasStopping = stayStopOnAdd_;
        sightHoldWriting_ = true;
        stayStopOnAdd_ = false;   // a stay the bot had before the hold is put back, not newly placed: it stops nothing
        for (std::string const& mode : sightHoldTaken_[0])
            ChangeStrategy("+" + mode, BotState::BOT_STATE_REACTION);
        for (std::string const& mode : sightHoldTaken_[1])
            ChangeStrategy("+" + mode, BotState::BOT_STATE_NON_COMBAT);
        sightHoldWriting_ = wasWriting;
        stayStopOnAdd_ = wasStopping;
    }
    sightHoldTaken_[0].clear();
    sightHoldTaken_[1].clear();
}

bool PlayerbotAI::InstallSightHold(float x, float y, float z, uint32 map)
{
    // The modes this hold takes the bot out of, per engine (the follow it was walking on). A hold that stands keeps what it took (the stay now is its
    // own); an owed one hands its debt to the new hold unless the bot has a mode of its own meanwhile.
    std::vector<std::string> now[2];
    for (char const* mode : { "follow", "wander", "passive", "stay" })
    {
        if (HasStrategy(mode, BotState::BOT_STATE_REACTION))
            now[0].push_back(mode);
        if (HasStrategy(mode, BotState::BOT_STATE_NON_COMBAT))
            now[1].push_back(mode);
    }
    if (sightHold_ == SightHoldState::Owed && sightHoldOwedEpoch_ != sightHoldEdits_)
    {
        // A movement edit since the stay went owns the bot: the debt it carried is dropped, never re-owed by the new hold.
        sightHoldTaken_[0].clear();
        sightHoldTaken_[1].clear();
    }
    if (sightHold_ == SightHoldState::None || (sightHold_ == SightHoldState::Owed && (!now[0].empty() || !now[1].empty())))
    {
        sightHoldTaken_[0] = now[0];
        sightHoldTaken_[1] = now[1];
    }
    sightHoldX_ = x;
    sightHoldY_ = y;
    sightHoldZ_ = z;
    sightHoldMap_ = map;
    // The add's own stop is off even here: it cancels any motion generator, and this hold must keep a point move it did not place.
    sightHoldWriting_ = true;
    ChangeStrategyWithoutStayStop("+stay,-follow,-wander,-passive", BotState::BOT_STATE_REACTION);
    ChangeStrategyWithoutStayStop("+stay,-follow,-wander,-passive", BotState::BOT_STATE_NON_COMBAT);
    sightHoldWriting_ = false;
    if (!HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT))
    {
        // The engines would not take the stay: nothing stays installed and the bot gets its modes back.
        sightHold_ = SightHoldState::None;
        StripSightHoldStay();
        RestoreSightHoldModes();
        return false;
    }
    sightHold_ = SightHoldState::Installed;
    return true;
}

bool PlayerbotAI::SightHoldAnchor(float& x, float& y, float& z, uint32& map) const
{
    if (sightHold_ != SightHoldState::Installed)
        return false;
    x = sightHoldX_;
    y = sightHoldY_;
    z = sightHoldZ_;
    map = sightHoldMap_;
    return true;
}

void PlayerbotAI::ReleaseSightHold(bool restoreNow)
{
    if (sightHold_ == SightHoldState::None)
        return;
    // Owed already: the debt is paid or dropped by the generation rule below; the epoch it noted is not renewed by a second release.
    bool const wasInstalled = sightHold_ == SightHoldState::Installed;
    bool const edited = !wasInstalled && sightHoldOwedEpoch_ != sightHoldEdits_;
    if (wasInstalled)
        StripSightHoldStay();
    if (restoreNow)
    {
        sightHold_ = SightHoldState::None;
        if (edited)
            ForgetSightHold();   // a movement edit since the stay went owns the bot: nothing is given back over it
        else
            RestoreSightHoldModes();
    }
    else if (wasInstalled)
    {
        sightHold_ = SightHoldState::Owed;
        sightHoldOwedEpoch_ = sightHoldEdits_;   // after the strip's own write: only a later edit takes the debt away
    }
}

bool PlayerbotAI::ResolveOwedSightHold()
{
    if (sightHold_ != SightHoldState::Owed || bot->IsInCombat())
        return false;
    // An edit of a movement mode since the release (a player's `-follow`, a newer order) is the newer owner of the bot's movement: the debt is dropped,
    // never paid over it (a bot left with no mode by that edit stays as the edit left it).
    bool const untouched = sightHoldOwedEpoch_ == sightHoldEdits_;
    sightHold_ = SightHoldState::None;
    if (untouched)
        RestoreSightHoldModes();
    else
        ForgetSightHold();
    return true;
}

void PlayerbotAI::DropSightHold()
{
    if (sightHold_ == SightHoldState::Installed)
        StripSightHoldStay();
    ForgetSightHold();
}

void PlayerbotAI::SightHoldSnapshot(BotState type, std::vector<std::string>& names) const
{
    if (type != BotState::BOT_STATE_NON_COMBAT && type != BotState::BOT_STATE_REACTION)
        return;
    bool const installed = sightHold_ == SightHoldState::Installed;
    ai::SightHoldPersistable(names, installed,
        ai::SightHoldDebtStands(installed, sightHold_ == SightHoldState::Owed, sightHoldOwedEpoch_, sightHoldEdits_),
        sightHoldTaken_[type == BotState::BOT_STATE_REACTION ? 0 : 1]);
}

void PlayerbotAI::PrintStrategies(Player* requester, BotState type)
{
    if (type == BotState::BOT_STATE_ALL)
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
        {
            Engine* engine = engines[i];
            if (engine)
            {
                engine->PrintStrategies(requester, BotStateToString(BotState(i)));
            }
        }
    }
    else
    {
        Engine* engine = engines[(uint8)type];
        if (engine)
        {
            engine->PrintStrategies(requester, BotStateToString(type));
        }
    }
}

void PlayerbotAI::ClearStrategies(BotState type)
{
    // #1248: a wipe of the engines the sight hold wrote (a settings reload) takes the hold with it: its stay goes first, nothing is owed afterwards.
    if (type == BotState::BOT_STATE_ALL || type == BotState::BOT_STATE_NON_COMBAT || type == BotState::BOT_STATE_REACTION)
        DropSightHold();
    if (type == BotState::BOT_STATE_ALL)
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
        {
            Engine* engine = engines[i];
            if (engine)
            {
                engine->removeAllStrategies();
            }
        }
    }
    else
    {
        Engine* engine = engines[(uint8)type];
        if (engine)
        {
            engine->removeAllStrategies();
        }
    }
}

std::list<std::string_view> PlayerbotAI::GetStrategies(BotState type)
{
    // Can't get all strategies for all engines
    if (type != BotState::BOT_STATE_ALL)
    {
        Engine* engine = engines[(uint8)type];
        if (engine)
        {
            return engine->GetStrategies();
        }
    }

    return std::list<std::string_view>();
}

bool PlayerbotAI::CanDoSpecificAction(const std::string& name, bool isUseful, bool isPossible)
{
    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        Engine* engine = engines[i];
        if(engine)
        {
            if(engine->CanExecuteAction(name, isUseful, isPossible))
            {
                return true;
            }
        }
    }

    return false;
}

bool PlayerbotAI::DoSpecificAction(const std::string& name, Event event, bool silent)
{
    Player* requester = event.getOwner();
    if (!requester && event.HasOwner())
        return false;
    // `.bot why`: an action somebody ordered (chat, commander or run leader)
    // is an order the trace shows. Internal callers pass the bot as owner.
    if (requester && bot && requester->GetGUID() != bot->GetGUID())
        TortoiseBots::WhyTraceService::Instance().NoteOrderAction(this, requester, name, event.getSource());
    for (uint8 i = 0 ; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        Engine* engine = engines[i];
        if(engine)
        {
            ActionResult res = engine->ExecuteAction(name, event);
            switch (res)
            {
                case ACTION_RESULT_OK:
                {
                    if (!silent)
                    {
                        PlaySound(TEXT_EMOTE_NOD);
                    }

                    return true;
                }

                case ACTION_RESULT_IMPOSSIBLE:
                {
                    if (!silent)
                    {
                        std::ostringstream out;
                        out << name << ": impossible";
                        TellError(requester, out.str());
                        PlaySound(TEXT_EMOTE_NO);
                    }

                    return false;
                }

                case ACTION_RESULT_USELESS:
                {
                    if (!silent)
                    {
                        std::ostringstream out;
                        out << name << ": useless";
                        TellError(requester, out.str());
                        PlaySound(TEXT_EMOTE_NO);
                    }

                    return false;
                }

                case ACTION_RESULT_FAILED:
                {
                    if (!silent)
                    {
                        std::ostringstream out;
                        out << name << ": failed";
                        TellError(requester, out.str());
                    }

                    return false;
                }

                default:
                {
                    if (!silent)
                    {
                        std::ostringstream out;
                        out << name << ": unknown action";
                        TellError(requester, out.str());
                    }

                    return false;
                }
            }
        }
        else
        {
            if (!silent)
            {
                std::ostringstream out;
                out << name << ": engine not ready";
                TellError(requester, out.str());
            }
        }
    }

    return false;
}

bool PlayerbotAI::PlaySound(uint32 emote)
{
    // The pinned core does not load the donor EmotesTextSound table. A text
    // emote packet is still a real client/core contract and lets the client
    // select the race/gender animation and associated sound from its DBC.
    return PlayEmote(emote);
}

bool PlayerbotAI::PlayEmote(uint32 emote)
{
    // A bot between two maps has no map: TeleportTo onto another map takes the player off
    // its map at once and the new one arrives with the worldport ack on a later tick. The
    // text-emote handler reads GetMap(), which asserts on a mapless player and takes the
    // whole world server down. Seen with a dead dungeon-crew bot: "find corpse" -> "spirit
    // healer" -> DoSpecificAction("repop") teleported the ghost from the instance to its
    // graveyard, returned OK, and the confirming nod right after it was the crash
    // (Object.cpp:2046 "Assertion in GetMap failed: m_currMap", backtrace PlayEmote <-
    // DoSpecificAction <- SpiritHealerAction). No map, no emote.
    if (!bot->IsInWorld() || bot->IsBeingTeleported() || !bot->FindMap())
        return false;

    uint32 const variant = urand(0, EmoteAction::GetNumberOfEmoteVariants((TextEmotes)emote, bot->GetRace(), bot->GetGender()) - 1);
    ObjectGuid const emoteTarget = ((master && (sServerFacade.GetDistance2d(bot, master) < 30.0f) && urand(0, 1)) ? master->GetGUID() : (!bot->GetTarget().IsEmpty() && urand(0, 1)) ? bot->GetTarget() : ObjectGuid());
    WorldPackets::Chat::CTextEmote packet{ WorldPacket(CMSG_SEND_TEXT_EMOTE) };
    packet.Target = emoteTarget;
    packet.EmoteID = int32(emote);
    packet.SoundIndex = -1;
    bot->GetSession()->HandleTextEmoteOpcode(packet);

    return true;
}

bool PlayerbotAI::ContainsStrategy(StrategyType type)
{
    for (uint8 i = 0 ; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        if(engines[i])
        {
            if (engines[i]->ContainsStrategy(type))
            {
                return true;
            }
        }
    }

    return false;
}

bool PlayerbotAI::HasStrategy(const std::string& name, BotState type)
{
    // Can't check the strategy for all engines at once
    if(type != BotState::BOT_STATE_ALL)
    {
        const uint8 typeIndex = (uint8)type;
        if (engines[typeIndex])
        {
            return engines[typeIndex]->HasStrategy(name);
        }
    }

    return false;
}

void PlayerbotAI::ResetStrategies(bool autoLoad)
{
    groupStrategyChanges.clear();
    groupStrategyGroup = ObjectGuid::Empty;
    CloseCastEvents();

    // The wipe below bypasses ChangeStrategy, so it would leave a pull's
    // window running with no "pull hold expired" left to end it and the
    // pull's delay in "wait for attack time". End it first: the player's
    // delay comes back and the anchor goes (PullJoinWindowPolicy.h).
    if (HasPullWindow())
        EndPullWindow("reset");

    // #1248: the rebuild is a wipe the sight hold does not outlive (its stay goes before the engines are emptied).
    DropSightHold();

    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        engines[i]->initMode = true;
        engines[i]->removeAllStrategies();
    }
    // A stored strategy that cannot be read must not leave the engines closed to every later rebuild.
    TortoiseBots::orderguard::AtExit const openEngines([this]
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
            engines[i]->initMode = false;
    });

    AiFactory::AddDefaultCombatStrategies(bot, this, engines[(uint8)BotState::BOT_STATE_COMBAT]);
    AiFactory::AddDefaultNonCombatStrategies(bot, this, engines[(uint8)BotState::BOT_STATE_NON_COMBAT]);
    AiFactory::AddDefaultDeadStrategies(bot, this, engines[(uint8)BotState::BOT_STATE_DEAD]);
    AiFactory::AddDefaultReactionStrategies(bot, this, reactionEngine);
    // A load that fails as a whole (a single bad row never gets here) ends the load only: the rebuild goes on, so the bot
    // keeps working triggers.
    if (autoLoad && HasPlayerRelation() && !TortoiseBots::orderguard::Run([this] { sPlayerbotDbStore.Load(this); },
        [this](char const* what)
        {
            sLog.outError("TortoiseBots: the stored settings of %s could not be loaded, the bot goes on without the rest: %s", bot->GetName().c_str(), what);
        }))
        ReleasePullHold();   // the load did not reach its own release of a stored pull anchor

    // A role handed out by the dungeon finder wins over both the talent spec
    // and the stored strategy set - hence applied last. addStrategy() drops the
    // sibling spec strategy by itself and does nothing for classes that cannot
    // fill the role, so a mage stays a mage.
    if (m_forcedRole)
    {
        char const* roleStrategy = m_forcedRole == 1 ? "tank" : (m_forcedRole == 2 ? "heal" : "dps");
        for (BotState state : { BotState::BOT_STATE_COMBAT, BotState::BOT_STATE_NON_COMBAT })
        {
            Engine* engine = engines[(uint8)state];
            // Priests heal from two specs and "heal" aliases Holy, which
            // would drop a Discipline priest's own spec as a sibling. A
            // Discipline priest is already a healer, so it keeps its spec.
            if (m_forcedRole == 2 && engine->HasStrategy("discipline"))
                continue;
            engine->addStrategy(roleStrategy);
        }
        sLog.outBasic("LFT: %s strategies rebuilt as %s", bot->GetName().c_str(), roleStrategy);
    }

    // A player's companion leaves every rebuild with a movement mode: a stored
    // snapshot saved without one would otherwise park it after each rebuild
    // until the player whispers "follow" (ai::NeedsDefaultMovementMode).
    if (ai::NeedsDefaultMovementMode(bot->InBattleground(), HasActivePlayerMaster(), HasActiveMovementStrategy()))
        SetMovementStrategy(GetDefaultMovementStrategy());

    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        engines[i]->initMode = false;
        engines[i]->Init();
    }
}

bool PlayerbotAI::IsRanged(Player* player, bool inGroup)
{
    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (botAi)
    {
        if (botAi->ContainsStrategy(STRATEGY_TYPE_RANGED))
            return true;
        if (botAi->ContainsStrategy(STRATEGY_TYPE_MELEE))
            return false;
    }

    switch (player->GetClass())
    {
    case CLASS_PALADIN:
    case CLASS_WARRIOR:
    case CLASS_ROGUE:
        return false;
    case CLASS_DRUID:
        return !HasAnyAuraOf(player, "cat form", "bear form", "dire bear form", NULL);
    }
    return true;
}

bool PlayerbotAI::IsMelee(Player* player, bool inGroup)
{
    return !IsRanged(player, inGroup);
}

bool PlayerbotAI::HasExplicitNonTankRole(Player* player)
{
    // Same read IsTank trusts: the player-wide stored role always counts,
    // while the bot AI's own role only counts for an owned companion with
    // an active master. A hire running on its own keeps its own read.
    uint8 forcedRole = PlayerbotAIStorage::Instance().GetPlayerForcedRole(player->GetGUID());
    if (forcedRole != static_cast<uint8>(BOT_ROLE_NONE))
        return forcedRole != static_cast<uint8>(BOT_ROLE_TANK);

    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (botAi)
    {
        uint8 botForcedRole = botAi->GetForcedRole();
        if (botForcedRole != static_cast<uint8>(BOT_ROLE_NONE) && botAi->HasActivePlayerMaster())
            return botForcedRole != static_cast<uint8>(BOT_ROLE_TANK);
    }
    return false;
}

bool PlayerbotAI::IsTank(Player* player, bool inGroup)
{
    if (!player)
        return false;
    if (player->GetClass() == CLASS_SHAMAN && !sPlayerbotAIConfig.shamanTankEnabled)
        return false;

    uint8 forcedRole = PlayerbotAIStorage::Instance().GetPlayerForcedRole(player->GetGUID());
    if (forcedRole != static_cast<uint8>(BOT_ROLE_NONE))
        return forcedRole == static_cast<uint8>(BOT_ROLE_TANK);

    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (botAi)
    {
        if (botAi->GetForcedRole() == static_cast<uint8>(BOT_ROLE_TANK))
            return true;
        if (botAi->ContainsStrategy(STRATEGY_TYPE_TANK))
            return true;
        // An explicit forced role wins over the talent read below for owned
        // companions: a Feral ordered to DPS must not report as a tank.
        if (HasExplicitNonTankRole(player))
            return false;
    }

    BotRoles botRoles = AiFactory::GetPlayerRoles(player);
    return (botRoles & BOT_ROLE_TANK) != 0;
}

bool PlayerbotAI::IsFriendlyPetHold(Player* bot, Unit* victim)
{
    if (!bot || !victim)
        return false;
    PetOwnerFacts in;
    in.victimIsPlayer = victim->IsPlayer();
    in.victimIsPet = victim->IsPet();
    if (in.victimIsPlayer || !in.victimIsPet)
        return IsFriendlyPet(in);
    Player* owner = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
    in.hasOwnerPlayer = owner != nullptr;
    if (owner)
    {
        in.ownerIsBot = owner == bot;
        PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot);
        in.ownerIsMaster = botAi && owner == botAi->GetMaster();
        in.ownerInBotsGroup = bot->IsInSameRaidWith(owner);
    }
    return IsFriendlyPet(in);
}

bool PlayerbotAI::UpdatePetHoldForTank(Player* bot, Unit* mob)
{
    if (!bot || !mob)
        return false;
    Unit* victim = mob->GetVictim();
    PetHoldFacts in;
    in.friendlyPet = IsFriendlyPetHold(bot, victim);
    if (!in.friendlyPet)
        return false;
    in.petHealthPct = victim->GetHealthPct();
    in.takeBackBelowPct = sPlayerbotAIConfig.tankTakesFromPetBelowPct;
    Creature* creature = mob->ToCreature();
    in.mobIsBoss = creature &&
        (creature->isWorldBoss() || ai::DungeonPlanSnapshot()->IsBossEntry(creature->GetMapId(), creature->GetEntry()));
    in.mobIsElite = creature && creature->IsElite();
    in.inRaidInstance = creature && creature->GetMap() && creature->GetMap()->IsRaid();
    in.takeRaidElites = sPlayerbotAIConfig.tankTakesRaidElitesFromPet;
    if (PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot))
    {
        in.planLeavesMobToPet = TankIgnoresTarget(botAi, bot, mob);
        ObjectGuid const pet = victim->GetGUID();
        auto& recovering = botAi->recoveringPets;
        in.wasRecovering = recovering.count(pet) != 0;
        if (PetNeedsRescue(in))
            recovering.insert(pet);
        else if (in.wasRecovering)
            recovering.erase(pet);
    }
    // A pet the stand-pull leash parked is called back to the stand: it holds nothing (fu-pet-stays-at-stand-1215).
    if (Player* petOwner = victim->GetCharmerOrOwnerPlayerOrPlayerItself())
        if (PlayerbotAI* ownerAi = PlayerbotAIStorage::Instance().GetAI(petOwner))
            in.petParkedByStandLeash = ownerAi->IsStandLeashPetParked();
    return PetHoldStandsTankDown(in);
}

bool PlayerbotAI::IsHeal(Player* player, bool inGroup)
{
    uint8 forcedRole = PlayerbotAIStorage::Instance().GetPlayerForcedRole(player->GetGUID());
    if (forcedRole != static_cast<uint8>(BOT_ROLE_NONE))
        return forcedRole == static_cast<uint8>(BOT_ROLE_HEALER);

    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (botAi)
    {
        if (botAi->GetForcedRole() == static_cast<uint8>(BOT_ROLE_HEALER))
            return true;
        if (botAi->ContainsStrategy(STRATEGY_TYPE_HEAL))
            return true;
        if (botAi->GetForcedRole() != static_cast<uint8>(BOT_ROLE_NONE) && botAi->HasActivePlayerMaster())
            return false;
    }

    BotRoles botRoles = AiFactory::GetPlayerRoles(player);
    return (botRoles & BOT_ROLE_HEALER) != 0;
}

namespace MaNGOS
{

    class UnitByGuidInRangeCheck
    {
    public:
        UnitByGuidInRangeCheck(WorldObject const* obj, ObjectGuid guid, float range) : i_obj(obj), i_range(range), i_guid(guid) {}
        WorldObject const& GetFocusObject() const { return *i_obj; }
        bool operator()(Unit* u)
        {
            return u->GetGUID() == i_guid && i_obj->IsWithinDistInMap(u, i_range);
        }
    private:
        WorldObject const* i_obj;
        float i_range;
        ObjectGuid i_guid;
    };

    class GameObjectByGuidInRangeCheck
    {
    public:
        GameObjectByGuidInRangeCheck(WorldObject const* obj, ObjectGuid guid, float range) : i_obj(obj), i_range(range), i_guid(guid) {}
        WorldObject const& GetFocusObject() const { return *i_obj; }
        bool operator()(GameObject* u)
        {
            if (u && i_obj->IsWithinDistInMap(u, i_range) && sServerFacade.isSpawned(u) && u->GetGOInfo() && u->GetGUID() == i_guid)
                return true;

            return false;
        }
    private:
        WorldObject const* i_obj;
        float i_range;
        ObjectGuid i_guid;
    };

};


Unit* PlayerbotAI::GetUnit(ObjectGuid guid)
{
    if (!guid || !bot->IsInWorld() || !bot->FindMap())
        return NULL;

    return ObjectAccessor::GetUnit(*bot, guid);
}

Unit* PlayerbotAI::GetUnit(std::pair<ObjectGuid::LowType const, CreatureData> const* creatureDataPair)
{
    // A spawn record's guid cannot be rebuilt from a spawn id on this core.
    return nullptr;
}


Creature* PlayerbotAI::GetCreature(ObjectGuid guid) const
{
    if (!guid || !bot->IsInWorld())
        return NULL;

    Map* map = bot->FindMap();
    if (!map)
        return NULL;

    return map->GetCreature(guid);
}

Creature* PlayerbotAI::GetAnyTypeCreature(ObjectGuid guid) const
{
    if (!guid || !bot->IsInWorld())
        return NULL;

    Map* map = bot->FindMap();
    if (!map)
        return NULL;

    return map->GetCreature(guid);
}

GameObject* PlayerbotAI::GetGameObject(ObjectGuid guid)
{
    if (!guid || !bot->IsInWorld())
        return NULL;

    Map* map = bot->FindMap();
    if (!map)
        return NULL;

    return map->GetGameObject(guid);
}

GameObject* PlayerbotAI::GetGameObject(std::pair<ObjectGuid::LowType const, GameObjectData> const* gameObjectDataPair)
{
    // A spawn record's guid cannot be rebuilt from a spawn id on this core.
    return nullptr;
}

WorldObject* PlayerbotAI::GetWorldObject(ObjectGuid guid)
{
    if (!guid || !bot->IsInWorld())
        return NULL;

    Map* map = bot->FindMap();
    if (!map)
        return NULL;

    if (guid.IsGameObject() || guid.IsMOTransport())
        return map->GetGameObject(guid);
    if (guid.IsPlayer())
        return map->GetPlayer(guid);
    if (guid.IsPet())
        return map->GetPet(guid);
    if (guid.IsCorpse())
        return map->GetCorpse(guid);
    return map->GetCreature(guid);
}

std::vector<Player*> PlayerbotAI::GetPlayersInGroup()
{
    std::vector<Player*> members;

    Group* group = bot->GetGroup();

    if (!group)
        return members;

    for (Player* member : LiveGroupMembers(group))
    {

        if (PlayerbotAIStorage::Instance().GetAI(member) && !PlayerbotAIStorage::Instance().GetAI(member)->IsRealPlayer())
            continue;

        members.push_back(member);
    }

    return members;
}

const AreaTableEntry* PlayerbotAI::GetCurrentArea()
{
    return sAreaTableStore.LookupEntry(sServerFacade.GetAreaId(bot));
}

const AreaTableEntry* PlayerbotAI::GetCurrentZone()
{
    return sAreaTableStore.LookupEntry(TerrainMgr::Instance().GetZoneId(PhasingHandler::GetEmptyPhaseShift(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()));
}

/*
* @return localized area_name
*/
std::string PlayerbotAI::GetLocalizedAreaName(const AreaTableEntry* entry)
{
    char const* name = entry ? entry->AreaName[LOCALE_enUS] : nullptr;
    return name ? name : "";
}

bool PlayerbotAI::IsInCapitalCity()
{
    AreaTableEntry const* current_area = sAreaTableStore.LookupEntry(sServerFacade.GetAreaId(bot));
    if (!current_area)
    {
        return false;
    }
    return (current_area->Flags[0] & uint32(AreaFlags::LinkedChat)) != 0;
}

void PlayerbotAI::DurabilityLoss(Item* item, double percent)
{
    if (item)
    {
        const uint32 pCurrDurability = *item->m_itemData->Durability;
        const uint32 pMaxDurability = *item->m_itemData->MaxDurability;
        if (pMaxDurability)
        {
            if (!HasCheat(BotCheatMask::repair))
            {
                // Break item
                uint32 pDurabilityLoss = std::max(uint32(pMaxDurability * percent), 1U);
                bot->DurabilityPointsLoss(item, pDurabilityLoss);
            }
            else if (pCurrDurability < pMaxDurability)
            {
                // Repair if broken
                bot->DurabilityRepair(item->GetPos(), false, 0.0f);
            }
        }
    }
}

bool IsAlliance(uint8 race)
{
    // The core owns race faction data, including Tortoise's Goblin/High Elf
    // rows. Do not duplicate the classic eight-race table here.
    return Player::TeamForRace(race) == ALLIANCE;
}

uint32 PlayerbotAI::GetFixedBotNumber(BotTypeNumber typeNumber, uint32 maxNum, float cyclePerMin, bool ignoreGuid)
{
    uint8 seedNumber = uint8(typeNumber);
    std::mt19937 rng(seedNumber);
    uint32 randseed = rng();                                       //Seed random number
    uint32 randnum = randseed;                                     //Semi-random.

    if (!ignoreGuid)
        randnum += bot->GetGUID().GetCounter();                              //but fixed number for each bot.

    if (cyclePerMin > 0)
    {
        uint32 cycle = floor(WorldTimer::getMSTime() / (1000));    //Semi-random number adds 1 each second.
        cycle = cycle * cyclePerMin / 60;                          //Cycles cyclePerMin per minute.
        randnum += cycle;                                          //Make the random number cylce.
    }
    randnum = (randnum % (maxNum+1));                              //Loops the randomnumber at maxNum. Bassically removes all the numbers above 99.
    return randnum;                                                //Now we have a number unique for each bot between 0 and maxNum that increases by cyclePerMin.
}

GrouperType PlayerbotAI::GetGrouperType()
{
    AiObjectContext* context = GetAiObjectContext();
    int32 grouperOverride = AI_VALUE2(int32, "manual saved int", "grouper override");

    if (grouperOverride >= 0)
        return GrouperType(grouperOverride);

    uint32 maxGroupType = sPlayerbotAIConfig.randomBotRaidNearby ? 100 : 95;
    uint32 grouperNumber = GetFixedBotNumber(BotTypeNumber::GROUPER_TYPE_NUMBER, maxGroupType, 0);

    //20% solo
    //50% member
    //20% leader
    //10% raider

    if (grouperNumber < 20 && !HasRealPlayerMaster())
        return GrouperType::SOLO;
    if (grouperNumber < 75)
        return GrouperType::MEMBER;
    if (grouperNumber < 80 || bot->GetLevel() < 3)
        return GrouperType::LEADER_2;
    if (grouperNumber < 85 || bot->GetLevel() < 5)
        return GrouperType::LEADER_3;
    if (grouperNumber < 90 || bot->GetLevel() < 7)
        return GrouperType::LEADER_4;
    if (grouperNumber <= 95 || bot->GetLevel() < 9)
        return GrouperType::LEADER_5;
    if (grouperNumber <= 97)
        return GrouperType::RAIDER_20;
   return GrouperType::RAIDER_MAX;
}

GuilderType PlayerbotAI::GetGuilderType()
{
    AiObjectContext* context = GetAiObjectContext();
    int32 guilderOverride = AI_VALUE2(int32, "manual saved int", "guilder override");

    if (guilderOverride >= 0)
        return GuilderType(guilderOverride);

    uint32 grouperNumber = GetFixedBotNumber(BotTypeNumber::GUILDER_TYPE_NUMBER, 100, 0);

    if (grouperNumber < 20 && !HasRealPlayerMaster())
        return GuilderType::SOLO;
    if (grouperNumber < 30)
        return GuilderType::TINY;
    if (grouperNumber < 40)
        return GuilderType::SMALL;
    if (grouperNumber < 60)
        return GuilderType::MEDIUM;
    if (grouperNumber < 80)
        return GuilderType::LARGE;

    return GuilderType::MASSIVE;
}

uint32 PlayerbotAI::GetMaxPreferedGuildSize()
{
    uint32 maxSize = (uint8)GetGuilderType();

    if (!bot->GetGuildId()) return maxSize;

    // Guild rank reads are not ported: a guilded bot keeps the full guild-size cap.
    return maxSize;
}

// Real (network) players in the world, rebuilt once per world loop. The
// donor's HasPlayerNearby walks its real-player registry; GetPlayers() here
// holds the headless random bots instead, so every call scanned the whole
// pool (2000 FindPlayer lookups, ~11% of bot AI time) and treated any
// nearby bot as a watching player.
static std::vector<ObjectGuid> const& RealPlayerGuids()
{
    static std::vector<ObjectGuid> guids;
    static uint32 builtAtLoop = 0;
    static bool built = false;
    uint32 const loop = World::m_worldLoopCounter;
    if (built && builtAtLoop == loop)
        return guids;
    built = true;
    builtAtLoop = loop;
    guids.clear();
    for (auto const& entry : sWorld->GetAllSessions())
    {
        WorldSession* session = entry.second;
        if (session && !session->IsBot())
            if (Player* player = session->GetPlayer())
                guids.push_back(player->GetGUID());
    }
    return guids;
}

bool PlayerbotAI::HasPlayerNearby(WorldPosition pos, float range)
{
    if (!range)
        range = pos.getVisibilityDistance();

    float sqRange = range * range;
    bool nearPlayer = false;
    for (ObjectGuid const& guid : RealPlayerGuids())
    {
        Player* player = ObjectAccessor::FindPlayer(guid);
        if (!player || !player->IsInWorld())
            continue;

        if (!player->IsGameMaster() || player->isGMVisible())
        {
            if (player->GetMapId() != bot->GetMapId())
                continue;

            if (pos.sqDistance(WorldPosition(player)) < sqRange)
                nearPlayer = true;

            // if player is far check farsight/cinematic camera
            WorldObject* viewObj = player->GetViewpoint();
            if (viewObj && viewObj != player && viewObj->IsInWorld())
            {
                if (pos.sqDistance(WorldPosition(viewObj)) < sqRange)
                    nearPlayer = true;
            }
        }
    }

    return nearPlayer;
}

bool PlayerbotAI::HasPlayerNearby(float range)
{
    return HasPlayerNearby(bot, range);
}

bool PlayerbotAI::AllowActivity(ActivityType activityType, bool checkNow)
{
    if (explicitActivityOverride)
        return true;

    if (!allowActiveCheckTimer[activityType])
        allowActiveCheckTimer[activityType] = time(NULL);

    if (!checkNow && time(NULL) < (allowActiveCheckTimer[activityType] + 5))
        return allowActive[activityType];

    bool allowed = AllowActive(activityType);
    allowActive[activityType] = allowed;
    allowActiveCheckTimer[activityType] = time(NULL);
    return allowed;
}

bool PlayerbotAI::HasCheat(BotCheatMask mask) const
{
    if (((uint32)mask & (uint32)cheatMask) != 0)
        return true;

    if (sRandomBotFacade.IsRandomBot(bot))
    {
        if (((uint32)mask & sPlayerbotAIConfig.rndBotCheatMask) != 0)
            return true;
    }
    else
    {
        if (((uint32)mask & sPlayerbotAIConfig.botCheatMask) != 0)
            return true;
        // Issue #872: the item cheat (ammo/reagents) applies to autonomous
        // alts as for the pool (B15). The cheat mask is never set per-bot,
        // so without this an alt would read the Bank list (BotCheats:
        // repair,breath) and lose the refill/ration/kit paths the pool gets
        // from the random list. Scoped to the item cheat only: gold/health/
        // mana/cooldown cheats stay off, so repair stays paid (B10).
        if (mask == BotCheatMask::item &&
            TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID()))
            return true;
    }

    return false;
}

bool PlayerbotAI::IsOpposing(Player* player)
{
    return IsOpposing(player->GetRace(), bot->GetRace());
}

bool PlayerbotAI::IsOpposing(uint8 race1, uint8 race2)
{
    return Player::TeamForRace(race1) != Player::TeamForRace(race2);
}

void PlayerbotAI::RemoveShapeshift()
{
    RemoveAura("bear form");
    RemoveAura("dire bear form");
    RemoveAura("moonkin form");
    RemoveAura("travel form");
    RemoveAura("cat form");
    RemoveAura("aquatic form");
    RemoveAura("ghost wolf");
    RemoveAura("tree of life form");
}

uint32 PlayerbotAI::GetEquipGearScore(Player* player, bool withBags, bool withBank)
{
    std::vector<uint32> gearScore(EQUIPMENT_SLOT_END);
    uint32 twoHandScore = 0;

    for (uint8 i = EQUIPMENT_SLOT_START; i < EQUIPMENT_SLOT_END; ++i)
    {
        if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
            _fillGearScoreData(player, item, &gearScore, twoHandScore);
    }

    if (withBags)
    {
        // check inventory
        for (uint8 i = INVENTORY_SLOT_ITEM_START; i < TortoiseBots::BackpackSlotEnd(player); ++i)
        {
            if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
                _fillGearScoreData(player, item, &gearScore, twoHandScore);
        }

        // check bags
        for (int i = INVENTORY_SLOT_BAG_START; i < INVENTORY_SLOT_BAG_END; ++i)
        {
            if (Bag* pBag = (Bag*)player->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
            {
                for (uint32 j = 0; j < pBag->GetBagSize(); ++j)
                {
                    if (Item* item2 = pBag->GetItemByPos(j))
                        _fillGearScoreData(player, item2, &gearScore, twoHandScore);
                }
            }
        }
    }

    if (withBank)
    {
        for (uint8 i = BANK_SLOT_BAG_START; i < BANK_SLOT_BAG_END; ++i)
        {
            if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
            {
                if (item->IsBag())
                {
                    Bag* bag = (Bag*)item;
                    for (uint8 j = 0; j < bag->GetBagSize(); ++j)
                    {
                        if (Item* item2 = bag->GetItemByPos(j))
                            _fillGearScoreData(player, item2, &gearScore, twoHandScore);
                    }
                }
            }
        }
    }

    uint8 count = EQUIPMENT_SLOT_END - 2;   // ignore body and tabard slots
    uint32 sum = 0;

    // check if 2h hand is higher level than main hand + off hand
    if (gearScore[EQUIPMENT_SLOT_MAINHAND] + gearScore[EQUIPMENT_SLOT_OFFHAND] < twoHandScore * 2)
    {
        gearScore[EQUIPMENT_SLOT_OFFHAND] = 0;  // off hand is ignored in calculations if 2h weapon has higher score
        --count;
        gearScore[EQUIPMENT_SLOT_MAINHAND] = twoHandScore;
    }

    for (uint8 i = EQUIPMENT_SLOT_START; i < EQUIPMENT_SLOT_END; ++i)
    {
       sum += gearScore[i];
    }

    if (count)
    {
        uint32 res = uint32(sum / count);
        return res;
    }
    else
        return 0;
}

uint32 PlayerbotAI::GetEquipStatsValue(Player* player)
{
    uint32 statsValue = 0;
    uint32 specId = sRandomItemMgr.GetPlayerSpecId(player);

    for (uint8 i = EQUIPMENT_SLOT_START; i < EQUIPMENT_SLOT_END; ++i)
    {
        if (Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
            statsValue += sRandomItemMgr.GetStatWeight(item->GetEntry(), specId);
    }

    return statsValue;
}

void PlayerbotAI::_fillGearScoreData(Player *player, Item* item, std::vector<uint32>* gearScore, uint32& twoHandScore)
{
    if (!item)
        return;

    ItemTemplate const* tpl = item->GetTemplate();
    if (!tpl || player->CanUseItem(tpl) != EQUIP_ERR_OK)
        return;

    uint8 type   = uint8(tpl->GetInventoryType());
    uint32 level = tpl->GetBaseItemLevel();

    switch (type)
    {
        case INVTYPE_2HWEAPON:
            twoHandScore = std::max(twoHandScore, level);
            break;
        case INVTYPE_WEAPON:
        case INVTYPE_WEAPONMAINHAND:
            (*gearScore)[EQUIPMENT_SLOT_MAINHAND] = std::max((*gearScore)[EQUIPMENT_SLOT_MAINHAND], level);
            break;
        case INVTYPE_SHIELD:
        case INVTYPE_WEAPONOFFHAND:
        case INVTYPE_HOLDABLE:
            (*gearScore)[EQUIPMENT_SLOT_OFFHAND] = std::max((*gearScore)[EQUIPMENT_SLOT_OFFHAND], level);
            break;
        case INVTYPE_THROWN:
        case INVTYPE_RANGEDRIGHT:
        case INVTYPE_RANGED:
        case INVTYPE_QUIVER:
        case INVTYPE_RELIC:
            (*gearScore)[EQUIPMENT_SLOT_RANGED] = std::max((*gearScore)[EQUIPMENT_SLOT_RANGED], level);
            break;
        case INVTYPE_HEAD:
            (*gearScore)[EQUIPMENT_SLOT_HEAD] = std::max((*gearScore)[EQUIPMENT_SLOT_HEAD], level);
            break;
        case INVTYPE_NECK:
            (*gearScore)[EQUIPMENT_SLOT_NECK] = std::max((*gearScore)[EQUIPMENT_SLOT_NECK], level);
            break;
        case INVTYPE_SHOULDERS:
            (*gearScore)[EQUIPMENT_SLOT_SHOULDERS] = std::max((*gearScore)[EQUIPMENT_SLOT_SHOULDERS], level);
            break;
        case INVTYPE_BODY:
            (*gearScore)[EQUIPMENT_SLOT_BODY] = std::max((*gearScore)[EQUIPMENT_SLOT_BODY], level);
            break;
        case INVTYPE_CHEST:
        case INVTYPE_ROBE:
            (*gearScore)[EQUIPMENT_SLOT_CHEST] = std::max((*gearScore)[EQUIPMENT_SLOT_CHEST], level);
            break;
        case INVTYPE_WAIST:
            (*gearScore)[EQUIPMENT_SLOT_WAIST] = std::max((*gearScore)[EQUIPMENT_SLOT_WAIST], level);
            break;
        case INVTYPE_LEGS:
            (*gearScore)[EQUIPMENT_SLOT_LEGS] = std::max((*gearScore)[EQUIPMENT_SLOT_LEGS], level);
            break;
        case INVTYPE_FEET:
            (*gearScore)[EQUIPMENT_SLOT_FEET] = std::max((*gearScore)[EQUIPMENT_SLOT_FEET], level);
            break;
        case INVTYPE_WRISTS:
            (*gearScore)[EQUIPMENT_SLOT_WRISTS] = std::max((*gearScore)[EQUIPMENT_SLOT_WRISTS], level);
            break;
        case INVTYPE_HANDS:
            (*gearScore)[EQUIPMENT_SLOT_HANDS] = std::max((*gearScore)[EQUIPMENT_SLOT_HANDS], level);
            break;
        // equipped gear score check uses both rings and trinkets for calculation, assume that for bags/banks it is the same
        // with keeping second highest score at second slot
        case INVTYPE_FINGER:
        {
            if ((*gearScore)[EQUIPMENT_SLOT_FINGER1] < level)
            {
                (*gearScore)[EQUIPMENT_SLOT_FINGER2] = (*gearScore)[EQUIPMENT_SLOT_FINGER1];
                (*gearScore)[EQUIPMENT_SLOT_FINGER1] = level;
            }
            else if ((*gearScore)[EQUIPMENT_SLOT_FINGER2] < level)
                (*gearScore)[EQUIPMENT_SLOT_FINGER2] = level;
            break;
        }
        case INVTYPE_TRINKET:
        {
            if ((*gearScore)[EQUIPMENT_SLOT_TRINKET1] < level)
            {
                (*gearScore)[EQUIPMENT_SLOT_TRINKET2] = (*gearScore)[EQUIPMENT_SLOT_TRINKET1];
                (*gearScore)[EQUIPMENT_SLOT_TRINKET1] = level;
            }
            else if ((*gearScore)[EQUIPMENT_SLOT_TRINKET2] < level)
                (*gearScore)[EQUIPMENT_SLOT_TRINKET2] = level;
            break;
        }
        case INVTYPE_CLOAK:
            (*gearScore)[EQUIPMENT_SLOT_BACK] = std::max((*gearScore)[EQUIPMENT_SLOT_BACK], level);
            break;
        default:
            break;
    }
}

std::string PlayerbotAI::BotStateToString(BotState state)
{
    switch (state)
    {
        case BotState::BOT_STATE_COMBAT: return "Combat";
        case BotState::BOT_STATE_NON_COMBAT: return "Non Combat";
        case BotState::BOT_STATE_DEAD: return "Dead";
        case BotState::BOT_STATE_REACTION: return "Reaction";
        default: return "";
    }
}

std::string PlayerbotAI::GetDefaultMovementStrategy()
{
    // The same choice the kit builder makes: a real player's companion and a hire
    // follow tightly, a battleground installs neither mode, and every other bot
    // wanders while AiPlayerbot.UseWanderAsDefaultFollowStrategy is on.
    return ai::DefaultFollowIsWander(HasRealPlayerMaster(),
                                     TortoiseBots::HireLifecycle::Instance().IsHired(bot->GetGUID()),
                                     bot->InBattleground(),
                                     sPlayerbotAIConfig.useWanderAsDefaultFollowStrategy)
        ? "wander" : "follow";
}

bool PlayerbotAI::HasActiveMovementStrategy()
{
    for (char const* strategy : ai::kMovementModeStrategies)
    {
        if (HasStrategy(strategy, BotState::BOT_STATE_NON_COMBAT) ||
            HasStrategy(strategy, BotState::BOT_STATE_REACTION))
            return true;
    }

    return false;
}

void PlayerbotAI::SetMovementStrategy(const std::string& movement)
{
    // An explicit movement order supersedes a pull's anchor hold. Dropping the
    // marker here is what lets the release paths tell our anchor stay from a
    // stay the player asked for: a player-placed stay must survive the hold's
    // release. Callers that place the hold write the marker after calling this.
    if (aiObjectContext)
        aiObjectContext->GetValue<PositionMap&>("position")->Get().erase("pull hold");
    // A movement mode set here replaces whatever hold was in place, so the run ceases to own it: the run's own
    // callers mark the flag again after this call (TbOrders.cpp NoteRunHold). This is what keeps a `stay` the player
    // gives the bot (a chat shortcut, not an order the host sees) from ever being lifted as the run's (#846).
    runHoldActive_ = false;

    if (movement == "follow")
        EndPartyRaiseFollowHold();

    // Keep the mature chat-shortcut semantics in one place. Follow, wander,
    // and stay are the mutually exclusive owner-controlled modes. Guard and
    // free intentionally retain their mature relationships with passive/stay.
    if (movement == "follow")
    {
        ChangeStrategy("+follow,-passive,-stay,-wander", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+follow,-passive,-stay,-wander", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("-stay,-wander,-guard", BotState::BOT_STATE_COMBAT);
        if (HasStrategy("passive", BotState::BOT_STATE_COMBAT))
            ChangeStrategy("-passive,-follow", BotState::BOT_STATE_COMBAT);
    }
    else if (movement == "wander")
    {
        ChangeStrategy("+wander,-follow,-stay,-passive", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+wander,-follow,-stay,-guard,-passive", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("-follow,-guard,-stay,-passive", BotState::BOT_STATE_COMBAT);
    }
    else if (movement == "stay")
    {
        ChangeStrategy("+stay,-follow,-wander,-passive", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+stay,-follow,-wander,-passive", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("+stay,-follow,-wander,-passive", BotState::BOT_STATE_COMBAT);
    }
    else if (movement == "guard")
    {
        ChangeStrategy("+guard,-follow,-wander,-passive", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+guard,-follow,-wander,-passive", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("+guard,-follow,-wander,-passive", BotState::BOT_STATE_COMBAT);
    }
    else if (movement == "free")
    {
        ChangeStrategy("+free,-passive", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+free,-passive", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("+free,-passive", BotState::BOT_STATE_COMBAT);
    }
    else if (movement == "passive")
    {
        ChangeStrategy("+passive", BotState::BOT_STATE_REACTION);
        ChangeStrategy("+passive", BotState::BOT_STATE_NON_COMBAT);
        ChangeStrategy("+passive", BotState::BOT_STATE_COMBAT);
    }
}

void PlayerbotAI::EnsureDefaultMovementStrategy(Player* requester)
{
    SetMovementStrategy(GetDefaultMovementStrategy());

    if (requester)
    {
        TellPlayerNoFacing(
            requester,
            "Welcome back!",
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL,
            false
        );
    }
}

void PlayerbotAI::ReleasePullHold()
{
    if (!aiObjectContext)
        return;

    // "pull hold" is the marker that the stay in posMap["stay"] is the anchor a
    // pull parked this bot on. Its absence means either no hold was placed or a
    // later movement order took it over (SetMovementStrategy drops the marker),
    // so a stay the player asked for is never cleared here. The hold has exactly
    // one reason - the pull that placed it - and the caller decides that it is
    // over: the fight ended, the bot died, or the wait window was cut short.
    PositionMap& posMap = aiObjectContext->GetValue<PositionMap&>("position")->Get();
    if (!posMap["pull hold"].isSet())
        return;

    posMap.erase("pull hold");
    if (posMap["stay"].isSet())
    {
        posMap.erase("stay");
        EnsureDefaultMovementStrategy();
    }
}

void PlayerbotAI::StartPullWindow(uint8 windowSeconds, bool leadKeyed, uint8 minSeconds, bool fightStart, uint64_t pullerGuid)
{
    if (!aiObjectContext)
        return;

    if (pullWindow_.Running() && pullWindow_.engage)
        EndPullWindow("order");

    // A restarted or chained window must not log the previous pull's reason.
    SetPullReleaseReason(nullptr);

    auto* waitTime = aiObjectContext->GetValue<uint8>("wait for attack time");
    uint8 const previousSeconds = waitTime->Get();

    // Only the engines without "wait for attack" get the pull's copy: one the
    // player put there (in any engine) stays theirs and outlives the window.
    // Added before the window (re)starts, so the add is not read as someone
    // else's change (SyncPullWindow).
    unsigned added = 0;
    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        BotState const state = static_cast<BotState>(i);
        if (HasStrategy("wait for attack", state))
            continue;
        ChangeStrategy("+wait for attack", state);
        added |= ai::PullJoinWindow::EngineBit(i);
    }

    waitTime->Set(windowSeconds);
    pullWindow_.Start(time(0), added, previousSeconds, leadKeyed, minSeconds, fightStart, pullerGuid);
}

void PlayerbotAI::StartEngageWindow(uint64_t requesterGuid, uint32 delaySeconds, uint32 timeoutSeconds)
{
    if (!aiObjectContext)
        return;

    SetPullReleaseReason(nullptr);

    auto* waitTime = aiObjectContext->GetValue<uint8>("wait for attack time");
    uint8 const previousSeconds = waitTime->Get();

    unsigned added = 0;
    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        BotState const state = static_cast<BotState>(i);
        if (HasStrategy("wait for attack", state))
            continue;
        ChangeStrategy("+wait for attack", state);
        added |= ai::PullJoinWindow::EngineBit(i);
    }

    waitTime->Set(static_cast<uint8>(std::min<uint32>(timeoutSeconds + delaySeconds, 255)));
    pullWindow_.StartEngage(time(0), added, previousSeconds, requesterGuid, delaySeconds, timeoutSeconds);
    ParkPetForPullHold();
}

bool PlayerbotAI::LandPullWindowLate(ai::PullEndLandingFacts const& facts)
{
    if (!aiObjectContext)
        return false;
    auto* waitTime = aiObjectContext->GetValue<uint8>("wait for attack time");
    unsigned seconds = waitTime->Get();
    if (!ai::PullEndLandsWindow(pullWindow_, seconds, facts))
        return false;
    waitTime->Set(static_cast<uint8>(seconds));
    aiObjectContext->GetValue<time_t>("combat start time")->Set(pullWindow_.start);
    return true;
}

void PlayerbotAI::SetPlayerWaitForAttackTime(uint8 seconds)
{
    if (pullWindow_.DeferPlayerWaitSeconds(seconds) || !aiObjectContext)
        return;
    aiObjectContext->GetValue<uint8>("wait for attack time")->Set(seconds);
}

void PlayerbotAI::SyncPullWindow(BotState type)
{
    if (!pullWindow_.Running())
        return;

    unsigned touched = 0;
    if (type == BotState::BOT_STATE_ALL)
    {
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
            touched |= ai::PullJoinWindow::EngineBit(i);
    }
    else
        touched = ai::PullJoinWindow::EngineBit(static_cast<unsigned>(type));
    pullWindow_.Forget(touched);

    // The combat engine's copy is the gate itself: once someone removed it
    // (an attack or flee order, a player's `co -wait for attack` or toggle),
    // the hold is over. The player's delay goes back as the window ends.
    if (!HasStrategy("wait for attack", BotState::BOT_STATE_COMBAT))
        EndPullWindow("order");
}

void PlayerbotAI::EndPullWindow(const char* reason)
{
    bool const running = pullWindow_.Running();
    ai::PullJoinWindow const window = pullWindow_;
    // Cleared first, so the removals below are not read as someone else's
    // change to the strategy (SyncPullWindow).
    pullWindow_.Clear();
    // The single release line: only a running window logs, exactly once, and
    // the stored reason dies with it so two consecutive windows never share
    // one. The trigger names the rule (tank-first/hit/tank-low/tank-dead/
    // cap/expired); direct callers name the path (order/reset/reload).
    if (running && bot)
    {
        std::string const stored = PullReleaseReason();
        std::string const logged = reason && *reason ? reason : (stored.empty() ? "order" : stored);
        sLog.outBasic("[BOT] pull-release %s reason=%s kind=%s elapsed=%u", bot->GetName().c_str(), logged.c_str(),
            window.engage ? "engage" : (window.fightStart ? "fight-start" : (window.leadKeyed ? "pull" : "chat")), window.start ? uint32(time(0) - window.start) : 0);
    }
    SetPullReleaseReason(nullptr);

    for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
    {
        BotState const state = static_cast<BotState>(i);
        if (window.Added(i) && HasStrategy("wait for attack", state))
            ChangeStrategy("-wait for attack", state);
    }

    // The pull's delay never replaces the player's own setting.
    if (window.Running() && aiObjectContext)
        aiObjectContext->GetValue<uint8>("wait for attack time")->Set(static_cast<uint8>(window.savedWaitSeconds));

    // The anchor goes with the window; a no-op when it is already released
    // (combat end, death, a movement order) or when none was placed.
    ReleasePullHold();
    // Member-owned pet stance: a pet the hold parked passive comes back even
    // when the tank's pull-end loop can no longer reach this bot (left the
    // group, logged out, died). Every path that outlives the window funnels
    // through here (expiry, strategy reset, reload).
    RestorePullHoldPet();
}

void PlayerbotAI::ParkPetForPullHold()
{
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet)
        return;
    std::uint32_t const number = PetNumberOf(pet);
    owedPetStance_.Parked(number);
    // Another pet than the one saved: that one is owed, this one is saved afresh.
    if (pullHoldPetStance_ != kNoSavedStance && pullHoldPetNumber_ != number)
    {
        owedPetStance_.Owe(pullHoldPetNumber_, pullHoldPetStance_);
        pullHoldPetStance_ = kNoSavedStance;
    }
    // Save once: a re-hold while already parked must not overwrite the
    // pre-hold stance with REACT_PASSIVE.
    if (pullHoldPetStance_ == kNoSavedStance)
    {
        pullHoldPetNumber_ = number;
        // The stand leash or idle hold parked this pet first: its saved stance is the pre-hold one. That hold keeps its park.
        if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == pet->GetGUID())
            pullHoldPetStance_ = standLeashPetStance_;
        else if (idlePetHoldStance_ != kNoSavedStance && idlePetHoldGuid_ == pet->GetGUID())
            pullHoldPetStance_ = idlePetHoldStance_;
        else if (pet->GetReactState() != REACT_PASSIVE)
            pullHoldPetStance_ = static_cast<int>(pet->GetReactState());
    }
    if (pet->GetReactState() != REACT_PASSIVE)
        pet->SetReactState(REACT_PASSIVE);
}

bool PlayerbotAI::PullHoldOwnsPet(Pet* pet) const
{
    return ai::PullHoldOwnsPet(pullHoldPetStance_ != kNoSavedStance, pullHoldPetNumber_, PetNumberOf(pet));
}

bool PlayerbotAI::CanDirectHeldGuardPet(ObjectGuid const& pet) const
{
    if (!heldBystanderPetGuard_)
        return false;
    Pet* const present = bot ? bot->GetPet() : nullptr;
    if (!present || present->GetGUID() != pet)
        return false;
    // A hold noted for an earlier pet (dismissed, another demon) does not count.
    return ai::HeldGuardPetTakesOrder(heldBystanderPetGuard_, charmHoldPetGuid_ == pet,
        charmHoldPetStance_ > REACT_PASSIVE, PullHoldOwnsPet(present),
        standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == pet,
        idlePetHold_.held && idlePetHoldGuid_ == pet);
}

void PlayerbotAI::ParkPetForStandLeash()
{
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet)
        return;
    ObjectGuid const guid = pet->GetGUID();
    // Save once per pet: a re-park keeps the stance saved before. A stance another hold saved for this pet (the pull hold's, the charm
    // hold's) is handed on, never PASSIVE from another hold.
    if (standLeashPetStance_ == kNoSavedStance || standLeashPetGuid_ != guid)
    {
        int const charmSaved = charmHoldPetGuid_ == guid ? charmHoldPetStance_ : kNoSavedStance;
        int const pullSaved = PullHoldOwnsPet(pet) ? pullHoldPetStance_
            : (idlePetHoldStance_ != kNoSavedStance && idlePetHoldGuid_ == guid ? idlePetHoldStance_ : kNoSavedStance);
        standLeashPetStance_ = ai::StandLeashSavedStanceToKeep(static_cast<int>(pet->GetReactState()),
            pet->GetReactState() == REACT_PASSIVE, pullSaved, charmSaved, kNoSavedStance);
        standLeashPetGuid_ = guid;
        standLeashPetNumber_ = PetNumberOf(pet);
    }
    owedPetStance_.Parked(PetNumberOf(pet));
    pet->SetReactState(REACT_PASSIVE);
    // The stance keeps the core's PetAI from re-acquiring a unit after this update; the stop takes the attack already under way.
    pet->AttackStop();
}

void PlayerbotAI::RestoreStandLeashPet()
{
    if (standLeashPetStance_ == kNoSavedStance)
        return;
    int const stance = standLeashPetStance_;
    ObjectGuid const guid = standLeashPetGuid_;
    standLeashPetStance_ = kNoSavedStance;
    standLeashPetGuid_.Clear();
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet || pet->GetGUID() != guid)
    {
        owedPetStance_.Owe(standLeashPetNumber_, stance);
        return;
    }
    // Only undo our own park: a stance the player set meanwhile is theirs.
    if (pet->GetReactState() != REACT_PASSIVE)
        return;
    // Another hold still owns the pet: hand it the stance it should put back, never restore under it.
    if (PullHoldOwnsPet(pet))
        return;
    if (idlePetHold_.held)
        return;
    if (charmHoldActive_)
    {
        if (charmHoldPetStance_ == kNoSavedStance || charmHoldPetGuid_ != guid)
        {
            charmHoldPetStance_ = stance;
            charmHoldPetGuid_ = guid;
            charmHoldPetNumber_ = standLeashPetNumber_;
        }
        return;
    }
    pet->SetReactState(static_cast<ReactStates>(stance));
}

void PlayerbotAI::ParkPetForIdleHold()
{
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet)
        return;
    ObjectGuid const guid = pet->GetGUID();
    if (idlePetHoldStance_ == kNoSavedStance || idlePetHoldGuid_ != guid)
    {
        int const standSaved = standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == guid
            ? standLeashPetStance_ : kNoSavedStance;
        int const pullSaved = PullHoldOwnsPet(pet) ? pullHoldPetStance_ : standSaved;
        int const charmSaved = charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid
            ? charmHoldPetStance_ : kNoSavedStance;
        idlePetHoldStance_ = ai::StandLeashSavedStanceToKeep(static_cast<int>(pet->GetReactState()),
            pet->GetReactState() == REACT_PASSIVE, pullSaved, charmSaved, kNoSavedStance);
        idlePetHoldGuid_ = guid;
        idlePetHoldNumber_ = PetNumberOf(pet);
    }
    owedPetStance_.Parked(PetNumberOf(pet));
    pet->SetReactState(REACT_PASSIVE);
    pet->AttackStop();
}

void PlayerbotAI::ReleaseIdlePetHoldStance()
{
    int const stance = idlePetHoldStance_;
    ObjectGuid const guid = idlePetHoldGuid_;
    idlePetHoldStance_ = kNoSavedStance;
    idlePetHoldGuid_.Clear();
    if (stance == kNoSavedStance || !bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet || pet->GetGUID() != guid)
    {
        owedPetStance_.Owe(idlePetHoldNumber_, stance);
        return;
    }
    // Only undo our own park: a stance the player (or another hold) set meanwhile is theirs.
    if (pet->GetReactState() != REACT_PASSIVE)
        return;
    if (PullHoldOwnsPet(pet))
        return;
    if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == guid)
        return;
    if (charmHoldActive_ && charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid)
        return;
    pet->SetReactState(static_cast<ReactStates>(stance));
}

void PlayerbotAI::ClearIdlePetHold(bool restore)
{
    idlePetHold_ = ai::PetIdleHoldState();
    idlePetHoldTarget_.Clear();
    if (restore)
        ReleaseIdlePetHoldStance();
    else
    {
        idlePetHoldStance_ = kNoSavedStance;
        idlePetHoldGuid_.Clear();
    }
}

void PlayerbotAI::RestoreIdlePetHold()
{
    ClearIdlePetHold(true);
}

void PlayerbotAI::YieldIdlePetHold()
{
    ClearIdlePetHold(false);
}

void PlayerbotAI::RestorePullHoldPet()
{
    if (pullHoldPetStance_ == kNoSavedStance)
        return;
    ReactStates stance = static_cast<ReactStates>(pullHoldPetStance_);
    pullHoldPetStance_ = kNoSavedStance;
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet || PetNumberOf(pet) != pullHoldPetNumber_)
    {
        owedPetStance_.Owe(pullHoldPetNumber_, static_cast<int>(stance));
        return;
    }
    // The stand leash or idle hold still parks this pet and holds the saved stance: it puts it back on its own release.
    if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == pet->GetGUID())
        return;
    if (idlePetHold_.held && idlePetHoldGuid_ == pet->GetGUID())
        return;
    // Only undo our own park: a stance the player (or another order) set
    // meanwhile is theirs, not the hold's.
    if (pet->GetReactState() != REACT_PASSIVE)
        return;
    pet->SetReactState(stance);
}

void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)
{
    if (!bot)
        return;
    Pet* pet = bot->GetPet();
    if (!pet)
        return;
    if (pet->GetReactState() != REACT_PASSIVE)
    {
        owedPetStance_.Wrote(PetNumberOf(pet));   // the save that follows takes a stance that is nobody's park
        return;
    }
    ObjectGuid const guid = pet->GetGUID();
    int const groundStance = TortoiseBots::onyxia::GroundPetStance(bot, pet, this);
    bool const pullHeld = PullHoldOwnsPet(pet);
    bool const charmHeld = charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid;
    bool const idleHeld = idlePetHold_.held && idlePetHoldStance_ != kNoSavedStance && idlePetHoldGuid_ == guid;
    // The core saves the live stance. The ground hold recognises the save and parks the pet again on its next tick.
    if (groundStance == kNoSavedStance && keepLiveHold &&
        (ai::StandLeashSaveKeepsLiveHold(keepLiveHold, pullHeld, charmHeld) || idleHeld))
        return;
    int stance = kNoSavedStance;
    if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == guid)
        stance = standLeashPetStance_;
    else if (charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid)
        stance = charmHoldPetStance_;
    else if (pullHeld)
        stance = pullHoldPetStance_;
    else if (idleHeld)
        stance = idlePetHoldStance_;
    if (stance <= REACT_PASSIVE && groundStance != kNoSavedStance)
        stance = groundStance;
    if (stance != kNoSavedStance)
    {
        pet->SetReactState(static_cast<ReactStates>(stance));
        owedPetStance_.Wrote(PetNumberOf(pet));
    }
}

int PlayerbotAI::PreparePetStanceForDismiss()
{
    Pet* pet = bot ? bot->GetPet() : nullptr;
    if (!pet)
        return kNoSavedStance;
    int const prevReact = static_cast<int>(pet->GetReactState());
    PersistStandLeashPetStance();
    return prevReact;
}

void PlayerbotAI::FinishPetDismiss(int prevReact, bool dismissed)
{
    if (dismissed)
    {
        RestoreStandLeashPet();
        RestoreIdlePetHold();
        return;
    }
    if (prevReact == kNoSavedStance || !bot)
        return;
    Pet* pet = bot->GetPet();
    if (pet && static_cast<int>(pet->GetReactState()) != prevReact)
    {
        owedPetStance_.Parked(PetNumberOf(pet));
        pet->SetReactState(static_cast<ReactStates>(prevReact));
    }
}

void PlayerbotAI::YieldPetStanceHolds()
{
    std::uint32_t const petNumber = PetNumberOf(bot ? bot->GetPet() : nullptr);
    petStanceOrders_.Record(petNumber);
    // A hold that saved the stance of another pet than the ordered one still owes it to that pet.
    ai::YieldPetHoldStance(owedPetStance_, pullHoldPetNumber_, petNumber, pullHoldPetStance_);
    ai::YieldPetHoldStance(owedPetStance_, standLeashPetNumber_, petNumber, standLeashPetStance_);
    ai::YieldPetHoldStance(owedPetStance_, charmHoldPetNumber_, petNumber, charmHoldPetStance_);
    ai::YieldPetHoldStance(owedPetStance_, idlePetHoldNumber_, petNumber, idlePetHoldStance_);
    standLeashPetStance_ = kNoSavedStance;
    standLeashPetGuid_.Clear();
    pullHoldPetStance_ = kNoSavedStance;
    charmHoldPetStance_ = kNoSavedStance;
    charmHoldPetGuid_.Clear();
    ClearIdlePetHold(false);
    owedPetStance_.Forget(petNumber);
}

// A hold whose pet is not the owner's pet any more (dismissed, dead, mounted away, another pet) ends here and owes that pet its stance,
// paid when it appears again passive (a pet something parks later is left alone). Runs before the holds, so a new park saves the paid
// stance.
void PlayerbotAI::SettlePetStance()
{
    if (!bot || !bot->IsInWorld())
        return;
    ObjectGuid const petGuid = bot->GetPetGUID();
    if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ != petGuid)
        RestoreStandLeashPet();
    if (idlePetHoldStance_ != kNoSavedStance && idlePetHoldGuid_ != petGuid)
        RestoreIdlePetHold();
    if (charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ != petGuid)
    {
        owedPetStance_.Owe(charmHoldPetNumber_, charmHoldPetStance_);
        charmHoldPetStance_ = kNoSavedStance;
        charmHoldPetGuid_.Clear();
    }
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsInWorld())
        return;
    bool const held = (pullHoldPetStance_ != kNoSavedStance && pullHoldPetNumber_ == PetNumberOf(pet)) ||
        standLeashPetStance_ != kNoSavedStance ||
        idlePetHoldStance_ != kNoSavedStance || charmHoldPetStance_ != kNoSavedStance;
    if (held || pet->GetGUID() == settledPetGuid_)
        return;
    settledPetGuid_ = pet->GetGUID();
    int const stance = owedPetStance_.Take(PetNumberOf(pet), pet->GetReactState() == REACT_PASSIVE);
    if (stance >= 0)
        pet->SetReactState(static_cast<ReactStates>(stance));
}

void PlayerbotAI::UpdateCharmedAllyPetHold()
{
    if (!bot)
        return;

    bool charmedAllyUp = false;
    bool damageBreakAllyUp = false;
    // The key gates the general Hakkar charm; a damage-break charm (Possess 17244) parks the pet whichever way the
    // key is set, because the pet must not add damage the party is holding at the member's break line.
    auto noteMember = [&](Player* member, bool sameMap)
    {
        if (!member)
            return;
        ObjectGuid const charmer = member->GetCharmerGUID();
        if (!MemberHoldsPetHold(member->IsAlive(), member->IsInWorld(), sameMap, !charmer.IsEmpty(), charmer.IsPlayer()))
            return;
        charmedAllyUp = true;
        if (ai::HeldCharmBreakBelowPct([member](std::uint32_t spellId) { return member->HasAura(spellId); }) != 0)
            damageBreakAllyUp = true;
    };
    // The bot itself counts: when a creature charms this bot, its own pet and guardians must stand down too.
    noteMember(bot, true);
    bool const playerLed = PlayerLedCharmProtection();
    if (bot->GetGroup())
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
        {
            noteMember(member, member && member->GetMap() == bot->GetMap());
            if (playerLed && member && AttackersValue::PlayerLedCharmedAlly(member->GetPet(), bot))
                charmedAllyUp = true;
        }

    bool const charmParksPet = CharmedAllyParksPet(
        sPlayerbotAIConfig.dungeonRunCharmYield || playerLed, charmedAllyUp, damageBreakAllyUp);
    // Defensive core pets retaliate without asking the bot's target selector.
    heldBystanderPetGuard_ = !charmParksPet && bot->GetPet() && HeldRunTargetNear(
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), sPlayerbotAIConfig.sightDistance);
    if (!charmParksPet && !heldBystanderPetGuard_)
    {
        if (!charmHoldActive_)
            return;
        charmHoldActive_ = false;

        // Undo only our own park: a stance the pull hold or the player set meanwhile is not the charm's to touch.
        if (charmHoldPetStance_ != kNoSavedStance)
        {
            Pet* pet = bot->GetPet();
            if (pet && pet->GetGUID() == charmHoldPetGuid_ && pet->GetReactState() == REACT_PASSIVE &&
                !ai::PetHoldKeepsOtherPark(PullHoldOwnsPet(pet),
                    standLeashPetStance_ != kNoSavedStance,
                    idlePetHold_.held && idlePetHoldGuid_ == pet->GetGUID()))
                pet->SetReactState(static_cast<ReactStates>(charmHoldPetStance_));
            if (!pet || pet->GetGUID() != charmHoldPetGuid_)
                owedPetStance_.Owe(charmHoldPetNumber_, charmHoldPetStance_);
            charmHoldPetStance_ = kNoSavedStance;
            charmHoldPetGuid_.Clear();
        }

        struct RestoreGuardian
        {
            std::map<ObjectGuid, int> const& saved;
            void operator()(Unit* unit) const
            {
                Creature* creature = dynamic_cast<Creature*>(unit);
                if (!creature || creature->IsTotem())
                    return;
                auto it = saved.find(creature->GetGUID());
                if (it == saved.end() || creature->GetReactState() != REACT_PASSIVE)
                    return;
                creature->SetReactState(static_cast<ReactStates>(it->second));
            }
        };
        {
            std::vector<Unit*> const snapshot(bot->m_Controlled.begin(), bot->m_Controlled.end());
            for (Unit* unit : snapshot)
                if (unit && unit->HasUnitTypeMask(UNIT_MASK_GUARDIAN) && !unit->IsPet() && !unit->IsTotem())
                    RestoreGuardian{charmHoldGuardianStances_}(unit);
        }
        charmHoldGuardianStances_.clear();
        return;
    }

    charmHoldActive_ = true;

    if (Pet* pet = bot->GetPet())
    {
        ObjectGuid const guid = pet->GetGUID();
        if (standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == guid)
        {
            // The stand leash parked this pet first: its saved stance is the pre-hold one. The leash keeps its park (it releases the pet itself).
            if (charmHoldPetStance_ == kNoSavedStance || charmHoldPetGuid_ != guid)
            {
                charmHoldPetStance_ = standLeashPetStance_;
                charmHoldPetGuid_ = guid;
            }
        }
        else if (idlePetHoldStance_ != kNoSavedStance && idlePetHoldGuid_ == guid && (charmHoldPetStance_ == kNoSavedStance || charmHoldPetGuid_ != guid))
        {
            charmHoldPetStance_ = idlePetHoldStance_;
            charmHoldPetGuid_ = guid;
        }
        else if (pet->GetReactState() != REACT_PASSIVE && (charmHoldPetStance_ == kNoSavedStance || charmHoldPetGuid_ != guid))
        {
            charmHoldPetStance_ = static_cast<int>(pet->GetReactState());
            charmHoldPetGuid_ = guid;
        }
        if (charmHoldPetStance_ != kNoSavedStance && charmHoldPetGuid_ == guid)
            charmHoldPetNumber_ = PetNumberOf(pet);
        owedPetStance_.Parked(PetNumberOf(pet));
        pet->SetReactState(REACT_PASSIVE);
        // The stance keeps the core's PetAI from re-acquiring the member after this update; the stop takes the
        // attack already under way now. Both are needed: AttackStop does not reset the strike timer.
        if (charmParksPet || TortoiseBots::run::AvoidHeldTarget(bot, pet->GetVictim()))
            pet->AttackStop();
        if (playerLed && charmParksPet)
        {
            if (CharmInfo* const charm = pet->GetCharmInfo())
                charm->SetIsCommandAttack(false);
            for (CurrentSpellTypes const slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
                if (Spell* const spell = pet->GetCurrentSpell(slot);
                    spell && AttackersValue::PlayerLedCharmedAlly(GetUnit(spell->m_targets.GetUnitTargetGUID()), bot))
                    pet->InterruptSpell(slot);
        }
    }

    struct ParkGuardian
    {
        std::map<ObjectGuid, int>& saved;
        void operator()(Unit* unit) const
        {
            Creature* creature = dynamic_cast<Creature*>(unit);
            if (!creature || creature->IsTotem())
                return;
            ObjectGuid const guid = creature->GetGUID();
            if (creature->GetReactState() != REACT_PASSIVE && saved.find(guid) == saved.end())
                saved[guid] = static_cast<int>(creature->GetReactState());
            creature->SetReactState(REACT_PASSIVE);
            creature->AttackStop();
        }
    };
    if (charmParksPet)
    {
        std::vector<Unit*> const snapshot(bot->m_Controlled.begin(), bot->m_Controlled.end());
        for (Unit* unit : snapshot)
            if (unit && unit->HasUnitTypeMask(UNIT_MASK_GUARDIAN) && !unit->IsPet() && !unit->IsTotem())
                ParkGuardian{charmHoldGuardianStances_}(unit);
    }
    else if (!charmHoldGuardianStances_.empty())
    {
        for (Unit* unit : bot->m_Controlled)
            if (Creature* creature = unit->ToCreature(); creature && creature->GetReactState() == REACT_PASSIVE)
                if (auto saved = charmHoldGuardianStances_.find(unit->GetGUID()); saved != charmHoldGuardianStances_.end())
                    creature->SetReactState(static_cast<ReactStates>(saved->second));
        charmHoldGuardianStances_.clear();
    }
}

void PlayerbotAI::UpdateCharmedAllyAttackHold()
{
    if (!bot || !bot->IsInWorld() || !bot->IsAlive() || bot->IsBeingTeleported() || !bot->GetGroup())
        return;

    ObjectGuid const ownCharmer = bot->GetCharmerGUID();
    if (!ownCharmer.IsEmpty())
    {
        bool const selfDamageBreak = !ownCharmer.IsPlayer() &&
            ai::HeldCharmBreakBelowPct([this](std::uint32_t spellId) { return bot->HasAura(spellId); }) != 0;
        if (selfDamageBreak)
        {
            for (CurrentSpellTypes const slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
            {
                Spell* const spell = bot->GetCurrentSpell(slot);
                if (!spell || !spell->m_spellInfo)
                    continue;
                if (!TortoiseBots::spelltarget::TargetsEnemy(spell->m_spellInfo->Id, spell->m_spellInfo->IsPositive()))
                {
                    ai::LogCastCancel(this, "charm_hold", slot);
                    bot->InterruptSpell(slot);
                }
            }
        }
        return;
    }

    Unit* const victim = bot->GetVictim();
    bool const protectedVictim = AttackersValue::PlayerLedCharmedAlly(victim, bot);
    if (protectedVictim || (victim && victim->IsPlayer() && AttackersValue::CharmedAllyShouldStopAttack(victim, bot, true)))
        bot->AttackStop();

    bool const playerLed = PlayerLedCharmProtection();
    bool const hasSweeping = bot->HasAura(12292u) || HasAura("sweeping strikes", bot);
    bool const hasBladeFlurry = bot->HasAura(13877u) || HasAura("blade flurry", bot);
    if (hasSweeping || hasBladeFlurry)
    {
        if (HeldRunTargetNear(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), 10.0f))
        {
            if (hasSweeping)
                RemoveAura("sweeping strikes");
            if (hasBladeFlurry)
                RemoveAura("blade flurry");
        }
        bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield || playerLed;
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
        {
            if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                member->GetMapId() != bot->GetMapId() || (playerLed && member->FindMap() != bot->FindMap()))
                continue;
            ObjectGuid const charmer = member->GetCharmerGUID();
            Pet* const pet = playerLed ? member->GetPet() : nullptr;
            bool const petInReach = AttackersValue::PlayerLedCharmedAlly(pet, bot) &&
                bot->GetDistance(pet) <= ai::kCharmedAllyAreaYd;
            if (!petInReach && (charmer.IsEmpty() || charmer.IsPlayer()))
                continue;
            std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
                [member](std::uint32_t spellId) { return member->HasAura(spellId); });
            if (petInReach ||
                ai::CharmedAllyShouldCancelCleaveBuff(keyOn, breakBelowPct != 0, true, bot->GetDistance(member)))
            {
                if (hasSweeping)
                {
                    RemoveAura("sweeping strikes");
                    bot->RemoveAurasDueToSpell(12292u);
                }
                if (hasBladeFlurry)
                {
                    RemoveAura("blade flurry");
                    bot->RemoveAurasDueToSpell(13877u);
                }
                break;
            }
        }
    }

    for (CurrentSpellTypes const slot :
        {CURRENT_AUTOREPEAT_SPELL, CURRENT_MELEE_SPELL, CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
    {
        Spell* const spell = bot->GetCurrentSpell(slot);
        if (!spell || !spell->m_spellInfo)
            continue;
        ObjectGuid const targetGuid = spell->m_targets.GetUnitTargetGUID();
        bool const melee = slot == CURRENT_MELEE_SPELL;
        bool const repeat = slot == CURRENT_AUTOREPEAT_SPELL;
        bool stop = protectedVictim && (melee || (repeat && targetGuid.IsEmpty()));
        if (playerLed && !stop)
            stop = ai::PlayerLedCharmBlocksRunningSpell(this, spell, melee || repeat);
        if (!playerLed && targetGuid.IsPlayer())
        {
            if (Unit* const target = ObjectAccessor::GetUnit(*bot, targetGuid))
            {
                bool const autoAttack = slot == CURRENT_AUTOREPEAT_SPELL;
                bool const harmful = slot == CURRENT_AUTOREPEAT_SPELL || slot == CURRENT_MELEE_SPELL ||
                    TortoiseBots::spelltarget::TargetsEnemy(spell->m_spellInfo->Id, spell->m_spellInfo->IsPositive());
                stop = AttackersValue::CharmedAllyShouldStopAttack(target, bot, autoAttack, harmful);
            }
        }
        if (!playerLed && !stop && slot == CURRENT_AUTOREPEAT_SPELL && spell->m_spellInfo->IsAutoRepeatRangedSpell())
        {
            for (Player* member : LiveGroupMembers(bot->GetGroup()))
            {
                if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                    member->GetMapId() != bot->GetMapId())
                    continue;
                ObjectGuid const charmer = member->GetCharmerGUID();
                if (charmer.IsEmpty() || charmer.IsPlayer())
                    continue;
                std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
                    [member](std::uint32_t spellId) { return member->HasAura(spellId); });
                if (!breakBelowPct || !member->GetMaxHealth())
                    continue;
                std::uint32_t const healthPct = static_cast<std::uint32_t>(
                    static_cast<std::uint64_t>(member->GetHealth()) * 100u / member->GetMaxHealth());
                std::uint32_t const expected = AttackersValue::CharmedAllyExpectedAttackerCount(member, bot);
                std::uint32_t const pending = AttackersValue::CharmedAllyPendingDamagePct(member, bot);
                bool const inSoleBand = healthPct < ai::CharmedAllySoleAttackerBelowPct(breakBelowPct, expected, pending);
                bool const soleOpen = inSoleBand && AttackersValue::CharmedAllyDamageBreakOpen(member, bot);
                if (ai::CharmedAllyShouldCancelMismatchedRepeat(soleOpen, true, targetGuid == member->GetGUID()))
                {
                    stop = true;
                    break;
                }
            }
        }
        bool atTarget = false;
        float radius = 0.0f;
        if (!playerLed && !stop && ai::EnemyAreaOf(spell->m_spellInfo, atTarget, radius) && radius > 0.0f)
        {
            float x = bot->GetPositionX();
            float y = bot->GetPositionY();
            float z = bot->GetPositionZ();
            uint32 mapId = bot->GetMapId();
            if (atTarget)
            {
                if (spell->m_targets.HasDst())
                {
                    auto const* dst = spell->m_targets.GetDstPos();
                    x = dst->GetPositionX();
                    y = dst->GetPositionY();
                    z = dst->GetPositionZ();
                }
                else if (!targetGuid.IsEmpty())
                {
                    if (Unit* const target = ObjectAccessor::GetUnit(*bot, targetGuid))
                    {
                        x = target->GetPositionX();
                        y = target->GetPositionY();
                        z = target->GetPositionZ();
                        mapId = target->GetMapId();
                    }
                }
            }
            bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield;
            for (Player* member : LiveGroupMembers(bot->GetGroup()))
            {
                if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
                    member->GetMapId() != mapId)
                    continue;
                ObjectGuid const charmer = member->GetCharmerGUID();
                if (charmer.IsEmpty() || charmer.IsPlayer())
                    continue;
                std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
                    [member](std::uint32_t spellId) { return member->HasAura(spellId); });
                if (ai::CharmedAllyRunningAreaReaches(keyOn, breakBelowPct != 0,
                        member->GetExactDist2d(x, y), member->GetPositionZ() - z, radius, member->GetCombatReach()))
                {
                    stop = true;
                    break;
                }
            }
        }
        if (stop)
        {
            ai::LogCastCancel(this, "charm_hold", slot);
            bot->InterruptSpell(slot);
        }
    }
}

size_t PlayerbotAI::DropQueuedMovementOrders()
{
    deferredFollow.reset();
    size_t const dropped = TortoiseBots::DropQueuedMovementOrders(chatCommands,
        [](ChatCommandHolder& holder) { return holder.GetCommand(); });
    // HandleCommands may already have turned a queued order into a pending
    // trigger that the engine has not processed yet: clear that too.
    if (aiObjectContext)
    {
        size_t count = 0;
        char const* const* orders = TortoiseBots::MovementChatOrders(count);
        for (size_t i = 0; i < count; ++i)
            if (Trigger* trigger = aiObjectContext->GetTrigger(orders[i]))
                trigger->Reset();
    }
    return dropped;
}

void PlayerbotAI::EndStayForOrder()
{
    // A flee parks the bot in passive follow; an order that sends it at a
    // target is the owner calling it back into the fight, so the passive
    // hold ends here too. Dropped first: "passive" counts as a movement
    // mode for the check below, and a fleeing bot given no mode back would
    // otherwise keep it through the fight (the PassiveMultiplier vetoes its
    // whole rotation) and stand wherever the fight ends afterwards.
    ChangeStrategy("-passive", BotState::BOT_STATE_NON_COMBAT);
    ChangeStrategy("-passive", BotState::BOT_STATE_COMBAT);
    // Stay is kept in all three engines by the central movement setter;
    // remove its reaction copy as well or it can survive the order and be
    // mistaken for an active hold during the next transition.
    ChangeStrategy("-stay", BotState::BOT_STATE_REACTION);
    ChangeStrategy("-stay", BotState::BOT_STATE_NON_COMBAT);
    // The broken stay was the bot's only movement mode: give it the default
    // back or it stands wherever the fight ends until the player whispers
    // "follow". Added directly rather than through SetMovementStrategy, which
    // would drop the "pull hold" marker the pull release still reads.
    if (!HasActiveMovementStrategy())
    {
        std::string const movement = "+" + GetDefaultMovementStrategy();
        ChangeStrategy(movement, BotState::BOT_STATE_REACTION);
        ChangeStrategy(movement, BotState::BOT_STATE_NON_COMBAT);
    }
    ChangeStrategy("-stay,-follow", BotState::BOT_STATE_COMBAT);
}

void PlayerbotAI::RestoreRunHoldMovement(std::string const& replaced)
{
    if (HasActiveMovementStrategy())
        return;
    SetMovementStrategy(replaced.empty() ? GetDefaultMovementStrategy() : replaced);
}

void PlayerbotAI::LiftRunHold(bool restoreDefault)
{
    runHoldActive_ = false;
    // The run's hold is a stay like any other in the engines; its position
    // entry is left alone (the run re-issues the hold it lifted, the lead's
    // own stand is re-applied at the spot it stands on). A pull's anchor
    // hold owns its stay and releases it itself, so it is not touched here.
    if (aiObjectContext)
    {
        PositionMap& positions = aiObjectContext->GetValue<PositionMap&>("position")->Get();
        auto const hold = positions.find("pull hold");
        if (hold != positions.end() && hold->second.isSet())
            return;
    }
    ChangeStrategy("-stay", BotState::BOT_STATE_REACTION);
    ChangeStrategy("-stay", BotState::BOT_STATE_NON_COMBAT);
    ChangeStrategy("-stay,-follow", BotState::BOT_STATE_COMBAT);
    if (restoreDefault)
        RestoreRunHoldMovement(std::string());
}

void PlayerbotAI::NoteActionTextAsked()
{
    // A new ask of a bot that writes nothing right now: what its engines still hold is from an old group or an old ask
    // (an engine that has not run since never dropped it itself).
    if (!ActionTextAsked() && sPlayerbotAIConfig.logInGroupOnly && !bot->GetGroup())
        for (uint8 i = 0; i < (uint8)BotState::BOT_STATE_ALL; i++)
            if (engines[i])
                engines[i]->ClearLastAction();
    actionTextAsked = true;
    actionTextAskedMs = WorldTimer::getMSTime();
}

bool PlayerbotAI::ActionTextAsked() const
{
    return ai::ActionTextAskedRecently(actionTextAsked, actionTextAskedMs, WorldTimer::getMSTime());
}

std::string PlayerbotAI::HandleRemoteCommand(std::string command)
{
    if (command == "state")
    {
        switch (currentState)
        {
        case BotState::BOT_STATE_COMBAT:
            return "combat";
        case BotState::BOT_STATE_DEAD:
            return "dead";
        case BotState::BOT_STATE_NON_COMBAT:
            return "non-combat";
        default:
            return "unknown";
        }
    }
    else if (command == "position")
    {
        std::ostringstream out; out << bot->GetPositionX() << " " << bot->GetPositionY() << " " << bot->GetPositionZ() << " " << bot->GetMapId() << " " << bot->GetOrientation();
        uint32 area = sServerFacade.GetAreaId(bot);
        if (const AreaTableEntry* areaEntry = sAreaTableStore.LookupEntry(area))
        {
            if (AreaTableEntry const* zoneEntry = areaEntry->ParentAreaID ? sAreaTableStore.LookupEntry(areaEntry->ParentAreaID) : areaEntry)
            {
                char const* zoneName = zoneEntry->AreaName[LOCALE_enUS];
                out << " |" << (zoneName ? zoneName : "") << "|";
            }
        }
        return out.str();
    }
    else if (command == "tpos")
    {
        Unit* target = *GetAiObjectContext()->GetValue<Unit*>("current target");
        if (!target) {
            return "";
        }

        std::ostringstream out; out << target->GetPositionX() << " " << target->GetPositionY() << " " << target->GetPositionZ() << " " << target->GetMapId() << " " << target->GetOrientation();
        return out.str();
    }
    else if (command == "target")
    {
        Unit* target = *GetAiObjectContext()->GetValue<Unit*>("current target");
        if (!target) {
            return "";
        }

        return target->GetName();
    }
    else if (command == "hp")
    {
        int pct = (int)((static_cast<float> (bot->GetHealth()) / bot->GetMaxHealth()) * 100);
        std::ostringstream out; out << pct << "%";

        Unit* target = *GetAiObjectContext()->GetValue<Unit*>("current target");
        if (!target) {
            return out.str();
        }

        pct = (int)((static_cast<float> (target->GetHealth()) / target->GetMaxHealth()) * 100);
        out << " / " << pct << "%";
        return out.str();
    }
    else if (command == "combat")
    {
        std::ostringstream out;

        bool unitFlagInCombat = bot->HasUnitFlag(UNIT_FLAG_IN_COMBAT);
        out << "UNIT_FLAG_IN_COMBAT: " << (unitFlagInCombat ? "SET" : "clear");

        out << ", IsInCombat(): " << (bot->IsInCombat() ? "true" : "false");

        out << ", CMaNGOS attackers: " << bot->getAttackers().size();

        Unit* victim = bot->GetVictim();
        out << ", victim: " << (victim ? victim->GetName() : "none");

        out << " | BotAI: current target: ";
        Unit* aiTarget = *GetAiObjectContext()->GetValue<Unit*>("current target");
        if (aiTarget)
        {
            out << aiTarget->GetName() << " (" << aiTarget->GetGUID().GetCounter() << ")";
            bool isInvalid = GetAiObjectContext()->GetValue<bool>("invalid target", "current target")->Get();
            out << ", invalid: " << (isInvalid ? "YES" : "no");
        }
        else
        {
            out << "none";
        }

        bool hasAttackers = GetAiObjectContext()->GetValue<bool>("has attackers")->Get();
        out << ", has attackers: " << (hasAttackers ? "true" : "false");

        out << " | Selection: " << bot->GetTarget().GetCounter();

        return out.str();
    }
    else if (command == "strategy")
    {
        return currentEngine->ListStrategies();
    }
    else if (command == "action")
    {
        NoteActionTextAsked();
        return currentEngine->GetLastAction();
    }
    else if (command == "values")
    {
        return GetAiObjectContext()->FormatValues();
    }
    else if (command == "travel")
    {
        std::ostringstream out;

        TravelTarget* target = GetAiObjectContext()->GetValue<TravelTarget*>("travel target")->Get();

        if (target->GetGroupmember() && target->GetGroupmember().GetPlayer())
            out << target->GetGroupmember().GetPlayer()->GetName() << "'s ";

        if (target->GetDestination()) {
            out << "Target: " << target->GetDestination()->GetTitle();
        }

        if (target->GetStatus() != TravelStatus::TRAVEL_STATUS_NONE)
        {
            out << "\nStatus: ";
            if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_READY)
                out << "ready";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
                out << "preparing";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_TRAVEL)
                out << (target->IsForced() ? "forced traveling" : "traveling");
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_WORK)
                out << "working";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_COOLDOWN)
                out << "cooldown";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_EXPIRED)
                out << "expired";

            if (target->GetStatus() != TravelStatus::TRAVEL_STATUS_EXPIRED)
                out << " [for " << (target->GetTimeLeft() / 1000) << "s]";

            if (target->GetRetryCount(true) || target->GetRetryCount(false))
                out << "(retry " << target->GetRetryCount(true) << "/" << target->GetRetryCount(false) << ")";
        }

        return out.str();
    }
    else if (command == "traveldetail")
    {
        std::ostringstream out;

        TravelTarget* target = GetAiObjectContext()->GetValue<TravelTarget*>("travel target")->Get();

        if (target->GetGroupmember() && target->GetGroupmember().GetPlayer())
            out << target->GetGroupmember().GetPlayer()->GetName() << "'s ";

        if (target->GetDestination()) {
            out << target->GetDestination()->GetShortName() << " travel target";

            out << "\nTarget: " << target->GetDestination()->GetTitle();

            out << "\nDistance " << round(target->GetDestination()->DistanceTo(bot)) << "y";

            if (*target->getPosition())
            {
                out << "\nLocation: " << target->getPosition()->GetAreaName();
                out << " (" << round(target->getPosition()->distance(bot)) << "y)";
            }
        }

        if (target->GetStatus() != TravelStatus::TRAVEL_STATUS_NONE)
        {
            out << "\nStatus: ";
            if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_READY)
                out << "ready";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
                out << "preparing";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_TRAVEL)
                out << (target->IsForced() ? "forced traveling" : "traveling");
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_WORK)
                out << "working";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_COOLDOWN)
                out << "cooldown";
            else if (target->GetStatus() == TravelStatus::TRAVEL_STATUS_EXPIRED)
                out << "expired";

            if (target->GetStatus() != TravelStatus::TRAVEL_STATUS_EXPIRED)
                out << " [for " << (target->GetTimeLeft() / 1000) << "s]";

            if (target->GetRetryCount(true) || target->GetRetryCount(false))
                out << "(retry " << target->GetRetryCount(true) << "/" << target->GetRetryCount(false) << ")";

            if (target->GetConditions().size())
            {
                out << "\nConditions: ";

                for (auto& condition : target->GetConditions())
                {
                    AiObjectContext* context = GetAiObjectContext();
                    out << condition;
                    if (AI_VALUE(bool, condition))
                        out << " (true)";
                    else
                        out << " (false)";

                    if (condition != target->GetConditions().back())
                        out << ", ";
                }
            }
        }

        return out.str();
    }
    else if (command.find("budget") == 0)
    {
        std::string sub;

        if (command.size() > 7)
            sub = command.substr(7);

        std::ostringstream out;

        AiObjectContext* context = GetAiObjectContext();

        if (sub.empty())
        {
            out << "Current money: " << ChatHelper::formatMoney(bot->GetMoney()) << " free to use:" << ChatHelper::formatMoney(AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::anything)) << "\n";
            out << "Purpose: Needed | Available\n";
        }

        for (uint32 i = 1; i < (uint32)NeedMoneyFor::anything; i++)
        {
            NeedMoneyFor needMoneyFor = NeedMoneyFor(i);

            std::unordered_map<NeedMoneyFor, std::string> needStrMap =
            { { NeedMoneyFor::none, "nothing"},
              { NeedMoneyFor::repair, "repair"},
              { NeedMoneyFor::ammo, "ammo"},
              { NeedMoneyFor::spells, "spells"},
              { NeedMoneyFor::travel, "travel"},
              { NeedMoneyFor::consumables, "consumables"},
              { NeedMoneyFor::gear, "gear"},
              { NeedMoneyFor::guild, "guild"},
              { NeedMoneyFor::tradeskill, "tradeskill"},
              { NeedMoneyFor::skilltraining, "skilltraining"},
              { NeedMoneyFor::ah, "ah"},
              { NeedMoneyFor::mount, "mount"},
              { NeedMoneyFor::anything, "anything"}};

            if (!sub.empty() && needStrMap.at(needMoneyFor).find(sub) == std::string::npos)
                continue;

            out <<  needStrMap.at(needMoneyFor);

            out << ": " << ChatHelper::formatMoney(AI_VALUE2(uint32, "money needed for", i)) << " | " << ChatHelper::formatMoney(AI_VALUE2(uint32, "free money for", i));

            if (i != (uint32)NeedMoneyFor::mount)
                out << "\n";
        }

        return out.str();
    }
    std::ostringstream out; out << "invalid command: " << command;
    return out.str();
}

bool PlayerbotAI::HasSkill(SkillType skill)
{
    return bot->HasSkill(skill) && bot->GetSkillValue(skill) > 0;
}

float PlayerbotAI::GetRange(std::string type)
{
    float val = 0;

    if (type == "follow" && bot->GetGroup() && bot->GetGroup()->isRaidGroup())
        type = "followraid";

    // In dungeons and raids the follow leash stays tight (raid distance)
    // so bots trail the master instead of cutting corners into side packs.
    if (type == "follow" && bot->FindMap() && (bot->FindMap()->IsDungeon() || bot->FindMap()->IsRaid()))
        type = "followraid";

    if (aiObjectContext) val = aiObjectContext->GetValue<float>("range", type)->Get();
    if (abs(val) >= 0.1f) return val;

    if (type == "spell") return sPlayerbotAIConfig.spellDistance;
    if (type == "shoot") return sPlayerbotAIConfig.shootDistance;
    if (type == "flee") return sPlayerbotAIConfig.fleeDistance;
    if (type == "heal") return sPlayerbotAIConfig.healDistance;
    if (type == "follow") return sPlayerbotAIConfig.followDistance;
    if (type == "guard") return sPlayerbotAIConfig.sightDistance;
    if (type == "followraid") return sPlayerbotAIConfig.raidFollowDistance;
    if (type == "wandermin") return sPlayerbotAIConfig.wanderMinDistance;
    if (type == "wandermax") return sPlayerbotAIConfig.wanderMaxDistance;
    if (type == "attack") return 0;
    return 0;
}

//Copy from reputation GetFactionReaction
ReputationRank PlayerbotAI::GetFactionReaction(FactionTemplateEntry const* thisTemplate, FactionTemplateEntry const* otherTemplate)
{
    return FactionReactionCompat(thisTemplate, otherTemplate);
}

bool PlayerbotAI::AddAura(Unit* unit, uint32 spellId)
{
    // Debug marker summons fail once the core summon cap is reached.
    if (!unit)
        return false;
    // number or [name] Shift-click form |color|Hspell:spell_id|h[name]|h|r or Htalent form

    SpellInfo const* core = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!core)
        return false;

    uint32 effMask = 0;
    for (SpellEffectInfo const& effect : core->GetEffects())
    {
        if (effect.EffectIndex >= MAX_EFFECT_INDEX)
            continue;
        if (effect.IsAreaAuraEffect() || effect.Effect == SPELL_EFFECT_APPLY_AURA || effect.Effect == SPELL_EFFECT_PERSISTENT_AREA_AURA)
            effMask |= 1u << effect.EffectIndex;
    }

    if (!effMask)
        return false;

    return unit->AddAura(core, effMask, unit) != nullptr;
}

std::list<Unit*> PlayerbotAI::GetAllHostileUnitsAroundWO(WorldObject* wo, float distanceAround)
{
    std::list<Unit*> hostileUnits;
    // Search around the world object `wo` (e.g. a lootable corpse) but judge hostility from
    // the BOT's perspective. The 2-arg ctor used the object itself as the friendly-reference,
    // so for a creature corpse it asked "is the dead mob friendly to u?" (flagging neutral
    // critters and even friendly guards as hostile), and for a non-Unit object (GameObject)
    // it set the reference to nullptr and crashed. Passing `bot` fixes both.
    MaNGOS::AnyUnfriendlyUnitInObjectRangeCheck u_check(wo, bot, distanceAround);
    Trinity::UnitListSearcher<MaNGOS::AnyUnfriendlyUnitInObjectRangeCheck> searcher(wo, hostileUnits, u_check);
    Cell::VisitAllObjects(wo, searcher, distanceAround);

    // AnyUnfriendlyUnitInObjectRangeCheck uses !IsFriendlyTo (reaction < REP_FRIENDLY), which
    // includes neutral critters and wolves. Strip them out — only units the bot is truly hostile
    // to (reaction <= REP_HOSTILE) are real threats that should block looting.
    hostileUnits.remove_if([this](Unit* u) { return !bot->IsHostileTo(u); });

    return hostileUnits;
}

std::list<Unit*> PlayerbotAI::GetAllHostileNPCNonPetUnitsAroundWO(WorldObject* wo, float distanceAround)
{
    std::list<Unit*> hostileUnitsNonPlayers;
    for (auto hostileUnit : GetAllHostileUnitsAroundWO(wo, distanceAround))
    {
        if (!hostileUnit->IsPlayer() && !hostileUnit->IsCorpse())
        {
            if (hostileUnit->IsCreature())
            {
                Creature* creature = GetCreature(hostileUnit->GetGUID());
                if (!creature || (creature && creature->IsPet()))
                {
                    continue;
                }
            }

            hostileUnitsNonPlayers.push_back(hostileUnit);
        }
    }

    return hostileUnitsNonPlayers;
}

bool PlayerbotAI::ReturnHeld()
{
    return ai::ReturnHoldOn((uint32)aiObjectContext->GetValue<int32>("manual int", "return hold until ms")->Get(),
        WorldTimer::getMSTime());
}

PlayerbotAI::MovePurpose PlayerbotAI::CurrentReclaimWalkPurpose()
{
    if (!partyReclaimHold_.Started() || bot->movespline->Finalized())
        return MovePurpose::Ordinary;
    G3D::Vector3 const end = bot->movespline->FinalDestination();
    if (reclaimBreath_.OwnsSwim(end.x, end.y, end.z))
        return MovePurpose::Breath;
    uint32 const splineId = bot->movespline->GetId();
    if (reclaimMagmaWalk_.Owns(splineId, true))
        return MovePurpose::Hazard;
    if (partyRaiseSpline_ && bot->movespline->GetId() == partyRaiseSpline_)
        return MovePurpose::PartyRaise;
    auto const* avoid = dynamic_cast<AvoidAoeAction*>(aiObjectContext->GetAction("avoid aoe"));
    return avoid && avoid->OwnsHazardWalk() ? MovePurpose::Hazard : MovePurpose::Ordinary;
}

bool PlayerbotAI::CanSurfaceForBreath()
{
    bool const reclaimHeld = PartyReclaimHeld();
    return CanMove(!reclaimHeld, MovePurpose::Breath) &&
        !(reclaimHeld && reclaimMagmaWalk_.Owns(bot->movespline->GetId(), !bot->movespline->Finalized()));
}

bool PlayerbotAI::CanMove(bool ignoreReturnHold, MovePurpose purpose)
{
    if ((purpose == MovePurpose::Ordinary || purpose == MovePurpose::PartyRaise) &&
        healerReturn_ && healerReturn_->deaths >= 2 && !PartyRaiseCanCome())
        return false;
    if (!ignoreReturnHold && PartyReclaimHeld() && purpose != MovePurpose::Hazard && purpose != MovePurpose::Breath &&
        !(purpose == MovePurpose::PartyRaise && !reclaimBreath_.surfaceSinceMs && PartyRaiseOwnsWalk()))
        return false;

    // No follow, walk, chase or pull while the run brings the bot back: it fights from where it stands. The mark is
    // only written with the revive hold key on (Commander's SyncReturnHolds), so the lookup itself waits for it.
    if (!ignoreReturnHold && sPlayerbotAIConfig.dungeonReviveHoldYd > 0.0f && ReturnHeld())
    {
        return false;
    }
    if (sServerFacade.IsFrozen(bot))
    {
        return false;
    }
    if (sServerFacade.IsInRoots(bot))
    {
        return false;
    }
    if (sServerFacade.IsFeared(bot))
    {
        return false;
    }
    if (sServerFacade.IsCharmed(bot))
    {
        return false;
    }
    if (bot->HasUnitState(UNIT_STATE_STUNNED))
    {
        return false;
    }
    if (bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION))
    {
        return false;
    }
    if (bot->IsPolymorphed())
    {
        return false;
    }
    if (bot->IsInFlight())
    {
        return false;
    }
    if (sServerFacade.UnitIsDead(bot) && !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))
    {
        return false;
    }
    if (bot->IsBeingTeleported())
    {
        return false;
    }
    if (bot->HasUnitState(UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL))
    {
        return false;
    }
    if (IsJumping())
    {
        return false;
    }
    if (bot->IsFalling())
    {
        return false;
    }

    MotionMaster& mm = *bot->GetMotionMaster();
    MovementGeneratorType currentMotion = mm.GetCurrentMovementGeneratorType();

#ifdef CMANGOS
    if (currentMotion == FLIGHT_MOTION_TYPE)
    {
        return false;
    }
#endif
#ifdef MANGOS
    if (currentMotion == FLIGHT_MOTION_TYPE)
    {
        return false;
    }
#endif
    return true;
}

bool PlayerbotAI::StopForObjectCast()
{
    if (!sServerFacade.isMoving(bot) && bot->movespline->Finalized())
        return false;
    StopMoving();
    return true;
}

bool PlayerbotAI::RunFollowSplineRunning() const
{
    return bot && aiObjectContext && bot->movespline && bot->movespline->Initialized() &&
        !bot->movespline->Finalized() && bot->movespline->GetId() != 0 &&
        aiObjectContext->GetValue<LastMovement&>("last movement")->Get().runFollowSplineId == bot->movespline->GetId();
}

void PlayerbotAI::StopMoving(bool checkGround)
{
    if (bot->IsInFlight())
        return;

    if (bot->IsBeingTeleportedFar())
        return;

    if (checkGround && ai::BrakePlayerGroundWalk(this, false))
        return;

    if (checkGround)
        ai::StopPlayerGroundWalk(this);
    else
        bot->StopMoving();
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType())
    {
        bot->GetMotionMaster()->Clear();
        bot->GetMotionMaster()->Clear(MOTION_SLOT_DEFAULT);
        bot->GetMotionMaster()->MoveIdle();
        if (checkGround)
            ai::RestorePlayerGroundWalk(this);
    }
}

bool PlayerbotAI::IsInRealGuild()
{
    if (!bot->GetGuildId())
        return false;

    Guild* guild = sGuildMgr->GetGuildById(bot->GetGuildId());
    if (!guild)
        return false;

    uint32 leaderAccount = sCharacterCache->GetCharacterAccountIdByGuid(guild->GetLeaderGUID());
    if (!leaderAccount)
        return false;

    return !sPlayerbotAIConfig.IsInRandomAccountList(leaderAccount);
}

bool PlayerbotAI::PlayAttackEmote(float chanceMultiplier)
{
    auto group = bot->GetGroup();
    if (group) chanceMultiplier /= (group->GetMembersCount() - 1);
    if ((float)urand(0, 10000) * chanceMultiplier < sPlayerbotAIConfig.attackEmoteChance * 10000.0f && bot->IsInCombat())
    {
        std::vector<uint32> sounds;
        sounds.push_back(TEXT_EMOTE_OPENFIRE);
        sounds.push_back(305);
        sounds.push_back(307);
        PlaySound(sounds[urand(0, sounds.size() - 1)]);
        return true;
    }

    return false;
}

void PlayerbotAI::QueuePacket(WorldPacket& pkt)
{
    bot->GetSession()->QueuePacket(WorldPacket(pkt));
}

namespace
{
char const* PartyRaiseSpellFor(Player* player)
{
    if (!player)
        return nullptr;
    switch (player->GetClass())
    {
        case CLASS_PRIEST: return "resurrection";
        case CLASS_PALADIN: return "redemption";
        case CLASS_SHAMAN: return "ancestral spirit";
        case CLASS_DRUID: return "revive";
        default: return nullptr;
    }
}

}

TortoiseBots::partyraise::RaiseScope PlayerbotAI::PlayerPartyRaiseScope() const
{
    if (!bot || !bot->IsInWorld())
        return TortoiseBots::partyraise::RaiseScope::None;
    Player* const master = GetLiveMaster();
    bool const realPlayerMaster = master && master->IsInWorld() && master->GetSession() &&
        HasNetworkTransportCompat(master->GetSession());
    bool const masterInGroup = realPlayerMaster && bot->GetGroup() && bot->GetGroup()->IsMember(master->GetGUID());
    Map* const map = bot->FindMap();
    if (!map)
        return TortoiseBots::partyraise::RaiseScope::None;
    bool const inBattleground = bot->InBattleground();
    bool const inLiveRun = TortoiseBots::run::BotInLiveRun(bot);
    bool const inRaid = map->IsRaid();
    bool const inFiveManDungeon = map->IsDungeon() && !map->IsRaid();
    return TortoiseBots::partyraise::RaiseScopeFor(realPlayerMaster, masterInGroup, inFiveManDungeon,
        inRaid, inBattleground, inLiveRun);
}

bool PlayerbotAI::InPlayerLedDungeon() const
{
    return PlayerPartyRaiseScope() == TortoiseBots::partyraise::RaiseScope::Dungeon;
}

bool PlayerbotAI::PlayerLedCharmProtection() const
{
    Group* const group = bot ? bot->GetGroup() : nullptr;
    if (!group || bot->duel || !bot->IsInWorld() || bot->InBattleground() || bot->GetCharmerGUID().IsPlayer())
        return false;
    Map* const map = bot->FindMap();
    auto const readParty = [&]
    {
        ai::PlayerLedCharmParty party;
        ObjectGuid const leaderGuid = group->GetLeaderGUID();
        Player* const leader = ObjectAccessor::FindPlayer(leaderGuid);
        Map* const leaderMap = leader && leader->IsInWorld() ? leader->FindMap() : nullptr;
        bool const leaderOutside = leaderMap && !leaderMap->Instanceable() &&
            HasNetworkTransportCompat(leader->GetSession());
        auto const& manager = TortoiseBots::BotMgr::Instance();
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member->IsInWorld() || member->FindMap() != map)
                continue;
            // Casts in flight and pet holds also need the party-wide damage-break exception.
            if (member->IsAlive() && member->GetCharmerGUID().IsCreatureOrVehicle() &&
                ai::HeldCharmBreakBelowPct([member](std::uint32_t spellId) { return member->HasAura(spellId); }) != 0)
            {
                party.damageBreakCharm = true;
                return party;
            }
            party.playerInCopy = party.playerInCopy || HasNetworkTransportCompat(member->GetSession());
            if (leaderOutside && !party.playerInCopy && !party.leaderReturning)
                party.leaderReturning = manager.HoldsDungeonExit(member, leaderGuid);
        }
        if (leaderOutside && !party.playerInCopy && !party.leaderReturning)
            party.leaderReturning = static_cast<bool>(manager.DungeonReleaseCopy(leader, map));
        return party;
    };
    return ai::PlayerLedCharmProtectionFor(map && map->IsNonRaidDungeon(), readParty, [&]
    {
        return !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty();
    });
}

bool PlayerbotAI::InPlayerLedOutdoors() const
{
    return PlayerPartyRaiseScope() == TortoiseBots::partyraise::RaiseScope::Outdoors;
}

bool PlayerbotAI::PartyRaiseCanRaise() const
{
    if (!bot || bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION))
        return false;
    char const* const name = PartyRaiseSpellFor(bot);
    return name && HasSpell(name);
}

WorldObject* PlayerbotAI::PartyRaiseBody(Unit* target) const
{
    if (Player* const member = target ? target->ToPlayer() : nullptr;
        member && member->HasPlayerFlag(PLAYER_FLAGS_GHOST) && InPlayerLedDungeon())
        return nullptr;
    return target && target->IsInWorld() && target->FindMap() == bot->FindMap() ? target : nullptr;
}

bool PlayerbotAI::PartyRaiseManaShort(Unit* target) const
{
    if (!bot || !PartyRaiseBody(target))
        return false;
    if (!InPlayerLedDungeon() && !InPlayerLedOutdoors())
        return false;
    if (bot->IsInCombat() || !PartyRaiseCanRaise())
        return false;
    char const* const name = PartyRaiseSpellFor(bot);
    if (!name || !aiObjectContext)
        return false;
    uint32 const spellId = aiObjectContext->GetValue<uint32>("spell id", name)->Get();
    SpellInfo const* const info = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
    if (!info)
        return false;
    uint32 const cost = TbSpellHelpers::PowerCost(info, bot);
    return TortoiseBots::partyraise::RaiseManaShort(int(bot->GetPower(POWER_MANA)), int(cost));
}

bool PlayerbotAI::PartyRaiseManaHoldActive(Unit* target)
{
    return raiseManaHold_.Active(PartyRaiseManaShort(target), WorldTimer::getMSTime());
}

void PlayerbotAI::PartyRaiseManaHoldReset()
{
    raiseManaHold_.Reset();
}

void PlayerbotAI::PartyRaiseNoteBlocked(Unit* target, float rangeYd, std::vector<ObjectGuid> const& packs,
    bool stoppedWalk)
{
    if (!target)
        return;
    raiseBlocks_.Note(PartyRaiseDeathKey(target), WorldTimer::getMSTime(), rangeYd, packs,
        PartyRaiseScene(target, packs), stoppedWalk);
    if (partyRaiseWalkGoal_ == target->GetGUID())
        ClearPartyRaiseWalkGoal();
    // A refused way releases the claim at once, so a second healer can go. The others follow this one until then.
    if (target == PartyRaiseCompanyPlayer())
    {
        raiseCompanyBody_ = PartyRaiseDeathKey(target);
        raiseClaimLocation_ = std::make_pair(bot->GetMapId(), bot->GetInstanceId());
        raiseCompanyRefused_ = true;
    }
}

static ai::WalkRefusalRetry::Point RaiseRetryPoint(WorldObject const* object)
{
    return {object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()};
}

void PlayerbotAI::PartyRaiseNoteWalkRefused(Unit* target)
{
    if (!target || target->IsAlive() || !ai::GroundDropLeader(this, bot))
        return;
    WorldObject const* const body = PartyRaiseBody(target);
    if (!body)
        return;
    if (raiseWalkRefusals_.size() >= 64)
        raiseWalkRefusals_.clear();
    raiseWalkRefusals_[PartyRaiseDeathKey(target)] =
        {WorldTimer::getMSTime(), RaiseRetryPoint(bot), RaiseRetryPoint(body)};
    if (partyRaiseWalkGoal_ == target->GetGUID())
        ClearPartyRaiseWalkGoal();
    if (target == PartyRaiseCompanyPlayer())
    {
        raiseCompanyBody_ = PartyRaiseDeathKey(target);
        raiseClaimLocation_ = std::make_pair(bot->GetMapId(), bot->GetInstanceId());
        raiseCompanyRefused_ = true;
    }
}

bool PlayerbotAI::PartyRaiseWalkRetryHeld(Unit* target)
{
    if (raiseWalkRefusals_.empty() || !target || target->IsAlive() || !ai::GroundDropLeader(this, bot))
        return false;
    auto const refusal = raiseWalkRefusals_.find(PartyRaiseDeathKey(target));
    if (refusal == raiseWalkRefusals_.end())
        return false;
    WorldObject const* const body = PartyRaiseBody(target);
    if (body && !refusal->second.Due(WorldTimer::getMSTime(), RaiseRetryPoint(bot), RaiseRetryPoint(body)))
        return true;
    raiseWalkRefusals_.erase(refusal);
    return false;
}

bool PlayerbotAI::PartyRaiseDropMoving(Unit* target)
{
    return target && partyRaiseWalkGoal_ == target->GetGUID() && partyRaiseSpline_ &&
        !bot->movespline->Finalized() && bot->movespline->GetId() == partyRaiseSpline_ &&
        GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().gapDropSpline == partyRaiseSpline_;
}

TortoiseBots::partyraise::RaiseScene PlayerbotAI::PartyRaiseScene(Unit* target, std::vector<ObjectGuid> const& packs)
{
    TortoiseBots::partyraise::RaiseScene scene;
    if (WorldObject* const body = PartyRaiseBody(target))
        scene.body = { body->GetPositionX(), body->GetPositionY(), body->GetPositionZ() };
    if (Player* const master = GetLiveMaster())
        scene.player = { master->GetPositionX(), master->GetPositionY(), master->GetPositionZ() };
    for (ObjectGuid const& guid : packs)
    {
        TortoiseBots::partyraise::RaisePackSeen seen;
        if (Unit* const unit = GetUnit(guid))
            seen = { { unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ() }, unit->IsAlive(), unit->IsInCombat() };
        scene.packs.push_back(seen);
    }
    // A door that opens changes the scene, so a body behind it is read again soon.
    ai::PlayerDungeonHasShutDoor(this, bot, &scene.doors);
    return scene;
}

bool PlayerbotAI::PartyRaiseBlocked(Unit* target)
{
    WorldObject* const body = bot ? PartyRaiseBody(target) : nullptr;
    if (!body)
        return false;
    if (PartyRaiseWalkRetryHeld(target))
        return true;
    auto const scope = target == PartyRaiseCompanyPlayer() ? TortoiseBots::partyraise::RaiseScope::Dungeon
                                                           : TortoiseBots::partyraise::RaiseScope::None;
    uint32 const retryMs = TortoiseBots::partyraise::RaiseRetryMs(scope);
    auto seen = [this, body]() { return bot->IsWithinLOSInMap(body, LINEOFSIGHT_ALL_CHECKS); };
    return raiseBlocks_.Blocked(PartyRaiseDeathKey(target), WorldTimer::getMSTime(),
        [&](float rangeYd) { return bot->GetDistance(body) <= rangeYd && seen(); },
        [&](std::vector<ObjectGuid> const& packs) { return PartyRaiseScene(target, packs); },
        [&](float rangeYd, std::vector<ObjectGuid>& packs)
        {
            // Read only, no walk: the same way the reach action would walk.
            float const stopYd = seen() ? rangeYd : std::min(rangeYd, sPlayerbotAIConfig.contactDistance);
            std::size_t const searches = partyWays_.Left();
            ai::RaiseWalkLeg const way = ai::RaiseWalkLegFor(this, bot, target, stopYd, &packs,
                TortoiseBots::partyraise::kSearchesKeptForWalk);
            if (way.pending) // out of searches this tick: the next tick goes on; else a second later
                raiseBlocks_.ReadAgainSoon(PartyRaiseDeathKey(target), WorldTimer::getMSTime(),
                    way.deferred ? 0 : TortoiseBots::partyraise::kPendingReadMs, retryMs);
            if (!way.deferred || partyWays_.Left() < searches)
                raiseBlocks_.MarkRead(PartyRaiseDeathKey(target), WorldTimer::getMSTime());
            if (way.blocked && scope == TortoiseBots::partyraise::RaiseScope::Dungeon)
            {
                if (way.shutDoor)
                    PartyRaiseSayNoWayOnce(target, false, true);
                else
                    PartyRaiseSayEnemiesOnce(target, packs);
            }
            if (way.unreachable && scope == TortoiseBots::partyraise::RaiseScope::Dungeon)
                PartyRaiseSayNoWayOnce(target);
            return way.blocked || way.unreachable || way.pending;
        }, retryMs);
}

std::uint32_t PlayerbotAI::PartyRaiseUnreadMs(Unit* target)
{
    return target ? raiseBlocks_.UnreadMs(PartyRaiseDeathKey(target), WorldTimer::getMSTime()) : 0;
}

void PlayerbotAI::PartyRaiseNoteUnreachable(Unit* target)
{
    if (!target)
        return;
    if (raiseUnreachableUntilMs_.size() > 64)
        raiseUnreachableUntilMs_.clear();
    raiseUnreachableUntilMs_[uint64(target->GetGUID().GetCounter())] =
        WorldTimer::getMSTime() + TortoiseBots::partyraise::kUnreachableNoteMs;
}

void PlayerbotAI::PartyRaiseClearUnreachable(Unit* target)
{
    if (!target)
        return;
    raiseUnreachableUntilMs_.erase(uint64(target->GetGUID().GetCounter()));
}

bool PlayerbotAI::PartyRaiseUnreachable(Unit* target)
{
    if (!target)
        return false;
    uint64 const key = uint64(target->GetGUID().GetCounter());
    auto itr = raiseUnreachableUntilMs_.find(key);
    if (itr == raiseUnreachableUntilMs_.end())
        return false;
    if (!TortoiseBots::partyraise::RaiseSkipActive(WorldTimer::getMSTime(), itr->second))
    {
        raiseUnreachableUntilMs_.erase(itr);
        return false;
    }
    return true;
}

void PlayerbotAI::NotePartyRaiseMemberState(Player* member)
{
    if (!member)
        return;
    uint64 const key = uint64(member->GetGUID().GetCounter());
    if (member->IsAlive())
    {
        partyMemberDeadSinceMs_.erase(key);
        return;
    }
    if (partyMemberDeadSinceMs_.find(key) == partyMemberDeadSinceMs_.end())
    {
        uint32 const now = WorldTimer::getMSTime();
        partyMemberDeadSinceMs_[key] = now ? now : 1;
    }
}

TortoiseBots::partyraise::RaiseTargetKey PlayerbotAI::PartyRaiseDeathKey(Unit* target)
{
    if (!target)
        return TortoiseBots::partyraise::RaiseKeyFor(0, 0);
    uint64 const guid = uint64(target->GetGUID().GetCounter());
    auto itr = partyMemberDeadSinceMs_.find(guid);
    uint64 deathTime = 0;
    if (itr != partyMemberDeadSinceMs_.end())
        deathTime = itr->second;
    else
    {
        uint32 const now = WorldTimer::getMSTime();
        deathTime = now ? now : 1;
        partyMemberDeadSinceMs_[guid] = uint32(deathTime);
    }
    return TortoiseBots::partyraise::RaiseKeyFor(guid, deathTime);
}

void PlayerbotAI::PartyRaiseSayManaOnce(Unit* target)
{
    if (!target)
        return;
    TortoiseBots::partyraise::RaiseTargetKey const key = PartyRaiseDeathKey(target);
    if (!TortoiseBots::partyraise::RaiseLineFresh(raiseLinesSaid_, key, 1))
        return;
    if (Player* master = GetLiveMaster())
        TellPlayer(master, TortoiseBots::partyraise::RaiseManaLine(target->GetName()),
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
}

void PlayerbotAI::PartyRaiseSayEnemiesOnce(Unit* target, std::vector<ObjectGuid> const& packs)
{
    if (!target)
        return;
    TortoiseBots::partyraise::RaiseTargetKey const key = PartyRaiseDeathKey(target);
    std::string line = TortoiseBots::partyraise::RaiseEnemiesLine(target->GetName());
    if (target == PartyRaiseCompanyPlayer())
    {
        if (raiseEnemyLineDeath_ != key)
        {
            raiseEnemyLineDeath_ = key;
            raiseEnemyLinePlaces_.clear();
        }
        TortoiseBots::partyraise::RaiseSpot const here{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()};
        for (auto const& place : raiseEnemyLinePlaces_)
            if (!TortoiseBots::partyraise::RaiseSpotMoved(place, here))
                return;
        raiseEnemyLinePlaces_.push_back(here);
        Unit* nearest = nullptr;
        float distance = std::numeric_limits<float>::max();
        for (ObjectGuid const& guid : packs)
            if (Unit* const enemy = GetUnit(guid))
                if (float const yd = bot->GetExactDist(enemy); yd < distance)
                {
                    nearest = enemy;
                    distance = yd;
                }
        if (nearest)
            line = TortoiseBots::partyraise::RaiseBlockerLine(target->GetName(), nearest->GetName(),
                static_cast<unsigned>(std::lround(distance)));
    }
    else if (!TortoiseBots::partyraise::RaiseLineFresh(raiseLinesSaid_, key, 2))
        return;
    if (Player* master = GetLiveMaster())
    {
        Player* const reader = IsRealPlayer(target) ? target->ToPlayer() : nullptr;
        std::string_view advice;
        if (reader && InPlayerLedDungeon())
            advice = TortoiseBots::partyraise::kRaiseReleaseAdvice;
        TellPlayer(reader ? reader : master, line,
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false, false, advice);
    }
}

void PlayerbotAI::PartyRaiseSayNoWayOnce(Unit* target, bool stalled, bool shutDoor)
{
    if (!target)
        return;
    TortoiseBots::partyraise::RaiseTargetKey const key = PartyRaiseDeathKey(target);
    if (!TortoiseBots::partyraise::RaiseLineFresh(raiseLinesSaid_, key,
            shutDoor ? TortoiseBots::partyraise::kRaiseShutDoorSaid : TortoiseBots::partyraise::kRaiseNoWaySaid))
        return;
    if (Player* master = GetLiveMaster())
    {
        Player* const reader = IsRealPlayer(target) ? target->ToPlayer() : nullptr;
        std::string_view advice;
        if (reader && InPlayerLedDungeon())
            advice = TortoiseBots::partyraise::kRaiseReleaseAdvice;
        else if (reader && stalled)
            advice = TortoiseBots::partyraise::kRaiseStallAdvice;
        TellPlayer(reader ? reader : master,
            shutDoor ? TortoiseBots::partyraise::RaiseShutDoorLine(target->GetName())
                     : TortoiseBots::partyraise::RaiseNoWayLine(target->GetName(), stalled),
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false, false, advice);
    }
}

bool PlayerbotAI::PartyRaiseShouldSuppressFollow()
{
    uint32 const now = WorldTimer::getMSTime();
    auto pause = [this, now]()
    {
        return TortoiseBots::partyraise::RaiseFollowHold(raiseFollow_, raiseFollow_.key, now, false);
    };
    if (!bot || !bot->IsAlive() || bot->IsInCombat())
        return pause();
    bool const dungeon = InPlayerLedDungeon();
    if (!dungeon && !InPlayerLedOutdoors())
        return pause();
    if (!PartyRaiseCanRaise() || !aiObjectContext)
        return pause();
    Unit* const target = aiObjectContext->GetValue<Unit*>("party member to resurrect")->Get();
    if (!target)
    {
        raiseManaHold_.Reset();
        return pause();
    }
    TortoiseBots::partyraise::RaiseTargetKey const key = PartyRaiseDeathKey(target);
    if (PartyRaiseBlocked(target))
        return TortoiseBots::partyraise::RaiseFollowHold(raiseFollow_, key, now, false);
    bool const manaShort = PartyRaiseManaShort(target);
    if (!manaShort)
        raiseManaHold_.Reset();
    Unit* const followTarget = !manaShort && dungeon && HasStrategy("follow", GetState()) ?
        aiObjectContext->GetValue<Unit*>("follow target")->Get() : nullptr;
    if (followTarget && TortoiseBots::partyraise::RaiseWalkPaused(raiseFollow_, key, now))
        return false;
    WorldObject const* const body = partyRaiseWalkGoal_ == target->GetGUID() ? PartyRaiseBody(target) : nullptr;
    Spell const* const cast = body ? bot->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    bool const raising = cast && cast->m_spellInfo && cast->m_targets.GetUnitTargetGUID() == target->GetGUID() &&
        cast->m_spellInfo->Id == aiObjectContext->GetValue<uint32>("spell id", PartyRaiseSpellFor(bot))->Get();
    if (followTarget && (body ? raiseWalkProgress_.Stalled(now, bot->GetExactDist(body), raising) :
        ai::GroundFollowCatchUpNeeded(this, bot, followTarget)))
    {
        TortoiseBots::partyraise::RaiseFollowHold(raiseFollow_, key, now, false);
        EndPartyRaiseFollowHold();
        ClearPartyRaiseWalkGoal();
        ai::NoteFollowPlace(bot, followTarget, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            "follow-raise-stalled");
        return false;
    }
    bool const want = manaShort ? PartyRaiseManaHoldActive(target) : true;
    bool const capped = TortoiseBots::partyraise::RaiseFollowCapped(manaShort, PartyRaiseUnreachable(target));
    return TortoiseBots::partyraise::RaiseFollowHold(raiseFollow_, key, now, want, capped);
}

bool PlayerbotAI::PartyRaiserOnWay()
{
    if (!bot)
        return false;
    Group* const group = bot->GetGroup();
    if (!group)
        return false;
    auto raisesOn = [this](Player* healer)
    {
        if (!healer || !bot)
            return false;
        if (bot->IsResurrectRequestedBy(healer->GetGUID()))
            return true;
        if (!healer->IsNonMeleeSpellCast(false, false, true))
            return false;
        ObjectGuid const corpseGuid = bot->GetCorpse() ? bot->GetCorpse()->GetGUID() : ObjectGuid();
        for (int type = CURRENT_GENERIC_SPELL; type < CURRENT_MAX_SPELL; ++type)
        {
            Spell* const spell = healer->GetCurrentSpell(static_cast<CurrentSpellTypes>(type));
            if (!spell || !spell->m_spellInfo)
                continue;
            if (spell->m_targets.GetUnitTargetGUID() == bot->GetGUID())
                return true;
            if (!corpseGuid.IsEmpty() && spell->m_targets.GetCorpseTargetGUID() == corpseGuid)
                return true;
        }
        return false;
    };
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member)
            continue;
        uint64 const memberKey = uint64(member->GetGUID().GetCounter());
        bool const candidate = member != bot && member->IsAlive() && member->IsInWorld() &&
            member->GetMapId() == bot->GetMapId() && member->GetInstanceId() == bot->GetInstanceId();
        PlayerbotAI* const other = candidate ? PlayerbotAIStorage::Instance().GetAI(member) : nullptr;
        if (!other || (!other->InPlayerLedDungeon() && !other->InPlayerLedOutdoors()) || !other->PartyRaiseCanCome() ||
            !other->PartyRaiseCanRaise() || !other->GetAiObjectContext() || other->PartyReturnWaitMarked())
        {
            raiserApproachYd_.erase(memberKey);
            continue;
        }
        Unit* const target = other->GetAiObjectContext()->GetValue<Unit*>("party member to resurrect")->Get();
        bool const casts = raisesOn(member);
        if (target != bot || member->IsInCombat() || (!casts && other->PartyRaiseManaShort(target)))
        {
            raiserApproachYd_.erase(memberKey);
            continue;
        }
        float const dist = bot->GetDistance(member);
        auto const itr = raiserApproachYd_.find(memberKey);
        bool const closer = TortoiseBots::partyraise::RaiserApproaching(itr != raiserApproachYd_.end(),
            itr != raiserApproachYd_.end() ? itr->second : 0.0f, dist, casts);
        raiserApproachYd_[memberKey] = dist;
        if (closer)
            return true;
    }
    return false;
}

bool PlayerbotAI::PartyRaiseWalkPaused(Unit* target)
{
    return target && TortoiseBots::partyraise::RaiseWalkPaused(raiseFollow_, PartyRaiseDeathKey(target),
        WorldTimer::getMSTime());
}

bool PlayerbotAI::PartyRaiseOwnsWalk()
{
    if (!bot || !bot->IsAlive() || bot->IsInCombat() || (!InPlayerLedDungeon() && !InPlayerLedOutdoors()) ||
        !PartyRaiseCanCome() || !PartyRaiseCanRaise() || !aiObjectContext)
        return false;
    Unit* const target = aiObjectContext->GetValue<Unit*>("party member to resurrect")->Get();
    return target && !PartyRaiseWalkPaused(target);
}

void PlayerbotAI::StartPartyReclaimHold()
{
    if (TortoiseBots::partyghost::Applies(PlayerPartyRaiseScope()))
    {
        reclaimBreath_ = {};
        reclaimMagmaWalk_ = {};
        partyReclaimHold_.Start(WorldTimer::getMSTime());
        PartyReclaimHeld();
    }
}

void PlayerbotAI::NoteReclaimMagmaMove(uint32 splineBefore)
{
    if (PartyReclaimHeld())
        reclaimMagmaWalk_.Note(splineBefore, bot->movespline->GetId(), !bot->movespline->Finalized());
}

void PlayerbotAI::NoteLiquidEscape()
{
    if (!bot->movespline->Finalized())
        liquidEscapeSpline = bot->movespline->GetId();
}

bool PlayerbotAI::LiquidEscapeRunning()
{
    return !bot->movespline->Finalized() &&
        (liquidEscapeSpline == bot->movespline->GetId() || ai::ExitLatchBlocks(this, bot));
}

bool PlayerbotAI::PartyReclaimHeld()
{
    if (!partyReclaimHold_.Started())
        return false;
    Player* const player = GetLiveMaster();
    bool const playerAlive = player && player->IsAlive() && !player->HasPlayerFlag(PLAYER_FLAGS_GHOST);
    bool const playerNear = playerAlive && player->IsInWorld() && bot->FindMap() == player->FindMap() &&
        bot->IsWithinDist(player, TortoiseBots::partyghost::kReclaimHoldYd);
    return partyReclaimHold_.Update(WorldTimer::getMSTime(), PlayerPartyRaiseScope(),
        bot->IsAlive(), playerAlive, playerNear);
}

Player* PlayerbotAI::PartyRaiseCompanyPlayer()
{
    if (raiseClaimLocation_ &&
        (raiseClaimLocation_->first != bot->GetMapId() || raiseClaimLocation_->second != bot->GetInstanceId()))
    {
        raiseCompanyBody_ = {};
        raiseCompanyRefused_ = false;
        raiseClaimStall_.Reset();
        raiseClaimLocation_.reset();
    }

    Player* const player = GetLiveMaster();
    if (!player || !player->IsInWorld() || player->IsAlive() || player->HasPlayerFlag(PLAYER_FLAGS_GHOST) ||
        sServerFacade.getDeathState(player) != CORPSE || !InPlayerLedDungeon() ||
        player->GetMapId() != bot->GetMapId() || player->GetInstanceId() != bot->GetInstanceId())
        return nullptr;
    return player;
}

Player* PlayerbotAI::PartyRaiseCompanyHealer(bool claimOnly)
{
    using namespace TortoiseBots;
    Player* const player = PartyRaiseCompanyPlayer();
    if (!player || !bot->IsAlive() || bot->IsInCombat())
        return nullptr;
    bool const ordered = raiseCompanyOrder_.first && raiseCompanyOrder_ == PartyRaiseDeathKey(player);
    bool const raisingOther = !claimOnly && !partyRaiseWalkGoal_.IsEmpty() && partyRaiseWalkGoal_ != player->GetGUID();
    Player* refused = nullptr;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member || !member->IsAlive() || !member->IsInWorld() || member->IsBeingTeleported() || member->IsInCombat())
            continue;
        if (raisingOther && member != bot)
            continue;
        bool const sameInstance = member->FindMap() == bot->FindMap();
        PlayerbotAI* const other = sameInstance ? PlayerbotAIStorage::Instance().GetAI(member) : nullptr;
        bool const hasRaiser = other && other->raiseCompanyBody_.first && other->GetLiveMaster() == player &&
            other->raiseCompanyBody_ == other->PartyRaiseDeathKey(player) && other->PartyRaiseCanCome() &&
            other->PartyRaiseCanRaise() && !other->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT);
        if (!partyreturn::RaiseCompanyApplies(partyraise::RaiseScope::Dungeon, true, sameInstance, ordered, hasRaiser))
            continue;
        if (!other->raiseCompanyRefused_)
            return member;
        if (!refused)
            refused = member;
    }
    return claimOnly ? nullptr : refused;
}

bool PlayerbotAI::PartyRaiseCompanyFollowNeeded(Player const* healer) const
{
    return healer != bot && (bot->GetExactDist(healer) > TortoiseBots::partyreturn::kRaiseCompanyFollowYd ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE);
}

bool PlayerbotAI::UsesPartyRaiseRoute(Unit* target)
{
    return target && target->IsPlayer() && !target->IsAlive() && InPlayerLedDungeon();
}

bool PlayerbotAI::StartPartyRaiseCompany(Unit* target, bool claim)
{
    if (!PartyRaiseCanCome())
        return false;
    Player* const player = PartyRaiseCompanyPlayer();
    if (!player)
        return true;
    if (target != player)
    {
        Player* const healer = PartyRaiseCompanyHealer();
        return partyRaiseWalkGoal_ == target->GetGUID() || !healer || (healer == bot && PartyRaiseBlocked(player));
    }
    if (!PartyRaiseCanRaise() || HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT))
        return false;
    auto const death = PartyRaiseDeathKey(target);
    if (raiseCompanyOrder_ == death)
        return true;
    if (Player* const healer = PartyRaiseCompanyHealer(true); healer && healer != bot)
        return false;
    // A body she gave back after a stall is not taken again for a while, unless nobody else can go.
    if (PartyRaiseYields(death) && PartyRaiseOtherCanGo(player))
        return false;
    if (!claim)
        return true;
    bool const fresh = raiseCompanyBody_ != death || raiseCompanyRefused_;
    raiseCompanyRefused_ = false;
    if (fresh)
    {
        raiseCompanyBody_ = death;
        raiseClaimLocation_ = std::make_pair(bot->GetMapId(), bot->GetInstanceId());
        raiseClaimStall_.Reset();
        uint32 const now = WorldTimer::getMSTime();
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
            if (member && member->IsInWorld() && member->FindMap() == bot->FindMap())
                if (PlayerbotAI* const other = PlayerbotAIStorage::Instance().GetAI(member))
                {
                    // A takeover ends the older claim for good: a healer who died or fought meanwhile claims anew.
                    if (other != this && !other->raiseCompanyRefused_)
                    {
                        other->raiseCompanyBody_ = {};
                        if (other->PartyRaiseWalkGoal() == player->GetGUID())
                            other->ClearPartyRaiseWalkGoal();
                    }
                    other->raiseCompanyWait_.Start(other->PartyRaiseDeathKey(target), now);
                }
    }
    return true;
}

bool PlayerbotAI::PartyRaiseYields(TortoiseBots::partyraise::RaiseTargetKey const& death) const
{
    return raiseYieldBody_ == death &&
        static_cast<uint32>(WorldTimer::getMSTime() - raiseYieldMs_) < TortoiseBots::partyraise::kClaimYieldMs;
}

bool PlayerbotAI::PartyRaiseOtherCanGo(Player* player)
{
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() || member->IsBeingTeleported() ||
            member->IsInCombat() || member->FindMap() != bot->FindMap())
            continue;
        PlayerbotAI* const other = PlayerbotAIStorage::Instance().GetAI(member);
        if (!other || other->GetLiveMaster() != player || !other->PartyRaiseCanCome() || !other->PartyRaiseCanRaise() ||
            other->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) || other->PartyRaiseManaShort(player))
            continue;
        auto const death = other->PartyRaiseDeathKey(player);
        if (!other->raiseBlocks_.Has(death) && !other->PartyRaiseYields(death))
            return true;
    }
    return false;
}

bool PlayerbotAI::PartyRaiseCanCome()
{
    using namespace TortoiseBots::partyreturn;
    if (!healerReturn_ || !bot->IsInWorld() || bot->IsBeingTeleported())
        return true;
    Group* const group = bot->GetGroup();
    HealerReturnAttempt& attempt = *healerReturn_;
    // A ghost can leave this copy briefly before releasing back to the same entrance.
    bool const outsideGhost = !bot->IsAlive() && !bot->GetInstanceId() && bot->HasPlayerFlag(PLAYER_FLAGS_GHOST);
    if (!group || group->isRaidGroup() ||
        attempt.party != HealerReturnAttempt::Party{group->GetGUID().GetCounter(), group->GetLeaderGUID().GetCounter()} ||
        (!outsideGhost && (!InPlayerLedDungeon() || attempt.copy != std::make_pair(bot->GetMapId(), bot->GetInstanceId()))))
    {
        healerReturn_.reset();
        return true;
    }
    if (attempt.releaseDeath != deathSerial_ || !bot->IsAlive())
        return true;
    if (attempt.landing)
        attempt.Land({bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()});
    for (Player* member : LiveGroupMembers(group))
        if (member != bot && member->IsInWorld() && member->FindMap() == bot->FindMap() &&
            (member->IsAlive() ||
                (member->GetGUID() == group->GetLeaderGUID() && !member->HasPlayerFlag(PLAYER_FLAGS_GHOST))) &&
            bot->GetDistance(member) <= kClearYd)
        {
            healerReturn_.reset();
            return true;
        }
    if (attempt.deaths < 2)
        return true;
    if (!attempt.told)
        if (Player* const leader = ObjectAccessor::FindPlayer(group->GetLeaderGUID()))
            attempt.told = TellPlayer(leader, kHealerParkedLine,
                PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    return false;
}

void PlayerbotAI::PartyRaiseStallCheck()
{
    Player* const player = PartyRaiseCompanyPlayer();
    if (!player)
        return;
    auto const death = PartyRaiseDeathKey(player);
    if (raiseCompanyBody_ != death || raiseCompanyRefused_ || raiseCompanyOrder_ == death)
        return;
    // Fighting, casting and an offered raise are no stall.
    bool const stands = bot->IsInCombat() || bot->IsNonMeleeSpellCast(false) || player->IsResurrectRequested();
    uint32 const now = WorldTimer::getMSTime();
    TortoiseBots::partyraise::RaiseSpot const at{ bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() };
    if (!raiseClaimStall_.Stalled(death, at, raiseClaimWay_, stands, now) || !PartyRaiseOtherCanGo(player))
        return;
    // No claim, as after a refused way: the others follow her until somebody claims.
    raiseCompanyRefused_ = true;
    raiseYieldBody_ = death;
    raiseYieldMs_ = now;
    ClearPartyRaiseWalkGoal();
    StopPartyRaiseMove();
}

bool PlayerbotAI::PartyRaiseCompanyWait(Unit* target)
{
    if (!target || target != PartyRaiseCompanyPlayer())
        return false;
    auto const death = PartyRaiseDeathKey(target);
    if (raiseCompanyOrder_ == death || partyRaiseWalkGoal_ == target->GetGUID())
        return false;
    float farthestYd = 0.0f;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
        if (member && member != bot && member->IsAlive() && member->IsInWorld() && member->FindMap() == bot->FindMap())
            if (PlayerbotAI* const other = PlayerbotAIStorage::Instance().GetAI(member); other && other->PartyRaiseCanCome())
                farthestYd = std::max(farthestYd, bot->GetExactDist(member));
    bool const waiting = raiseCompanyWait_.Waiting(death, WorldTimer::getMSTime(), farthestYd);
    if (waiting)
    {
        raiseClaimStall_.Stand(WorldTimer::getMSTime());
        StopPartyRaiseMove();
    }
    return waiting;
}

void PlayerbotAI::StopPartyRaiseMove()
{
    if (partyRaiseSpline_ && bot->movespline->GetId() == partyRaiseSpline_ && !bot->movespline->Finalized())
        StopMoving();
    partyRaiseSpline_ = 0;
}

void PlayerbotAI::ClearPartyRaiseWalkGoal()
{
    if (partyRaiseWalkGoal_.IsEmpty())
        return;
    partyRaiseWalkGoal_.Clear();
    StopPartyRaiseMove();
}

bool PlayerbotAI::PartyRaiseLegDue() const
{
    return !partyRaiseWalkGoal_.IsEmpty() &&
        (!partyRaiseSpline_ || bot->movespline->GetId() != partyRaiseSpline_ || bot->movespline->Finalized());
}

void PlayerbotAI::NotePartyRaiseCompanyOrder()
{
    ClearPartyRaiseWalkGoal();
    Player* const player = PartyRaiseCompanyPlayer();
    if (!player)
        return;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
        if (member && member->IsInWorld() && member->FindMap() == bot->FindMap())
            if (PlayerbotAI* const other = PlayerbotAIStorage::Instance().GetAI(member))
            {
                other->raiseCompanyOrder_ = other->PartyRaiseDeathKey(player);
                other->ForgetPartyRaiseBlocks();
                other->StopPartyRaiseMove();
            }
}

bool PlayerbotAI::PartyHoldFollow(Unit* followTarget)
{
    // The first look after the revive, before a raise can take the bot elsewhere: it still stands where it came back.
    if (partyReturnWait_ && !partyReturnSpotSet_ && bot && !bot->IsBeingTeleported())
    {
        partyReturnSpotSet_ = true;
        partyReturnX_ = bot->GetPositionX();
        partyReturnY_ = bot->GetPositionY();
        partyReturnZ_ = bot->GetPositionZ();
    }
    bool const hopChain = TortoiseBots::run::HopChainHoldsFollow(bot);
    bool hold = hopChain || PartyRaiseCompanyHealer() ||
        PartyRaiseShouldSuppressFollow() || !partyRaiseWalkGoal_.IsEmpty() || PartyReturnHoldsMovement() ||
        (bot && followTarget && followTarget->FindMap() != bot->FindMap() && bot->FindMap() &&
            TortoiseBots::BotMgr::Instance().HoldsDungeonExit(bot));
    if (!hold && bot && bot->IsAlive() && InPlayerLedDungeon() && followTarget && followTarget->IsPlayer() &&
        !followTarget->IsAlive())
    {
        bool const wayWakes = PartyReturnWayWakes(followTarget);
        hold = !TortoiseBots::partyreturn::MayFollowDeadPlayer(PartyReturnWaitMarked(), true, wayWakes);
    }
    if (hold && bot && bot->IsAlive() && (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE ||
        (hopChain && !bot->movespline->Finalized() && bot->movespline->GetId() ==
            aiObjectContext->GetValue<LastMovement&>("last movement")->Get().followShutDoor.pointSplineId)))
        StopMoving();
    return hold;
}

bool PlayerbotAI::PartyReturnMarkActive()
{
    if (!partyReturnWait_)
        return false;
    bool const dead = !bot || !bot->IsInWorld() || !bot->IsAlive();
    bool const scopeEnded = !bot || !InPlayerLedDungeon();
    bool const leftMap = !bot || bot->GetMapId() != partyReturnMapId_ ||
        bot->GetInstanceId() != partyReturnInstanceId_;
    bool within = false;
    if (!dead)
    {
        if (Player* const master = GetLiveMaster())
            within = master->IsInWorld() && !master->HasPlayerFlag(PLAYER_FLAGS_GHOST) &&
                master->GetMapId() == bot->GetMapId() &&
                master->GetInstanceId() == bot->GetInstanceId() &&
                bot->GetDistance(master) <= TortoiseBots::partyreturn::kClearYd;
    }
    if (TortoiseBots::partyreturn::Clears(partyReturnWait_, within, partyReturnOrdered_, dead, leftMap, scopeEnded))
    {
        ClearPartyReturnWait();
        return false;
    }
    return true;
}

bool PlayerbotAI::PartyReturnWayWakes(Unit* target)
{
    if (!bot || !target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
        return false;
    return ai::PartyWayWakes(this, bot, target);
}

bool PlayerbotAI::PartyReturnHoldsMovement(bool withRaiser)
{
    if (!PartyRaiseCanCome())
        return true;
    if (!PartyReturnMarkActive())
        return false;
    Player* const master = GetLiveMaster();
    if (!master || !master->IsAlive() || master->HasPlayerFlag(PLAYER_FLAGS_GHOST))
        return TortoiseBots::partyreturn::Hold(true, false, false, withRaiser);
    bool const wayFree = !PartyReturnWayWakes(master);
    if (!TortoiseBots::partyreturn::Hold(true, true, wayFree))
        return false;
    ai::NoteFollowPlace(bot, master, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), "follow-return-pack");
    uint32 const now = WorldTimer::getMSTime();
    if (TortoiseBots::partyreturn::MessageDue(now, partyReturnToldMs_))
    {
        partyReturnToldMs_ = now;
        TellPlayer(master, partyReturnSpotSet_
                ? TortoiseBots::partyreturn::ReturnWaitLine(bot->GetExactDist(partyReturnX_, partyReturnY_, partyReturnZ_))
                : TortoiseBots::partyreturn::EntranceLine(),
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
    return true;
}

void PlayerbotAI::SetPartyReturnWait()
{
    if (bot)
        SetPartyReturnWaitFor(bot->GetMapId(), bot->GetInstanceId());
}

void PlayerbotAI::SetPartyReturnWaitFor(uint32 mapId, uint32 instanceId)
{
    partyReturnWait_ = true;
    partyReturnOrdered_ = false;
    partyReturnMapId_ = mapId;
    partyReturnInstanceId_ = instanceId;
    partyReturnToldMs_ = 0;
    partyReturnSpotSet_ = false;
    Group* const group = bot->GetGroup();
    Player const* const leader = group ? ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : nullptr;
    if (!group || group->isRaidGroup() || !leader || !HasNetworkTransportCompat(leader->GetSession()) || !IsHeal(bot))
        return ClearHealerReturn();
    using Attempt = TortoiseBots::partyreturn::HealerReturnAttempt;
    Attempt::Party const party{group->GetGUID().GetCounter(), group->GetLeaderGUID().GetCounter()};
    auto const copy = std::make_pair(mapId, instanceId);
    if (!healerReturn_ || healerReturn_->party != party || healerReturn_->copy != copy)
        healerReturn_ = Attempt{party, copy};
    healerReturn_->releaseDeath = deathSerial_;
    healerReturn_->landing = true;
}

void PlayerbotAI::NotePartyReturnOrder()
{
    NotePartyRaiseCompanyOrder();
    healerReturn_.reset();
    if (partyReturnWait_)
        partyReturnOrdered_ = true;
}

void PlayerbotAI::NotePlayerOrder(std::string const& verb)
{
    NotePartyRaiseCompanyOrder();
    ClearPartyReclaimHold();
    if (ai::FollowDrinkHoldClearsOrder(verb))
    {
        orderedMs = 0;
        followDrinkHoldOrderOff = false;
        // Both are kept for two ticks: a "no" of a moment ago must not refuse the meal asked for now.
        if (aiObjectContext)
            for (char const* meal : { "should drink", "should eat" })
                if (ai::Value<bool>* const wanted = aiObjectContext->GetValue<bool>(meal))
                    wanted->Reset();
        return;
    }
    if (ai::FollowDrinkHoldStampsOrder(verb) && HasRealPlayerMaster())
    {
        uint32 const nowMs = WorldTimer::getMSTime();
        orderedMs = nowMs ? nowMs : 1;
    }
}

void PlayerbotAI::ClearPartyReturnWait()
{
    partyReturnWait_ = false;
    partyReturnOrdered_ = false;
    partyReturnMapId_ = 0;
    partyReturnInstanceId_ = 0;
    partyReturnToldMs_ = 0;
}

void PlayerbotAI::EndPartyRaiseFollowHold()
{
    TortoiseBots::partyraise::RaiseFollowEnd(raiseFollow_, WorldTimer::getMSTime());
    raiseManaHold_.Reset();
}

float PlayerbotAI::GetLevelFloat() const
{
    float level = bot->GetLevel();

    uint32 nextLevelXp = bot->GetXPForNextLevel();

    if (!nextLevelXp)
        return level;

    uint32 xp = bot->GetXP();

    while (xp > nextLevelXp)
    {
        level++;
        xp -= nextLevelXp;

        nextLevelXp = sObjectMgr->GetXPForLevel(level);
    }

    level += float(xp) / float(nextLevelXp);

    return level;
}
