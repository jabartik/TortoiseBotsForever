// Standalone regression test for carried action-basket provenance (w26):
// which origin an engine push creates, which carried basket a tick may drop,
// and the millisecond expiry boundary. Self-contained (the header is pure std).
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -I ai/playerbot/strategy tools/test_queue_provenance.cpp -o /tmp/test_queue_provenance
#include <cstdio>
#include <cstdint>
#include <string>

#include "../ai/playerbot/strategy/QueueProvenance.h"
#include "../ai/playerbot/strategy/QueueMerge.h"

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

using ai::Origin;
using ai::OriginFromPushType;
using ai::OriginObservesWorld;
using ai::BasketSurvivesRevalidation;
using ai::BasketExpired;
using ai::IsChainOrigin;
using ai::IsOrderOrigin;
using ai::ChainTakesEntry;
using ai::EntryKeepsChainOwnership;
using ai::MergeIntoEntry;

// Minimal basket/request/node shapes for driving the shipped QueueMerge.h merge rule without the engine.
struct FakeEvent { int code = 0; };
struct FakeNode
{
    std::string name;
    explicit FakeNode(std::string n) : name(n) {}
    std::string const& getName() const { return name; }    // by reference, as ActionNode's: a use after free shows
};
struct FakeBasket
{
    FakeNode* action;
    float relevance;
    bool skipPrerequisites;
    FakeEvent event;
    Origin origin;
    void* source;
    uint32_t createdMs;
    uint32_t createdTick;
    uint32_t lastSeenTick;
    bool lent = false;
    float ownRelevance = 0.0f;
    FakeEvent ownEvent;
    uint32_t lentTick = 0;
    uint32_t rankTick;
    uint32_t ownTick = 0;
    bool borrowed = false;
    float fallbackRelevance = 0.0f;
    FakeEvent fallbackEvent;

    FakeBasket(std::string name, float rel, Origin org, uint32_t tick, uint32_t ms, int ev = 0)
        : action(new FakeNode(name)), relevance(rel), skipPrerequisites(false), event{ev}, origin(org),
          source(nullptr), createdMs(ms), createdTick(tick), lastSeenTick(tick), rankTick(tick) {}

    FakeNode* getAction() { return action; }
    void setAction(FakeNode* a) { action = a; }
    bool isSkipPrerequisites() { return skipPrerequisites; }
    void setSkipPrerequisites(bool skip) { skipPrerequisites = skip; }
    void clearSkipPrerequisites() { skipPrerequisites = false; }
    float getRelevance() { return relevance; }
    void setRelevance(float r) { relevance = r; }
    FakeEvent getEvent() { return event; }
    void setEvent(FakeEvent e) { event = e; }
    Origin getOrigin() const { return origin; }
    void* getSource() const { return source; }
    uint32_t getCreatedTick() const { return createdTick; }
    uint32_t getCreatedMs() const { return createdMs; }
    void setCreatedMs(uint32_t ms) { createdMs = ms; }
    uint32_t getLastSeenTick() const { return lastSeenTick; }
    void setLastSeenTick(uint32_t tick) { if (tick > lastSeenTick) lastSeenTick = tick; }
    void lend(float r, const FakeEvent& ev, uint32_t tick)
    {
        if (!lent) { ownRelevance = relevance; ownEvent = event; ownTick = rankTick; lent = true; }
        relevance = r; event = ev; lentTick = tick; rankTick = tick;
    }
    void noteOwnRequest(float r, const FakeEvent& ev)
    {
        if (lent && ownRelevance < r) { ownRelevance = r; ownEvent = ev; }
    }
    void setBorrowed(float r, const FakeEvent& ev) { borrowed = true; fallbackRelevance = r; fallbackEvent = ev; }
    bool isBorrowed() const { return borrowed; }
    float getFallbackRelevance() const { return fallbackRelevance; }
    FakeEvent getFallbackEvent() const { return fallbackEvent; }
    bool isLent() const { return lent; }
    float getOwnRelevance() const { return ownRelevance; }
    FakeEvent getOwnEvent() const { return ownEvent; }
    void markLoan(float own, const FakeEvent& ev, uint32_t tick) { lent = true; ownRelevance = own; ownEvent = ev; ownTick = tick; lentTick = tick; rankTick = tick; }
    uint32_t getLentTick() const { return lentTick; }
    void restoreLent() { if (lent) { relevance = ownRelevance; event = ownEvent; rankTick = ownTick; lent = false; } }
    void clearLent() { lent = false; }
    uint32_t getRankTick() const { return rankTick; }
    void setRankTick(uint32_t tick) { rankTick = tick; }
    void setOrigin(Origin o, void* s) { origin = o; source = s; }
};

