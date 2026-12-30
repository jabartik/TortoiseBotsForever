"""Wiring pins for the run-level interrupt order (issue #783).

The rules are pure and tested in tools/test_interrupt_rotation_policy.cpp. These pins prove the live path feeds them:
the key ships off and reloads with the run keys, the plan loader reads `interrupt_spells`, the interrupt value consults
the plan and the hand rows behind the key, the rotation hands the cast to the next ready kicker, and the run records
an actual kick in its event ring.

Run: python3 -m unittest tools/test_interrupt_order_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
CONFIG_H = (ROOT / "ai/playerbot/PlayerbotAIConfig.h").read_text()
CONFIG_CPP = (ROOT / "ai/playerbot/PlayerbotAIConfig.cpp").read_text()
CONF = (ROOT / "forever/conf/aiplayerbot.conf.dist").read_text()
PLAN_POLICY = (ROOT / "ai/playerbot/DungeonPlanPolicy.h").read_text()
PLAN_MGR = (ROOT / "ai/playerbot/DungeonPlanMgr.cpp").read_text()
VALUE = (ROOT / "ai/playerbot/strategy/values/InterruptTargetValue.cpp").read_text()
GENERIC = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.cpp").read_text()
ROTATION = (ROOT / "ai/playerbot/policy/combat/InterruptRotationPolicy.h").read_text()
ENGINE_H = (ROOT / "ai/playerbot/strategy/Engine.h").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()
TRIGGER_H = (ROOT / "ai/playerbot/strategy/Trigger.h").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
RUN_PLAN = (ROOT / "forever/src/host/run/TbRunPlan.h").read_text()
MIGRATION = (ROOT / "data/sql/world/20261203120000_world.sql").read_text()
FOREVER_SQL = (ROOT / "forever/sql/world/2026_12_03_00_tortoisebots_plan_interrupt_spells.sql").read_text()


def brace_body(text, signature):
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace:i + 1]
    raise AssertionError("unbalanced braces after %s" % signature)


class InterruptOrder(unittest.TestCase):
    def test_the_key_ships_on_and_reloads(self):
        self.assertIn("bool dungeonRunInterruptOrder = false;", CONFIG_H)
        self.assertIn('config.GetBoolDefault("AiPlayerbot.DungeonRunInterruptOrder", true)', CONFIG_CPP)
        self.assertIn("\nAiPlayerbot.DungeonRunInterruptOrder = 1\n", CONF)
        self.assertIn('config.GetBoolDefault("AiPlayerbot.DungeonRunInterruptOrder", true)',
                      brace_body(CONFIG_CPP, "void PlayerbotAIConfig::LoadDungeonRunKeys()"))

    def test_the_plan_carries_the_list(self):
        self.assertIn("std::vector<std::uint32_t> interruptSpells;", PLAN_POLICY)
        self.assertIn("bool SetInterruptSpells(const std::string& planName, const std::string& text,", PLAN_POLICY)
        self.assertIn("`interrupt_spells`", PLAN_MGR)
        self.assertIn("if (listedSpells && !table.SetInterruptSpells(plan, fields[6].GetString(), spellsError))",
                      PLAN_MGR)
        # An old database without the column keeps its plans instead of losing the whole table to the schema guard.
        self.assertIn('WorldSchemaHasCompat("ai_dungeon_plan", {"interrupt_spells"})', PLAN_MGR)
        self.assertIn('planQuery += ", `interrupt_spells`";', PLAN_MGR)
        self.assertIn('planColumns += ", `interrupt_spells`";', PLAN_MGR)
        self.assertIn("ADD COLUMN `interrupt_spells` varchar(255) NOT NULL DEFAULT '''' AFTER `cc_never`", MIGRATION)
        # ForeverCore's updater applies its own copy; it is idempotent like every file in that folder.
        self.assertIn("ADD COLUMN `interrupt_spells` varchar(255) NOT NULL DEFAULT '''' AFTER `cc_never`", FOREVER_SQL)
        self.assertIn("information_schema.COLUMNS", FOREVER_SQL)

    def test_the_value_reads_the_key_plan_hand_rows_and_rotation(self):
        self.assertIn('#include "playerbot/policy/combat/InterruptRotationPolicy.h"', VALUE)
        self.assertIn('#include "host/run/TbRunPlan.h"', VALUE)
        self.assertIn("bool const orderOn = sPlayerbotAIConfig.dungeonRunInterruptOrder;", VALUE)
        self.assertIn("TortoiseBots::run::PlanOfMember(bot)", VALUE)
        self.assertIn("ReadHandInterruptRows(", VALUE)
        self.assertIn("MustInterruptCast(handRowForCaster, handRowListed, planListed)", VALUE)
        self.assertIn("InterruptTargetTierFor(orderOn, priority, listedCast, claimed, offLimits)", VALUE)
        # A ready member of the fight's order takes the cast; a new cast is a
        # new clock; the pick is claimed before the cast attempt, and the pick
        # is keyed by the cast so an expired claim can be passed down.
        self.assertIn("InterruptRotationRegistry::PickKicker(", VALUE)
        self.assertIn("InterruptRotationRegistry::ObserveListedCast(", VALUE)
        self.assertIn("InterruptRotationRegistry::ClaimKick(", VALUE)
        self.assertIn("InterruptRotationRegistry::PickKicker(groupKey, targetKey, listedSpell,", VALUE)
        self.assertLess(VALUE.index("InterruptRotationRegistry::ObserveListedCast("),
                        VALUE.index("InterruptRotationRegistry::PickKicker("))
        # "Ready" is "can cast it now": the member's row must be in an active
        # strategy and its own cast check must pass, not only its cooldown.
        self.assertIn("InterruptKickerCanCast(", VALUE)
        self.assertIn("InterruptRowActive(", VALUE)
        self.assertIn("memberAi->CanCastSpell(spellId, castUnit, 0, true, nullptr, true, false, false, &check)",
                      VALUE)
        self.assertIn("engine->HasTriggerAction(spellName)", VALUE)
        self.assertIn('+ " on interrupt target");', VALUE)
        # The rotation compares the map instance, not the map id.
        self.assertIn("member->GetMap() != bot->GetMap()", VALUE)
        # The other members leave listed casts to the pick and keep their own
        # kicks for a cast nobody lists, instead of returning NULL.
        self.assertIn("if (rotationHandled && listedCast)", VALUE)
        # The event is written on the cast result, not on every value recalculation.
        self.assertNotIn("NoteInterrupt", VALUE)
        # The tier selector keeps the old rule as the key-off branch.
        self.assertIn(": InterruptTargetTier(priorityCast, claimedByOther, offLimits);", ROTATION)

    def test_the_run_exposes_its_plan_and_the_event(self):
        self.assertIn("ai::DungeonPlan const* PlanOfMember(Player* member);", RUN_PLAN)
        self.assertIn("void NoteInterrupt(Player* caster, std::uint32_t spellId, std::uint32_t targetEntry, int rank);",
                      RUN_PLAN)
        body = brace_body(RUN, "ai::DungeonPlan const* PlanOfMember(Player* member)")
        self.assertIn("rec->leader == guid || rec->bound.count(guid)", body)
        self.assertIn("return rec->run.plan;", body)
        # The map side only queues the note; the world tick writes the record.
        note = brace_body(RUN, "void NoteInterrupt(Player* caster, uint32 spellId, uint32 targetEntry, int rank)")
        self.assertIn("std::lock_guard<std::mutex> lock(InterruptNoteMutex());", note)
        self.assertIn("notes.push_back(note);", note)
        self.assertNotIn("Note(*rec", note)
        drain = brace_body(RUN, "void DrainInterruptNotes()")
        self.assertIn("notes.swap(PendingInterruptNotes());", drain)
        self.assertIn('Note(*rec, nowMs, "interrupt", int32(rec->run.step), why);', drain)
        update = brace_body(RUN, "void Update(uint32 diffMs)")
        self.assertLess(update.index("DrainInterruptNotes();"), update.index("if (Table().empty())"))

    def test_the_kick_event_is_written_on_the_cast_result(self):
        body = brace_body(GENERIC, "bool CastInterruptSpellAction::Execute(Event& event)")
        # The core accepted the cast: the instance is spent for the party...
        self.assertIn("InterruptRotationRegistry::MarkKicked(", body)
        # ...and the event is written only when the victim's cast bar changed,
        # so a prepared cast that did not take is never reported as a kick.
        self.assertIn("if (CastingSpellOf(target) == targetCast)", body)
        self.assertIn("InterruptRotationRegistry::NoteKick(", body)
        self.assertIn("TortoiseBots::run::NoteInterrupt(bot, GetSpellID(), target->GetEntry(), rank);", body)

    def test_the_rotation_is_not_a_fixed_rank(self):
        # The backup timer is gone: the next alive ready kicker takes the cast.
        self.assertNotIn("kInterruptBackupDelayMs", ROTATION)
        self.assertNotIn("InterruptBackupDue", ROTATION)
        self.assertIn("InterruptRotationPick(", ROTATION)
        self.assertIn("if (k.guid == guid && k.ready && k.inRange && k.needsSwap == swap)", ROTATION)
        # The cast clock and the claim are per cast instance.
        self.assertIn("kInterruptCastStartToleranceMs", ROTATION)
        self.assertIn("kInterruptClaimHoldMs", ROTATION)
        self.assertIn("kInterruptNoteMinGapMs", ROTATION)
        self.assertIn("static bool ObserveListedCast(", ROTATION)
        self.assertIn("static bool ClaimKick(", ROTATION)
        self.assertIn("static bool MarkKicked(", ROTATION)
        self.assertIn("static int NoteKick(", ROTATION)
        # A claim that ran out unconfirmed is passed over for that cast only,
        # and a member absent at the latch joins the end of the order.
        self.assertIn("std::set<std::uint64_t> passedOver;", ROTATION)
        self.assertIn("cast->passedOver.insert(cast->kicker);", ROTATION)
        self.assertIn("fight.order.push_back(k.guid);", ROTATION)
        self.assertIn("nowMs - cast->claimMs >= cast->holdMs", ROTATION)
        # A kicker the order never had writes no rank, not a fake rank 0.
        note = brace_body(ROTATION, "static int NoteKick(")
        self.assertIn("return kInterruptNoRank;", note)

    def test_the_engine_indexes_the_actions_its_strategies_push(self):
        # The rotation asks whether an interrupt row is in the member's active
        # strategy set; the engine answers from an index built with the triggers.
        self.assertIn("bool HasTriggerAction(std::string const& action) const", ENGINE_H)
        self.assertIn("triggerActionNames.find(action) != triggerActionNames.end()", ENGINE_H)
        self.assertIn("std::unordered_set<std::string> triggerActionNames;", ENGINE_H)
        self.assertIn("NextAction* const* OwnActions() const { return handlers; }", TRIGGER_H)
        init = brace_body(ENGINE, "void Engine::Init()")
        self.assertIn("node->OwnActions()", init)
        self.assertIn("triggerActionNames.insert((*action)->getName());", init)
        reset = brace_body(ENGINE, "bool Engine::Reset()")
        self.assertIn("triggerActionNames.clear();", reset)


if __name__ == "__main__":
    unittest.main()
