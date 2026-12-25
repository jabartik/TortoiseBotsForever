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

    def test_roster_reuses_behavior_state_without_refreshing_bags(self):
        roster = body(HOST / "TbAddonRoster.cpp", "void HandleRoster(", "void HandleAlts(")
        behavior = HOST / "TbAddonBehaviorService.cpp"
        wire = body(behavior, "std::string BotStateLine(", "void RegisterAddonVerbsBehaviorService(")
        self.assertIn("behsvc::BotStateLine(requester, bot, ai)", roster)
        self.assertIn("BotStateLine(requester, bot, ai)", behavior.read_text().split("void SendBotState(", 1)[1])
        for search in ("BestGiftFor(", "GetFreeInventorySlotCount(", "ObjectAccessor::", "GetMaster("):
            self.assertNotIn(search, wire)

    def test_named_status_is_an_update(self):
        status = body(HOST / "TbAddonBehaviorService.cpp", "if (parsed.isStatus)", "BehaviorToggle const* toggle")
        self.assertIn("if (parsed.isPartyScope)\n            addon::Send(requester, roster::BotStateBegin", status)
        self.assertIn('if (parsed.isPartyScope)\n            addon::Send(requester, "TBM:BOTSTATE_END")', status)

    def test_spell_rows_start_with_spell_links_and_all_rows_are_sent(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        builder = body(action, "ListSpellsAction::GetSpellList(", "bool ListSpellsAction::Execute(")
        self.assertIn("out << spellLink", builder)
        self.assertLess(builder.index("out << spellLink"), builder.index("out << chat->formatItem(proto)"))
        self.assertIn("kMaxLineBytes", builder)
        execute = action.read_text().split("bool ListSpellsAction::Execute(", 1)[1]
        self.assertNotIn("50", execute)
        self.assertNotIn("more...", execute)
        self.assertIn("PLAYERBOT_SECURITY_ALLOW_ALL, true, false", execute)

    def test_run_status_does_not_send_a_placeholder_as_a_tank(self):
        status = body(HOST / "TbAddonInfo.cpp", "void HandleRunStatus(", "void HandleRunHere(")
        self.assertIn('RaidLayoutLine(std::to_string(rec->bound.size() + 1), "", "", "", "")', status)


if __name__ == "__main__":
    unittest.main()
