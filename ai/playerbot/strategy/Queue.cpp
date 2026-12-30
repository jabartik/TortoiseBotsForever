
#include "playerbot/playerbot.h"
#include "Action.h"
#include "Queue.h"
#include "QueueMerge.h"
#include "host/TbPerfGuard.h"

#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/SchoolSwitchCast.h"
#include "playerbot/policy/combat/SpellSchoolChoicePolicy.h"

#include <algorithm>

using namespace ai;


ActionBasket* Queue::Push(ActionBasket *action, QueuePushInfo* info, bool markQueueScan, int checks)
{
	if (action)
    {
        // One entry per spell. With the switch off a kit's school-switch filler row is the plain "<spell>" row's cast, so the
        // two share its entry as dev's merge by name had them (a plain row that failed this tick does not leave the filler
        // retrying the same spell). With it on the filler may cast another school's nuke, so it keeps its own entry: the plain
        // row owns only its own basket, and when it cannot land (an immune main school) the filler still gets its turn.
        // The request node's own name: the node lives until the merge of the request itself, the last use below.
        std::string const& name = action->getAction()->getName();
        bool const switchOn = SchoolSwitchOn();
        std::string_view const entry = QueueEntry(name, switchOn);

        // One basket per entry, also right after a reload flipped the switch: the same spell then sits under both "<spell>
        // filler" and "<spell>", and the extra basket would let the cast be tried twice a tick for its lifetime. The later
        // basket folds into the first with the same merge rule a push uses (ownership, relevance, payload and expiry).
        ActionBasket* basket = nullptr;
        if (markQueueScan && TortoiseBots::perfguard::Recording())
            TortoiseBots::perfguard::Work("engine", "triggers.queue", name.c_str(),
                static_cast<std::int32_t>(actions.size()), checks);
        for (std::list<ActionBasket*>::iterator iter = actions.begin(); iter != actions.end();)
        {
            ActionBasket* queued = *iter;
            if (entry != QueueEntry(queued->getAction()->getName(), switchOn))
            {
                ++iter;
                continue;
            }
            if (!basket)
            {
                basket = queued;
                ++iter;
                continue;
            }
            iter = actions.erase(iter);
            // A folded basket's loan ends with the fold: it ranks by its own relevance and event like any other request,
            // and a borrowed push's fallback no longer stands for this tick.
            queued->restoreLent();
            queued->clearBorrowed();
            uint32_t const queuedSeen = queued->getLastSeenTick();
            MergeIntoEntry(basket, queued);
            basket->setLastSeenTick(std::max(basket->getLastSeenTick(), queuedSeen));
        }

        if (basket)
        {
            if (info)
            {
                // The entry's own state before this request: the chain's own when it is on loan.
                bool const loanNow = basket->isLent() && basket->getLentTick() >= action->getCreatedTick();
                info->entryId = basket->getEntryId();
                info->onLoan = loanNow;
                info->priorChain = IsChainOrigin(basket->getOrigin());
                info->priorRelevance = basket->isLent() ? basket->getOwnRelevance() : basket->getRelevance();
                info->priorEvent = basket->isLent() ? basket->getOwnEvent() : basket->getEvent();
            }
            MergeIntoEntry(basket, action);
            if (info)
                info->raised = basket->getRelevance() > info->priorRelevance;
            return basket;
        }
		actions.push_back(action);
        if (info)
        {
            info->entryId = action->getEntryId();
            info->created = true;
        }
        return action;
    }
    return nullptr;
}

void Queue::MarkLoan(QueuePushInfo const& info, float pushedRelevance, float ownRelevance, const Event& ownEvent, uint32_t tick)
{
    if (info.onLoan)
        return;
    // The entry a push named must still be queued: a fold can free it mid-batch (the school switch flipped) and a
    // later basket of that batch can be handed its address, so the record names it by id, never by address.
    std::list<ActionBasket*>::iterator const queued = std::find_if(actions.begin(), actions.end(),
        [&info](ActionBasket* basket) { return basket->getEntryId() == info.entryId; });
    if (queued == actions.end())
        return;
    ActionBasket* const entry = *queued;
    // Only the chain-owned entry the push set to the pushed rank holds a loan; one that kept a higher rank is another
    // chain's or trigger's and is not ours to put on loan.
    if (entry->isLent() || !IsChainOrigin(entry->getOrigin()) || entry->getRelevance() != pushedRelevance)
        return;
    if (info.created || !info.priorChain)
    {
        // Every push made from a lent entry is borrowed, so its entry falls back to the lending chain's own request
        // whatever rank the push used: a requeue below that rank (a relevance multiplier, a retry) would otherwise
        // keep the lender's rank and event as the entry's own for the rest of its expiry.
        entry->markLoan(ownRelevance, ownEvent, tick);
    }
    else if (info.raised)
    {
        // The entry falls back to the stronger of its prior own request and the borrowed push's: a chain that asked
        // for this action at a higher rank than the pushing chain keeps its rank and event past the loan.
        if (info.priorRelevance < ownRelevance)
            entry->markLoan(ownRelevance, ownEvent, tick);
        else
            entry->markLoan(info.priorRelevance, info.priorEvent, tick);
    }
}

ActionNode* Queue::Pop(ActionBasket* action)
{
    ActionBasket* selection = action;
    if (selection == nullptr)
    {
        float max = -400;
        for (std::list<ActionBasket*>::iterator iter = actions.begin(); iter != actions.end(); iter++)
        {
            ActionBasket* basket = *iter;
            if (basket->getRelevance() > max)
            {
                max = basket->getRelevance();
                selection = basket;
            }
        }
    }

    if (selection != nullptr)
    {
        ActionNode* action = selection->getAction();
        actions.remove(selection);
        delete selection;
        return action;
    }

    return nullptr;
}

ActionBasket* Queue::Peek()
{
    float max = -400;
    ActionBasket* selection = NULL;
    for (std::list<ActionBasket*>::iterator iter = actions.begin(); iter != actions.end(); iter++)
    {
        ActionBasket* basket = *iter;
        if (basket->getRelevance() > max)
        {
            max = basket->getRelevance();
            selection = basket;
        }
    }
    return selection;
}

int Queue::Size() const
{
	return actions.size();
}

void Queue::RemoveExpired()
{
    std::list<ActionBasket*> expired;
    uint32_t const nowMs = WorldTimer::getMSTime();
    for (std::list<ActionBasket*>::iterator iter = actions.begin(); iter != actions.end(); iter++)
    {
        ActionBasket* basket = *iter;
        if (sPlayerbotAIConfig.expireActionTime && basket->isExpired(nowMs, sPlayerbotAIConfig.expireActionTime))
            expired.push_back(basket);
    }

    for (std::list<ActionBasket*>::iterator iter = expired.begin(); iter != expired.end(); iter++)
    {
        ActionBasket* basket = *iter;
        actions.remove(basket);
        ActionNode* action = basket->getAction();
        if (action)
        {
            sLog.outDebug("Action %s is expired", action->getName().c_str());
            delete action;
        }
        delete basket;
    }
}

void Queue::Snapshot(std::vector<PendingAction>& out, size_t limit)
{
    out.clear();
    for (ActionBasket* basket : actions)
    {
        ActionNode* node = basket ? basket->getAction() : nullptr;
        if (!node)
            continue;
        out.push_back(PendingAction{ node->getName(), basket->getRelevance() });
    }
    std::sort(out.begin(), out.end(),
        [](PendingAction const& a, PendingAction const& b) { return a.relevance > b.relevance; });
    if (out.size() > limit)
        out.resize(limit);
}
