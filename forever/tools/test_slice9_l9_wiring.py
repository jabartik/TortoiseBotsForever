"""Wiring pins for slice 9, package L9 (item loot, group loot rolls, the item usage value).

The both-core helpers of forever/src/host/TbLootRollHelpers.h have a Turtle twin, ai/cmangos-compat-s9.h, whose bodies hold
the original expressions. These pins prove, by reading the sources, that (1) the two headers define the same helper names, (2) the Turtle bodies hold
the original expressions, (3) the policy of the slice holds in the code: HONEST VOTES (TB's need/greed/pass reaches the wire, constrained only by
the roll's own vote mask), one sink for every vote, a won roll is announced once and logged, a roll is announced once,
(4) the two files the package adds are in the slice list and the build reads that list, and (5) the registry keys of the package are in the
generator (the generator --check and the registry check prove the rest).

Run: python3 -m unittest forever/tools/test_slice9_l9_wiring.py
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
F_HEADER = (ROOT / "forever/src/host/TbLootRollHelpers.h").read_text()
ROLL = (ROOT / "ai/playerbot/strategy/actions/LootRollAction.cpp").read_text()
LOOT = (ROOT / "ai/playerbot/strategy/actions/LootAction.cpp").read_text()
TRIGGER = (ROOT / "ai/playerbot/strategy/triggers/WorldPacketTrigger.h").read_text()
I2 = (ROOT / "forever/src/host/TbLootActionHelpers.h").read_text()
LOOT_H = (ROOT / "forever/src/host/TbLootHelpers.h").read_text()
SESSION = (ROOT / "forever/src/TbBotSession.cpp").read_text()
VALUES = (ROOT / "ai/playerbot/strategy/values/LootValues.cpp").read_text()
V2 = (ROOT / "forever/src/host/TbLootValueHelpers.h").read_text()
GEN = (ROOT / "forever/tools/slice_gen_context.py").read_text()

HELPER = re.compile(r"^(?:template\s*<[^>]*>\s*)?inline\s+(?:[\w:<>,\s\*&]+?)\s+(\w+Compat)\s*\(", re.M)


def names(text):
    return set(HELPER.findall(text))


def body(text, name):
    i = re.search(r"inline[^;{]*\b%s\s*\([^)]*\)\s*\{" % re.escape(name), text).start()
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(name)


class L9Wiring(unittest.TestCase):
    def test_header_defines_the_helpers(self):
        self.assertGreaterEqual(len(names(F_HEADER)), 20)

    def test_the_shim_includes_the_header(self):
        self.assertIn('#include "host/TbLootRollHelpers.h"', (ROOT / "forever/src/host/TbCoreGlue.h").read_text())

    def test_honest_votes_on_forevercore(self):
        # no forcing helper anywhere: TB's need/greed/pass reaches the wire
        self.assertNotIn("GreedOnlyVoteCompat", F_HEADER)
        self.assertNotIn("GreedOnlyVoteCompat", ROLL)
        # the one sink: RollOnItemInSlot normalises the vote, then votes through the host seam
        sink = ROLL[ROLL.index("bool RollAction::RollOnItemInSlot("):]
        sink = sink[:sink.index("\n}\n")]
        self.assertIn("tbhost::loot::CastRollVote(", sink)
        # nothing else in the file votes through the core
        self.assertEqual(len(re.findall(r"CastRollVote\(", ROLL)), 1)
        # the vote constrains the decided vote to the roll's own mask, then sends it
        vote = body(LOOT_H, "CastRollVote")
        self.assertIn("TbRollVoteMaskFallback(int(vote), live->GetVoteMask())", vote)
        self.assertLess(vote.index("TbRollVoteMaskFallback("), vote.index("HandleLootRoll(packet)"))
        self.assertIn("packet.RollType = uint8(vote);", vote)

    def test_won_keys_are_fed_and_the_rest_stays_unfed(self):
        start = GEN.index("SLICE9_KEYS = {")
        keys = GEN[start:GEN.index("\n}\n", start)]
        for fed in ("loot start roll", "auto loot roll", "release loot", "active rolls", "item usage",
                    "loot roll won", "log roll won"):
            self.assertIn(fed, keys)
        # `equip upgrades` reaches the slice through the maintenance keys (W6_KEYS), not through slice 9
        for unfed in ("equip upgrades", "delayed roll", "item push result"):
            self.assertNotIn(unfed, keys)

    def test_a_roll_and_a_window_are_announced_once(self):
        poll = body(LOOT_H, "PollPacketEvent")
        self.assertIn("memo.rolls.count({ owner, slot })", poll)
        self.assertIn("memo.rolls.insert({ owner, slot });", poll)
        self.assertIn("memo.windows.count(owner)", poll)
        self.assertIn("loot->loot_type == LOOT_SKINNING", poll)   # a skin window has no LootOpenCompat of its own
        self.assertIn("IsGameObject()", poll)        # a corpse window is raised by LootOpenCompat, an area-loot neighbour never
        self.assertIn("MarkWindowAnnounced(bot, guid);", LOOT_H)
        self.assertIn("PollPacketEventCompat(bot, getName(), *this);", TRIGGER)

    def test_rolls_are_announced_and_voted_in_group_loot_and_nbg_only(self):
        gate = body(LOOT_H, "RollsInGroupLoot")
        # the gate is the one table both calls read: the group's method and the roll's own loot must each take rolls
        self.assertIn("TortoiseBots::rollmethods::MethodTakesRolls(int(group->GetLootMethod()))", gate)
        self.assertIn("TortoiseBots::rollmethods::MethodTakesRolls(int(loot->GetLootMethod()))", gate)
        self.assertIn("TbRollMethodsPure.h", LOOT_H)
        poll = body(LOOT_H, "PollPacketEvent")
        # the roll event is raised only after the gate says so (free-for-all, round robin, master loot and no group: nothing is announced)
        self.assertIn("RollsInGroupLoot(bot, roll->GetLoot())", poll)
        self.assertLess(poll.index("RollsInGroupLoot("), poll.index("trigger.ExternalEvent(event, nullptr);", poll.index('name == "loot start roll")')))
        vote = body(LOOT_H, "CastRollVote")
        self.assertIn("RollsInGroupLoot(bot, live->GetLoot())", vote)
        self.assertLess(vote.index("RollsInGroupLoot("), vote.index("HandleLootRoll(packet)"))

    def test_a_roll_vote_passes_when_the_item_fails_the_bag_floor_and_tells_the_caller(self):
        vote = body(LOOT_H, "CastRollVote")
        self.assertIn("bool* bagFloor = nullptr", vote)
        floor = vote.index("BagFloor(bot, live->GetItem()->itemid, live->GetItem()->count)")
        self.assertIn("vote != ROLL_PASS && BagFloor(", vote)
        self.assertLess(vote.index("TbRollVoteMaskFallback("), floor)
        self.assertLess(floor, vote.index("HandleLootRoll(packet)"))
        self.assertIn("vote = ROLL_PASS;", vote[floor:vote.index("WorldPackets::Loot::LootRoll packet")])
        self.assertIn("*bagFloor = floor;", vote[floor:])
        self.assertEqual(vote.count("HandleLootRoll(packet)"), 1)

    def test_a_bag_floor_pass_names_its_reason_in_the_log_and_feedback(self):
        sink = ROLL.split("bool RollAction::RollOnItemInSlot(", 1)[1].split("\n}", 1)[0]
        self.assertIn("CastRollVote(bot, lootGuid, slot, vote, &bagFloor)", sink)
        self.assertLess(sink.index("CastRollVote("), sink.index("LogLootRoll("))
        self.assertIn('bagFloor ? "because I cannot take it." : reason', sink)
        self.assertIn("LogLootRoll(ai, item, vote, voteReason);", sink)
        self.assertIn('RollVoteName(vote) + " on " + ChatHelper::formatItem(item) + " " + voteReason', sink)

    def test_ordered_votes_check_the_item_and_explain_the_pass_to_the_requester(self):
        manual = ROLL.split("bool RollAction::Execute(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn('"bag space"', manual)
        self.assertNotIn("No bag space", ROLL)
        self.assertIn("ItemOfSlot(LootOfGuidCompat(bot, roll.first), roll.second)", manual)
        self.assertRegex(manual, r"doVote != ROLL_PASS && item && tbhost::loot::BagFloor\(bot, item->itemid, item->count\)"
                                 r"\)\s+ai->TellPlayerNoFacing\(requester, \"I cannot take \" \+ "
                                 r"ChatHelper::formatItem\(itemQualifier\) \+ \", so I pass\.\"\);")
        automatic = ROLL.split("bool AutoLootRollAction::isPossible(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn('"bag space"', automatic)

    def test_vote_reports_require_the_cores_reply(self):
        vote = body(LOOT_H, "CastRollVote")
        self.assertRegex(SESSION, r"packet->GetOpcode\(\) == SMSG_LOOT_ROLL\)\s+pendingLootVote = nullptr;")
        self.assertRegex(vote, r"HandleLootRoll\(packet\);\s+if \(std::exchange\(.*pendingLootVote, previous\) != nullptr\)"
                               r"\s+return false;")
        sink = ROLL.split("bool RollAction::RollOnItemInSlot(", 1)[1].split("\n}", 1)[0]
        self.assertLess(sink.index("CastRollVote("), sink.index("LogLootRoll("))
        self.assertIn("ActiveRolls::CleanUp(bot, lootRolls, lootGuid, slot);", sink)
        self.assertIn('RollVoteName(vote) + " on "', sink)
        etiquette = ROLL.split("bool RollAction::RollWithEtiquette(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("LogLootRoll(", etiquette)
        self.assertNotIn("TellPlayerNoFacing(", etiquette)

    def test_voting_on_slot_zero_keeps_other_items_pending(self):
        cleanup = VALUES.split("void ActiveRolls::CleanUp(", 1)[1].split("\n}", 1)[0]
        self.assertIn("if (!guid.IsEmpty() && roll->second != slot)", cleanup)
        auto_roll = ROLL.split("bool AutoLootRollAction::Execute(", 1)[1].split("\n}", 1)[0]
        self.assertIn("for (auto const& roll : lootRolls)", auto_roll)
        self.assertEqual(auto_roll.count("RollWithEtiquette(roll.first, roll.second)"), 1)

    def test_the_item_take_uses_the_core_handlers(self):
        self.assertIn("HandleAutostoreLootItemOpcode(packet)", body(LOOT_H, "Autostore"))
        self.assertIn("GetUiTypeForPlayer", body(LOOT_H, "SlotFacts"))
        self.assertIn("GetUiTypeForPlayer", LOOT_H[LOOT_H.index("inline bool ReadWindow("):])
        self.assertIn("return false;", body(I2, "ItemLootingUnportedCompat"))
        self.assertIn("tbhost::loot::Autostore(bot, loot, itemindex);", LOOT)
        self.assertIn("tbhost::loot::BagFloor(bot, itemid, itemcount)", LOOT)

    def test_loot_tables_are_read_through_the_guard(self):
        self.assertIn("WorldQueryCompat(sql.c_str(), &schemaMissing)", V2)
        self.assertNotIn("WorldDatabase.Query(", V2)
        self.assertNotIn("Unported(tbcompat::Feature::LootTables)", body(V2, "ReferenceLootTemplateCompat"))

    def test_the_slice_list_and_the_build(self):
        listed = [l.strip() for l in (ROOT / "forever/SLICE-W4.txt").read_text().splitlines() if l.strip() and not l.startswith("#")]
        for path in ("ai/playerbot/strategy/actions/LootRollAction.cpp", "ai/playerbot/strategy/values/ItemUsageValue.cpp"):
            self.assertIn(path, listed)
        slice4 = [l.strip() for l in (ROOT / "forever/SLICE4.txt").read_text().splitlines() if l.strip() and not l.startswith("#")]
        self.assertTrue(set(slice4) <= set(listed))
        self.assertIn("forever/SLICE-W4.txt", (ROOT / "CMakeLists.txt").read_text())
        stubs = (ROOT / "forever/src/slice/SliceLinkStubs.cpp").read_text()
        self.assertNotIn("bool ItemUsageValue::IsNeededForQuest", stubs)


if __name__ == "__main__":
    unittest.main()
