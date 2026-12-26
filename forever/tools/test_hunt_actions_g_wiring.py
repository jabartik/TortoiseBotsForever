#!/usr/bin/env python3
"""Wiring pins for the G-P action crash hunt.

Run:
  python3 -m unittest forever/tools/test_hunt_actions_g_wiring.py
"""
import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def read(rel):
    with open(os.path.join(ROOT, rel), "r", encoding="utf-8") as f:
        return f.read()


def body(text, signature):
    i = text.index(signature)
    depth = 0
    for k in range(text.index("{", i), len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


class TestHuntActionsGWiring(unittest.TestCase):
    def test_order_mail_loop_walks_a_mail_snapshot(self):
        mail_action = read("ai/playerbot/strategy/actions/MailAction.cpp")
        take_order = body(mail_action, "uint32_t ai::TakeOrderMail(")
        self.assertIn(
            "std::vector<Mail*> const mails(owner->GetMails().begin(), owner->GetMails().end());",
            take_order,
        )
        self.assertIn("for (Mail* mail : mails)", take_order)
        self.assertNotRegex(take_order, r"for \(auto itr = owner->GetMails\(\)\.begin\(\)")
        self.assertIn("tbhost::town::DeleteMail(bot, mail->messageID);", take_order)

    def test_relist_mail_loop_walks_a_mail_snapshot(self):
        mail_action = read("ai/playerbot/strategy/actions/MailAction.cpp")
        take_relist = body(mail_action, "uint32_t ai::TakeRelistMail(")
        self.assertIn(
            "std::vector<Mail*> const mails(owner->GetMails().begin(), owner->GetMails().end());",
            take_relist,
        )
        self.assertIn("for (Mail* mail : mails)", take_relist)
        self.assertNotRegex(take_relist, r"for \(auto itr = owner->GetMails\(\)\.begin\(\)")
        self.assertIn("DeleteEmptyRelistMail(ai, owner, mailbox, mail->messageID);", take_relist)

    def test_list_quests_skips_a_missing_quest_template(self):
        quests = read("ai/playerbot/strategy/actions/ListQuestsActions.cpp")
        list_body = body(quests, "int ListQuestsAction::ListQuests(Player* requester, bool completed")
        guard = re.search(r"if \(!pQuest\)\s*\n\s*continue;", list_body)
        self.assertIsNotNone(guard, "missing quest template null guard")
        self.assertGreater(guard.start(), list_body.index("Quest const* pQuest = sObjectMgr->GetQuestTemplate(questId);"))
        self.assertLess(guard.start(), list_body.index("chat->formatQuest(pQuest)"))


if __name__ == "__main__":
    unittest.main()
