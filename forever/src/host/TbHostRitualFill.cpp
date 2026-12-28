// Issue #14 round 1: the ritual fill (see host/TbHostRitualFill.h for what this is for). The decisions are host/TbObjectUsePure.h;
// this file only fills facts from the core, holds the bots and walks them.
//
// Three sources feed one fill:
//   * a real player's `CMSG_GAME_OBJ_USE` (OnPacket) of a type-18 object: the scripted altars never reach the core's own counter,
//     so their users are counted from the clicks plus the bots this fill sent (TbObjectUsePure.h Users);
//   * the groups of the world (once a second): a channeling member whose spell-created object is type 18 is a summoned ritual
//     (Ritual of Summoning); its owner must keep the channel or every use is refused (GameObject.cpp:3243-3244);
//   * the holds: a held bot walks to an altar or joins a portal in reach, uses it once and stands still. It is re-judged
//     every second against the object, channel, its own state, its owner and HoldSeconds (TbObjectUsePure.h JudgeHold).
//     Only the starter's own bots are held, and no hold outlives its owner. The fill's switch ends automatic holds.
//     Holds from chat commands are stepped here under either switch.
#include "host/TbLiveKeys.h"
#include "host/TbCoreGlue.h"
#include "host/TbHostRitualFill.h"

#include "host/TbObjectUsePure.h"


#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "host/TbUnitHelpers.h"

#include "Config.h"
#include "GameObject.h"
#include "Group.h"
#include "GroupMgr.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "Player.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include "TbBotMgr.h"
#include "host/TbH3.h"
#include "host/TbText.h"
#include "host/cmd/TbCmdBinding.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunTasks.h"
#include "runtime/PlayerbotAIStorage.h"
#include "runtime/RemoteCommanderTasks.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/WorldPosition.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/generic/PullStrategy.h"

