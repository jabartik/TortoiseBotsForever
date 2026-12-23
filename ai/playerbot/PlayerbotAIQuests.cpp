#include "playerbot/playerbot.h"
#include "PlayerbotAI.h"
#include "host/TbRunLent.h"

using namespace ai;

namespace
{
static uint32 GetQuestSlotQuestId(Player* player, uint16 slot)
{
    return GetQuestSlotIdCompat(player, slot);
}

} // namespace

bool PlayerbotAI::DropQuest(uint32 questIdToDrop)
{
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
            continue;

        if (questId == questIdToDrop)
        {
            // Dropping the quest takes its items by entry: it waits while a dungeon run's loan is one of them.
            if (TortoiseBots::HandsInLent(bot, sObjectMgr->GetQuestTemplate(questIdToDrop)))
                return false;
            RemoveQuestFromLogCompat(bot, questId);
            // The core can refuse: true only when the quest really left the log.
            if (bot->FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE)
                return false;
            if (Quest const* q = sObjectMgr->GetQuestTemplate(questIdToDrop))
                sPlayerbotAIConfig.logEvent(this, "QuestDropped", QuestTitleCompat(q), std::to_string(questIdToDrop));
            return true;
        }
    }
    return false;
}

char const* PlayerbotAI::WhyQuestKept(uint32 questId)
{
    if (TortoiseBots::HandsInLent(bot, sObjectMgr->GetQuestTemplate(questId)))
        return "That quest stays in my log for now: it uses an item lent for the dungeon run.";
    return "The game did not let me drop that quest (one of its items cannot be removed, a filled bag for example).";
}

std::vector<const Quest*> PlayerbotAI::GetAllCurrentQuests()
{
    std::vector<const Quest*> result;

    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
        {
            continue;
        }

        result.push_back(sObjectMgr->GetQuestTemplate(questId));
    }

    return result;
}

std::vector<const Quest*> PlayerbotAI::GetCurrentIncompleteQuests()
{
    std::vector<const Quest*> result;

    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
        {
            continue;
        }

        QuestStatus status = bot->GetQuestStatus(questId);
        if (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_NONE)
        {
            result.push_back(sObjectMgr->GetQuestTemplate(questId));
        }
    }

    return result;
}

std::set<uint32> PlayerbotAI::GetAllCurrentQuestIds()
{
    std::set<uint32> result;

    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
        {
            continue;
        }

        result.insert(questId);
    }

    return result;
}

std::set<uint32> PlayerbotAI::GetCurrentIncompleteQuestIds()
{
    std::set<uint32> result;

    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
        {
            continue;
        }

        QuestStatus status = bot->GetQuestStatus(questId);
        if (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_NONE)
        {
            result.insert(questId);
        }
    }

    return result;
}

const Quest* PlayerbotAI::GetCurrentIncompleteQuestWithId(uint32 pQuestId)
{
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
            continue;

        QuestStatus status = bot->GetQuestStatus(questId);
        if (pQuestId == questId && status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_NONE)
            return sObjectMgr->GetQuestTemplate(questId);
    }

    return nullptr;
}

bool PlayerbotAI::HasCurrentIncompleteQuestWithId(uint32 pQuestId)
{
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
            continue;

        QuestStatus status = bot->GetQuestStatus(questId);
        if (pQuestId == questId && status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_NONE)
            return true;
    }

    return false;
}

/*
* @return vector of pair<quest, count>
*/
std::vector<std::pair<const Quest*, uint32>> PlayerbotAI::GetCurrentQuestsRequiringItemId(uint32 itemId)
{
    std::vector<std::pair<const Quest*, uint32>> result;

    if (!itemId)
    {
        return result;
    }

    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = GetQuestSlotQuestId(bot, slot);
        if (!questId)
            continue;

        QuestStatus status = bot->GetQuestStatus(questId);
        const Quest* quest = sObjectMgr->GetQuestTemplate(questId);
        for (auto const& required : QuestRequiredItemsCompat(quest))
        {
            if (required.first == itemId)
            {
                result.push_back(std::pair(quest, required.second));
                break;
            }
        }
    }

    return result;
}
