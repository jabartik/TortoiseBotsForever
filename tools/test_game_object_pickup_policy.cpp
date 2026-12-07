// Automatic game-object pickup: open world props holding only common items
// (Empty Festive Mug) stay on the ground unless a quest needs them; nodes,
// locked chests and open chests with better loot keep working. An explicit
// order (the Deadmines gunpowder chest, its common key) is always allowed.
// The one activated object a bot may reopen is a chest holding its won roll.
//
//   g++ -std=c++17 -Wall -Wextra tools/test_game_object_pickup_policy.cpp -o /tmp/test_game_object_pickup

#include "../ai/playerbot/policy/loot/GameObjectPickupPolicy.h"

#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

static GameObjectPickupFacts OpenChest()
{
    GameObjectPickupFacts facts;
    facts.isChest = true;
    return facts;
}

int main()
{
    GameObjectPickupFacts mug = OpenChest();
    mug.onlyCommonLoot = true;
    CHECK(!AllowGameObjectPickup(mug));

    GameObjectPickupFacts questMug = mug;
    questMug.questObject = true;
    CHECK(AllowGameObjectPickup(questMug));

    GameObjectPickupFacts treasure = OpenChest();
    CHECK(AllowGameObjectPickup(treasure));

    GameObjectPickupFacts node = mug;
    node.keyOrSkillLocked = true;
    CHECK(AllowGameObjectPickup(node));

    GameObjectPickupFacts notChest;
    notChest.onlyCommonLoot = true;
    CHECK(AllowGameObjectPickup(notChest));

    // The Deadmines gunpowder chest (GO 17155): a chest with an open lock, only common loot
    // (loot 2882 -> item 5397, class Key) and no quest link. A commander's loot order must
    // reach it; the bot's own pickup sweep still skips it.
    GameObjectPickupFacts orderedChest = OpenChest();
    orderedChest.onlyCommonLoot = true;
    orderedChest.playerOrder = true;
    CHECK(AllowGameObjectPickup(orderedChest));

    GameObjectPickupFacts orderedMug = mug;
    orderedMug.playerOrder = true;
    CHECK(AllowGameObjectPickup(orderedMug));

    // Same facts, no order: the filter still refuses it.
    GameObjectPickupFacts unorderedChest = orderedChest;
    unorderedChest.playerOrder = false;
    CHECK(!AllowGameObjectPickup(unorderedChest));

    // An opened chest stays GO_ACTIVATED while any item is unlooted. It is this bot's to
    // reopen only when the loot holds a resolved roll the core kept for it.
    CHECK(AllowActivatedChestLoot(true, true, true));
    CHECK(!AllowActivatedChestLoot(true, true, false));
    CHECK(!AllowActivatedChestLoot(true, false, true));
    CHECK(!AllowActivatedChestLoot(false, true, true));

    // #940: an explicit order reopens an activated chest with loot left for this bot and no other looter (a Zul'Farrak
    // grave whose window its own fight closed); never without the order, a spent one, another looter's or a non-chest.
    CHECK(AllowReopenOrderedChest(true, true, true, true, false));
    CHECK(!AllowReopenOrderedChest(true, true, false, true, false)); // the bot's own pickup: no
    CHECK(!AllowReopenOrderedChest(true, true, true, false, false)); // spent (nothing left for this bot)
    CHECK(!AllowReopenOrderedChest(true, true, true, true, true));   // another player has its window open
    CHECK(!AllowReopenOrderedChest(true, false, true, true, false)); // not activated (ready: the normal open)
    CHECK(!AllowReopenOrderedChest(false, true, true, true, false)); // not a chest

    // #940 round 5: a grave with a normal group-loot item left and no gold is loot left (hasItemFor sees only quest/FFA).
    CHECK(OrderedChestLootLeft(false, false, false, true));          // normal item left, no gold
    CHECK(OrderedChestLootLeft(false, true, false, false));          // a quest or FFA item for the bot
    CHECK(OrderedChestLootLeft(false, false, true, false));          // gold
    CHECK(!OrderedChestLootLeft(false, false, false, false));        // nothing this bot may take
    CHECK(!OrderedChestLootLeft(true, true, true, true));            // looted out
    CHECK(LootSlotTakeable(true, kLootSlotAllowLoot));
    CHECK(LootSlotTakeable(true, kLootSlotOwner));
    CHECK(!LootSlotTakeable(true, 1));                               // a roll still running
    CHECK(!LootSlotTakeable(true, 2));                               // locked (shown in red)
    CHECK(!LootSlotTakeable(true, 3));                               // master loot
    CHECK(!LootSlotTakeable(false, kLootSlotAllowLoot));             // not shown to this bot

    std::printf("OK (%d checks)\n", checks);
    return 0;
}