namespace tbhost
{
namespace ritualfill
{
namespace
{
// The fill's own clock (the engine reads the same holds every AI tick).
constexpr std::uint32_t kTickMs = 1000;
constexpr std::uint32_t kRitualOfSummoning = 698;

std::uint64_t NowMs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool Enabled()
{
    return tbhost::livekeys::Get().ritualFill;
}

float FillRangeYd()
{
    // Whole yards, the same integer `.tb feature` shows (TbAddonInfo.cpp kFeatures).
    std::int32_t const yards = tbhost::livekeys::Get().ritualFillRangeYd;
    return float(yards);
}

std::uint64_t HoldMs()
{
    std::int32_t const seconds = tbhost::livekeys::Get().ritualFillHoldSeconds;
    return std::uint64_t(seconds) * 1000ull;
}

// A real player's use of one object, copied off the packet thread. Nothing here is resolved yet.
struct Click
{
    ObjectGuid player;
    ObjectGuid go;
    std::uint64_t ms = 0;
};

// One object the fill works on. A click on the same object refreshes it; an owned one is found again by the channel scan.
struct Target
{
    ObjectGuid go;
    std::uint32_t mapId = 0;
    ObjectGuid initiator;            // the real player whose group fills it
    ObjectGuid owner;                // the summoning caster, for an owned ritual
    bool owned = false;
    std::uint32_t casters = 0;
    std::vector<ObjectGuid> clickers;   // the real players who clicked it
    std::set<ObjectGuid> used;       // bots that already tried this object or were ordered away
    std::uint32_t refusedUses = 0;
    bool announced = false;
    std::uint64_t lastSeenMs = 0;    // last click, hold step or channel scan: the target's memory window
    std::uint64_t startedMs = 0;
    std::uint32_t completionSpell = 0;
    std::uint64_t endedMs = 0;
    char const* endReason = nullptr;
};

// One bot held at one object.
struct Hold
{
    ObjectGuid bot;
    ObjectGuid go;
    ObjectGuid initiator;
    ObjectGuid owner;
    bool owned = false;
    bool named = false;              // round 2's `use <object>`
    bool ownerHere = true;           // whether the owner stood with the bot when the hold began
    std::uint32_t casters = 0;
    std::uint32_t mapId = 0;
    std::uint64_t bornMs = 0;
    std::uint32_t maxUsers = 0;      // the highest use count seen since the assignment
    MovementGenerator const* walkMotion = nullptr;
    float rangeYd = 0.0f;            // the range the bot was picked within; farther than this and the hold ends
    bool used = false;
};

std::mutex& ClickLock()
{
    static std::mutex lock;
    return lock;
}

TortoiseBots::objuse::ClickQueue<Click>& Clicks()
{
    static TortoiseBots::objuse::ClickQueue<Click> clicks;
    return clicks;
}

struct RitualCast
{
    ObjectGuid caster;
    std::uint32_t spell;
    std::uint64_t ms;
};

struct SummonCast
{
    ObjectGuid castId;
    ObjectGuid recipient;
};

struct CastWatch
{
    std::atomic<bool> active{false};
    bool clickPending = false;
    std::set<std::uint32_t> spells;
    TortoiseBots::objuse::ClickQueue<RitualCast> casts;
    std::map<ObjectGuid, SummonCast> summonTargets;
};

CastWatch& CompletionCasts()
{
    static CastWatch watch;
    return watch;
}

std::map<ObjectGuid, Target>& Targets()
{
    static std::map<ObjectGuid, Target> targets;
    return targets;
}

std::map<ObjectGuid, Hold>& Holds()
{
    static std::map<ObjectGuid, Hold> holds;
    return holds;
}

std::uint32_t& ElapsedMs()
{
    static std::uint32_t elapsed = 0;
    return elapsed;
}

Player* FindPlayer(ObjectGuid guid)
{
    if (guid.IsEmpty())
        return nullptr;
    Player* player = ObjectAccessor::FindConnectedPlayer(guid);
    return player && player->IsInWorld() ? player : nullptr;
}

GameObject* FindObject(Player* by, std::uint32_t mapId, ObjectGuid guid)
{
    if (!by || by->GetMapId() != mapId || !by->FindMap() || guid.IsEmpty())
        return nullptr;
    return by->GetMap()->GetGameObject(guid);
}

bool RitualReady(GameObject* go)
{
    return go && go->isSpawned() && go->GetGoState() == GO_STATE_READY && !go->HasFlag(GO_FLAG_NOT_SELECTABLE) &&
        go->getLootState() != GO_NOT_READY && go->getLootState() != GO_JUST_DEACTIVATED;
}

bool GroupInCombat(Player* player)
{
    if (player->IsInCombat())
        return true;
    if (Group* group = player->GetGroup())
        for (GroupReference const& reference : group->GetMembers())
            if (Player* member = reference.GetSource(); member && member->IsInWorld() && member->IsInCombat())
                return true;
    return false;
}

bool CompletionSpellCast(GameObject* go, Player* initiator, Target const& target)
{
    if (!target.completionSpell)
        return false;
    std::lock_guard<std::mutex> guard(ClickLock());
    for (RitualCast const& cast : CompletionCasts().casts.items)
    {
        if (cast.spell != target.completionSpell || cast.ms < target.startedMs)
            continue;
        Player* caster = FindPlayer(cast.caster);
        if (caster && caster->FindMap() == go->FindMap() && caster->GetGroup() == initiator->GetGroup() &&
            go->InSamePhase(caster) &&
            caster->GetDistance(go) <= TortoiseBots::objuse::kScriptedUserYd)
            return true;
    }
    return false;
}

void RefreshCastWatch(bool enabled)
{
    std::lock_guard<std::mutex> guard(ClickLock());
    CastWatch& watch = CompletionCasts();
    watch.spells.clear();
    if (enabled)
        for (auto const& entry : Targets())
            if (entry.second.completionSpell && !entry.second.endReason)
                watch.spells.insert(entry.second.completionSpell);
    watch.clickPending = !Clicks().items.empty();
    watch.active.store(watch.clickPending || !watch.spells.empty(), std::memory_order_relaxed);
    if (!enabled)
        watch.casts.items.clear();
}

// The caster's channel runs and the object it created is this one (`Unit::GetGameObject`, Unit.h:1688).
bool OwnerChannels(Player* owner, GameObject* go)
{
    if (!owner || !go || !owner->IsInWorld())
        return false;
    Spell* channel = owner->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!channel || !channel->GetSpellInfo())
        return false;
    GameObject* summon = owner->GetGameObject(channel->GetSpellInfo()->Id);
    return summon && summon->GetGUID() == go->GetGUID();
}

ObjectGuid RitualRecipient(GameObject* go)
{
    if (go->GetSpellId() != kRitualOfSummoning)
        return ObjectGuid::Empty;
    Player* caster = FindPlayer(go->GetOwnerGUID());
    Spell* channel = caster ? caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL) : nullptr;
    if (!channel || !channel->GetSpellInfo() || channel->GetSpellInfo()->Id != go->GetSpellId())
        return ObjectGuid::Empty;
    std::lock_guard<std::mutex> guard(ClickLock());
    auto const& targets = CompletionCasts().summonTargets;
    auto const found = targets.find(caster->GetGUID());
    if (found != targets.end() && found->second.castId == channel->m_castId && !found->second.recipient.IsEmpty())
        return found->second.recipient;
    ObjectGuid const recipient = channel->m_targets.GetUnitTargetGUID();
    return recipient.IsPlayer() && recipient != caster->GetGUID() ? recipient : ObjectGuid::Empty;
}

std::uint32_t RitualCasters(GameObject* go)
{
    if (!go || !go->GetGOInfo())
        return 0;
    bool const ritual = go->GetGoType() == GAMEOBJECT_TYPE_RITUAL;
    if (ritual && !go->GetOwnerGUID().IsEmpty() && go->GetSpellId())
        return go->GetGOInfo()->ritual.casters;
    if (!go->GetMap()->IsDungeon())
        return 0;
    if (ritual)
        return go->GetGOInfo()->ritual.casters;
    switch (go->GetEntry())
    {
        case 130511: // Altar of the Keepers
        case 133234: // Altar of Archaedas
        case 175706: // Blackrock Altar
            return 3;
        default:
            return 0;
    }
}

// The owner stands where the object acts: in the bot's group, on the object's map, in the world. A hold remembers whether
// that was true when it began, so only a change ends it (a master may order from elsewhere; HoldSeconds still bounds it).
bool OwnerHere(Player* bot, Player* owner, std::uint32_t mapId)
{
    if (!bot || !owner || !owner->IsInWorld() || owner->IsBeingTeleported() || owner->GetMapId() != mapId)
        return false;
    Group* group = bot->GetGroup();
    return group && group->IsMember(owner->GetGUID());
}

bool HeldByCommander(Player* bot)
{
    return TortoiseBots::RemoteCommander::RitualHolds().Claimed(GuidKeyCompat(bot->GetGUID()));
}

bool BusyWithOrderOrRun(Player* bot)
{
    ObjectGuid const guid = bot->GetGUID();
    auto const order = TortoiseBots::BotMgr::Instance().MovementOrderOf(guid);
    PlayerbotAI* const brain = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!brain || !brain->GetAiObjectContext() || TortoiseBots::run::BotInRunningRun(bot) ||
        TortoiseBots::h3::LastOrder(guid).result == "queued" ||
        brain->QueuedChatCommandCount() || (order.Holds() && order.map == bot->GetMapId()) ||
        brain->SightHoldActive() || brain->RunHoldActive())
        return true;
    auto const target = brain->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
    if (Unit* const unit = target.IsEmpty() ? nullptr : brain->GetUnit(target); unit && unit->IsAlive())
        return true;
    auto const* pull = ai::PullStrategy::Get(brain);
    return pull && pull->IsPullPlayerOrdered() && pull->HasTarget();
}

