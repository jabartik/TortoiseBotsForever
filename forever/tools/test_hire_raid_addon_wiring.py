#!/usr/bin/env python3
"""Check raid hire handshakes and commands reach their shared host paths.

Build server play checks:
* Handshake under all eight combinations of hiring, HireAnywhere and raids. Check
  CAPS and HIRE_INFO order, the live companion cap, unlocked tier, and fee waiver.
* In a party that would need conversion, quote the same roster twice, then hire
  it. Confirm both quotes agree and preserve the group and gold. After the hires
  join, compare the gold spent with one quote.
* Quote 40 seats and a locked tier at level 60. Check the reason and one ERR for
  each, with no group, hire or gold change.
* Send hire and stop in the same drain, then repeat with a stop after some steps.
  Check the partial summary and no further steps. Stop after the final step and
  summary to check one no-job ERR. Let a separate job complete and check steps
  are numbered 1 through planned and each command gets one ACK or ERR.
"""
import unittest
from pathlib import Path

HOST = Path(__file__).resolve().parents[1] / "src" / "host"


def function_body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start)]


class HireRaidAddonWiring(unittest.TestCase):
    def setUp(self):
        self.verbs = (HOST / "TbAddonVerbs.cpp").read_text()
        self.roster = (HOST / "TbAddonRoster.cpp").read_text()
        self.raid = (HOST / "hire" / "TbHireRaid.cpp").read_text()
        self.provision = (HOST / "hire" / "TbHireProvision.cpp").read_text()
        self.player = (HOST / "player" / "TbPlayerCmd.cpp").read_text()

    def test_raid_capability_and_info_share_the_handshake(self):
        caps = function_body(self.verbs, "void AppendDynamicVerbCaps(")
        for setting in ("hire::Enabled()", "hire::HireAnywhere()", "RaidsEnabled()"):
            self.assertIn(setting, caps)
        self.assertIn("AppendHireRaidCap(", caps)
        trailer = function_body(self.roster, "void SendTrailer(")
        self.assertRegex(trailer, r'if \(.*"hire-raid".*\)\s+addon::Send\(requester, hire::HireInfo\(requester\)\);')
        self.assertLess(trailer.index("CapsLines(caps)"), trailer.index("hire::HireInfo(requester)"))
        self.assertLess(trailer.index("hire::HireInfo(requester)"), trailer.index("TransportLine("))

    def test_quote_reuses_plan_and_cannot_create_or_charge(self):
        command = function_body(self.player, "bool HandleHireRaid(")
        self.assertIn('"quote"', command)
        raid = function_body(self.raid, "RaidOutcome Raid(")
        plan = function_body(self.raid, "RaidPlan PrepareRaid(")
        self.assertIn("PrepareRaid(", raid)
        self.assertIn("PlanHireRaid(", plan)
        self.assertIn("AttunementRefusal(", plan)
        quote = raid.index("if (quoteOnly")
        for mutation in ("ConvertToRaid()", "g_raidJobs.push_back("):
            self.assertLess(quote, raid.index(mutation))
            self.assertNotIn(mutation, plan)
        step = function_body(self.raid, "void StepRaidJob(")
        self.assertEqual(step.count("Hire(master, selection, nullptr)"), 1)
        create = function_body(self.provision, "bool StepCreate(")
        self.assertEqual(create.count("ModifyMoney(-int64_t(pending.cost))"), 1)

    def test_stop_and_progress_use_addon_transport(self):
        command = function_body(self.player, "bool HandleHireRaid(")
        self.assertIn('"stop"', command)
        self.assertIn('"no-job"', command)
        stop = function_body(self.raid, "bool StopRaid(")
        self.assertLess(stop.index("return false"), stop.index("FinishRaidJob("))
        self.assertIn("FinishRaidJob(", stop)
        self.assertIn("g_raidJobs.erase(it)", function_body(self.raid, "void FinishRaidJob("))
        step = function_body(self.raid, "void StepRaidJob(")
        self.assertIn("RaidStepLine(", step)
        self.assertIn("job.cursor + 1", step)
        self.assertIn("addon::Send(", step)
        report = function_body(self.raid, "void ReportRaid(")
        self.assertIn("SendSysMessage(", report)
        self.assertIn("addon::Send(", report)
        self.assertNotRegex(self.raid, r'SendSysMessage\("TBM:')


if __name__ == "__main__":
    unittest.main()
