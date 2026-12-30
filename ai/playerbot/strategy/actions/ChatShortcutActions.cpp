
#include "playerbot/playerbot.h"
#include "ChatShortcutActions.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/strategy/values/Formations.h"
#include "../../../../behavior/PlayerConvenience.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "host/cmd/TbPlace.h"
#include "TbBotMgr.h"

using namespace ai;

void ReturnPositionResetAction::ResetPosition(std::string posName)
{
    ai::PositionMap& posMap = context->GetValue<ai::PositionMap&>("position")->Get();
    ai::PositionEntry pos = posMap[posName];
    pos.Reset();
    posMap[posName] = pos;
}

void ReturnPositionResetAction::SetPosition(WorldPosition wPos, std::string posName)
{
    ai::PositionMap& posMap = context->GetValue<ai::PositionMap&>("position")->Get();
    ai::PositionEntry pos = posMap[posName];
    pos.Set(wPos);
    posMap[posName] = pos;
}

void ReturnPositionResetAction::PrintStrategies(PlayerbotAI* ai, Event& event)
{
    if (event.GetParam() == "?")
    {
        Player* requester = event.GetOwner() ? event.GetOwner() : ai->GetMaster();
        ai->PrintStrategies(requester, BotState::BOT_STATE_ALL);
    }
}

// A chat word of a player that was carried out is his movement order (host/MovementOrderPure.h). A host order ("tb order") and a
// summon ("host summon") are noted by the host, a bot's word is nobody's order.
static void NotePlayerMove(Player* bot, Player* requester, Event& event, char const* word)
{
    std::string const source = event.getSource();
    if (source != "tb order" && source != "host summon" && !TortoiseBots::BotMgr::Instance().IsBot(requester->GetGUID()))
    {
        TortoiseBots::BotMgr::Instance().NoteMovementOrder(bot, word);
        TortoiseBots::BotMgr::Instance().NotePlayerOrder(bot, word);
    }
}

bool FollowChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    if (ai::UnderwaterClimbHolds(ai, bot))
    {
        ai->DeferFollow(event);
        return true;
    }

    ai->Reset();
    // Keep the owner-controlled movement mode coherent in every engine. The
    // shortcut still owns formation/return-anchor bookkeeping below, while
    // PlayerbotAI owns the cross-state strategy transition.
    ai->SetMovementStrategy("follow");

    // A summon or ownership rebind can change the master immediately before
    // this action runs. Recompute the derived targets instead of following a
    // cached player from the previous master for one value-cache interval.
    if (ai::Value<Unit*>* masterTarget = context->GetValue<Unit*>("master target"))
        masterTarget->Reset();
    if (ai::Value<Unit*>* followTargetValue = context->GetValue<Unit*>("follow target"))
        followTargetValue->Reset();

    ai::PositionMap& posMap = context->GetValue<ai::PositionMap&>("position")->Get();
    ai::PositionEntry pos = posMap["return"];
    pos.Reset();
    posMap["return"] = pos;

    ReturnPositionResetAction::PrintStrategies(ai, event);

    Formation* formation = AI_VALUE(Formation*, "formation");
    MEM_AI_VALUE(WorldPosition, "master position")->Reset();

    if (formation->GetName() == "custom") //If in custom formation set relative position to current position.
    {
        ai::PositionEntry pos = posMap["follow"];

        WorldPosition relPos(bot);

        if (!ai->GetMaster() || !ai->IsSafe(requester) || sServerFacade.GetDistance2d(bot, requester) > sPlayerbotAIConfig.reactDistance) //Use default formation location.
        {
            relPos = WorldPosition(bot->GetMapId(), cos(GetFollowAngle()) * ai->GetRange("follow"), sin(GetFollowAngle()) * ai->GetRange("follow"), 0);
        }
        else //Use relative location.
        {
            relPos -= WorldPosition(ai->GetMaster());
            relPos.rotateXY(-1 * ai->GetMaster()->GetOrientation());
        }

        pos.Set(relPos.getX(), relPos.getY(), relPos.getZ(), relPos.GetMapId());
        posMap["follow"] = pos;
    }

    Unit* followTarget = AI_VALUE(Unit*, "follow target");
    std::string targetName = followTarget ? followTarget->GetName() : (requester ? requester->GetName() : "");

    // "is following X" announces the shortcut to whoever asked for it. Every
    // bot-to-bot invite ends in this shortcut, so when another pool bot asked,
    // the announcement is chat nobody asked to read.
    bool announce = !targetName.empty() &&
        !TortoiseBots::BotManager::Instance().IsBot(requester->GetGUID());

    if (sServerFacade.IsInCombat(bot))
    {
        WorldPosition loc = formation->GetLocation();
        if (Formation::IsNullLocation(loc) || loc.mapId == -1)
            return false;
        if (ai::FormationWalkRefused(ai, bot, loc.x, loc.y, loc.z))
        {
            // Only a player who typed the word hears why the walk is not made: a run's or the host's follow is not his order.
            std::string const source = event.getSource();
            if (announce && event.GetOwner() && source != "tb order" && source != "host summon")
                ai->TellPlayerNoFacing(requester, "I cannot come yet, the way would wake enemies.");
            ai->NoteFollowWalkRefused();
            return false;
        }

        if (MoveTo(loc.mapId, loc.x, loc.y, loc.z, false, false))
        {
            if (!ai->HasStrategy("silent", BotState::BOT_STATE_NON_COMBAT) && announce)
                bot->TextEmote("is following " + targetName + ".");
            TortoiseBots::place::NoteBotOrdered(bot, "follow");
            NotePlayerMove(bot, requester, event, "follow");
            return true;
        }
    }

    if (!ai->HasStrategy("silent", BotState::BOT_STATE_NON_COMBAT) && announce)
        bot->TextEmote("is following " + targetName + ".");
    TortoiseBots::place::NoteBotOrdered(bot, "follow");
    NotePlayerMove(bot, requester, event, "follow");
    return true;
}