bool RitualRouteClear(PlayerbotAI* brain, Player* bot, std::vector<G3D::Vector3> const& points)
{
    float const eye = bot->GetCollisionHeight();
    G3D::Vector3 from(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        auto const& to = points[i];
        if (!bot->GetMap()->isInLineOfSight(bot->GetPhaseShift(), from.x, from.y, from.z + eye,
            to.x, to.y, to.z + eye, LINEOFSIGHT_CHECK_GOBJECT, VMAP::ModelIgnoreFlags::Nothing))
            return false;
        from = to;
    }
    ai::WorldPosition const destination(bot->GetMapId(), from.x, from.y, from.z);
    return !ai::PlayerDungeonFollowRouteBlocked(brain, bot, points, destination) &&
        !ai::HealSightWalkWakes(brain, bot, destination, &points);
}

bool WalkToRitual(Player* bot, GameObject* go, Hold& hold)
{
    PlayerbotAI* const brain = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!brain || !brain->CanMove() || bot->IsInFlight() || bot->IsFlying() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater())
        return false;
    // A route to the object's center can hit the altar's own collision model.
    auto const stand = TortoiseBots::RemoteCommander::StandingPoint(bot->GetPositionX(), bot->GetPositionY(),
        go->GetPositionX(), go->GetPositionY(), go->GetPositionZ(), 3.0f);
    float floor = stand.z;
    if (!ai::WorldPosition::ResolveSameLevelFloorHeight(bot->GetMap(), stand.x, stand.y, stand.z, floor, 3.0f))
        return false;
    ai::WorldPosition const destination(bot->GetMapId(), stand.x, stand.y, floor);
    ai::MovementAction::LaunchGuard const guard = [&](std::vector<G3D::Vector3> const& points)
    {
        if (!RitualRouteClear(brain, bot, points))
            return false;
        if (bot->IsMounted())
            bot->Dismount();
        return true;
    };
    int32 launchMs = 0;
    if (!ai::MovementAction::LaunchLandWalk(bot, destination, false, nullptr, "ritual", &launchMs, &guard, true) ||
        launchMs <= 0)
        return false;
    hold.walkMotion = MotionMasterTopCompat(bot->GetMotionMaster());
    return true;
}

bool RitualWalkStillClear(Player* bot, Hold const& hold)
{
    if (!hold.walkMotion || bot->movespline->Finalized())
        return true;
    PlayerbotAI* const brain = PlayerbotAIStorage::Instance().GetAI(bot);
    if (!brain || !brain->CanMove() || MotionMasterTopCompat(bot->GetMotionMaster()) != hold.walkMotion)
        return false;
    std::vector<G3D::Vector3> remaining{{bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()}};
    auto const& spline = bot->movespline->_Spline();
    for (int32 i = std::max(0, bot->movespline->_currentSplineIdx()) + 1;
        i <= spline.last() && i < spline.getPointCount(); ++i)
        remaining.push_back(spline.getPoint(i));
    return RitualRouteClear(brain, bot, remaining);
}

bool CanUseRitual(Player* bot, GameObject* go)
{
    return bot->GetGameObjectIfCanInteractWith(go->GetGUID()) == go;
}

