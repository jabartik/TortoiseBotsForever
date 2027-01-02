"""Check that a bot answers both loot slots on one corpse."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ROLL = (ROOT / "ai/playerbot/strategy/actions/LootRollAction.cpp").read_text()
HOST = (ROOT / "forever/src/host/TbLootHelpers.h").read_text()


def body(text, start):
    i = text.index(start)
    return text[i:text.index("\n}\n", i) + 2]


class RollAnswerWiringTest(unittest.TestCase):
    def test_auto_roll_recovers_missing_slots_without_queuing_known_slots_twice(self):
        fn = body(ROLL, "bool AutoLootRollAction::Execute(")
        self.assertIn("bot->GetLootRolls()", fn)
        self.assertIn("LootListId", fn)
        self.assertIn("RollsInGroupLoot", fn)
        self.assertIn("lootRolls.equal_range(owner)", fn)
        self.assertIn("roll.second == slot", fn)
        self.assertIn("HasVoted(", fn)
        self.assertLess(fn.index("bot->GetLootRolls()"), fn.index("for (auto const& roll : lootRolls)"))
        possible = body(ROLL, "bool AutoLootRollAction::isPossible(")
        self.assertIn("bot->GetLootRolls()", possible)

    def test_unreadable_item_is_passed(self):
        fn = body(ROLL, "bool RollAction::RollWithEtiquette(")
        self.assertRegex(fn, r"if \(!itemQualifier.GetId\(\)\)\s+return RollOnItemInSlot\(ROLL_PASS, lootGuid, slot,")

    def test_readable_recipe_keeps_existing_vote_policy(self):
        fn = body(ROLL, "BotRollVote RollAction::CalculateRollVote(")
        self.assertIn("if (poolRoll && itemProto->GetClass() == ITEM_CLASS_RECIPE)", fn)
        self.assertIn("usage == ItemUsage::ITEM_USAGE_NONE", fn)
        self.assertIn("ai::RecipeRollVote(", fn)
        self.assertIn("BotRollVote decision = canLoot ? needVote : ROLL_PASS;", fn)
        self.assertNotIn("FallbackRollVote", fn)

    def test_host_remembers_only_accepted_votes(self):
        fn = body(HOST, "inline bool CastRollVote(")
        self.assertRegex(fn, r"HandleLootRoll\(packet\);\s+if \(std::exchange\(.*?\) != nullptr\)\s+"
                             r"return false;\s+return .*votedRolls.emplace\(lootGuid, uint8\(slot\)\).second;")
        poll = body(HOST, "inline void PollPacketEvent(")
        self.assertIn("HasVoted(bot, roll->GetLoot()->GetGUID(), uint8(slot))", poll)

    @unittest.skipUnless(shutil.which("c++"), "no C++ compiler")
    def test_two_slots_are_voted_once_even_if_both_stay_open(self):
        execute = body(ROLL, "bool AutoLootRollAction::Execute(")
        source = HARNESS.replace("@EXECUTE@", execute)
        with tempfile.TemporaryDirectory(prefix="roll-4253-") as tmp:
            cpp = pathlib.Path(tmp) / "roll.cpp"
            cpp.write_text(source)
            exe = cpp.with_suffix("")
            subprocess.run(["c++", "-std=c++17", str(cpp), "-o", str(exe)], check=True, timeout=60)
            subprocess.run([str(exe)], check=True, timeout=10)


HARNESS = r"""#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <set>
#include <unordered_map>
#include <utility>

using ObjectGuid = unsigned;
using uint32 = uint32_t;
using uint8 = uint8_t;
using LootRollMap = std::unordered_multimap<ObjectGuid, uint32>;

struct Loot {
    ObjectGuid GetOwnerGUID() const { return 1; }
    ObjectGuid GetGUID() const { return 2; }
};
struct LootItem { uint8 LootListId; };
struct LootRoll {
    Loot const* loot;
    LootItem item;
    bool IsStarted() const { return true; }
    Loot const* GetLoot() const { return loot; }
    LootItem const* GetItem() const { return &item; }
};
struct Player {
    std::array<LootRoll const*, 2> rolls;
    std::set<std::pair<ObjectGuid, uint8>> votes;
    auto const& GetLootRolls() const { return rolls; }
};
namespace tbhost::loot {
    bool RollsInGroupLoot(Player*, Loot const*) { return true; }
    bool HasVoted(Player* player, ObjectGuid guid, uint8 slot) { return player->votes.count({guid, slot}); }
}

struct Event {};
struct AutoLootRollAction {
    Player* bot;
    LootRollMap active{{1, 0}};
    std::array<unsigned, 2> attempts{};
    bool Execute(Event&);
    bool ShouldWaitForPlayers(ObjectGuid, uint32) { return false; }
    bool RollWithEtiquette(ObjectGuid owner, uint32 slot) {
        ++attempts.at(slot);
        auto const [first, last] = active.equal_range(owner);
        for (auto it = first; it != last; ++it)
            if (it->second == slot) {
                active.erase(it);
                break;
            }
        return bot->votes.emplace(2, slot).second;
    }
};

#define AI_VALUE(type, name) active
@EXECUTE@

int main() {
    Loot corpse;
    LootRoll first{&corpse, {0}}, second{&corpse, {1}};
    Player bot{{&first, &second}, {}};
    AutoLootRollAction action{&bot};
    Event event;
    assert(action.Execute(event));
    assert(bot.votes.size() == 2);
    assert(!action.Execute(event));
    assert(action.attempts[0] == 1 && action.attempts[1] == 1);
}
"""


if __name__ == "__main__":
    unittest.main()
