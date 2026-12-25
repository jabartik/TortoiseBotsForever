#!/usr/bin/env python3
"""A member the run calls back to its fight point walks before its next cast (#1265, Scarlet Library t4b).

The walk back weighs 1.5 and Frostbolt 11: the recalled mage cast to the end of the fight. Behind
TortoiseBots.Run.RecallWalkFirst (default 1) the combat stay strategy offers the same walk above the casts, only while the
run has the member's recall walk out (RunRecallPolicy.h, tools/test_run_recall_policy.cpp).

Run: python3 tools/test_run_recall_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(text, head):
    start = text.index(head)
    return text[start:text.index("\n}\n", start)]


class RunRecallWiring(unittest.TestCase):
    def test_the_recall_walk_outweighs_the_casts_in_a_fight_only(self):
        text = read("ai/playerbot/strategy/generic/StayStrategy.cpp")
        combat = body(text, "void StayStrategy::InitCombatTriggers(")
        self.assertIn('new TriggerNode(\n        "run recall",', combat)
        self.assertIn('new NextAction("return to stay position", 95.0f)', combat)
        self.assertNotIn("run recall", body(text, "void StayStrategy::InitNonCombatTriggers("))

    def test_the_trigger_is_registered_in_both_contexts(self):
        for rel in ("ai/playerbot/strategy/triggers/TriggerContext.h", "forever/src/slice/SliceAiObjectContext.cpp"):
            self.assertIn('creators["run recall"]', read(rel), rel)

    def test_the_trigger_asks_the_key_first_then_the_run_and_the_policy(self):
        text = read("ai/playerbot/strategy/triggers/GenericTriggers.cpp")
        run = body(text, "bool RunRecallTrigger::IsActive()")
        # read at config load (TbLiveKeys.cpp); it ships on
        self.assertIn('flag("TortoiseBots.Run.RecallWalkFirst", true)', read("forever/src/host/TbLiveKeys.cpp"))
        key = run.index("tbhost::livekeys::Get().recallWalkFirst")
        self.assertLess(key, run.index("TortoiseBots::run::RunRecallOf(bot)"))
        self.assertIn("bot->getAttackers()", run)
        self.assertIn("f.casting = bot->IsNonMeleeSpellCast(false, false, true);", run)
        # The running cast is remembered by its cast id, never a time: a pushback keeps waiting, a chained next cast does not.
        self.assertIn("cast->m_castId", run)
        self.assertNotIn("recallCastUntilMs", run)
        self.assertNotIn("GetTimer()", run)
        self.assertIn("else if (castId != recallCastId)", run)
        self.assertIn("recallCastId = ObjectGuid();", run)
        self.assertIn("f.castElapsed = f.casting && recallCastSpent;", run)
        # A healer's heal/resurrect chain is never cut while somebody is under 60 % (dead included as 0 %).
        self.assertIn("f.healer = PlayerbotAI::IsHeal(bot);", run)
        self.assertIn("f.healNeeded = f.healer && RecallPartyMemberUnderPct(bot, 60.0f);", run)
        self.assertIn("if (!sServerFacade.IsAlive(member) || member->GetHealthPct() < pct)", text)
        self.assertNotIn("sPlayerbotAIConfig.criticalHealth", run[run.index("ai::RunRecallFacts f;"):])
        self.assertIn("ReturnToStayPositionTrigger::IsActive()", run)
        self.assertIn("return ai::RunRecallWalksFirst(f) &&", run)

    def test_the_host_answers_only_for_a_live_recall_of_a_running_run(self):
        run = body(read("forever/src/host/run/TbRun.cpp"), "bool RunRecallOf(Player* member)")
        for part in ("DungeonRun::State::Running", "standHoldRecallWalkMs != 0", "standHoldRecallName == member->GetName()",
                     "DungeonRun::StandTankHoldKeeps("):
            self.assertIn(part, run)

    def test_the_trigger_is_asked_on_every_tick(self):
        # The 2 s interval of the stay walk's trigger let the next cast start before another look.
        head = read("ai/playerbot/strategy/triggers/GenericTriggers.h")
        start = head.index("class RunRecallTrigger")
        self.assertIn("checkInterval = 1;", head[start:head.index("};", start)])

    def test_the_run_alone_says_when_the_member_is_back(self):
        # Dire Maul North: the stand is 4.4 yd from the fight point, the run calls the mage off it; no distance rule of our own.
        run = body(read("ai/playerbot/strategy/triggers/GenericTriggers.cpp"), "bool RunRecallTrigger::IsActive()")
        self.assertIn("f.recalled = TortoiseBots::run::RunRecallOf(bot);", run)
        for text in (run, read("ai/playerbot/policy/combat/RunRecallPolicy.h")):
            self.assertNotIn("backYd", text)

    def test_the_key_ships_on(self):
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), r"(?m)^TortoiseBots\.Run\.RecallWalkFirst\s*=\s*1\s*$")

    def test_the_lead_tank_walks_back_before_he_attacks(self):
        # Scholomance r3 step 223: three walk orders in 10 s, the tank stayed 18.4 yd off the fight point (1.5 against his attacks).
        run = body(read("ai/playerbot/strategy/triggers/GenericTriggers.cpp"), "bool RunRecallTrigger::IsActive()")
        key = run.index('tbhost::livekeys::Get().standHoldWalkFirst')
        self.assertLess(key, run.index("TortoiseBots::run::StandHoldWalkOfLead(bot)"))
        # Ahead of the member recall's own key: one key on is enough for its own walk.
        self.assertLess(key, run.index('tbhost::livekeys::Get().recallWalkFirst'))
        self.assertIn("for (Group::MemberSlot const& slot : group->GetMemberSlots())", run)
        self.assertIn("lead.healerInDanger = ai::StandWalkHealerInDanger(members, sPlayerbotAIConfig.criticalHealth);", run)
        self.assertIn("if (ai::StandHoldWalksFirst(lead) && ReturnToStayPositionTrigger::IsActive())", run)

    def test_the_host_answers_only_for_the_lead_on_his_walk_back(self):
        run = body(read("forever/src/host/run/TbRun.cpp"), "bool StandHoldWalkOfLead(Player* bot)")
        for part in ("rec->leader == bot->GetGUID()", "DungeonRun::State::Running", "DungeonRun::StandHoldOwnsTankNow(rec->run)",
                     # Not before the walk order went out: his stay point is still the firing stand until then.
                     "rec->run.standHoldWalked"):
            self.assertIn(part, run)

    def test_the_lead_key_ships_off(self):
        self.assertRegex(read("forever/conf/tortoisebots.conf.dist"), r"(?m)^TortoiseBots\.Run\.StandHoldWalkFirst\s*=\s*0\s*$")


if __name__ == "__main__":
    unittest.main()