void StopRitualWalk(Player* bot, Hold const& hold)
{
    auto* motion = bot->GetMotionMaster();
    if (!hold.named && (!hold.walkMotion || MotionMasterTopCompat(motion) != hold.walkMotion))
        return;
    if (bot->isMoving())
        bot->StopMoving();
    if (motion->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
    {
        motion->Clear();
        motion->MoveIdle();
    }
}

// Releases the engine hold and stands the bot down. The bot's own AI takes it from its next tick.
void ReleaseHold(std::map<ObjectGuid, Hold>::iterator it, char const* code)
{
    Player* bot = FindPlayer(it->second.bot);
    TortoiseBots::RemoteCommander::RitualHolds().Release(GuidKeyCompat(it->second.bot));
    if (bot)
    {
        StopRitualWalk(bot, it->second);
        sLog.outDetail("ritual-fill: bot=%s object=%s release=%s used=%d", bot->GetName().c_str(),
            it->second.go.ToString().c_str(), code, it->second.used ? 1 : 0);
    }
    Holds().erase(it);
}

// The chat commands keep their own holds when the automatic fill is switched off.
void ReleaseAutomatic(char const* code)
{
    for (auto it = Holds().begin(); it != Holds().end();)
    {
        if (TortoiseBots::objuse::ReleasedWhenFillOff(it->second.named))
            ReleaseHold(it++, code);
        else
            ++it;
    }
    // A toggle does not give a portal a new click budget.
    for (auto it = Targets().begin(); it != Targets().end();)
    {
        if (!it->second.owned)
            it = Targets().erase(it);
        else
            ++it;
    }
}

bool PlayerHasBots(Player* player)
{
    auto& bots = TortoiseBots::BotMgr::Instance();
    if (Group* group = player->GetGroup())
        for (GroupReference const& reference : group->GetMembers())
        {
            Player* member = reference.GetSource();
            if (member && bots.IsBot(member->GetGUID()))
                return true;
        }
    return false;
}

// World thread: a real player's click on a supported object becomes (or refreshes) a fill target.
void DrainClicks()
{
    std::vector<Click> clicks;
    {
        std::lock_guard<std::mutex> guard(ClickLock());
        clicks = Clicks().Drain();
    }
    for (Click const& click : clicks)
    {
        Player* player = FindPlayer(click.player);
        if (!player || TortoiseBots::BotMgr::Instance().IsBot(player->GetGUID()))
            continue;
        GameObject* go = FindObject(player, player->GetMapId(), click.go);
        if (!RitualReady(go))
            continue;
        std::uint32_t const casters = RitualCasters(go);
        if (casters < 2 || !PlayerHasBots(player) || player->GetGameObjectIfCanInteractWith(click.go) != go)
            continue;

        Target& target = Targets()[go->GetGUID()];
        if (target.endReason)
        {
            if (target.owned || click.ms <= target.endedMs)
                continue;
            target = Target{};
        }
        if (target.go.IsEmpty())
        {
            target.startedMs = click.ms;
            if (go->GetGoType() == GAMEOBJECT_TYPE_RITUAL)
                target.completionSpell = go->GetGOInfo()->ritual.spell;
        }
        target.go = go->GetGUID();
        target.mapId = player->GetMapId();
        target.lastSeenMs = click.ms;
        target.casters = std::max(target.casters, casters);
        if (!go->GetOwnerGUID().IsEmpty())
        {
            target.owned = true;
            target.owner = go->GetOwnerGUID();
        }
        if (target.initiator.IsEmpty())
            target.initiator = player->GetGUID();
        bool refreshed = false;
        for (ObjectGuid const& clicker : target.clickers)
        {
            if (clicker == player->GetGUID())
            {
                refreshed = true;
                break;
            }
        }
        if (!refreshed)
            target.clickers.push_back(player->GetGUID());
    }
}

Target& TrackOwnedRitual(GameObject* go, Player* caster, Player* initiator, std::uint64_t now)
{
    Target& target = Targets()[go->GetGUID()];
    if (target.endReason)
        return target;
    if (target.go.IsEmpty())
    {
        target.startedMs = now;
        target.completionSpell = go->GetGOInfo()->ritual.spell;
    }
    target.go = go->GetGUID();
    target.mapId = caster->GetMapId();
    target.lastSeenMs = now;
    target.owned = true;
    target.owner = caster->GetGUID();
    target.initiator = initiator->GetGUID();
    target.casters = std::max(target.casters, go->GetGOInfo()->ritual.casters);
    return target;
}

// World thread: every group that holds a bot, once a second, for a channeling member whose spell-created object is a type-18
// ritual. That is the summoned ritual (Ritual of Summoning), whether its caster is a player or a bot.
void ScanOwnedRituals()
{
    for (auto const& entry : sGroupMgr->GetGroupStore())
    {
        Group* group = entry.second;
        if (!group)
            continue;
        bool hasBot = false;
        Player* caster = nullptr;
        GameObject* ritual = nullptr;
        for (GroupReference const& reference : group->GetMembers())
        {
            Player* member = reference.GetSource();
            if (!member || !member->IsInWorld())
                continue;
            if (!hasBot && TortoiseBots::BotMgr::Instance().IsBot(member->GetGUID()))
                hasBot = true;
            if (caster)
                continue;
            Spell* channel = member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
            if (!channel || !channel->GetSpellInfo())
                continue;
            GameObject* go = member->GetGameObject(channel->GetSpellInfo()->Id);
            if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_RITUAL || RitualCasters(go) < 2)
                continue;
            if (go->GetOwnerGUID() != member->GetGUID())
                continue;
            caster = member;
            ritual = go;
        }
        if (!hasBot || !caster || !ritual)
            continue;

        // A bot caster's owner is its master: the ritual it started fills with the master's own bots, as a player's does.
        Player* initiator = caster;
        if (TortoiseBots::BotMgr::Instance().IsBot(caster->GetGUID()))
        {
            initiator = FindPlayer(TortoiseBots::BotMgr::Instance().MasterOf(caster->GetGUID()));
            if (!initiator)
                continue;
        }

        if (!RitualReady(ritual) && !Targets().count(ritual->GetGUID()))
            continue;
        TrackOwnedRitual(ritual, caster, initiator, NowMs());
    }
}

struct PickList
{
    std::vector<TortoiseBots::objuse::Candidate> candidates;
    std::map<std::uint64_t, Player*> players;
};

// The initiator's own bots in its group, as the picker reads them.
PickList BuildPickList(Player* initiator, GameObject* go, Target const& target, bool automatic)
{
    PickList list;
    Group* group = initiator ? initiator->GetGroup() : nullptr;
    if (!group)
        return list;
    ObjectGuid const recipient = target.owned ? RitualRecipient(go) : ObjectGuid::Empty;
    if (target.owned && go->GetSpellId() == kRitualOfSummoning && recipient.IsEmpty())
        return list;
    for (GroupReference const& reference : group->GetMembers())
    {
        Player* member = reference.GetSource();
        if (!member || !member->IsInWorld() || member->FindMap() != go->FindMap() || !go->InSamePhase(member) ||
            !TortoiseBots::BotMgr::Instance().IsBot(member->GetGUID()))
            continue;
        if (member->GetGUID() == initiator->GetGUID() || member->GetGUID() == target.owner ||
            member->GetGUID() == recipient || (target.owned && !CanUseRitual(member, go)))
            continue;
        if (Holds().count(member->GetGUID()) || (automatic && (member->IsBeingTeleported() || BusyWithOrderOrRun(member))))
            continue;

        TortoiseBots::objuse::Candidate candidate;
        candidate.guid = GuidKeyCompat(member->GetGUID());
        candidate.alive = member->IsAlive();
        candidate.inCombat = member->IsInCombat();
        candidate.used = target.used.count(member->GetGUID()) != 0;
        candidate.held = HeldByCommander(member);
        candidate.inRun = TortoiseBots::run::BotInRunningRun(member);
        candidate.inBattleground = member->InBattleground() || member->InArena();
        candidate.authorized = automatic
            ? TortoiseBots::BotMgr::Instance().MasterOf(member->GetGUID()) == initiator->GetGUID()
            : OwnedBy(member, initiator);
        candidate.isTank = PlayerbotAI::IsTank(member);
        candidate.isHealer = PlayerbotAI::IsHeal(member);
        candidate.distance = member->GetDistance(go);
        list.players[candidate.guid] = member;
        list.candidates.push_back(candidate);
    }
    return list;
}

