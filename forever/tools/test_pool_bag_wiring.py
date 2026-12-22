"""Wiring pins for the pool/hire bag upkeep.

The pure picker is runtime/PoolBagPolicy.h (tools/test_pool_bag_policy.cpp); these pins prove where the live half
(forever/src/host/TbPoolBags.cpp) is reached, that only pool bots and hired companions are touched, and that the
catalog is an in-memory pass over the item store rather than a database query.

Run:
  python3 forever/tools/test_pool_bag_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
HOST = (ROOT / "forever/src/host/TbPoolBags.cpp").read_text()
HEADER = (ROOT / "forever/src/host/TbPoolBags.h").read_text()
EQUIP = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()
SELL = (ROOT / "ai/playerbot/strategy/actions/SellAction.cpp").read_text()
POLICY = (ROOT / "runtime/PoolBagPolicy.h").read_text()
HIRE_POLICY = (ROOT / "runtime/policy/hire/HireBagPolicy.h").read_text()
TEST = (ROOT / "tools/test_pool_bag_policy.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class PoolBagWiring(unittest.TestCase):
    def test_catalog_is_built_at_world_start(self):
        world = body(SCRIPTS, "void OnWorldInitialized() override", "void OnStartup() override")
        self.assertIn("TortoiseBots::poolbags::BuildCatalog();", world)
        self.assertIn("GetItemTemplateStore()", HOST)
        self.assertIn("catalog.built = true;", HOST)

    def test_login_syncs_after_the_spawn_kit(self):
        login = body(SCRIPTS, "void OnLogin(Player* player, bool /*firstLogin*/) override", "void OnLevelChanged")
        self.assertIn('TortoiseBots::poolbags::Sync(player, "login");', login)
        self.assertLess(login.index("TortoiseBots::poolspawn::SeedSpawnKit(player);"),
            login.index('TortoiseBots::poolbags::Sync(player, "login");'))

    def test_level_hook_syncs(self):
        level = body(SCRIPTS, "void OnLevelChanged(Player* player, uint8 /*oldLevel*/) override", "void OnFreeTalentPointsChanged")
        self.assertIn('TortoiseBots::poolbags::Sync(player, "level");', level)

    def test_equipment_audit_syncs_out_of_combat(self):
        execute = body(EQUIP, "bool EquipUpgradesAction::Execute(Event& event)", "if (event.getSource() == \"trade status\")")
        self.assertIn('TortoiseBots::poolbags::Sync(bot, "audit");', execute)
        self.assertIn("!sServerFacade.IsInCombat(bot)", execute.split('TortoiseBots::poolbags::Sync(bot, "audit");')[0])
        self.assertLess(execute.index('TortoiseBots::poolbags::Sync(bot, "audit");'),
            execute.index("tbhost::equip::MayAutoEquipUpgrades(bot)"))

    def test_only_pool_bots_and_hires_are_eligible(self):
        eligible = body(HOST, "bool Eligible(Player* bot)", "Item* EquipBag(")
        self.assertIn("mgr.IsOwnedBot(guid)", eligible)
        self.assertIn("mgr.IsPoolBot(guid)", eligible)
        self.assertIn("HireLifecycle::Instance().IsHired(guid)", eligible)

    def test_catalog_is_not_a_database_read(self):
        for needle in ("CharacterDatabase", "WorldDatabase", "Query(", "TbCharStore", "SELECT "):
            self.assertNotIn(needle, HOST)
        self.assertIn("proto.GetMaxCount() != 1", HOST)  # four slots cannot take one unique bag
        self.assertIn("ITEM_FLAG_UNIQUE_EQUIPPABLE", HOST)

    def test_bag_equip_goes_through_the_core(self):
        self.assertIn("bot->CanEquipNewItem(slot, dest, itemId, false)", HOST)
        self.assertIn("bot->EquipNewItem(dest, itemId, ItemContext::NONE, true)", HOST)
        self.assertIn("EvacuateBag(bot, action.slot, replaceSlots)", HOST)
        self.assertIn("bag->IsEmpty()", HOST)

    def test_policy_ladder_and_test_exist(self):
        self.assertIn("kPlainBagBaselineSlots = 16", POLICY)
        self.assertIn("kPlainBagTierTwoLevel = 40", POLICY)
        self.assertIn("kPlainBagTierThreeLevel = 60", POLICY)
        self.assertIn("PickPlainBag", TEST)
        self.assertIn("PickAmmoBag", TEST)
        self.assertIn("AmmoBagIsUpgrade", TEST)

    def test_header_declares_the_live_half(self):
        self.assertIn("void BuildCatalog();", HEADER)
        self.assertIn("std::uint32_t Sync(Player* bot, char const* why);", HEADER)
        self.assertIn("bool IsGivenHireBag(Player* bot, Item* item);", HEADER)

    def test_hire_bags_are_remembered_in_the_hire_record(self):
        # Ours = the item guid is in the hire's record; no creator or soulbound flag is read from the item.
        given = body(HOST, "bool IsGivenHireBag(Player* bot, Item* item)", "namespace\n{\n\n// A bag of ours")
        self.assertIn("IsGivenBag(bot->GetGUID(), item->GetGUID().GetCounter())", given)
        self.assertNotIn("GetCreator", HOST)
        self.assertNotIn("SetCreator", HOST)
        self.assertNotIn("IsSoulBound", HOST)
        self.assertIn("AddGivenBag(bot->GetGUID(), item->GetGUID().GetCounter())", HOST)
        self.assertIn("SetBinding(true)", HOST)
        self.assertIn("BagsTracked(bot->GetGUID())", HOST)
        self.assertIn("TrackBags(bot->GetGUID())", HOST)

    def test_hire_swap_wears_the_new_bag_before_the_old_one_goes(self):
        swap = body(HOST, "bool ReplaceOurBag(", "std::uint32_t SyncHire(")
        self.assertIn("CanEquipNewItem(slot, equipDest, itemId, true)", swap)
        self.assertLess(swap.index("WearBySwap(bot, fresh, slot)"), swap.index("DestroyItem("))
        self.assertLess(swap.index("MayDestroyOldHireBag"), swap.index("DestroyItem("))
        self.assertIn("IsGivenHireBag(bot, old)", swap)
        # No path outside the swap destroys a bag.
        hire = body(HOST, "bool IsGivenHireBag(Player* bot, Item* item)", "std::uint32_t Sync(Player* bot")
        self.assertEqual(hire.count("DestroyItem("), 1)

    def test_hire_upkeep_is_scoped_to_hires_with_the_key_on(self):
        self.assertIn("sPlayerbotAIConfig.hireBagsByLevel", HOST)
        self.assertIn("if (HireBagsOn(bot))\n        return SyncHire(bot, why);", HOST)
        sync = body(HOST, "std::uint32_t SyncHire(", "std::uint32_t Sync(Player* bot")
        self.assertIn("bot->IsInCombat()", sync)
        self.assertIn("MaySwapHireBag(", sync)
        self.assertIn("FillSlot(", sync)

    def test_hire_fill_reuses_a_loose_bag_of_ours(self):
        fill = body(HOST, "bool FillSlot(", "bool ReplaceOurBag(")
        self.assertIn("ChooseHireFill(", fill)
        self.assertIn("HireFill::ReuseLoose", fill)

    def test_stub_has_the_given_bag_check(self):
        stub = HOST[HOST.rindex("#else"):]
        self.assertIn("bool IsGivenHireBag(", stub)

    def test_sell_refuses_a_given_hire_bag(self):
        sell = body(SELL, "bool SellAction::Sell(Player* requester, Item* item, Creature* vendor",
            "SellKeepingBalance")
        self.assertIn("IsGivenHireBag(ai->GetBot(), item)", sell)
        self.assertIn("RunGivenItems::Has", sell)

    def test_hire_policy_ladder_and_test_exist(self):
        self.assertIn("kDefaultHireBagTable", HIRE_POLICY)
        self.assertIn("1:16:4500,40:18:14155,60:20:14156", HIRE_POLICY)
        self.assertIn("PickHireBag", HIRE_POLICY)
        self.assertIn("MayReplaceHireBag", HIRE_POLICY)
        self.assertIn("ChooseHireFill", HIRE_POLICY)
        self.assertIn("struct GivenBags", HIRE_POLICY)


if __name__ == "__main__":
    unittest.main()
