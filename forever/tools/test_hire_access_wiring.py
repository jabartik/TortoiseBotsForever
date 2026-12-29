#!/usr/bin/env python3
"""Wiring pins for raid entry of hired companions (ForeverCore 0.1.44 entry requirements).

The pure rules are forever/tools/test_hire_access.cpp. This file pins the seams: a hire the companions could not follow
is refused before anything is charged, both outside (a raid preset) and inside the instance; a companion is given what
the hirer holds, as the core's access table asks; the hirer is never given anything.

Run:
  python3 -m unittest forever/tools/test_hire_access_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HIRE = ROOT / "forever" / "src" / "host" / "hire"


def read(path):
    return path.read_text()


def between(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


class HireAccessWiring(unittest.TestCase):
    def setUp(self):
        self.provision = read(HIRE / "TbHireProvision.cpp")
        self.raid = read(HIRE / "TbHireRaid.cpp")

    def test_a_hire_inside_an_instance_is_refused_before_a_character_or_a_fee(self):
        hire = between(self.provision, "Outcome Hire(Player* hirer", "void Update(uint32_t diff)")
        refusal = hire.index("AttunementRefusal(hirer, hirer->GetMapId())")
        self.assertLess(refusal, hire.index("AcquireHireAccount("))
        self.assertIn("hirer->GetMap()->Instanceable()", hire[:refusal])

    def test_a_raid_preset_is_refused_before_the_job_is_queued(self):
        plan = between(self.raid, "RaidPlan PrepareRaid(", "} // namespace")
        self.assertIn("RaidHireMap(hirer->GetMap()->IsRaid(), hirer->GetMapId(), preset)", plan)
        refusal = plan.index("AttunementRefusal(hirer, map)")
        self.assertIn('plan.code = "attunement";', plan[refusal:])
        raid = between(self.raid, "RaidOutcome Raid(Player* hirer", "void UpdateRaid(")
        refusal = raid.index("if (quoteOnly || !out.accepted)")
        self.assertLess(raid.index("PrepareRaid("), refusal)
        self.assertLess(refusal, raid.index("group->ConvertToRaid();"))
        self.assertLess(refusal, raid.index("g_raidJobs.push_back("))

    def test_companions_get_what_the_hirer_holds_and_the_hirer_nothing(self):
        create = between(self.provision, "bool StepCreate(Pending& pending)", "bool PlaceBesideHirer(")
        self.assertLess(create.index("CollectCompanionAccess(hirer, pending);"), create.index("hirer->ModifyMoney("))
        provision = between(self.provision, "bool Provision(Player* bot", "void SendParty(")
        self.assertLess(provision.index("GrantCompanionAccess(bot, pending)"),
                        provision.index("poolbags::BindHireInventory(bot);"))
        for write in ("hirer->SetRewardedQuest", "hirer->AddItem", "hirer->StoreNewItem"):
            self.assertNotIn(write, self.provision)

    def test_a_companion_that_could_not_be_given_the_access_is_undone_and_refunded(self):
        grant = between(self.provision, "bool GrantCompanionAccess(Player* bot", "bool Provision(Player* bot")
        self.assertLess(grant.index("bot->AddItem(item, 1)"), grant.rindex("return false;"))
        self.assertIn("!bot->HasItemCount(item)", grant)
        self.assertIn("!bot->GetQuestRewardStatus(quest)", grant)
        provision = between(self.provision, "bool Provision(Player* bot", "void SendParty(")
        self.assertIn("if (!GrantCompanionAccess(bot, pending))\n        return false;", provision)
        login = between(self.provision, "bool StepLogin(Pending& pending", "bool Step(Pending& pending")
        abort = login.index("if (!Provision(bot, pending))")
        self.assertIn("Abort(pending, ", login[abort:login.index("pending.provisioned = true;")])

    def test_each_charge_of_a_raid_hire_rechecks_the_entry(self):
        create = between(self.provision, "bool StepCreate(Pending& pending)", "bool PlaceBesideHirer(")
        check = create.index("AttunementRefusal(hirer, pending.raidMap)")
        for later in ("HireLifecycle::Instance().Claim(", "hirer->ModifyMoney("):
            self.assertLess(check, create.index(later))
        self.assertIn("StopRaidBatch(pending.raidBatch, ", create[check:create.index("hirer->ModifyMoney(")])
        self.assertIn("other.raidBatch == pending.raidBatch", create)
        self.assertIn("pending.raidBatch = selection.raidBatch;", self.provision)
        self.assertIn("selection.raidBatch = job.batch;", self.raid)
        self.assertIn("job.batch = ++g_raidBatch;", self.raid)
        self.assertIn("pending.raidMap = selection.raidMap;", self.provision)
        self.assertIn("job.map = raidMap;", self.raid)
        self.assertIn("selection.raidMap = job.map;", self.raid)

    def test_the_requirements_are_the_core_s(self):
        self.assertIn("sObjectMgr->GetAccessRequirement(", self.provision)
        self.assertIn("sWorld->getBoolConfig(CONFIG_INSTANCE_IGNORE_ATTUNEMENT)", self.provision)
        for quest_or_item in ("16309", "7761", "9378"):
            self.assertNotIn(quest_or_item, self.provision + self.raid)


if __name__ == "__main__":
    unittest.main()
