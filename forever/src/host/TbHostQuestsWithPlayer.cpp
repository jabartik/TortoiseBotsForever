#include "host/TbCoreGlue.h"
#include "host/TbHostQuestsWithPlayer.h"
#include "host/TbHostAltBots.h"
#include "host/TbQuestHelpers.h"
#include "host/TbRunLent.h"
#include "host/text/TbBotTexts.h"
#include "host/TbQuestsWithPlayerPure.h"
#include "TbBotMgr.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/actions/AcceptQuestAction.h"
#include "playerbot/strategy/actions/TalkToQuestGiverAction.h"

#include <set>

namespace tbhost::quests_with_player
{
namespace
{
using TortoiseBots::BotMgr;

struct Click
{
    ObjectGuid player, giver;
    uint32 questId, captured;
    bool reward;

    bool operator==(Click const& other) const
    {
        return player == other.player && questId == other.questId && reward == other.reward &&
            giver.IsEmpty() == other.giver.IsEmpty();
    }
};
PendingClicks<ObjectGuid, Click> playerClicks, pendingClicks;
std::map<ObjectGuid, std::set<std::pair<ObjectGuid, uint32>>> reportedHandIns;

bool CanQuestTogether(Player* owner, Player* bot)
{
    if (!owner || !owner->IsInWorld() || !owner->GetSession() || owner->GetSession()->IsBot() ||
        !bot || !bot->IsInWorld() || bot->IsBeingTeleported() || owner->IsBeingTeleported())
        return false;

    auto& mgr = BotMgr::Instance();
    ObjectGuid const guid = bot->GetGUID();
    uint32 const ownerAccount = owner->GetSession()->GetBattlenetAccountId();
    bool const sameMap = bot->FindMap() && bot->FindMap() == owner->FindMap() && bot->InSamePhase(owner);
    bool const sameOwner = mgr.IsOwnedBot(guid) && ownerAccount != 0 && mgr.OwnerBnetOf(guid) == ownerAccount &&
        mgr.AddingOwnerBnetOf(guid) == ownerAccount;
    return mgr.HasBrain(guid) && !mgr.LogoutRequested(guid) && !altbots::IsAutonomous(guid) &&
        IsNearbyOwnedBot(sameOwner, mgr.MasterOf(guid) == owner->GetGUID(), sameMap, bot->IsAlive(),
            sameMap ? bot->GetDistance(owner) : QuestShareRange + 1.0f);
}

CopyStatus StatusOf(Player* player, uint32 questId)
{
    switch (player->GetQuestStatus(questId))
    {
        case QUEST_STATUS_INCOMPLETE: return CopyStatus::Incomplete;
        case QUEST_STATUS_FAILED: return CopyStatus::Failed;
        case QUEST_STATUS_COMPLETE: return CopyStatus::Complete;
        case QUEST_STATUS_REWARDED: return CopyStatus::Rewarded;
        default: return CopyStatus::Missing;
    }
}

void Accept(PlayerbotAI* ai, Player* owner, Quest const* quest, WorldObject* giver)
{
    Player* bot = ai->GetBot();
    uint32 const questId = quest->GetQuestId();
    if (quest->IsPushedToPartyOnAccept() || bot->IsActiveQuest(questId) ||
        (!bot->GetPlayerSharingQuest().IsEmpty() && bot->GetSharedQuestID() == questId))
        return;

    char const* reason;
    if (!giver || !giver->hasQuest(questId))
    {
        sLog.outDebug("Quest %u could not be copied because its giver was unavailable.", questId);
        reason = "the quest giver is unavailable";
    }
    else if (!bot->CanTakeQuest(quest, false))
        reason = "I do not meet the quest requirements";
    else if (!bot->SatisfyQuestLog(false))
        reason = "my quest log is full";
    else if (!bot->CanAddQuest(quest, false))
        reason = "I cannot carry the quest items";
    else if (!::ai::AcceptAllQuestsAction::WouldAcceptQuest(ai, bot, quest, giver))
        reason = "the quest is excluded for bots";
    else
    {
        bot->AddQuestAndCheckCompletion(quest, giver);
        return;
    }
    bool const partyChat = sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.Enable", false, true);
    if (partyChat || TortoiseBots::bottexts::Enabled())
        ai->TellPlayerNoFacing(owner, "I could not take " + quest->GetLogTitle() + ": " + reason + ".",
            PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, !partyChat);
}

void HandIn(PlayerbotAI* ai, Player* owner, Quest const* quest, WorldObject* giver)
{
    Player* bot = ai->GetBot();
    uint32 const questId = quest->GetQuestId();
    if (!giver || bot->GetDistance(giver) > QuestShareRange || !giver->hasInvolvedQuest(questId))
        return;
    if (ShouldCompletePlayerCopy(StatusOf(bot, questId), sPlayerbotAIConfig.syncQuestWithPlayer))
        bot->CompleteQuest(questId);
    if (bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE || bot->GetQuestRewardStatus(questId) ||
        !bot->CanRewardQuest(quest, false) ||
        TortoiseBots::HandsInLent(bot, quest) || TortoiseBots::HandsInRation(bot, quest))
        return;
    auto choice = ::ai::TalkToQuestGiverAction(ai).ClearRewardChoice(quest);
    if (choice && quest->GetRewChoiceItemsCount() && quest->RewardChoiceItemType[*choice] != LootItemType::Item)
        choice.reset();
    auto const decision = ChooseHandIn(choice, [&](uint32 index)
    {
        return tbhost::quest::CanStoreReward(bot, quest, index, false);
    });
    if (decision == HandInDecision::Reward)
    {
        if (tbhost::quest::RewardDirect(bot, quest, *choice, giver, true))
        {
            sPlayerbotAIConfig.logEvent(ai, "QuestRewarded", quest->GetLogTitle(), std::to_string(questId));
            if (quest->GetRewChoiceItemsCount() || quest->GetRewItemsCount())
                ai->DoSpecificAction("equip upgrades");
        }
    }
    else if (reportedHandIns[bot->GetGUID()].emplace(giver->GetGUID(), questId).second)
    {
        std::string const room = decision == HandInDecision::MakeRoom ? "Make room in my bags first. " : "";
        bot->Whisper(quest->GetLogTitle() + " is ready. " + room +
            "Bring me to the giver and whisper talk.", LANG_UNIVERSAL, owner);
    }
}
}

void OnPacket(WorldSession* session, WorldPacket const& packet)
{
    bool const reward = packet.GetOpcode() == CMSG_QUEST_GIVER_CHOOSE_REWARD;
    if ((!reward && packet.GetOpcode() != CMSG_QUEST_GIVER_ACCEPT_QUEST) || !sPlayerbotAIConfig.questsWithPlayer ||
        !session || session->IsBot())
        return;
    Player* owner = session->GetPlayer();
    if (!owner || !owner->IsInWorld())
        return;

    ObjectGuid giver;
    uint32 questId;
    try
    {
        WorldPacket copy(packet); // The socket has already advanced past the opcode.
        copy >> giver >> questId;
        if (!reward)
            copy.ReadBit();
    }
    catch (ByteBufferException const&)
    {
        return;
    }
    if (giver.IsEmpty() || giver.IsPlayer() || !questId)
        return;
    CopyStatus const before = StatusOf(owner, questId);
    if (reward ? before == CopyStatus::Rewarded || owner->IsQuestRewarded(questId) : before != CopyStatus::Missing)
        return;
    playerClicks.Push(owner->GetGUID(), { owner->GetGUID(), giver, questId, uint32(GameTime::GetGameTimeMS()), reward });
}

void DistributeClicks()
{
    if (!sPlayerbotAIConfig.questsWithPlayer)
        return;
    for (auto const& [guid, clicks] : playerClicks.Drain())
    {
        Player* owner = ObjectAccessor::FindPlayer(guid);
        Group* group = owner && owner->IsInWorld() ? owner->GetGroup() : nullptr;
        for (Player* bot : LiveGroupMembers(group))
            if (CanQuestTogether(owner, bot))
                for (Click const& click : clicks)
                    pendingClicks.Push(bot->GetGUID(), click);
    }
}

void OnBotRewarded(Player* bot, std::uint32_t questId)
{
    if (!sPlayerbotAIConfig.questsWithPlayer || !sPlayerbotAIConfig.syncQuestForPlayer ||
        !BotMgr::Instance().IsOwnedBot(bot->GetGUID()))
        return;
    ObjectGuid const owner = BotMgr::Instance().MasterOf(bot->GetGUID());
    Player* commander = ObjectAccessor::FindPlayer(owner);
    if (CanQuestTogether(commander, bot) && ShouldCompletePlayerCopy(StatusOf(commander, questId), true))
        pendingClicks.Push(bot->GetGUID(), { owner, {}, questId, uint32(GameTime::GetGameTimeMS()), true });
}

void Update(PlayerbotAI* ai)
{
    if (!sPlayerbotAIConfig.questsWithPlayer)
        return;
    Player* const bot = ai->GetBot();
    for (Click const& click : pendingClicks.Take(bot->GetGUID()))
    {
        Player* owner = ObjectAccessor::FindPlayer(click.player);
        if (ClickExpired(click.captured, GameTime::GetGameTimeMS()) || !CanQuestTogether(owner, bot))
            continue;
        uint32 const questId = click.questId;
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
            continue;
        if (click.giver.IsEmpty())
        {
            if (ShouldCompletePlayerCopy(StatusOf(owner, questId), sPlayerbotAIConfig.syncQuestForPlayer))
                owner->CompleteQuest(questId);
            continue;
        }
        if (!SuccessfulClick(quest->IsRepeatable(), click.reward, StatusOf(owner, questId),
                click.reward && owner->IsQuestRewarded(questId)) || !bot->IsInSameRaidWith(owner))
            continue;
        WorldObject* giver = (click.giver.IsAnyTypeCreature() || click.giver.IsGameObject()) ?
            ObjectAccessor::GetWorldObject(*bot, click.giver) : nullptr;
        if (giver && (!giver->IsInWorld() || !giver->InSamePhase(bot)))
            giver = nullptr;
        if (click.reward)
            HandIn(ai, owner, quest, giver);
        else
            Accept(ai, owner, quest, giver);
    }
}

void ForgetBot(ObjectGuid const& bot)
{
    pendingClicks.Erase(bot);
    reportedHandIns.erase(bot);
}
}
