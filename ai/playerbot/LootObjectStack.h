#pragma once
#include "playerbot.h"
#include <map>
#include <utility>

namespace ai
{
    class ItemQualifier;

    class LootObject
    {
    public:
        LootObject() : skillId(0), reqSkillValue(0), reqItem(0) {}
        // playerOrder marks an explicit order (a player's "use" on a chest, a commander's loot
        // act): Refresh keeps a chest holding only common loot instead of dropping it on the
        // automatic pickup filter. The flag lives on the object because GetWorldObject and the
        // open-loot path Refresh it again from the guid alone.
        LootObject(Player* bot, ObjectGuid guid, bool playerOrder);
        LootObject(const LootObject& other);

    public:
        bool IsEmpty() { return !guid; }
        // why (optional): the condition that refused, a short constant ("bags-full", "not-for-quest", "in-use"...).
        bool IsLootPossible(Player* bot, char const** why = nullptr);

        // True when a game object's loot holds a resolved roll this bot won and the core
        // kept on it (LootItem::rollWinnerGUID). Static because the open path asks the
        // question from the raw object, the same object Refresh classifies.
        static bool HoldsWonLoot(Player* bot, GameObject* go);

        // #940: an activated chest an explicit order may reopen (ai::AllowReopenOrderedChest): loot this bot may take is
        // left in it (an item for it or gold) and no other player on the map has its window open.
        static bool ReopenableByOrder(Player* bot, GameObject* go, bool playerOrder);

        // This bot needs something from the node: an objective on the object itself, the node's own quest, or a quest
        // item in its loot. For a herb, GameObject::ActivateToQuest no longer answers that (true for everybody since
        // ForeverCore 0.1.44).
        static bool NeedsQuestFromNode(Player* bot, GameObject* go);

        // True when the bot stands inside the server's own loot range of this object (see the
        // implementation): creatures use the 3D Player::GetMaxLootDistance rule, game objects
        // INTERACTION_DISTANCE. One rule for "can loot", "far from loot target" and "open loot".
        bool IsInLootRange(Player* bot);

        void Refresh(Player* bot, ObjectGuid guid, bool debug = false);
        WorldObject* GetWorldObject(Player* bot);
        ObjectGuid guid;
        bool playerOrder = false;

        uint32 skillId;
        uint32 reqSkillValue;
        uint32 reqItem;
    };

    class LootTarget
    {
    public:
        LootTarget(ObjectGuid guid, bool playerOrder = false);
        LootTarget(LootTarget const& other);

    public:
        LootTarget& operator=(LootTarget const& other);
        bool operator< (const LootTarget& other) const;

    public:
        ObjectGuid guid;
        time_t asOfTime;
        // The order that queued this entry (a player's "add all loot" on a chest): OrderByDistance
        // builds its LootObject with it, or a chest holding only common loot is cleared on Refresh
        // before the selection ever sees it.
        bool playerOrder;
    };

    class LootTargetList : public std::set<LootTarget>
    {
    public:
        void shrink(time_t fromTime);
    };

    class LootObjectStack
    {
    public:
        LootObjectStack(Player* bot) : bot(bot) {}

    public:
        bool Add(ObjectGuid guid, bool playerOrder = false);
        bool Contains(ObjectGuid guid) const { return availableLoot.find(LootTarget(guid)) != availableLoot.end(); }
        // The open step: takes the object out of the queue and keeps the order/won-loot marks
        // for the window it is about to open (corpses and chests raise "loot response" later).
        void Dequeue(ObjectGuid guid);
        // Done or given up: unqueues the object and erases its marks so they cannot pass to a
        // later window on the same guid.
        void Remove(ObjectGuid guid);
        void Clear();
        bool CanLoot(float maxDistance);
        LootObject GetLoot(float maxDistance = 0);

        // True when the master is close enough to the object (creature corpses only, as for
        // "loot" and "far from loot target") that approaching it will not break the follow
        // leash. Shared predicate so loot availability, target selection and the move-to-loot
        // trigger cannot disagree.
        bool IsWithinMasterLootRange(LootObject& loot);

        // Bounded give-up for corpses we cannot path to (see MoveToLootAction).
        // A corpse is retried a few times; after that it is ignored until the
        // failure memory ages out, so it cannot pin the loot chain forever.
        void NoteApproachFailure(ObjectGuid guid);
        bool IsAbandoned(ObjectGuid guid);
        // A loot window from this object paid out (see StoreLootAction): the attempts
        // counted so far were not a wedge, so a multi-use ore vein is not abandoned
        // after its third mine.
        void ForgetFailures(ObjectGuid guid);
        // A loot window that gave this bot nothing (the server refused it, or every item
        // was blocked by a roll, view-only or not wanted) is abandoned at once: the corpse
        // stays lootable for the core, so "add all loot" would re-queue it and "open loot"
        // would re-open it every few seconds on the same spot. Same TTL as above.
        void Abandon(ObjectGuid guid);
        // A player's explicit "loot" order on this object: it clears the failure memory and any
        // left-for-player window on this source so an earlier abandon or leave cannot silently
        // veto the order, and marks the object so the window it opens takes its quest/key items
        // and does not record a new abandon (StoreLootAction consumes the mark before the item
        // loop; the open step Dequeue keeps it, Remove/Abandon/Clear drop it).
        void NotePlayerOrder(ObjectGuid guid);
        bool TakePlayerOrder(ObjectGuid guid);
        // Read-only peek at the player-order mark (same 120 s TTL): the walk wake guard asks
        // whether a real order stands on this object without consuming the mark the window reads.
        bool HasPlayerOrder(ObjectGuid guid) const;
        // The automatic won-roll pass queuing a source for a roll this bot won: it clears the
        // failure memory so an earlier abandon cannot veto the fetch, but it is not a player
        // order: the window still leaves a quest/key item for the real player and does not
        // clear the leave window (TakeWonLootFetch consumes the mark).
        void NoteWonLootFetch(ObjectGuid guid);
        bool TakeWonLootFetch(ObjectGuid guid);
        // Read-only peek at the won-loot fetch mark (the won-loot pending window, 180 s): the fetch is the bot's own walk.
        bool HasWonLootFetch(ObjectGuid guid) const;
        // A won-roll fetch refused by the idle-pack walk guard: the source stays queued and is
        // held out of the stack for kWonLootPackHoldSec (20 s), then offered again while the
        // corpse is still there (IsAbandoned reads the hold; a real order clears it).
        void HoldWonLootFetch(ObjectGuid guid);
        // A quest/key item left on this source for a real player of the party: the source stays out of the
        // stack for the leave window (60 s), then reopens so the bot takes the item when it may.
        void LeftItemForPlayer(ObjectGuid guid, uint32 itemId);
        bool LeftItemForPlayerDue(ObjectGuid guid, uint32 itemId);
        void ClearLeftItemForPlayer(ObjectGuid guid, uint32 itemId);

    public:
        std::vector<LootObject> OrderByDistance(float maxDistance = 0);

    private:
        static const uint32 MAX_APPROACH_FAILURES = 3;
        static const time_t APPROACH_FAILURE_TTL = 120;  // seconds

        Player* bot;
        LootTargetList availableLoot;
        std::map<ObjectGuid, std::pair<uint32, time_t> > approachFailures;
        std::map<ObjectGuid, time_t> playerOrders;
        std::map<ObjectGuid, time_t> wonLootFetches;
        std::map<ObjectGuid, time_t> wonLootHolds;
        std::map<ObjectGuid, std::map<uint32, time_t> > playerLeaves;
    };

};