bool StayChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;

    // Latest explicit order wins: a pending summon must not put this bot
    // back on follow when it lands.
    TortoiseBots::PlayerConvenience::Instance().NoteHoldOrder(bot->GetGUID());

    // A placement's hold ends before this stay writes its own point: the row goes and its stay strategies are cleared first, so the release
    // cannot swallow the stay given here (a bot already on its slot writes the very same point).
    TortoiseBots::place::NoteBotOrdered(bot, "stay");
    NotePlayerMove(bot, requester, event, "stay");

    ai->Reset();
    // Keep Stay in the reaction engine as well as combat/non-combat so a
    // later state transition cannot resurrect an obsolete Follow strategy.
    ai->SetMovementStrategy("stay");

    SetPosition(bot);
    SetPosition(bot, "stay");
    // The run's end stay clears the return position the stay just wrote: the release clears it after the stay, never
    // before (ReturnPositionPolicy.h). A player's own stay keeps its return position.
    if (event.GetParam() == "release")
        ResetPosition();
    // An explicit order is a fresh stay walk (StayWalkOrdered).
    TortoiseBots::StayWalkOrdered(AI_VALUE(LastMovement&, "last movement").stayWalk);
    MEM_AI_VALUE(WorldPosition, "master position")->Reset();

    PrintStrategies(ai, event);

    ai->TellPlayerNoFacing(requester, BOT_TEXT("staying"));
    return true;
}

bool GuardChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "guard");

    // Latest explicit order wins over a pending summon's follow restore.
    TortoiseBots::PlayerConvenience::Instance().NoteHoldOrder(bot->GetGUID());

    ai->Reset();
    // M4: route through the central setter so the REACTION engine cannot keep
    // a stale follow while combat/non-combat guard (same sets, plus reaction).
    ai->SetMovementStrategy("guard");

    SetPosition(bot);
    SetPosition(bot, "guard");
    MEM_AI_VALUE(WorldPosition, "master position")->Reset();

    PrintStrategies(ai, event);

    ai->TellPlayerNoFacing(requester, BOT_TEXT("guarding"));
    TortoiseBots::place::NoteBotOrdered(bot, "guard");
    return true;
}

bool FreeChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "free");

    ai->Reset();
    // M4: central setter, as above — a stale reaction follow must not survive.
    ai->SetMovementStrategy("free");

    PrintStrategies(ai, event);

    ai->TellPlayerNoFacing(requester, BOT_TEXT("free_moving"));
    TortoiseBots::place::NoteBotOrdered(bot, "free");
    return true;
}

bool WanderChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "wander");

    ai->Reset();
    ai->ChangeStrategy("+wander,-follow,-guard,-stay,-passive", BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy("-follow,-guard,-stay,-passive", BotState::BOT_STATE_COMBAT);

    PrintStrategies(ai, event);

    ai->TellPlayerNoFacing(requester, BOT_TEXT("wandering"));
    return true;
}

bool FleeChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "flee");

    ai->Reset();
    std::string movement = ai->GetDefaultMovementStrategy();
    ai->ChangeStrategy("+" + movement + ",+passive", BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy("+" + movement + ",+passive", BotState::BOT_STATE_COMBAT);
    ResetPosition();

    PrintStrategies(ai, event);

    if (bot->GetMapId() != requester->GetMapId() || sServerFacade.GetDistance2d(bot, requester) > sPlayerbotAIConfig.sightDistance)
    {
        ai->TellPlayerNoFacing(requester, BOT_TEXT("fleeing_far"));
        return true;
    }
    ai->TellPlayerNoFacing(requester, BOT_TEXT("fleeing"));
    return true;
}

bool GoawayChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "goaway");

    ai->Reset();
    ai->ChangeStrategy("+runaway", BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy("+runaway", BotState::BOT_STATE_COMBAT);
    ResetPosition();

    PrintStrategies(ai, event);

    ai->TellPlayerNoFacing(requester, "Running away");
    return true;
}

bool GrindChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;
    NotePlayerMove(bot, requester, event, "grind");

    ai->Reset();
    ai->ChangeStrategy("+grind,-passive", BotState::BOT_STATE_NON_COMBAT);
    ResetPosition();
    ai->TellPlayerNoFacing(requester, BOT_TEXT("grinding"));
    return true;
}

bool TankAttackChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;

    if (!ai->IsTank(bot))
        return false;

    NotePlayerMove(bot, requester, event, "tank attack");
    ai->Reset();
    ai->ChangeStrategy("-passive", BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy("-passive", BotState::BOT_STATE_COMBAT);
    ResetPosition();
    ai->TellPlayerNoFacing(requester, BOT_TEXT("attacking"));
    return true;
}

bool MaxDpsChatShortcutAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;

    if (!ai->ContainsStrategy(STRATEGY_TYPE_DPS))
        return false;

    ai->Reset();
    ai->ChangeStrategy("-threat,-conserve mana,-cast time,+dps debuff,+boost", BotState::BOT_STATE_COMBAT);
    ai->TellPlayerNoFacing(requester, "Max DPS!");
    return true;
}
