"""Wiring pins for the login pet-resummon guard.

The rule is pure and tested in tools/test_pet_resummon_guard_policy.cpp: the core's 4 s login pet resummon is
pushed out while the bot is in combat or too hurt to survive the tick the load would start in. These pins prove
the host pass feeds it the bot's facts and pushes the core's timer, in the one place that lands before the map
update consumes that timer.

Why it matters: a pet load started in the tick a bot dies aborts the core. Player::setDeathState's
RemovePet(nullptr, PET_SAVE_NOT_IN_SLOT) resets the stable's current row while the pet is still loading, then
RemoveAllControlled UnSummons the loading pet; Pet::SavePetToDB no-ops while m_loading, so Player::RemovePet's
assert on the missing current row fires (8 Dec 2026 world crash, pool warlock Dotster).

Run: python3 -m unittest tools/test_pet_resummon_guard_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
BOT_MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
PET_HELPERS = (ROOT / "forever/src/host/TbPetHelpers.h").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()


def function(text, signature):
    start = text.index(signature)
    end = text.index("\n}\n", start)
    return text[start:end]


class PetResummonGuardWiring(unittest.TestCase):
    def test_the_pet_helper_feeds_the_bots_facts_and_pushes_the_core_timer(self):
        helper = function(PET_HELPERS, "inline void DeferPetResummonInDanger(Player* bot)")
        self.assertIn('#include "runtime/policy/pet/PetResummonGuardPolicy.h"', PET_HELPERS)
        self.assertIn("if (!bot || !bot->IsInWorld())", helper,
            "a bot out of the world has no world tick to race")
        self.assertIn("if (TortoiseBots::ShouldDeferPetResummon(inputs))", helper)
        self.assertIn("bot->DelayPetResummon(TortoiseBots::PET_RESUMMON_DEFER_MS);", helper,
            "the core's own login resummon timer is the one the guard moves")
        facts = helper[helper.index("TortoiseBots::PetResummonGuardInputs inputs;"):]
        self.assertIn("inputs.alive = bot->IsAlive();", facts)
        self.assertIn("inputs.inCombat = bot->IsInCombat();", facts)
        self.assertIn("inputs.healthPct = bot->GetHealthPct();", facts)
        self.assertIn("inputs.petRemembered = bot->GetTemporaryUnsummonedPetNumber() != 0;", facts,
            "only the pet the core remembered at login can be resumed by its timer")
        self.assertIn("inputs.petGuidSet = !bot->GetPetGUID().IsEmpty();", facts,
            "a pet (or a load) already owning the slot leaves the timer nothing to do")

    def test_the_bot_pass_runs_the_guard_for_every_bot(self):
        self.assertIn('#include "host/TbPetHelpers.h"', BOT_MGR)
        update = function(BOT_MGR, "void BotMgr::Update(uint32 diff)")
        # The scan that classifies every bot every tick is where it runs: the budget may skip a bot's turn,
        # but it never skips this loop, and a combat bot is exactly the one a budget would skip.
        scan = update[update.index("for (auto const& [guid, bot] : _bots)"):]
        scan = scan[:scan.index("\n    }")]
        self.assertIn("tbhost::pet::DeferPetResummonInDanger(me);", scan)
        self.assertIn("bot.session ? bot.session->GetPlayer() : nullptr", scan)
        # Still one classification loop: the guard rides it instead of adding a pass.
        self.assertIn("_turnOrder", scan)
        self.assertIn("_alwaysOrder", scan)

    def test_the_push_lands_before_the_map_update_reads_the_timer(self):
        hook = function(SCRIPTS, "void OnBeforeMapsUpdate(uint32 diff) override")
        self.assertIn("BotMgr::Instance().Update(diff);", hook,
            "the world script's pre-map pass is the module's only spot before Player::Update in the same tick")


if __name__ == "__main__":
    unittest.main()