void AssignHold(Player* bot, GameObject* go, Player* initiator, bool named, bool owned, ObjectGuid owner,
    std::uint32_t casters, float rangeYd, std::uint64_t now, Hold hold = {})
{
    hold.bot = bot->GetGUID();
    hold.go = go->GetGUID();
    hold.initiator = initiator->GetGUID();
    hold.owner = owner;
    hold.owned = owned;
    hold.named = named;
    hold.casters = casters;
    hold.mapId = bot->GetMapId();
    hold.rangeYd = rangeYd;
    hold.ownerHere = OwnerHere(bot, initiator, hold.mapId);
    hold.bornMs = now;
    Holds()[bot->GetGUID()] = std::move(hold);

    // Hold at once: the engine must not move, cast or drink the bot off the object while it walks there.
    TortoiseBots::RemoteCommander::RitualHolds().Hold(GuidKeyCompat(bot->GetGUID()));
    if (bot->IsMounted())
        bot->Dismount();

    std::string const name = go->GetGOInfo()->name.empty() ? std::to_string(go->GetEntry()) : go->GetGOInfo()->name;
    if (initiator->GetSession() && (!owned || !std::exchange(Targets().at(go->GetGUID()).announced, true)))
        TortoiseBots::tbtext::Whisper(bot, initiator, "tb_ritual_using", { name });
    sLog.outDetail("ritual-fill: bot=%s held for object=%s (%s) by %s%s", bot->GetName().c_str(), name.c_str(),
        go->GetGUID().ToString().c_str(), initiator->GetName().c_str(), named ? " on order" : "");
}

TortoiseBots::objuse::FillFacts CountUsers(GameObject* go, std::uint32_t casters, Target const* target)
{
    TortoiseBots::objuse::FillFacts facts;
    facts.casters = casters;
    if (!go)
        return facts;
    ObjectGuid const owner = target ? target->owner : go->GetOwnerGUID();
    facts.ownedRitual = !owner.IsEmpty();
    facts.ownerChanneling = !facts.ownedRitual || OwnerChannels(FindPlayer(owner), go);
    facts.uniqueUses = go->GetUniqueUseCount();
    facts.refusedUses = target ? target->refusedUses : 0;

    if (target && !facts.ownedRitual)
        for (ObjectGuid const& clickerGuid : target->clickers)
        {
            Player* clicker = FindPlayer(clickerGuid);
            if (clicker && clicker->FindMap() == go->FindMap() &&
                clicker->GetDistance(go) <= TortoiseBots::objuse::kScriptedUserYd)
                ++facts.recordedUsers;
        }

    for (auto const& entry : Holds())
    {
        Hold const& hold = entry.second;
        if (hold.go != go->GetGUID())
            continue;
        if (!hold.used)
            ++facts.walking;
        else if (!facts.ownedRitual)
            ++facts.heldBotsUsed;
    }
    return facts;
}

void EndTarget(Target& target, char const* reason)
{
    target.endedMs = NowMs();
    target.endReason = reason;
}

void CheckTargetEnd(Target& target, Player* initiator, GameObject* go, TortoiseBots::objuse::FillFacts const& facts)
{
    if (target.endReason)
        return;
    if (!initiator)
        EndTarget(target, "owner-gone");
    else if (GroupInCombat(initiator))
        EndTarget(target, "combat");
    else if (!RitualReady(go))
        EndTarget(target, "object-not-ready");
    else if (TortoiseBots::objuse::Users(facts) >= target.casters || CompletionSpellCast(go, initiator, target))
        EndTarget(target, "ritual-complete");
    else if (target.owned && !facts.ownerChanneling)
        EndTarget(target, "channel-ended");
}

void FillTarget(Target& target, std::uint64_t now)
{
    if (target.endReason)
        return;
    Player* initiator = FindPlayer(target.initiator);
    Player* anchor = target.owned ? FindPlayer(target.owner) : initiator;
    GameObject* go = FindObject(anchor, target.mapId, target.go);
    auto const facts = CountUsers(go, target.casters, &target);
    CheckTargetEnd(target, initiator, go, facts);
    if (target.endReason || (!target.owned && !facts.recordedUsers))
        return;
    if (target.owned && (initiator->IsBeingTeleported() || initiator->FindMap() != go->FindMap()))
        return;

    std::uint32_t missing = TortoiseBots::objuse::MissingUsers(facts);
    if (!missing)
        return;

    PickList list = BuildPickList(initiator, go, target, true);
    if (list.candidates.empty())
        return;
    float const range = FillRangeYd();
    auto const picked = TortoiseBots::objuse::PickFillers(list.candidates, list.candidates.size(), range);
    for (std::uint64_t key : picked)
    {
        Player* bot = list.players.at(key);
        Hold hold;
        if (!target.owned && !CanUseRitual(bot, go) && !WalkToRitual(bot, go, hold))
            continue;
        AssignHold(bot, go, initiator, false, target.owned, target.owner, target.casters, range, now, std::move(hold));
        if (!--missing)
            break;
    }
}

void EndFightingTargets()
{
    for (auto& entry : Targets())
    {
        Target& target = entry.second;
        if (target.endReason)
            continue;
        if (Player* starter = FindPlayer(target.initiator); starter && GroupInCombat(starter))
            EndTarget(target, "combat");
    }
}

