"""A chest that keeps a won roll for this bot is re-looted while still GO_ACTIVATED (#452).

The core opens a chest by setting GO_ACTIVATED and only leaves that state once the loot is
fully taken (WorldSession::DoLootRelease), so a resolved roll whose item stayed for the
winner leaves the chest activated. The rule itself is pure
(ai/playerbot/policy/loot/GameObjectPickupPolicy.h, tested in
tools/test_game_object_pickup_policy.cpp); this pins every gate that used to refuse the
activated chest:
- LootObject::Refresh keeps the object when it is GO_READY or an activated chest holding
  this bot's won roll (otherwise OrderByDistance clears the guid and nothing can select it);
- LootObject::IsLootPossible passes the same object through its "in use" rejection;
- OpenLootAction::DoLoot opens it instead of refusing GO_ACTIVATED.

Run: python3 -m unittest tools.test_chest_won_loot_wiring
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
STACK = (ROOT / "ai/playerbot/LootObjectStack.cpp").read_text(encoding="utf-8")
HEADER = (ROOT / "ai/playerbot/LootObjectStack.h").read_text(encoding="utf-8")
ACTION = (ROOT / "ai/playerbot/strategy/actions/LootAction.cpp").read_text(encoding="utf-8")
POLICY = (ROOT / "ai/playerbot/policy/loot/GameObjectPickupPolicy.h").read_text(encoding="utf-8")


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i) + len(end)]


class ChestWonLootWiringTest(unittest.TestCase):
    def test_refresh_keeps_an_activated_chest_holding_the_win(self):
        refresh = body(STACK, "void LootObject::Refresh(")
        self.assertIn("go->GetGoType() == GAMEOBJECT_TYPE_CHEST &&", refresh)
        self.assertIn("(go->getLootState() == GO_READY ||", refresh)
        self.assertIn("ai::AllowActivatedChestLoot(true, go->getLootState() == GO_ACTIVATED, HoldsWonLoot(bot, go))", refresh)

    def test_loot_possible_passes_the_win_through_the_in_use_gate(self):
        possible = body(STACK, "bool LootObject::IsLootPossible(")
        self.assertIn("bool const holdsGoWonLoot = goLoot && ai::HasWonLootFor(*goLoot, bot);", possible)
        self.assertIn("ai::AllowActivatedChestLoot(go->GetGoType() == GAMEOBJECT_TYPE_CHEST,", possible)
        self.assertIn("go->getLootState() == GO_ACTIVATED, holdsGoWonLoot)", possible)
        # A plain activated object still never passes.
        self.assertIn("go->GetGoState() == GO_STATE_ACTIVE", possible)

    def test_open_loot_opens_the_activated_chest_for_the_win(self):
        do_loot = body(ACTION, "bool OpenLootAction::DoLoot(")
        self.assertIn("go->GetGoState() == GO_STATE_ACTIVE", do_loot)
        self.assertIn("ai::AllowActivatedChestLoot(go->GetGoType() == GAMEOBJECT_TYPE_CHEST,", do_loot)
        self.assertIn("go->getLootState() == GO_ACTIVATED, LootObject::HoldsWonLoot(bot, go)", do_loot)

    def test_won_loot_fetch_mark_uses_the_pending_window(self):
        for name in ("NoteWonLootFetch", "HasWonLootFetch", "TakeWonLootFetch"):
            self.assertIn("WonLootFetchMarkFresh", body(STACK, name + "(ObjectGuid guid)"))

    def test_the_won_loot_read_is_the_corpse_rule_on_the_object_loot(self):
        holds = body(STACK, "bool LootObject::HoldsWonLoot(", "\n}\n")
        self.assertIn("go->GetLootForPlayer(bot)", holds)
        self.assertIn("ai::HasWonLootFor(*loot, bot)", holds)
        self.assertIn("static bool HoldsWonLoot(Player* bot, GameObject* go);", HEADER)

    def test_only_an_activated_chest_with_the_win_may_pass(self):
        rule = body(POLICY, "inline bool AllowActivatedChestLoot(")
        self.assertIn("return activated && isChest && holdsWonLootForBot;", rule)

    # #940: an explicit order also reopens an activated chest with loot left for this bot and no other looter (a grave
    # whose window its own fight closed). Every gate that lets the won roll through lets the order through too.
    def test_every_gate_lets_an_ordered_reopen_through(self):
        refresh = body(STACK, "void LootObject::Refresh(")
        self.assertIn("ReopenableByOrder(bot, go, playerOrder)", refresh)
        possible = body(STACK, "bool LootObject::IsLootPossible(")
        self.assertIn("!ReopenableByOrder(bot, go, playerOrder)", possible)
        do_loot = body(ACTION, "bool OpenLootAction::DoLoot(")
        self.assertIn("!LootObject::ReopenableByOrder(bot, go, lootObject.playerOrder)", do_loot)
        self.assertIn("static bool ReopenableByOrder(Player* bot, GameObject* go, bool playerOrder);", HEADER)

    def test_the_reopen_reads_loot_left_and_other_looters(self):
        reopen = body(STACK, "bool LootObject::ReopenableByOrder(")
        self.assertIn("go->getLootState() != GO_ACTIVATED", reopen)
        self.assertIn("item.GetUiTypeForPlayer(bot, *loot)", reopen)
        self.assertIn("ai::OrderedChestLootLeft(loot->isLooted(), loot->hasItemFor(bot), loot->gold > 0,", reopen)
        self.assertIn("normalItemTakeable", reopen)
        self.assertIn("player != bot && player->GetLootByWorldObjectGUID(go->GetGUID())", reopen)
        self.assertIn("ai::AllowReopenOrderedChest(", reopen)
        rule = body(POLICY, "inline bool AllowReopenOrderedChest(")
        self.assertIn("return isChest && activated && playerOrder && lootLeftForBot && !anotherLooter;", rule)

    def test_player_led_dungeon_leaves_the_gunpowder_crate(self):
        refresh = body(STACK, "void LootObject::Refresh(")
        self.assertRegex(refresh, r"IsPlayerLedDungeonLoot\(bot\) && HasDungeonObjectItem\(go\)\)\s+this->guid.Clear\(\);")
        check = body(STACK, "static bool HasDungeonObjectItem(")
        for token in ("LOCK_KEY_ITEM", "ITEM_SPELLTRIGGER_ON_USE", "TARGET_FLAG_GAMEOBJECT", "GetExplicitTargetMask()"):
            self.assertIn(token, check)

    def test_order_can_still_loot_the_crate(self):
        refresh = body(STACK, "void LootObject::Refresh(")
        self.assertRegex(refresh, r"if \([^\n]*&& !playerOrder[^\n]*\n\s+IsPlayerLedDungeonLoot\(bot\)")
        queue = body(STACK, "std::vector<LootObject> LootObjectStack::OrderByDistance(")
        self.assertIn("LootObject lootObject(bot, guid, i->playerOrder);", queue)

    def test_normal_chest_keeps_its_existing_checks(self):
        refresh = body(STACK, "void LootObject::Refresh(")
        self.assertIn("HasDungeonObjectItem(go)", refresh)
        self.assertLess(refresh.index("IsCommonWorldProp("), refresh.index("HasDungeonObjectItem("))
        common = body(STACK, "static bool IsCommonWorldProp(")
        self.assertIn("ItemUsageValue::IsNeededForQuest(bot, itemId)", common)
        check = body(STACK, "static bool HasDungeonObjectItem(")
        self.assertIn("byEntry.try_emplace(go->GetEntry(), false)", check)
        self.assertIn("return cached->second;", check)

    def test_bot_led_run_bypasses_the_crate_check(self):
        self.assertIn("static bool IsPlayerLedDungeonLoot(", STACK)
        scope = body(STACK, "static bool IsPlayerLedDungeonLoot(")
        self.assertIn("!map->IsDungeon() || map->IsRaid()", scope)
        self.assertIn("!leader->GetSession()->IsBot()", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)


if __name__ == "__main__":
    unittest.main()
