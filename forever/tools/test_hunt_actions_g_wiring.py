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
    def assert_walks_ids(self, loop):
        # A take saves the mailbox and the core frees every letter already marked deleted, so no
        # pointer is kept from one round to the next: the ids are copied first.
        self.assertNotIn("std::vector<Mail*>", loop)
        self.assertNotIn("for (Mail* mail : owner->GetMails())", loop)
        self.assertNotRegex(loop, r"for \(auto itr = owner->GetMails\(\)\.begin\(\)")
        copy = loop.index("mailIds.push_back(listed->messageID);")
        walk = loop.index("for (uint64_t const mailId : mailIds)")
        ask = loop.index("Mail* mail = owner->GetMail(mailId);", walk)
        self.assertLess(copy, walk)
        self.assertLess(walk, ask)
        return ask

    def test_order_mail_loop_walks_the_mail_ids(self):
        mail_action = read("ai/playerbot/strategy/actions/MailAction.cpp")
        take_order = body(mail_action, "uint32_t ai::TakeOrderMail(")
        self.assert_walks_ids(take_order)
        after_take = take_order[take_order.index("tbhost::town::TakeMailItem(bot, mailbox, mailId, wantedGuid)"):]
        self.assertNotIn("mail->", after_take)
        self.assertIn("Mail* current = owner->GetMail(mailId);", after_take)
        self.assertIn("tbhost::town::DeleteMail(bot, mailId);", after_take)

    def test_relist_mail_loops_walk_the_mail_ids(self):
        mail_action = read("ai/playerbot/strategy/actions/MailAction.cpp")
        take_relist = body(mail_action, "uint32_t ai::TakeRelistMail(")
        ask = self.assert_walks_ids(take_relist)
        claimed, listed = take_relist[:ask], take_relist[ask:]
        for loop, last_take in ((claimed, "TakeRelistValue("), (listed, "TakeRelistValue(")):
            after_take = loop[loop.index(last_take):].split("continue;", 1)[1]
            self.assertNotIn("mail->", after_take)
            self.assertIn("DeleteEmptyRelistMail(ai, owner, mailbox, mailId);", after_take)
        self.assertIn("uint64_t const mailId = entry.claimMailId;", claimed)

    def test_disenchant_intake_walks_the_mail_ids(self):
        service = read("forever/src/host/TbHostGuildOrderDisenchant.cpp")
        intake = body(service, "void IntakeMail(Player* bot, BotState& st, ObjectGuid const& mailbox)\n{")
        self.assertNotIn("for (Mail* mail : bot->GetMails())", intake)
        walk = intake.index("for (uint64_t const mailId : mailIds)")
        self.assertLess(intake.index("mailIds.push_back(listed->messageID);"), walk)
        self.assertLess(walk, intake.index("Mail* mail = bot->GetMail(mailId);"))
        # The take and the mail back both run core code: the letter is asked for again after them.
        after_take = intake[intake.index("tbhost::town::TakeMailItem("):]
        again = after_take.index("mail = bot->GetMail(mailId);")
        self.assertNotIn("mail->", after_take[:again])
        self.assertIn("if (!stop && mail && mail->items.empty() && mail->money == 0)", after_take[again:])

    def test_lockbox_intake_copies_the_attachment_before_the_take(self):
        service = read("forever/src/host/TbHostThievery.cpp")
        receive = body(service, "void ReceiveLockboxMail(Player* bot, BotState& st, GameObject* mailbox)\n{")
        copy = receive.index("uint64_t const attachId = info.item_guid;")
        take = receive.index("tbhost::town::TakeMailItem(bot, mailbox->GetGUID(), mailId, attachId)")
        self.assertLess(copy, take)
        self.assertNotIn("info.", receive[take:])

    def test_list_quests_counts_only_what_it_lists(self):
        quests = read("ai/playerbot/strategy/actions/ListQuestsActions.cpp")
        list_body = body(quests, "int ListQuestsAction::ListQuests(Player* requester, bool completed")
        push = list_body.index("questIds.push_back(questId);")
        condition = list_body[list_body.rindex("if (", 0, push):push]
        self.assertIn("sObjectMgr->GetQuestTemplate(questId)", condition)

    def test_unreadable_quest_focus_changes_nothing(self):
        travel = read("ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp")
        focus = body(travel, "bool FocusTravelTargetAction::Execute(Event& event)")
        refusal = focus.rindex("if (questIds.empty() && !text.empty())")   # the first one reads the numbers
        branch = body(focus[refusal:], "if (questIds.empty() && !text.empty())")
        self.assertIn('"Incorrect value "', branch)
        self.assertIn("return false;", branch)
        self.assertLess(refusal, focus.index('SET_AI_VALUE(focusQuestTravelList, "focus travel target", questIds);'))
        self.assertLess(refusal, focus.index("SetExpireIn("))

    def test_list_quests_skips_a_missing_quest_template(self):
        quests = read("ai/playerbot/strategy/actions/ListQuestsActions.cpp")
        list_body = body(quests, "int ListQuestsAction::ListQuests(Player* requester, bool completed")
        guard = re.search(r"if \(!pQuest\)\s*\n\s*continue;", list_body)
        self.assertIsNotNone(guard, "missing quest template null guard")
        self.assertGreater(guard.start(), list_body.index("Quest const* pQuest = sObjectMgr->GetQuestTemplate(questId);"))
        self.assertLess(guard.start(), list_body.index("chat->formatQuest(pQuest)"))


if __name__ == "__main__":
    unittest.main()