void ReleaseEndedHolds()
{
    for (auto hold = Holds().begin(); hold != Holds().end();)
    {
        auto target = Targets().find(hold->second.go);
        if (target != Targets().end() && target->second.endReason)
        {
            ReleaseHold(hold++, target->second.endReason);
            continue;
        }
        if (hold->second.casters > 1)
            if (Player* bot = FindPlayer(hold->first); bot && GroupInCombat(bot))
            {
                ReleaseHold(hold++, "combat");
                continue;
            }
        ++hold;
    }
}

// Keep the used-bot record while the object still fills, within the target memory window.
void PruneTargets(std::uint64_t now)
{
    for (auto it = Targets().begin(); it != Targets().end();)
    {
        Target& target = it->second;
        if (target.endReason)
        {
            // Let the next click drain discard older clicks. A portal can also be found again by the channel scan.
            if (target.endedMs >= now || (target.owned && FindObject(FindPlayer(target.owner), target.mapId, target.go)))
                ++it;
            else
                it = Targets().erase(it);
            continue;
        }
        bool held = false;
        for (auto const& entry : Holds())
            if (entry.second.go == target.go)
            {
                held = true;
                break;
            }
        if (held)
        {
            target.lastSeenMs = now;
            ++it;
            continue;
        }
        Player* anchor = FindPlayer(target.owned ? target.owner : target.initiator);
        GameObject* go = FindObject(anchor, target.mapId, target.go);
        // A click can be newer than this tick's clock, so the age never goes below zero.
        std::uint64_t const seenAgoMs = now > target.lastSeenMs ? now - target.lastSeenMs : 0;
        if ((target.owned && go) || TortoiseBots::objuse::RemembersTarget(go && go->isSpawned(),
            go && go->GetGoState() == GO_STATE_READY, seenAgoMs, TortoiseBots::objuse::kTargetMemoryMs))
        {
            ++it;
            continue;
        }
        it = Targets().erase(it);
    }
}

// `ritual <name>` asked while the fill is off: the cast takes time, so the portal does not exist yet when the word is
// answered. The ask waits here for the caster's channel and the object it creates, then holds the initiator's bots as named
// holds (the fill's own are gone with its switch).
struct WantedRitual
{
    ObjectGuid caster;
    ObjectGuid initiator;
    std::uint64_t askedMs = 0;
};

std::map<ObjectGuid, WantedRitual>& Wanted()
{
    static std::map<ObjectGuid, WantedRitual> wanted;
    return wanted;
}

void HoldWantedRituals()
{
    std::uint64_t const now = NowMs();
    for (auto it = Wanted().begin(); it != Wanted().end();)
    {
        Player* caster = FindPlayer(it->second.caster);
        Player* initiator = FindPlayer(it->second.initiator);
        if (!caster || !initiator || now - it->second.askedMs > 120000ull)
        {
            it = Wanted().erase(it);
            continue;
        }
        Spell* channel = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        GameObject* go = channel && channel->GetSpellInfo() ? caster->GetGameObject(channel->GetSpellInfo()->Id) : nullptr;
        if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_RITUAL || !go->GetGOInfo()
            || go->GetOwnerGUID() != caster->GetGUID())
        {
            ++it;                                  // the cast is not finished yet
            continue;
        }
        if (go->getLootState() == GO_NOT_READY)
        {
            ++it;
            continue;
        }
        if (!RitualReady(go) || GroupInCombat(initiator) || GroupInCombat(caster))
        {
            it = Wanted().erase(it);
            continue;
        }

        Target const& target = TrackOwnedRitual(go, caster, initiator, now);
        std::uint32_t const casters = target.casters;
        std::uint32_t const missing = TortoiseBots::objuse::MissingUsers(CountUsers(go, casters, &target));
        PickList list = !target.endReason && casters >= 2 && missing ? BuildPickList(initiator, go, target, false)
            : PickList();
        for (std::uint64_t key : TortoiseBots::objuse::PickFillers(list.candidates, missing, TortoiseBots::objuse::kObjectUseYd))
        {
            auto found = list.players.find(key);
            if (found != list.players.end() && found->second)
                HoldNamed(found->second, go, initiator, casters);
        }
        it = Wanted().erase(it);
    }
}