int main()
{
    // 1. Every engine push type maps to its origin; an unknown one is explicit.
    {
        CHECK(OriginFromPushType("trigger") == Origin::Trigger);
        CHECK(OriginFromPushType("default") == Origin::Default);
        CHECK(OriginFromPushType("command") == Origin::Command);
        CHECK(OriginFromPushType("prereq") == Origin::Prerequisite);
        CHECK(OriginFromPushType("alt") == Origin::Alternative);
        CHECK(OriginFromPushType("cont") == Origin::Continuer);
        CHECK(OriginFromPushType("again") == Origin::Again);
        CHECK(OriginFromPushType("totem") == Origin::TotemRerun);
        CHECK(OriginFromPushType("explicit") == Origin::Explicit);
        CHECK(OriginFromPushType(nullptr) == Origin::Explicit);
    }

    // 2. Only observations of the world refresh an entry's last-seen tick.
    {
        CHECK(OriginObservesWorld(Origin::Trigger));
        CHECK(OriginObservesWorld(Origin::Default));
        CHECK(OriginObservesWorld(Origin::Command));
        CHECK(OriginObservesWorld(Origin::Explicit));
        CHECK(!OriginObservesWorld(Origin::Prerequisite));
        CHECK(!OriginObservesWorld(Origin::Alternative));
        CHECK(!OriginObservesWorld(Origin::Continuer));
        CHECK(!OriginObservesWorld(Origin::Again));
        CHECK(!OriginObservesWorld(Origin::TotemRerun));
    }

    // 3. Revalidation: a carried trigger basket lives only while its source is
    //    active; a default lives only if this tick re-pushed it; commands and
    //    execution chains always stay until expiry.
    {
        // Trigger basket, not seen this tick.
        CHECK(BasketSurvivesRevalidation(Origin::Trigger, false, true));
        CHECK(!BasketSurvivesRevalidation(Origin::Trigger, false, false));
        // Trigger basket whose condition held again this tick.
        CHECK(BasketSurvivesRevalidation(Origin::Trigger, true, false));
        // Default basket: the fresh push is this tick's, an old one is backlog.
        CHECK(BasketSurvivesRevalidation(Origin::Default, true, false));
        CHECK(!BasketSurvivesRevalidation(Origin::Default, false, false));
        CHECK(!BasketSurvivesRevalidation(Origin::Default, false, true));
        // Orders and chains are not observations of the world.
        const Origin stays[] = {Origin::Command, Origin::Explicit, Origin::Prerequisite,
                                Origin::Alternative, Origin::Continuer, Origin::Again,
                                Origin::TotemRerun};
        for (Origin origin : stays)
        {
            CHECK(BasketSurvivesRevalidation(origin, false, false));
            CHECK(BasketSurvivesRevalidation(origin, false, true));
            CHECK(BasketSurvivesRevalidation(origin, true, false));
        }
    }

    // 3b. A chain request that merges into a trigger/default entry takes it over, so a trigger that went quiet
    //     does not drop what a chain asked for. Trigger T pushes A(30)+B(30); A runs and its follow-on B(10)
    //     merges (it loses on relevance); next tick T is inactive: B must be kept and run.
    {
        CHECK(IsChainOrigin(Origin::Continuer));
        CHECK(IsChainOrigin(Origin::Prerequisite));
        CHECK(IsChainOrigin(Origin::Again));
        CHECK(IsChainOrigin(Origin::Alternative));
        CHECK(!IsChainOrigin(Origin::Trigger));
        CHECK(!IsChainOrigin(Origin::Default));
        CHECK(!IsChainOrigin(Origin::Command));
        CHECK(!IsChainOrigin(Origin::Explicit));
        CHECK(!IsChainOrigin(Origin::TotemRerun));

        // Queue::Push merge: entry B queued by trigger T, the continuer merges in.
        Origin entry = Origin::Trigger;
        if (ChainTakesEntry(entry, Origin::Continuer)) entry = Origin::Continuer;
        CHECK(entry == Origin::Continuer);
        // Next tick: T inactive, entry carried from an earlier tick.
        CHECK(BasketSurvivesRevalidation(entry, false, false));
        // Before the fix the entry kept its trigger origin and was dropped.
        CHECK(!BasketSurvivesRevalidation(Origin::Trigger, false, false));

        // Ownership never moves back: a trigger/default merge into a chain-owned entry keeps the chain's origin.
        CHECK(EntryKeepsChainOwnership(Origin::Continuer, Origin::Trigger));
        CHECK(EntryKeepsChainOwnership(Origin::Again, Origin::Default));
        CHECK(!EntryKeepsChainOwnership(Origin::Trigger, Origin::Trigger));
        CHECK(!EntryKeepsChainOwnership(Origin::Continuer, Origin::Command));
        CHECK(!EntryKeepsChainOwnership(Origin::Continuer, Origin::Explicit));

        // A default entry is taken over too (a chain request pushed by a falling default action carries a negative
        // relevance below the default's -200 offset); chain and order entries are left alone.
        CHECK(ChainTakesEntry(Origin::Default, Origin::Again));
        CHECK(!ChainTakesEntry(Origin::Command, Origin::Continuer));
        CHECK(!ChainTakesEntry(Origin::Continuer, Origin::Continuer));
        // A trigger or default request never takes the entry as a chain: a stale trigger is still dropped.
        CHECK(!ChainTakesEntry(Origin::Trigger, Origin::Trigger));
        CHECK(!ChainTakesEntry(Origin::Trigger, Origin::Default));
        CHECK(!ChainTakesEntry(Origin::Default, Origin::Trigger));
        CHECK(!BasketSurvivesRevalidation(Origin::Trigger, false, false));
    }

    // 3c. An order is a command or an explicit order, and nothing else: a borrowed boost must not displace it.
    {
        CHECK(IsOrderOrigin(Origin::Command));
        CHECK(IsOrderOrigin(Origin::Explicit));
        CHECK(!IsOrderOrigin(Origin::Trigger));
        CHECK(!IsOrderOrigin(Origin::Default));
        CHECK(!IsOrderOrigin(Origin::Prerequisite));
        CHECK(!IsOrderOrigin(Origin::Alternative));
        CHECK(!IsOrderOrigin(Origin::Continuer));
        CHECK(!IsOrderOrigin(Origin::Again));
        CHECK(!IsOrderOrigin(Origin::TotemRerun));
    }

    // 3d. The shipped QueueMerge.h rule, driven through fake baskets: a default entry is outranked by an ordinary
    //     chain request, and a default action's own failed-alternative request carries a negative relevance that can
    //     sit below another default entry; a default request cannot outrank a positive chain entry but can lend to a
    //     negative chain entry left by a default action; a lower chain request takes a trigger entry at its own
    //     relevance; and a loan from a quiet trigger ends on the next tick's first push, restoring the chain's own
    //     relevance and event.
    {
        FakeBasket def("shadow ward", -172.5f, Origin::Default, 4, 100, 1);
        MergeIntoEntry(&def, new FakeBasket("shadow ward", 0.02f, Origin::Prerequisite, 5, 500, 2));
        CHECK(def.origin == Origin::Prerequisite);
        CHECK(def.relevance == 0.02f);
        CHECK(def.event.code == 2);
        CHECK(def.createdMs == 500);
        delete def.action;

        FakeBasket lowDefault("cheap shot", -188.0f, Origin::Default, 1, 100, 1);
        MergeIntoEntry(&lowDefault, new FakeBasket("cheap shot", -188.97f, Origin::Alternative, 2, 200, 6));
        CHECK(lowDefault.origin == Origin::Alternative);
        CHECK(lowDefault.relevance == -188.97f);
        CHECK(lowDefault.event.code == 6);
        CHECK(lowDefault.createdMs == 200);
        delete lowDefault.action;

        FakeBasket lowChain("cheap shot", -188.97f, Origin::Alternative, 1, 100, 5);
        MergeIntoEntry(&lowChain, new FakeBasket("cheap shot", -188.0f, Origin::Default, 2, 200, 7));
        CHECK(lowChain.origin == Origin::Alternative);
        CHECK(lowChain.relevance == -188.0f);
        CHECK(lowChain.event.code == 7);
        CHECK(lowChain.lent);
        CHECK(lowChain.getOwnRelevance() == -188.97f);
        CHECK(lowChain.lastSeenTick == 2);
        delete lowChain.action;

        FakeBasket chain("shadow ward", 10.0f, Origin::Continuer, 1, 100, 1);
        MergeIntoEntry(&chain, new FakeBasket("shadow ward", -172.5f, Origin::Default, 2, 200, 9));
        CHECK(chain.origin == Origin::Continuer);
        CHECK(chain.relevance == 10.0f);
        CHECK(chain.event.code == 1);
        CHECK(!chain.lent);
        CHECK(chain.createdMs == 100);
        CHECK(chain.lastSeenTick == 2);
        delete chain.action;

        FakeBasket trigger("pull action", 30.0f, Origin::Trigger, 1, 100, 1);
        MergeIntoEntry(&trigger, new FakeBasket("pull action", 10.0f, Origin::Continuer, 2, 100, 3));
        CHECK(trigger.origin == Origin::Continuer);
        CHECK(trigger.relevance == 10.0f);
        CHECK(trigger.event.code == 3);
        CHECK(trigger.createdMs == 100);
        delete trigger.action;

        // The trigger's rank is this tick's observation (same tick): the chain takes the entry but the entry keeps the
        // trigger's relevance and event as a one-tick loan, the chain's own request saved aside.
        FakeBasket sameTick("pull action", 30.0f, Origin::Trigger, 1, 100, 1);
        MergeIntoEntry(&sameTick, new FakeBasket("pull action", 10.0f, Origin::Continuer, 1, 100, 3));
        CHECK(sameTick.origin == Origin::Continuer);
        CHECK(sameTick.relevance == 30.0f);
        CHECK(sameTick.event.code == 1);
        CHECK(sameTick.lent);
        CHECK(sameTick.getOwnRelevance() == 10.0f);
        CHECK(sameTick.ownEvent.code == 3);
        delete sameTick.action;

        FakeBasket loaned("pull action", 30.0f, Origin::Continuer, 1, 100, 9);
        loaned.lent = true;
        loaned.ownRelevance = 10.0f;
        loaned.ownEvent = FakeEvent{1};
        loaned.lentTick = 1;
        MergeIntoEntry(&loaned, new FakeBasket("pull action", 10.0f, Origin::Continuer, 2, 200, 4));
        CHECK(loaned.origin == Origin::Continuer);
        CHECK(loaned.relevance == 10.0f);
        CHECK(loaned.event.code == 1);
        CHECK(!loaned.lent);
        delete loaned.action;
    }

    // 4. Expiry is precise to the millisecond and wrap-safe.
    {
        const uint32_t t = 1000;
        const uint32_t expire = 5000;
        CHECK(!BasketExpired(t, t, expire));
        CHECK(!BasketExpired(t, t + expire - 1, expire));
        CHECK(BasketExpired(t, t + expire, expire));
        CHECK(BasketExpired(t, t + expire + 1, expire));
        // Zero disables expiry (the engine gates on the config being nonzero).
        CHECK(!BasketExpired(t, t + 1000000, 0));
        // Approaching the 32-bit wrap, the unsigned difference stays a small age.
        const uint32_t nearWrap = 0xFFFFFFFFu - 1000;
        CHECK(!BasketExpired(nearWrap, nearWrap + 999, expire));
        CHECK(BasketExpired(nearWrap, nearWrap + 5000, expire));
    }

    std::printf("test_queue_provenance: %d checks passed\n", checks);
    return 0;
}
