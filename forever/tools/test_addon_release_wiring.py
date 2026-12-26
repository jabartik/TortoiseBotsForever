#!/usr/bin/env python3
"""Wiring checks for the server-side addon release fixes."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "forever/src/host"


def body(path, start, end):
    _, found, section = path.read_text().partition(start)
    if not found:
        raise AssertionError(f"{path.name} is missing {start}")
    return section.split(end, 1)[0]


class AddonReleaseWiring(unittest.TestCase):
    def test_mail_proxy_uses_the_whisper_result_before_forwarding(self):
        proxy = body(HOST / "player/TbPlayerCmd.cpp", "bool HandleCommandProxy(", "bool HandleStatus(")
        mail = "tbhost::mail::TrySendMailWhisper(bot, player, request.words)"
        self.assertIn(mail, proxy)
        self.assertLess(proxy.index("Tier::Tactical"), proxy.index(mail))
        self.assertLess(proxy.index(mail), proxy.index("chatin::Hear("))
        self.assertIn('Refuse(player, "command", result->error, result->text)', proxy)
        self.assertIn('": ok " + result->text', proxy)
        whisper = body(HOST / "TbHostMail.cpp", "bool HandleWhisper(", "} // namespace mail")
        self.assertIn("TrySendMailWhisper(bot, sender, text)", whisper)
        handler = body(HOST / "TbHostMail.cpp", "std::optional<SendMailResult> TrySendMailWhisper(",
                       "bool HandleWhisper(")
        self.assertLess(handler.index("Admitted(bot, sender)"), handler.index("HandleSendMailWhisper("))
        self.assertLess(handler.index("GetAI(bot)"), handler.index("HandleSendMailWhisper("))

    def test_roster_reuses_the_gift_offer_and_refreshes_the_free_slot_count(self):
        roster = body(HOST / "TbAddonRoster.cpp", "void HandleRoster(", "void HandleAlts(")
        behavior = HOST / "TbAddonBehaviorService.cpp"
        wire = body(behavior, "std::string BotStateLine(Player* requester, Player* bot, PlayerbotAI* ai)\n{",
                    "} // namespace")
        self.assertIn("behsvc::RosterBotStateLine(requester, bot, ai, caller, FactsOf(requester, bot, scope))", roster)
        self.assertIn("BotStateLine(requester, bot, ai)", behavior.read_text().split("void SendBotState(", 1)[1])
        self.assertIn("if (bags.checked)", wire)
        self.assertIn("gift::FormatFields(bot->GetFreeInventorySlotCount(), offer)", wire)
        for search in ("BestGiftFor(", "ObjectAccessor::", "GetMaster("):
            self.assertNotIn(search, wire)

    def test_roster_requires_behavior_permission_to_show_more_than_movement(self):
        behavior = HOST / "TbAddonBehaviorService.cpp"
        owner = body(behavior, "player::Verdict OwnerVerdict(", "bool OwnerAllowed(")
        self.assertIn("player::Decide(caller, facts, player::Tier::Owner)", owner)
        self.assertIn("ClaimLifecycle::Instance().MayControl(", owner)
        named = body(behavior, "Player* FindOwnedBotByName(", "std::vector<Player*> ResolvePartyScope(")
        self.assertIn("OwnerVerdict(requester, bot, caller, FactsFor(requester, bot, bnet))", named)
        wire = body(behavior, "std::string RosterBotStateLine(", "void RegisterAddonVerbsBehaviorService(")
        self.assertIn("if (ai && OwnerVerdict(requester, bot, caller, facts) == player::Verdict::Allowed)\n"
                      "        return BotStateLine(requester, bot, ai);", wire)
        self.assertIn('return roster::BotStateText(bot->GetName(), "move=" + roster::MovementWord(bot, ai));', wire)

    def test_named_status_is_an_update(self):
        status = body(HOST / "TbAddonBehaviorService.cpp", "if (parsed.isStatus)", "BehaviorToggle const* toggle")
        self.assertIn("if (parsed.isPartyScope)\n            addon::Send(requester, roster::BotStateBegin", status)
        self.assertIn('if (parsed.isPartyScope)\n            addon::Send(requester, "TBM:BOTSTATE_END")', status)

    def test_spell_rows_start_with_spell_links(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        builder = body(action, "ListSpellsAction::GetSpellList(", "bool ListSpellsAction::Execute(")
        self.assertIn("out << spellLink", builder)
        self.assertLess(builder.index("out << spellLink"), builder.index("out << chat->formatItem(proto)"))
        self.assertIn("kMaxLineBytes", builder)

    def test_spells_send_up_to_150_rows(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        execute = action.read_text().split("bool ListSpellsAction::Execute(", 1)[1]
        self.assertIn("kMaxRows = 150", execute)
        self.assertIn("if (sent++ == kMaxRows)", execute)
        self.assertIn('" more..."', execute)
        self.assertIn("PLAYERBOT_SECURITY_ALLOW_ALL, true, false", execute)

    def test_spell_rows_are_sorted_by_precomputed_keys_before_the_limit(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        execute = action.read_text().split("bool ListSpellsAction::Execute(", 1)[1]
        self.assertIn("MakeSpellListSortKey(", execute)
        self.assertLess(execute.index("MakeSpellListSortKey("), execute.index("std::sort("))
        self.assertLess(execute.index("std::sort("), execute.index("if (sent++ == kMaxRows)"))
        self.assertIn("return first.key < second.key;", execute)
        self.assertNotIn("CompareSpells", action.read_text())
        self.assertIn('ai->TellPlayer(requester, "=== Spells ===")', execute)

    def test_spell_filters_and_reagent_division_use_checked_inputs(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        builder = body(action, "ListSpellsAction::GetSpellList(", "bool ListSpellsAction::Execute(")
        self.assertIn("ParseSpellListSkill(", builder)
        self.assertIn("ParseSpellListLevels(", builder)
        self.assertIn("levels.Allows(reqLevel)", builder)
        self.assertLess(builder.index("pSpellInfo->ReagentCount[x] <= 0"),
                        builder.index("reagentsInInventory / reagentsRequired"))

    def test_run_status_keeps_the_count_in_the_released_layout_format(self):
        status = body(HOST / "TbAddonInfo.cpp", "void HandleRunStatus(", "void HandleRunHere(")
        self.assertIn('RaidLayoutLine(std::to_string(rec->bound.size() + 1), "-", "-", "-", "-")', status)


if __name__ == "__main__":
    unittest.main()