// World thread: re-judge every held bot and take its next step (walk, use once, stand still).
void StepHolds()
{
    std::uint64_t const now = NowMs();
    for (auto it = Holds().begin(); it != Holds().end();)
    {
        Hold& hold = it->second;
        Player* bot = FindPlayer(hold.bot);
        if (!bot)
        {
            ReleaseHold(it++, "gone");
            continue;
        }
        Player* initiator = FindPlayer(hold.initiator);
        if (!hold.named && BusyWithOrderOrRun(bot))
        {
            ReleaseHold(it++, "busy");
            continue;
        }

        GameObject* go = FindObject(bot, hold.mapId, hold.go);
        auto target = Targets().find(hold.go);
        if (target != Targets().end() && target->second.endReason)
        {
            ReleaseHold(it++, target->second.endReason);
            continue;
        }
        bool ownerChanneling = true;
        if (hold.owned)
            ownerChanneling = OwnerChannels(FindPlayer(hold.owner), go);
        std::uint32_t const users = go ? go->GetUniqueUseCount() : 0;
        if (users > hold.maxUsers)
            hold.maxUsers = users;

        TortoiseBots::objuse::HoldFacts facts;
        facts.named = hold.named;
        facts.objectPresent = go && go->isSpawned() && (hold.named || go->InSamePhase(bot));
        facts.objectReady = hold.casters > 1 ? RitualReady(go) : go && go->GetGoState() == GO_STATE_READY;
        facts.outOfRange = go && !bot->IsBeingTeleported() && bot->GetDistance(go) > hold.rangeYd;
        facts.ownedRitual = hold.owned;
        facts.ownerChanneling = ownerChanneling;
        facts.ritualComplete = hold.casters > 1 && users >= hold.casters;
        facts.ritualReset = hold.casters > 1 && hold.maxUsers >= hold.casters && users < hold.casters;
        facts.inCombat = bot->IsInCombat() || (hold.casters > 1 && GroupInCombat(bot));
        facts.dead = !bot->IsAlive();
        facts.offMap = bot->IsBeingTeleported() || bot->GetMapId() != hold.mapId;
        facts.holdElapsed = now - hold.bornMs >= HoldMs();
        facts.ownerPresent = initiator != nullptr;
        facts.ownerAuthorized = hold.named ? OwnedBy(bot, initiator)
            : initiator && initiator->FindMap() == bot->FindMap() &&
                TortoiseBots::BotMgr::Instance().MasterOf(hold.bot) == hold.initiator;
        facts.ownerHere = OwnerHere(bot, initiator, hold.mapId);
        facts.ownerWasHere = hold.ownerHere;

        TortoiseBots::objuse::HoldVerdict verdict = TortoiseBots::objuse::JudgeHold(facts);
        if (verdict.release)
        {
            if (facts.inCombat && target != Targets().end())
                if (Player* starter = FindPlayer(target->second.initiator); starter && GroupInCombat(starter))
                    EndTarget(target->second, "combat");
            ReleaseHold(it++, verdict.code);
            continue;
        }
        if (hold.owned && !CanUseRitual(bot, go))
        {
            ReleaseHold(it++, "out-of-range");
            continue;
        }

        if (!hold.named && !hold.used && !RitualWalkStillClear(bot, hold))
        {
            ReleaseHold(it++, "blocked");
            continue;
        }
        if (hold.used)
        {
            if (bot->isMoving())
                bot->StopMoving();
        }
        else if (facts.objectPresent && (hold.owned || (hold.named
            ? bot->GetGameObjectIfCanInteractWith(hold.go) != nullptr : CanUseRitual(bot, go))))
        {
            if (hold.owned)
            {
                if (target == Targets().end() || users + target->second.refusedUses >= hold.casters)
                {
                    ReleaseHold(it++, "no-room");
                    continue;
                }
                if (!target->second.used.insert(hold.bot).second)
                {
                    ReleaseHold(it++, "already-tried");
                    continue;
                }
            }
            if (!hold.named)
                StopRitualWalk(bot, hold);
            bot->StopMoving();
            bool const sent = TortoiseBots::run::tasks::SendGameObjectUse(bot, go);
            if (sent)
                hold.used = true;
            if (target != Targets().end() && (sent || hold.owned))
            {
                if (!hold.owned)
                    target->second.used.insert(hold.bot);
                Player* starter = FindPlayer(target->second.initiator);
                Player* anchor = hold.owned ? FindPlayer(hold.owner) : starter;
                GameObject* current = FindObject(anchor, target->second.mapId, hold.go);
                auto const count = CountUsers(current, target->second.casters, &target->second);
                CheckTargetEnd(target->second, starter, current, count);
                // The use handler reports delivery. The final click can also clear the core count as it closes the portal.
                if (hold.owned && !target->second.endReason && (!sent || count.uniqueUses <= users))
                {
                    ++target->second.refusedUses;
                    ReleaseHold(it++, "refused");
                    continue;
                }
            }
        }
        else if (!hold.owned && facts.objectPresent && !bot->IsBeingTeleported() && !bot->isMoving())
        {
            if (hold.named)
                bot->GetMotionMaster()->MovePoint(0, go->GetPositionX(), go->GetPositionY(), go->GetPositionZ());
            else if (!WalkToRitual(bot, go, hold))
            {
                ReleaseHold(it++, "unreachable");
                continue;
            }
        }
        ++it;
    }
}

void TickOnce()
{
    std::uint64_t const now = NowMs();
    DrainClicks();
    ScanOwnedRituals();
    RefreshCastWatch(true);
    for (auto& entry : Targets())
        FillTarget(entry.second, now);
    HoldWantedRituals();
    StepHolds();
    ReleaseEndedHolds();
    PruneTargets(now);
}
}

// Round 2: the explicit `use <object>` hold. A bot already filling the same object becomes a named hold; any other hold is
// left alone, so a commander's or another fill's hold is never stolen.
bool HoldNamed(Player* bot, GameObject* go, Player* initiator, std::uint32_t casters)
{
    if (!bot || !go || !initiator || !bot->IsInWorld() || go->GetMapId() != bot->GetMapId())
        return false;
    casters = std::max(casters, RitualCasters(go));
    if (casters > 1 && (!RitualReady(go) || GroupInCombat(bot)))
        return false;
    if (auto target = Targets().find(go->GetGUID()); target != Targets().end() && target->second.endReason)
        return false;
    if (auto existing = Holds().find(bot->GetGUID()); existing != Holds().end())
    {
        if (existing->second.go != go->GetGUID())
            return false;
        existing->second.named = true;
        return true;
    }
    if (HeldByCommander(bot))
        return false;

    bool const owned = go->GetGoType() == GAMEOBJECT_TYPE_RITUAL && !go->GetOwnerGUID().IsEmpty();
    if (owned)
    {
        Player* caster = FindPlayer(go->GetOwnerGUID());
        ObjectGuid const recipient = RitualRecipient(go);
        if (!caster || bot == caster || bot->GetGUID() == recipient || !CanUseRitual(bot, go) ||
            (go->GetSpellId() == kRitualOfSummoning && recipient.IsEmpty()))
            return false;
        auto const found = Targets().find(go->GetGUID());
        Target const& target = found != Targets().end() ? found->second
            : TrackOwnedRitual(go, caster, initiator, NowMs());
        if (target.used.count(bot->GetGUID()) || !TortoiseBots::objuse::MissingUsers(CountUsers(go, casters, &target)))
            return false;
    }
    AssignHold(bot, go, initiator, true, owned, owned ? go->GetOwnerGUID() : ObjectGuid::Empty, casters,
        TortoiseBots::objuse::HoldRangeYd(true, TortoiseBots::objuse::kObjectUseYd), NowMs());
    return true;
}

