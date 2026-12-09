#pragma once

// Automatic game-object pickup. Open world props anyone can take (festive
// mugs, feast food, goblets) hold only common or poor items; bots leave them
// unless one of their quests needs the object or an item in it. Gathering
// nodes, chests that ask for a key or a skill, and open chests that can hold
// something better than common (treasure, tomes) are picked up as before.
//
// The filter only decides what a bot picks up on its own: an object a player
// or a commander ordered looted (the Deadmines gunpowder chest, which holds
// only a common key) is always allowed.
namespace ai
{
    struct GameObjectPickupFacts
    {
        bool isChest = false;            // GAMEOBJECT_TYPE_CHEST
        bool keyOrSkillLocked = false;   // lock asks for an item or a gathering/lockpick skill
        bool questObject = false;        // the object or one of its loot items is needed for a quest
        bool onlyCommonLoot = false;     // every possible item is common or poor quality
        bool playerOrder = false;        // a player or a commander explicitly ordered this object
    };

    inline bool AllowGameObjectPickup(GameObjectPickupFacts const& facts)
    {
        if (facts.playerOrder)
            return true;
        if (!facts.isChest || facts.keyOrSkillLocked || facts.questObject)
            return true;
        return !facts.onlyCommonLoot;
    }

    // A chest keeps GO_ACTIVATED while any of its items is still unlooted: DoLootRelease
    // only leaves that state once the loot is fully taken. So an activated chest is not
    // necessarily spent, but the only case a bot may open it again is a resolved roll
    // whose item the core kept there for the winner (LootItem::rollWinnerGUID, set when
    // the bags were full). Every other activated object is another player's open window
    // or a spent node and stays refused.
    inline bool AllowActivatedChestLoot(bool isChest, bool activated, bool holdsWonLootForBot)
    {
        return activated && isChest && holdsWonLootForBot;
    }

    // #940: an explicit order (a player's use, a commander's or a run's loot act) may also reopen an activated chest
    // whose window closed with loot still in it: a Zul'Farrak grave its own order opened releases its dead, the fight
    // closes the window, and the core leaves the chest GO_ACTIVATED (WorldSession::DoLootRelease). Only while loot this
    // bot may take is left (OrderedChestLootLeft below) and no one else has the chest's window open; a spent chest, one
    // another player is looting, or a plain activated object stays refused. The two rules add up: a won roll
    // (AllowActivatedChestLoot) reopens a chest for its winner with or without an order, this one only for an order.
    inline bool AllowReopenOrderedChest(bool isChest, bool activated, bool playerOrder, bool lootLeftForBot,
        bool anotherLooter)
    {
        return isChest && activated && playerOrder && lootLeftForBot && !anotherLooter;
    }

    // The "loot this bot may take is left" of AllowReopenOrderedChest. Loot::hasItemFor reads only quest/conditional and
    // free-for-all items, so the normal items of a group-loot chest (a grave's greens and whites) are read apart: one
    // unlooted item the core shows this bot as takeable (LootItem::GetUiTypeForPlayer ALLOW_LOOT 0 or OWNER 4; a roll
    // still running, a master-loot or a locked item is not this bot's to take now).
    constexpr int kLootSlotAllowLoot = 0, kLootSlotOwner = 4;
    inline bool LootSlotTakeable(bool shown, int uiType)
    {
        return shown && (uiType == kLootSlotAllowLoot || uiType == kLootSlotOwner);
    }
    inline bool OrderedChestLootLeft(bool looted, bool questOrFfaItemForBot, bool gold, bool normalItemTakeable)
    {
        return !looted && (questOrFfaItemForBot || gold || normalItemTakeable);
    }
}
