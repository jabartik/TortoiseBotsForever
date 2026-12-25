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
        wire = body(behavior, "std::string BotStateLine(Player* requester, Player* bot, PlayerbotAI* ai)\n{",
                    "} // namespace")
        self.assertIn("behsvc::RosterBotStateLine(requester, bot, ai, caller, FactsOf(requester, bot, scope))", roster)
        self.assertIn("BotStateLine(requester, bot, ai)", behavior.read_text().split("void SendBotState(", 1)[1])
        for search in ("BestGiftFor(", "GetFreeInventorySlotCount(", "ObjectAccessor::", "GetMaster("):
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
    def test_spells_only_uncaps_addon_requests(self):
        action = ROOT / "ai/playerbot/strategy/actions/ListSpellsAction.cpp"
        execute = body(action, "bool ListSpellsAction::Execute(", "\n}\n")
        self.assertIn("bool const fromAddon = event.IsAddonCommand();", execute)
        self.assertIn("rowLimit = fromAddon ? spells.size() : 50", execute)
        self.assertIn("if (sent == rowLimit)\n            break;", execute)
        self.assertIn("PLAYERBOT_SECURITY_ALLOW_ALL, true, !fromAddon", execute)
        self.assertIn('if (sent < spells.size())\n        ai->TellPlayerNoFacing(requester, '
                      'std::to_string(spells.size() - sent) + " more...");', execute)

    def test_spell_request_source_survives_addon_and_chat_queues(self):
        verbs = body(HOST / "TbAddonVerbs.cpp", "void RunVerb(", "void HandleAdd(")
        commands = HOST / "player/TbPlayerCmd.cpp"
        proxy = body(commands, "bool HandleCommandProxy(", "bool HandleStatus(")
        ingress = HOST / "chat/TbChatIn.cpp"
        self.assertIn("player::Dispatch(requester, rest, true)", verbs)
        self.assertIn("Dispatch(Player* player, std::string_view rest, bool fromAddon = false)",
                      (HOST / "player/TbPlayerCmd.h").read_text())
        self.assertIn("HandleCommandProxy(player, caller, scope, AfterFirstWord(rest), fromAddon)", commands.read_text())
        self.assertIn("chatin::Hear(bot, player, chatin::KindWhisper, request.words, fromAddon)", proxy)
        self.assertIn("line.fromAddon = fromAddon;", body(ingress, "Verdict Consider(", "void Queue("))
        self.assertIn("Consider(receiver, sender, line.kind, line.lang, line.text, false);", ingress.read_text())
        self.assertIn("bool fromAddon = false", (HOST / "chat/TbChatIn.h").read_text())
        deliver = body(HOST / "TbEngineBrain.cpp", "void DeliverChat(", "void DeliverCastResults(")
        self.assertIn("HandleCommand(line.kind, line.text, *sender, line.lang, line.fromAddon)", deliver)
        ai = ROOT / "ai/playerbot"
        self.assertIn("ParseChatCommand(command, owner, holder.IsAddonCommand())", (ai / "PlayerbotAI.cpp").read_text())
        self.assertIn("ExternalEvent(param, owner, fromAddon)", (ai / "strategy/ExternalEventHelper.h").read_text())
        self.assertIn("Event(getName(), param, owner, fromAddon)",
                      (ai / "strategy/triggers/ChatCommandTrigger.h").read_text())
        event = (ai / "strategy/Event.h").read_text()
        self.assertIn("fromAddon(other.fromAddon)", event)
        self.assertIn("fromAddon = other.fromAddon;", event)

    def test_run_status_keeps_the_count_in_the_released_layout_format(self):
        status = body(HOST / "TbAddonInfo.cpp", "void HandleRunStatus(", "void HandleRunHere(")
        self.assertIn('RaidLayoutLine(std::to_string(rec->bound.size() + 1), "-", "-", "-", "-")', status)


if __name__ == "__main__":
    unittest.main()