bool FillEnabled()
{
    return Enabled();
}

void NoteSpellCast(Player* player, Spell const* spell)
{
    CastWatch& watch = CompletionCasts();
    std::uint32_t const spellId = spell->GetSpellInfo()->Id;
    bool const summoning = spellId == kRitualOfSummoning;
    if ((!summoning && !watch.active.load(std::memory_order_relaxed)) || !player->GetGroup())
        return;
    std::lock_guard<std::mutex> guard(ClickLock());
    if (summoning)
    {
        ObjectGuid const caster = player->GetGUID();
        ObjectGuid recipient = spell->m_targets.GetUnitTargetGUID();
        if (!recipient.IsPlayer() || recipient == caster)
            recipient = player->GetTarget();
        watch.summonTargets[caster] = { spell->m_castId, recipient.IsPlayer() && recipient != caster
            ? recipient : ObjectGuid::Empty };
    }
    if (watch.clickPending || watch.spells.count(spellId))
        watch.casts.Record({ player->GetGUID(), spellId, NowMs() });
}

void WantRitualFill(Player* caster, Player* initiator)
{
    if (!caster || !initiator)
        return;
    WantedRitual& wanted = Wanted()[caster->GetGUID()];
    wanted.caster = caster->GetGUID();
    wanted.initiator = initiator->GetGUID();
    wanted.askedMs = NowMs();
}

bool OwnedBy(Player* bot, Player* player)
{
    if (!bot || !player)
        return false;
    return TortoiseBots::BotMgr::Instance().MasterOf(bot->GetGUID()) == player->GetGUID()
        || TortoiseBots::cmd::IsCommandedBy(player, bot);
}

bool ReleaseForOrder(Player* bot)
{
    if (!bot)
        return false;
    auto it = Holds().find(bot->GetGUID());
    if (it == Holds().end())
        return false;
    // The order outranks the fill: the bot is not picked again for this object while the target lives, or the fill would hold
    // it again on the next tick and the order would never run.
    if (auto target = Targets().find(it->second.go); target != Targets().end())
        target->second.used.insert(bot->GetGUID());
    ReleaseHold(it, "ordered");
    return true;
}

bool HoldsObject(Player* bot, GameObject* go)
{
    if (!bot || !go)
        return false;
    auto it = Holds().find(bot->GetGUID());
    return it != Holds().end() && it->second.go == go->GetGUID();
}

// Round 2: does this type-18 object still want another user? The same count the fill uses (the core's counter, the recorded
// clicks, the bots this fill sent and the ones already walking).
bool HasRoomForUser(GameObject* go, std::uint32_t casters)
{
    if (!go || casters < 2)
        return true;

    auto const it = Targets().find(go->GetGUID());
    Target const* target = it != Targets().end() ? &it->second : nullptr;
    return RitualReady(go) && (!target || !target->endReason) &&
        TortoiseBots::objuse::MissingUsers(CountUsers(go, casters, target)) > 0;
}

void OnPacket(WorldSession* session, WorldPacket& packet)
{
    if (!session || packet.GetOpcode() != CMSG_GAME_OBJ_USE)
        return;
    if (!Enabled())
        return;                                  // the fill is off: record no packet
    Player* player = session->GetPlayer();
    if (!player)
        return;
    ObjectGuid botGuid;
    if (PlayerbotAIStorage::Instance().GetBotGuid(player, botGuid))
        return;                                  // a bot's own use: it is never a fill trigger
    WorldPacket copy(packet);                    // the hook runs before the handler reads it
    ObjectGuid go;
    copy >> go;
    if (go.IsEmpty())
        return;
    std::lock_guard<std::mutex> guard(ClickLock());
    if (Clicks().Record({ player->GetGUID(), go, NowMs() }))
    {
        CastWatch& watch = CompletionCasts();
        // The core can cast the finishing spell before the world tick resolves this click.
        watch.clickPending = true;
        watch.active.store(true, std::memory_order_relaxed);
    }
}

void Tick(std::uint32_t diffMs)
{
    EndFightingTargets();
    ReleaseEndedHolds();
    ElapsedMs() += diffMs;
    if (ElapsedMs() < kTickMs)
        return;
    ElapsedMs() = 0;
    bool const enabled = Enabled();
    {
        std::lock_guard<std::mutex> guard(ClickLock());
        Clicks().SetEnabled(enabled);            // off: queued clicks are dropped, never replayed
    }
    if (!enabled)
    {
        // The fill is off, the chat words may still be on: its own holds and targets go, a `use`/`ritual` hold stays and is
        // stepped here like any other second.
        ReleaseAutomatic("disabled");
        RefreshCastWatch(false);
        HoldWantedRituals();
        StepHolds();
        ReleaseEndedHolds();
        PruneTargets(NowMs());
        return;
    }
    TickOnce();
}

void NoteLogout(Player* player)
{
    if (!player)
        return;
    if (auto hold = Holds().find(player->GetGUID()); hold != Holds().end())
        ReleaseHold(hold, "logout");
    {
        std::lock_guard<std::mutex> guard(ClickLock());
        CompletionCasts().summonTargets.erase(player->GetGUID());
    }
    for (auto it = Targets().begin(); it != Targets().end();)
        if (it->second.initiator == player->GetGUID() && !it->second.owned)
            it = Targets().erase(it);
        else
            ++it;
}
}
}
