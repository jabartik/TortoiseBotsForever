#pragma once

#include "QueueProvenance.h"

#include <string>

namespace ai
{
    // Merges one request into the queue entry of the same spell: the one rule for a push and for the fold of two baskets
    // already queued (a reload that turned the school switch off leaves a spell's plain and filler baskets side by side).
    // Consumes `action` (the request basket and its node). `name` is the request's action name.
    template <class Basket, class Request>
inline void MergeIntoEntry(Basket* basket, Request* action)
{
    // A reference into the request's node, which is deleted only at the end here (or lives on in the entry).
    std::string const& name = action->getAction()->getName();
    bool const lender = action->getOrigin() == Origin::Trigger || action->getOrigin() == Origin::Default;
    // A loan lasts the tick that lent it: a request of a later tick ranks against the chain's own relevance and event,
    // not against a stale trigger's (the trigger that is still active lends again below, with its fresh event).
    if (basket->isLent() && basket->getLentTick() < action->getCreatedTick())
        basket->restoreLent();
    // A command, explicit order or chain request takes the entry against the chain's own relevance, not the transient
    // loan's, and only when it outranks it: a request that loses leaves this tick's loan standing. A loan set below the
    // owner (the requeue a relevance multiplier downranked) must not let a weaker request take the entry on the loan's
    // low rank, nor a stronger one wait behind it, so owners rank against the entry's own request below. A borrowed push
    // only lends its rank for the tick, so it keeps ranking against the visible one.
    bool const order = IsOrderOrigin(action->getOrigin());
    if (basket->isLent() && order && basket->getOwnRelevance() < action->getRelevance())
        basket->restoreLent();
    bool const owner = !lender && !action->isBorrowed();
    float const entryRelevance = (owner && basket->isLent()) ? basket->getOwnRelevance() : basket->getRelevance();
    bool const entryWasOrder = IsOrderOrigin(basket->getOrigin());
    // A chain, command or explicit request carries its own relevance and event: record them as the entry's own.
    // A borrowed request (pushed from a lent entry) records its own chain's fallback, never the borrowed rank and event.
    if (!lender)
    {
        if (action->isBorrowed())
            basket->noteOwnRequest(action->getFallbackRelevance(), action->getFallbackEvent());
        else
            basket->noteOwnRequest(action->getRelevance(), action->getEvent());
    }
    // A borrowed request (pushed from a lent entry) carries the lender's rank and event for that tick only. An entry
    // already on loan ranks at it like any request, but keeps its loan: its own request is what the next sweep puts
    // back, so the borrowed pair never becomes the entry's own rank and event.
    bool const borrowedIntoLoan = action->isBorrowed() && basket->isLent();
    // A borrowed push reaches the entry on the lending entry's rank. That rank is no claim on an order: when the
    // request behind the loan ranks no higher than the order, the order keeps the entry, its event and its origin.
    bool const orderKeepsEntry = action->isBorrowed() && IsOrderOrigin(basket->getOrigin()) &&
                                 action->getFallbackRelevance() <= basket->getRelevance();
    if (!orderKeepsEntry && entryRelevance < action->getRelevance())
    {
        // A trigger or default request lends its relevance and event to a chain-owned entry only while it keeps
        // re-pushing (a tick without the refresh puts the chain's own back, Engine::RevalidateQueue).
        if (EntryKeepsChainOwnership(basket->getOrigin(), action->getOrigin()))
            basket->lend(action->getRelevance(), action->getEvent(), action->getCreatedTick());
        else
        {
            // A request borrowed from another lent entry only lends its rank and event for this tick: taken as the
            // entry's own they would drop the destination's saved state for the rest of its expiry.
            if (borrowedIntoLoan)
                basket->lend(action->getRelevance(), action->getEvent(), action->getCreatedTick());
            else
            {
                basket->setRelevance(action->getRelevance());
                basket->setEvent(action->getEvent());
                basket->setRankTick(action->getCreatedTick());
                basket->clearLent();  // a non-lending owner (chain, order) replaced the loan: its payload and rank stay
            }
        }
        // The higher-relevance request is the entry's, as if it had been pushed first (dev kept one node, the same
        // action either way). A leftover filler basket must not run its switch where the plain row asked this tick.
        if (name != basket->getAction()->getName())
        {
            delete basket->getAction();
            basket->setAction(action->getAction());
            basket->setSkipPrerequisites(action->isSkipPrerequisites());
        }
        // A chain request that outranks a trigger/default entry also starts the entry's expiry clock afresh.
        if (ChainTakesEntry(basket->getOrigin(), action->getOrigin()))
            basket->setCreatedMs(action->getCreatedMs());
        // A chain-owned entry stays the chain's when a trigger or default request outranks it: the trigger lends
        // its relevance while it is active, and the entry still outlives it once it goes quiet.
        if (!EntryKeepsChainOwnership(basket->getOrigin(), action->getOrigin()))
            basket->setOrigin(action->getOrigin(), action->getSource());
    }
    // A chain request (continuer, prerequisite, again, alternative) merging into a trigger entry
    // takes the entry over whatever the relevance: a lower-relevance continuer that lost above would leave
    // the entry on its trigger origin, and the next tick's revalidation drops it once that trigger is quiet
    // (stand pull: "pull start" clears its own condition, the chained "pull action" was dropped unrun). The
    // action a chain asked for stays until its normal expiry. A quiet observation's relevance and event do not
    // survive the takeover: they are no longer the world's, and the entry must not run ahead of the work that
    // ended the trigger (a pull-end cleanup queued at that rank would lose a tie to the older entry). An entry whose
    // rank is this tick's observation still ranks as that request left it: it keeps the relevance and event for this
    // tick as a loan, with the chain's own request saved aside (a walk-up a trigger asks for at a high rank and a low
    // action also pushes as a prerequisite at +0.02 keeps its rank and event until the sweep).
    else if (ChainTakesEntry(basket->getOrigin(), action->getOrigin()))
    {
        if (basket->getRankTick() >= action->getCreatedTick())
        {
            float const ownRelevance = action->isBorrowed() ? action->getFallbackRelevance() : action->getRelevance();
            auto const ownEvent = action->isBorrowed() ? action->getFallbackEvent() : action->getEvent();
            basket->markLoan(ownRelevance, ownEvent, action->getCreatedTick());
        }
        else
        {
            basket->setRelevance(action->getRelevance());
            basket->setEvent(action->getEvent());
            basket->setRankTick(action->getCreatedTick());
        }
        // The chain's own request time starts the expiry clock: kept at the trigger entry's creation time, a
        // chain asked for at the end of its five seconds expires in the sweep before its first run (a delayed
        // "pull start" merges "pull action" into the old entry, then ends the turn). Only a chain takeover
        // resets it; a trigger or default observation that merges keeps the original cap.
        basket->setCreatedMs(action->getCreatedMs());
        basket->setOrigin(action->getOrigin(), action->getSource());
        basket->setLastSeenTick(action->getCreatedTick());
    }
    // A borrowed push is its chain's own request behind this tick's rank. When that request outranks the entry's own,
    // the entry keeps it, however low the borrowed rank was, so the loan ending never drops the stronger request. A
    // chain entry takes it as its own fallback and resumes it once the loan ends; an order's entry is handed to the
    // chain now, rank, event and origin together, so the expiry never leaves the order running the chain's payload.
    if (action->isBorrowed() &&
        action->getFallbackRelevance() > (basket->isLent() ? basket->getOwnRelevance() : basket->getRelevance()))
    {
        if (entryWasOrder)
        {
            basket->setRelevance(action->getFallbackRelevance());
            basket->setEvent(action->getFallbackEvent());
            basket->setCreatedMs(action->getCreatedMs());
            basket->setOrigin(action->getOrigin(), action->getSource());
            basket->clearLent();
            if (name != basket->getAction()->getName())
            {
                delete basket->getAction();
                basket->setAction(action->getAction());
                basket->setSkipPrerequisites(action->isSkipPrerequisites());
            }
        }
        else
        {
            basket->setOrigin(action->getOrigin(), action->getSource());
            basket->markLoan(action->getFallbackRelevance(), action->getFallbackEvent(), action->getCreatedTick());
        }
    }
    // A fresh request (trigger, default, alternative, continuer)
    // re-arms the prerequisites. The skip mark only belongs to the
    // PushAgain after a prerequisite: kept across ticks, every other
    // tick ran the action without its walk-up (out of reach, so
    // impossible) and a lower action such as follow ran instead.
    if (!action->isSkipPrerequisites())
        basket->clearSkipPrerequisites();
    // A trigger or default request that merges proves its condition is
    // current even when it loses on relevance; it does not extend the
    // entry's ms expiry, which stays the original request's cap. An
    // observation at a trigger/default entry's own rank takes the fresh
    // event with it and makes that rank this tick's, so a chain request below
    // it keeps today's payload instead of an older one. Orders and totem
    // reruns keep their own event even on a tie, and the fresh observation's
    // origin and source move with the event it refreshes. Within the same
    // tick, two equal-rank observations keep the earlier-registered trigger's
    // event and source (first-wins), while an order still overrides an
    // equal-rank trigger or default. A chain-owned entry keeps its own
    // payload: a trigger or default request only lends through the branch above.
    if (OriginObservesWorld(action->getOrigin()))
    {
        basket->setLastSeenTick(action->getCreatedTick());
        if ((basket->getOrigin() == Origin::Trigger || basket->getOrigin() == Origin::Default) &&
            action->getRelevance() >= basket->getRelevance() &&
            (basket->getRankTick() < action->getRankTick() || IsOrderOrigin(action->getOrigin())))
        {
            basket->setEvent(action->getEvent());
            basket->setRankTick(action->getRankTick());
            basket->setOrigin(action->getOrigin(), action->getSource());
        }
    }
    if (basket->getAction() != action->getAction())
    {
        auto actionNode = action->getAction();
        if (actionNode)
            delete actionNode;
    }
    delete action;
}
}
