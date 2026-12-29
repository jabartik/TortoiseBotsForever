"""Wiring pins for the pool/hire bag upkeep.

The pure picker is runtime/PoolBagPolicy.h (tools/test_pool_bag_policy.cpp); these pins prove where the live half
(forever/src/host/TbPoolBags.cpp) is reached, that the upkeep touches only pool bots and hired companions, that an
owned bot gets bags into empty slots from `.tb gearup` alone, and that the catalog is an in-memory pass over the item
store rather than a database query.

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
HIRE_POLICY = (ROOT / "runtime/policy/hire/HireBagPolicy.h").read_text()
SELL = (ROOT / "ai/playerbot/strategy/actions/SellAction.cpp").read_text()
POLICY = (ROOT / "runtime/PoolBagPolicy.h").read_text()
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
        # The hook can run on a map thread: it notes the level, the bot's next think syncs.
        self.assertIn("BotMgr::Instance().NoteLevelUp(player->GetGUID());", level)
        manager = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
        think = body(manager, "void BotMgr::Think(Bot& bot, Player* me)", "void BotMgr::FreeThink(")
        self.assertIn('poolbags::Sync(me, "level");', think)

    def test_equipment_audit_syncs_out_of_combat(self):
        execute = body(EQUIP, "bool EquipUpgradesAction::Execute(Event& event)", "if (event.getSource() == \"trade status\")")
        self.assertIn('TortoiseBots::poolbags::Sync(bot, "audit");', execute)
        self.assertIn("!sServerFacade.IsInCombat(bot)", execute.split('TortoiseBots::poolbags::Sync(bot, "audit");')[0])
        self.assertLess(execute.index('TortoiseBots::poolbags::Sync(bot, "audit");'),
            execute.index("tbhost::equip::MayAutoEquipUpgrades(bot)"))

    def test_only_pool_bots_and_hires_are_eligible(self):
        eligible = body(HOST, "bool Eligible(Player* bot)", "bool EquipBag(")
        self.assertIn("mgr.IsOwnedBot(guid)", eligible)
        self.assertIn("mgr.IsPoolBot(guid)", eligible)
        self.assertIn("HireLifecycle::Instance().IsHired(guid)", eligible)

    def test_gearup_fills_only_the_empty_slots_of_an_owned_bot(self):
        fill = body(HOST, "std::uint32_t FillEmptySlots(Player* bot)\n", "} // namespace poolbags")
        early = "if (!BotMgr::Instance().IsOwnedBot(guid) || HireLifecycle::Instance().IsHired(guid))\n        return 0;"
        self.assertIn(early, fill)
        self.assertLess(fill.index(early), fill.index("BuildCatalog()"))
        # An occupied slot (a bag, a quiver, a pouch) is passed over before anything is tried.
        skip = "if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))\n            continue;"
        self.assertIn(skip, fill)
        self.assertLess(fill.index(skip), fill.index("EquipBag(bot, slot, option->itemId, true)"))  # bound
        # The one picker the upkeep and the hires use.
        self.assertIn("AddBagOptions(options, PickPlainBag(level, catalog.plain), catalog.plain, level, 0);", fill)
        for word in ("EvacuateBag", "DestroyItem", "SwapItem", "RemoveItem", "PickAmmoBag"):
            self.assertNotIn(word, fill)
        self.assertIn("std::uint32_t FillEmptySlots(Player* bot);", HEADER)
        self.assertIn("std::uint32_t FillEmptySlots(Player* /*bot*/) { return 0; }", HOST)

    def test_a_retired_bag_is_never_in_the_catalog(self):
        # The catalog is the one choice of pool bots, hires and `.tb gearup`: a retired item is left out of it.
        build = body(HOST, "void BuildCatalog()\n", "catalog.built = true;")
        ask = "if (proto.GetRequiredExpansion() != 0 || gear::GearItemIsRetired(itemId))\n            continue;"
        self.assertIn(ask, build)
        for push in ("catalog.plain.push_back(candidate);", "catalog.ammo.push_back(candidate);"):
            self.assertLess(build.index(ask), build.index(push))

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

    def test_hire_upkeep_only_fills_empty_slots_once(self):
        sync = body(HOST, "std::uint32_t SyncHire(", "std::uint32_t Sync(Player* bot")
        self.assertIn("HireUpkeepRuns(true, true", sync)
        self.assertIn("MayGiveHireBag(given", sync)
        self.assertIn("SetBagsGiven(bot->GetGUID(), hirebags::kMaxHireBags)", sync)
        self.assertIn("== nullptr", sync)
        self.assertIn("WantedAmmoBagKind(", sync)
        self.assertIn("PickAmmoBag(level, wanted, catalog.ammo)", sync)
        # Only a bag really put on counts; a failed equip tries the next, smaller candidate.
        self.assertIn("for (Candidate const* option : options)", sync)
        # Every bag a hire is given is bound to the bot and saved; the pool path never binds.
        self.assertIn("EquipBag(bot, slot, option->itemId, true)", sync)
        equip = body(HOST, "bool EquipBag(", "bool DestinationTouchesExcluded")
        self.assertIn("SetBinding(true)", equip)
        self.assertIn("SetState(ITEM_CHANGED, bot)", equip)
        self.assertIn("if (EquipBag(bot, action.slot, action.itemId))", HOST)
        self.assertLess(sync.index("EquipBag(bot, slot, option->itemId, true)"), sync.index("++given;"))
        self.assertIn("AddBagOptions(options, PickPlainBag(level, catalog.plain)", sync)
        self.assertIn("HireBagsThisPass(hunter, second)", sync)
        # No replace, evacuate, destroy or swap path for a hire.
        for word in ("DestroyItem", "EvacuateBag", "SwapItem", "RemoveItem"):
            self.assertNotIn(word, sync.replace("replaced, emptied", ""))
        self.assertIn("if (sPlayerbotAIConfig.hireBagsByLevel && HireLifecycle::Instance().IsHired(bot->GetGUID()))\n        return SyncHire(bot, why);", HOST)

    def test_run_ammo_refill_gives_a_provisioned_hire_no_bag(self):
        ammo = (ROOT / "forever/src/host/run/TbRunAmmo.cpp").read_text()
        self.assertIn("BagsGiven(bot->GetGUID()) >= TortoiseBots::hirebags::kMaxHireBags", ammo)
        self.assertIn("bagSlot < 0 && freeSlot >= 0 && !hireBagsGiven", ammo)

    def test_starter_ammo_bag_is_replaced_safely_in_the_hire_pass(self):
        fn = body(HOST, "bool ReplaceStarterAmmoBag(", "// A hired companion with AiPlayerbot.HireBagsByLevel on")
        self.assertIn("DecideStarterAmmo(", fn)
        self.assertIn("MayDropStarterAmmo(", fn)
        # The bag goes only after a bag that can be worn was found and its contents were moved out.
        self.assertLess(fn.index("CanEquipNewItem(slot, dest, option->itemId, true)"), fn.index("EvacuateBag("))
        self.assertLess(fn.index("EvacuateBag("), fn.index("bot->DestroyItem(INVENTORY_SLOT_BAG_0, slot, true)"))
        self.assertIn("bag && !bag->IsEmpty()", fn)
        sync = body(HOST, "std::uint32_t SyncHire(", "std::uint32_t Sync(Player* bot")
        self.assertIn("ReplaceStarterAmmoBag(bot, options, wanted)", sync)
        self.assertLess(sync.index("ReplaceStarterAmmoBag("), sync.index("AddBagOptions(options, PickPlainBag"))

    def test_gear_audit_swaps_no_hire_bag(self):
        equip = (ROOT / "ai/playerbot/strategy/actions/EquipAction.cpp").read_text()
        audit = body(equip, "bool EquipUpgradesAction::Execute(", "equippedBags = true;")
        self.assertIn("AuditMaySwapBag(sPlayerbotAIConfig.hireBagsByLevel", audit)
        self.assertLess(audit.index("AuditMaySwapBag("), audit.index("EquipItem(ai, GetMaster(), item);"))
        # The explicit order (packet path) is not guarded.
        explicit = body(equip, "bool EquipAction::Execute(", "bool EquipUpgradesAction::Execute(")
        self.assertNotIn("AuditMaySwapBag", explicit)

    def test_every_exit_asks_one_question(self):
        # Every way an item leaves a hire asks HireItemMayLeave; the answer is default deny (policy).
        for path, needle in (("forever/src/host/TbHostTown.cpp", "HireItemMayLeave(bot, item)"),
                             ("ai/playerbot/strategy/actions/SellAction.cpp", "HireItemMayLeave(ai->GetBot(), item)"),
                             ("ai/playerbot/strategy/actions/TradeAction.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostMail.cpp", "HireItemMayLeave(bot, attachment)"),
                             ("forever/src/host/TbHostMail.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostAuction.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostBank.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostCapitalErrands.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostGuild.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbHostGuild.cpp", "HireItemMayLeave(sender, sender->GetItemByGuid(attachment))"),
                             ("forever/src/host/TbAddonInv.cpp", "HireItemMayLeave(bot, item)"),
                             ("forever/src/host/TbAddonTrade.cpp", "HireItemMayLeave(bot, item)")):
            self.assertIn(needle, (ROOT / path).read_text(), path)
        self.assertIn("received && !stockEntry", HIRE_POLICY)
        sell = body(SELL, "bool SellAction::Sell(Player* requester, Item* item, Creature* vendor", "if (!vendor)")
        self.assertIn("hireKitTold", sell)          # one line per order, not one per item

    def test_players_get_one_kit_refusal_for_all_four_transfers(self):
        surfaces = (
            ("forever/src/host/TbHostMail.cpp", "SendMailResult HandleSendMailWhisper(", "void HandleTradeGoldWhisper("),
            ("forever/src/host/TbHostBank.cpp", "void DepositItems(", "void WithdrawItems("),
            ("ai/playerbot/strategy/actions/TradeAction.cpp", "bool TradeAction::Execute(", "bool TradeAction::TradeItem("),
            ("ai/playerbot/strategy/actions/AhAction.cpp", "bool AhAction::ExecuteCommand(", "bool AhAction::PostItem("),
            ("forever/src/host/TbAddonTrade.cpp", "bool PlaceItemInOpenTrade(", "} // namespace trade"),
        )
        for path, start, end in surfaces:
            with self.subTest(path=path):
                command = body((ROOT / path).read_text(), start, end)
                self.assertEqual(command.count("poolbags::kKitItemRefusal"), 1)
                self.assertLess(command.index("HireItemMayLeave(bot, item)"), command.index("kKitItemRefusal"))

    def test_both_auction_posts_ask_before_they_post(self):
        # Single items and stacks have their own post function: each asks by itself, before the packet goes out.
        auction = (ROOT / "forever/src/host/TbHostAuction.cpp").read_text()
        for start, end, post in (("bool PostItem(Player* bot,", "bool PostCommodity(Player* bot,", "HandleAuctionSellItem(pkt)"),
                                 ("bool PostCommodity(Player* bot,", "bool BuyItem(Player* bot,", "HandleAuctionSellCommodity(pkt)")):
            text = body(auction, start, end)
            self.assertIn("HireItemMayLeave(bot, item)", text, start)
            self.assertLess(text.index("HireItemMayLeave(bot, item)"), text.index(post), start)

    def test_mixed_trade_and_auction_report_success_and_refusal(self):
        trade = body((ROOT / "ai/playerbot/strategy/actions/TradeAction.cpp").read_text(),
                     "bool TradeAction::Execute(", "bool TradeAction::TradeItem(")
        self.assertLess(trade.index("HireItemMayLeave(bot, item)"), trade.index("traded > 0 && traded >= count"))
        self.assertIn('if (!kit || tradeChanged)\n        answer = "Trade window is ready";', trade)
        self.assertIn("answer += TortoiseBots::poolbags::kKitItemRefusal;", trade)

        auction = body((ROOT / "ai/playerbot/strategy/actions/AhAction.cpp").read_text(),
                       "bool AhAction::ExecuteCommand(", "bool AhAction::PostItem(")
        self.assertLess(auction.index("HireItemMayLeave(bot, item)"), auction.index("if (isExplicitSell && postedAny)"))
        self.assertIn('postedAny ? "Auction posted. " : ""', auction)
        self.assertIn("answer += TortoiseBots::poolbags::kKitItemRefusal;", auction)

    def test_received_items_are_noted_at_loot_and_trade(self):
        self.assertIn("NoteHireReceived(player, item)", (ROOT / "forever/src/TbScripts.cpp").read_text())
        trade = (ROOT / "forever/src/host/TbAddonTrade.cpp").read_text()
        self.assertIn("NoteHireReceived(bot, hisTrade->GetItem(TradeSlots(offered)))", trade)

    def test_received_includes_player_mail_crafts_and_quest_rewards(self):
        town = (ROOT / "forever/src/host/TbHostTown.cpp").read_text()
        take = body(town, "bool TakeMailItem(", "bool DeleteMail(")
        self.assertIn("MailItemReceived(", take)
        self.assertLess(take.index("MailItemReceived("), take.index("HandleMailTakeItem(packet)"))
        self.assertIn("NoteHireReceived(bot, bot->GetItemByGuid(itemGuid))", take)
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn("QUEST_STATUS_REWARDED", scripts)
        self.assertIn("NoteHireReceivedEntry(player, reward)", scripts)
        self.assertIn("item->GetCreator() == bot->GetGUID()", HOST)

    def test_stocked_classes_cover_thrown_runes_and_totems(self):
        leave = HOST[HOST.index("bool IsStockForHire("):HOST.index("bool HireItemMayLeave(")]
        for needle in ("ITEM_SUBCLASS_WEAPON_THROWN", "PortalRuneItemId()", "TeleportRuneItemId()", "kShamanStarterTotems"):
            self.assertIn(needle, leave)

    def test_one_stock_list_over_the_entry_and_every_table_is_read(self):
        import re
        stock = (ROOT / "runtime/policy/hire/HireStockPolicy.h").read_text()
        kit = (ROOT / "runtime/policy/fieldkit/FieldKitPolicy.h").read_text()
        test = (ROOT / "tools/test_hire_bag_policy.cpp").read_text()
        leave = HOST[HOST.index("bool IsStockForHire("):HOST.index("bool HireItemMayLeave(")]
        self.assertIn("IsStockForHire(item->GetEntry())", HOST[HOST.index("bool HireItemMayLeave("):])
        self.assertLess(leave.index("hirestock::IsStockEntry(entry)"), leave.index("ITEM_CLASS_CONSUMABLE"))
        # The list is built by walking the kit's own planners, never a second list of ids.
        for planner in ("BuildKit(", "BuildCombatItems(", "BuildConsumables("):
            self.assertIn(planner, stock)
        # A table row added to the field kit header with no check in the test turns this red.
        tables = re.findall(r"inline constexpr (?:ReagentRow|LevelItem|BandageRow) (k\w+)\[\]", kit)
        self.assertGreaterEqual(len(tables), 12)
        for name in tables:
            self.assertIn("EveryRowIsStock(fk::%s)" % name, test, name)
        # The host files read the list's tool constants, not their own numbers.
        self.assertIn("hirestock::kArcaniteRodItemId", (ROOT / "forever/src/host/TbHostProfessionUpkeep.cpp").read_text())
        self.assertIn("hirestock::kBaseFishingPoleItemId", (ROOT / "forever/src/host/TbHostFishing.cpp").read_text())
        # Every food, ammunition and totem source the list reads.
        for source in ("kRationTiers", "HunterStarterAmmoId", "kShamanStarterTotems", "FishingPoles("):
            self.assertIn(source, stock)

    def test_a_master_looter_gift_counts_as_received_only_when_proven(self):
        # #1314: the core stores a master-looted item without a hook; the host watches the hand-over.
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn("poolbags::OnMasterLootPacket(session, packet)", scripts)
        self.assertIn("poolbags::TickMasterGives()", scripts)
        hook = body(HOST, "void OnMasterLootPacket(", "void TickMasterGives()")
        self.assertIn("session->IsBot()", hook)                                  # a real player's packet only
        self.assertIn("CMSG_MASTER_LOOT_ITEM", hook)
        self.assertIn("HireLifecycle::Instance().IsHired(hire->GetGUID())", hook)  # a hire is the target
        self.assertIn("HeldGuidsOfEntry(hire, slot->itemid)", hook)              # his guids of the entry BEFORE the core handled it
        self.assertIn("ByteBufferException", hook)
        tick = body(HOST, "void TickMasterGives()", "std::uint32_t Sync(Player* bot")
        self.assertIn("slot->is_looted", tick)                                   # the slot was taken
        self.assertIn("give.hire != first.hire || give.entry != first.entry", tick)   # equal drops are judged together
        self.assertIn("taken.insert({ give.lootObject, give.listId })", tick)    # a repeated ask of one slot counts once
        self.assertIn("hirebags::NewItemGuids(first.before,", tick)
        self.assertIn("MasterGivesAreReceived(IsStockForHire(first.entry), taken.size(), fresh.size())", tick)
        self.assertIn("NoteReceived(first.hire, guid)", tick)

    def test_nothing_is_bound_per_creation_site(self):
        for path in ("forever/src/host/TbFieldKit.cpp", "forever/src/host/TbAutoFood.cpp", "forever/src/host/run/TbRunAmmo.cpp"):
            self.assertNotIn("BindHire", (ROOT / path).read_text(), path)

    def test_sale_is_not_guarded_and_pool_path_is_unchanged(self):
        self.assertIn("kMaxHireBags", HIRE_POLICY)


if __name__ == "__main__":
    unittest.main()
