#!/usr/bin/env python3
"""Wiring checks for the HoldClearOfIdle pet hold (TortoiseBots.Run.HoldClearOfIdle) and the shared idle-pack question.

Pure rules: tools/test_pet_idle_hold_policy.cpp. This file pins what the policy cannot see: the bot's pet is set PASSIVE
and called to follow on a refused walk, the core's own harmful-cast send is covered before the shot goes out, the pack
read carries floorYd and sight, every release path restores or yields the saved stance, and the log says what is true.

    python3 -m unittest tools/test_pet_idle_hold_wiring.py
"""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLAYERBOT_H = (ROOT / "ai/playerbot/PlayerbotAI.h").read_text()
PLAYERBOT_CPP = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
ATTACK_CPP = (ROOT / "ai/playerbot/strategy/actions/AttackAction.cpp").read_text()
GENERIC_CPP = (ROOT / "ai/playerbot/strategy/actions/GenericActions.cpp").read_text()
REACH_CPP = (ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.cpp").read_text()
MOVEMENT_CPP = (ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
MOVEMENT_H = (ROOT / "ai/playerbot/strategy/actions/MovementActions.h").read_text()
TB_SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
TB_ENGINE_H = (ROOT / "forever/src/host/TbEngineBrain.h").read_text()
TB_ENGINE_CPP = (ROOT / "forever/src/host/TbEngineBrain.cpp").read_text()
TB_ORDERS = (ROOT / "forever/src/host/TbOrders.cpp").read_text()
TB_BOTMGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
ONYXIA_CPP = (ROOT / "forever/src/host/TbOnyxiaGround.cpp").read_text()


def body(text, sig):
    start = text.index(sig)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced body of " + sig)


class PetHoldWiring(unittest.TestCase):
    def test_the_state_is_remembered_per_bot_and_asks_the_policy(self):
        self.assertIn('#include "playerbot/policy/combat/PetIdleHoldPolicy.h"', PLAYERBOT_H)
        self.assertIn("ai::PetIdleHoldState idlePetHold_;", PLAYERBOT_H)
        self.assertIn("int idlePetHoldStance_ = kNoSavedStance;", PLAYERBOT_H)
        self.assertIn("ObjectGuid idlePetHoldGuid_;", PLAYERBOT_H)
        for needle in ("void ParkPetForIdleHold();", "void RestoreIdlePetHold();",
                       "void YieldIdlePetHold();", "bool IsIdlePetHoldParked() const"):
            self.assertIn(needle, PLAYERBOT_H)

    def test_pet_attack_refuses_and_drives_the_hold(self):
        can_pet = body(ATTACK_CPP, "bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)")
        self.assertIn("PetIdleHoldOrderRefused(ai, bot, pet, target)", can_pet)
        self.assertIn("PetAttackIdleStepWakes(ai, bot, pet, target)", ATTACK_CPP)
        hold = body(ATTACK_CPP, "bool ai::PetIdleHoldOrderRefused(")
        apply = body(ATTACK_CPP, "bool ai::PetIdleHoldApply(")
        self.assertIn("ai::PetIdleHoldStep(", apply)
        self.assertIn("ai->ParkPetForIdleHold()", apply)
        self.assertIn("ai::PetIdleHoldApply(", hold)
        self.assertIn('"pet held passive"', ATTACK_CPP)
        self.assertIn('"pet released after 20 s"', ATTACK_CPP)

    def test_an_allowed_order_ends_the_hold(self):
        # The order path asks the hold again while the pet is held, and before the passive check gives up.
        can_pet = body(ATTACK_CPP, "bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)")
        ask = "(ai->IsIdlePetHoldParked() || PetAttackIdleStepWakes(ai, bot, pet, target))"
        self.assertIn(ask, can_pet)
        self.assertLess(can_pet.index(ask), can_pet.index("PetIdleHoldOrderRefused("))
        self.assertLess(can_pet.index("PetIdleHoldOrderRefused("), can_pet.index("pet->GetReactState() == REACT_PASSIVE"))
        # A hold is never let go for an order that a later rule stops (it would be parked again at once).
        for rule in ("RunnerGuardBeside(", "LedgeHoldBeyondFor(", "ShouldWait(ai)", "HasPullWindow()", "ShouldHoldPetForTankLead("):
            self.assertLess(can_pet.index(rule), can_pet.index(ask))
        self.assertIn("PetIdleHoldEvent::Allowed", body(ATTACK_CPP, "bool ai::PetIdleHoldOrderRefused("))

    def test_the_walk_ends_where_the_core_lets_the_pet_stop(self):
        fetch = body(ATTACK_CPP, "bool PetAttackIdleStepWakes(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target)")
        self.assertIn("pet->GetPetChaseDistance()", fetch)
        self.assertIn("ai::PetAttackStopYd(", fetch)
        self.assertIn("pet->IsWithinLOSInMap(target)", fetch)
        self.assertIn("target->GetOrientation(), stopYd, chaseYd <= 0.0f && target->GetVictim() != pet);", fetch)

    def test_the_hold_sets_passive_and_calls_follow(self):
        park = body(PLAYERBOT_CPP, "void PlayerbotAI::ParkPetForIdleHold()")
        self.assertIn("pet->SetReactState(REACT_PASSIVE);", park)
        self.assertIn("pet->AttackStop();", park)
        hold = body(ATTACK_CPP, "bool ai::PetIdleHoldApply(")
        self.assertLess(hold.index("ai->ParkPetForIdleHold()"), hold.index("COMMAND_FOLLOW"))
        self.assertIn("tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());", hold)

    def test_the_core_own_send_is_covered_before_the_shot_goes_out(self):
        on_cast = body(TB_SCRIPTS, "void OnSpellCast(Player* player, Spell* spell, bool /*skipCheck*/)")
        self.assertIn("DmgClass != SPELL_DAMAGE_CLASS_NONE", on_cast)
        self.assertIn("PetIdleHoldOnHarmfulCast(player, target)", on_cast)
        self.assertIn("spell->m_targets.GetUnitTarget()", on_cast)
        self.assertIn("void PetIdleHoldOnHarmfulCast(Player* bot, Unit* target);", TB_ENGINE_H)
        hook = body(TB_ENGINE_CPP, "void PetIdleHoldOnHarmfulCast(Player* bot, Unit* target)")
        self.assertIn("PetIdleHoldOnHarmfulCast", hook)
        apply = body(ATTACK_CPP, "void ai::PetIdleHoldOnHarmfulCast(")
        self.assertIn("PetAttackIdleStepWakes(ai, bot, pet, target)", apply)
        self.assertIn("PetIdleHoldApply(", apply)

    def test_pet_already_on_a_target_and_a_players_order_are_left_alone(self):
        can_pet = body(ATTACK_CPP, "bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)")
        self.assertIn("PlayerPetOrdered(pet->GetGUID())", can_pet)
        self.assertIn("petAlreadyOnTarget", ATTACK_CPP)
        hold = body(ATTACK_CPP, "bool ai::PetIdleHoldOrderRefused(")
        self.assertIn("PlayerPetOrdered", hold)
        self.assertIn("StandPullPlayerOrdered", hold)

    def test_no_walk_when_the_pet_stands_at_its_hit_spot(self):
        fetch = body(ATTACK_CPP, "bool PetAttackIdleStepWakes(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target)")
        self.assertIn("MoveOutCollisionWalkNeeded(", fetch)
        self.assertLess(fetch.index("PetAttackStopPoint("), fetch.index("MoveOutCollisionWalkNeeded("))
        self.assertLess(fetch.index("MoveOutCollisionWalkNeeded("), fetch.index("WalkWakesIdlePack("))

    def test_floor_gap_and_sight_are_part_of_the_same_pack_question(self):
        reader = body(REACH_CPP, "static bool StandLeashIdlePacksOf(PlayerbotAI* ai, Player* bot, std::vector<ai::StandPullIdlePack>& out)")
        self.assertIn("StandPullIdlePackFloorYd(bot, unit, floorOn)", reader)
        self.assertIn("StandPullIdlePackFloorOn(bot)", reader)
        # TortoiseBots.Run.IdlePackFloor acts only for a bot-led run outside raids; a player's group keeps the plain distance.
        gate = body(REACH_CPP, "static bool StandPullIdlePackFloorOn(Player* bot)")
        self.assertLess(gate.index("ai::StandPullIdlePackFloorAllowed("), gate.index("tuning::IdlePackFloorOn()"))
        tuning = (ROOT / "forever/src/host/run/TbRunTuning.cpp").read_text()
        self.assertIn("return tbhost::livekeys::Get().idlePackFloor;", body(tuning, "bool IdlePackFloorOn()"))
        self.assertIn('k.idlePackFloor = flag("TortoiseBots.Run.IdlePackFloor", true);',
                      (ROOT / "forever/src/host/TbLiveKeys.cpp").read_text())
        self.assertIn("ai::StandPullIdlePackFloorAllowed(true,", gate)
        self.assertIn("TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed, bot->GetMap()->IsRaid()", gate)
        walk = body(REACH_CPP, "bool ai::WalkWakesIdlePack(Player* bot, WorldPosition const& from, WorldPosition const& to,")
        # The walk builds its whole route, to the end point, and the route helper answers for it.
        self.assertLess(walk.index("route.push_back(StandPullWalkPoint{to.getX(), to.getY(), to.getZ()});"),
                        walk.index("return WalkWakesIdlePack(bot, route, allPacks);"))
        judge = body(REACH_CPP, "bool ai::WalkWakesIdlePack(Player* bot, std::vector<StandPullWalkPoint> const& route,")
        self.assertIn("for (StandPullIdlePack const& pack : packs)", judge)
        self.assertLess(judge.index("return ai::FormationPackSeen(bot, point.x, point.y, point.z, pack);"),
                        judge.index("if (seen && !ai::HunterStepOutPackAllowed(true, 0.0f, 0.0f, route, pack))"))
        # The crowd sidestep uses the one walk helper too, not a second route copy.
        execute = body(MOVEMENT_CPP, "bool MoveOutOfCollisionAction::Execute(Event& event)")
        self.assertIn("WalkWakesIdlePack(", execute)
        self.assertNotIn("MoveOutCollisionRouteRefused(", execute)

    def test_a_core_sent_pet_is_stopped_when_its_remaining_walk_wakes(self):
        supervise = body(ATTACK_CPP, "void ai::PetIdleHoldSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("IdlePetHoldSeenVictim()", supervise)
        self.assertIn("NoteIdlePetHoldSeenVictim(", supervise)
        self.assertIn("victimGuid != seenVictim", supervise)
        self.assertIn("PetAttackIdleStepWakes(ai, bot, pet, petVictim)", supervise)
        self.assertIn("IdlePetHoldSeenVictim", PLAYERBOT_H)

    def test_release_paths_are_wired(self):
        supervise = body(ATTACK_CPP, "void ai::PetIdleHoldSupervise(PlayerbotAI* ai, Player* bot)")
        for event in ("PetIdleHoldEvent::KeyOff", "PetIdleHoldEvent::RunEnd", "PetIdleHoldEvent::FightOver",
                      "PetIdleHoldEvent::Tick", "PetIdleHoldEvent::TargetDead", "PetIdleHoldEvent::PlayerOrder"):
            self.assertIn(event, supervise)
        self.assertIn("PetIdleHoldSupervise(ai, bot);", TB_ORDERS)
        self.assertIn("PetIdleHoldOnHarmfulCast", TB_ENGINE_H)
        self.assertIn("RestoreIdlePetHold(player)", TB_SCRIPTS)
        self.assertIn("RestoreIdlePetHold(brain->bot)", TB_ENGINE_CPP)
        self.assertIn("RestoreIdlePetHold(bot.session->GetPlayer())", TB_BOTMGR)
        finish = body(PLAYERBOT_CPP, "void PlayerbotAI::FinishPetDismiss(")
        self.assertIn("RestoreIdlePetHold()", finish)
        yield_holds = body(PLAYERBOT_CPP, "void PlayerbotAI::YieldPetStanceHolds()")
        self.assertIn("ClearIdlePetHold(false)", yield_holds)
        note = body(PLAYERBOT_H, "void NotePlayerPetOrder(ObjectGuid const& petGuid)")
        self.assertIn("ClearIdlePetHold(true)", note)
        persist = body(PLAYERBOT_CPP, "void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)")
        self.assertIn("idleHeld", persist)

    def test_charm_end_does_not_restore_under_the_idle_hold(self):
        charm = body(PLAYERBOT_CPP, "void PlayerbotAI::UpdateCharmedAllyPetHold()")
        self.assertIn("PetHoldKeepsOtherPark(", charm)
        self.assertIn("idlePetHold_.held && idlePetHoldGuid_ == pet->GetGUID()", charm)

    def test_pull_hold_ownership_uses_the_current_pet_number(self):
        for name in ("ParkPetForStandLeash", "ParkPetForIdleHold"):
            park = body(PLAYERBOT_CPP, f"void PlayerbotAI::{name}()")
            self.assertIn("PullHoldOwnsPet(pet) ? pullHoldPetStance_", park, name)
        for name in ("RestoreStandLeashPet", "ReleaseIdlePetHoldStance"):
            release = body(PLAYERBOT_CPP, f"void PlayerbotAI::{name}()")
            self.assertIn("if (PullHoldOwnsPet(pet))", release, name)
        save = body(PLAYERBOT_CPP, "void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)")
        self.assertIn("bool const pullHeld = PullHoldOwnsPet(pet);", save)
        self.assertIn("StandLeashSaveKeepsLiveHold(keepLiveHold, pullHeld, charmHeld)", save)
        self.assertIn("else if (pullHeld)\n        stance = pullHoldPetStance_;", save)
        owns = body(PLAYERBOT_CPP, "bool PlayerbotAI::PullHoldOwnsPet(Pet* pet) const")
        self.assertIn("pullHoldPetNumber_, PetNumberOf(pet)", owns)

    def test_a_pet_swap_inside_a_pull_hold_leaves_the_new_pet_alone(self):
        charm = body(PLAYERBOT_CPP, "void PlayerbotAI::UpdateCharmedAllyPetHold()")
        self.assertIn("!ai::PetHoldKeepsOtherPark(PullHoldOwnsPet(pet),", charm)
        self.assertNotIn("pullHoldPetStance_", charm)
        interrupted = body(PLAYERBOT_CPP, "void PlayerbotAI::SpellInterrupted(uint32 spellid)")
        self.assertIn("PullHoldOwnsPet(pet) ||", interrupted)
        self.assertNotIn("pullHoldPetStance_", interrupted)

    def test_only_a_hold_that_owns_this_pet_stops_the_order_to_a_guard_parked_pet(self):
        self.assertIn("bool CanDirectHeldGuardPet(ObjectGuid const& pet) const;", PLAYERBOT_H)
        order = body(PLAYERBOT_CPP, "bool PlayerbotAI::CanDirectHeldGuardPet(ObjectGuid const& pet) const")
        for needle in ("if (!heldBystanderPetGuard_)", "present->GetGUID() != pet", "ai::HeldGuardPetTakesOrder(",
                       "charmHoldPetGuid_ == pet", "charmHoldPetStance_ > REACT_PASSIVE", "PullHoldOwnsPet(present)",
                       "standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == pet",
                       "idlePetHold_.held && idlePetHoldGuid_ == pet"):
            self.assertIn(needle, order)
        # A hold noted for an earlier pet (dismissed, another demon) says nothing about this one.
        self.assertNotIn("pullHoldPetStance_", order)
        self.assertNotIn("IsStandLeashPetParked()", order)

    def test_an_order_keeps_what_another_pet_is_owed(self):
        yield_holds = body(PLAYERBOT_CPP, "void PlayerbotAI::YieldPetStanceHolds()")
        for hold, clear in (("pullHold", "pullHoldPetStance_ = kNoSavedStance;"),
                            ("standLeash", "standLeashPetStance_ = kNoSavedStance;"),
                            ("charmHold", "charmHoldPetStance_ = kNoSavedStance;"),
                            ("idlePetHold", "ClearIdlePetHold(false);")):
            stance = "idlePetHoldStance_" if hold == "idlePetHold" else hold + "PetStance_"
            number = "idlePetHoldNumber_" if hold == "idlePetHold" else hold + "PetNumber_"
            owe = f"ai::YieldPetHoldStance(owedPetStance_, {number}, petNumber, {stance});"
            self.assertIn(owe, yield_holds)
            self.assertLess(yield_holds.index(owe), yield_holds.index(clear), hold)

    def test_a_held_pet_that_goes_away_is_owed_its_own_stance(self):
        self.assertIn("ai::PetOwedStance owedPetStance_;", PLAYERBOT_H)
        for sig in ("void PlayerbotAI::ReleaseIdlePetHoldStance()", "void PlayerbotAI::RestoreStandLeashPet()",
                    "void PlayerbotAI::RestorePullHoldPet()", "void PlayerbotAI::UpdateCharmedAllyPetHold()",
                    "void PlayerbotAI::ParkPetForPullHold()"):
            self.assertIn("owedPetStance_.Owe(", body(PLAYERBOT_CPP, sig), sig)
        # Every park of a pet says so, or an earlier save's stance would be taken as still written on it.
        for sig in ("void PlayerbotAI::ParkPetForPullHold()", "void PlayerbotAI::ParkPetForStandLeash()",
                    "void PlayerbotAI::ParkPetForIdleHold()", "void PlayerbotAI::UpdateCharmedAllyPetHold()",
                    "void PlayerbotAI::SpellInterrupted(uint32 spellid)", "void PlayerbotAI::FinishPetDismiss("):
            self.assertIn("owedPetStance_.Parked(", body(PLAYERBOT_CPP, sig), sig)
        persist = body(PLAYERBOT_CPP, "void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)")
        self.assertEqual(persist.count("owedPetStance_.Wrote("), 2)
        yield_holds = body(PLAYERBOT_CPP, "void PlayerbotAI::YieldPetStanceHolds()")
        self.assertIn("petNumber = PetNumberOf(bot ? bot->GetPet() : nullptr);", yield_holds)
        self.assertIn("owedPetStance_.Forget(petNumber);", yield_holds)
        settle = body(PLAYERBOT_CPP, "void PlayerbotAI::SettlePetStance()")
        for needle in ("bot->GetPetGUID()", "RestoreStandLeashPet()", "RestoreIdlePetHold()", "charmHoldPetGuid_ != petGuid",
                       "owedPetStance_.Take(PetNumberOf(pet)", "pet->GetGUID() == settledPetGuid_"):
            self.assertIn(needle, settle)
        update = body(PLAYERBOT_CPP, "void PlayerbotAI::UpdateAI(uint32 elapsed, bool minimal)")
        self.assertLess(update.index("SettlePetStance();"), update.index("UpdateCharmedAllyPetHold();"))

    def test_the_onyxia_ground_hold_owes_its_pet_too(self):
        restore = body(ONYXIA_CPP, "void RestorePet(Player* bot,GroundState& state)")
        # Matched by the pet number (a new summon has a new guid); a pet that is gone is owed its stance.
        self.assertIn("PetNumber(pet)==state.petNumber", restore)
        self.assertIn("OweOutsidePetStance(state.petNumber,state.petReact)", restore)
        self.assertNotIn("pet->GetGUID()==state.pet", restore)
        # The player's own pet order since the park wins: nothing is put back or owed.
        self.assertIn("PetStanceOrderCount(state.petNumber) != state.petOrders", restore)
        self.assertLess(restore.index("PetStanceOrderCount(state.petNumber)"), restore.index("SetReactState"))
        yield_holds = body(PLAYERBOT_CPP, "void PlayerbotAI::YieldPetStanceHolds()")
        self.assertIn("petStanceOrders_.Record(petNumber);", yield_holds)
        tick = body(ONYXIA_CPP, "void GroundTick(Player* bot,PlayerbotAI* ai)")
        # The same pet summoned again keeps the saved stance: it is never read again from the passive pet.
        self.assertIn("state->petNumber!=number) RestorePet(bot,*state);", tick)
        self.assertNotIn("state->pet!=pet->GetGUID()", tick)
        self.assertIn("state->petOrders = ai->PetStanceOrderCount(number);", tick)
        self.assertIn("ai->NoteOutsidePetPark(number);", tick)

    def test_ground_hold_saves_its_stance_and_resumes_after_the_save(self):
        persist = body(PLAYERBOT_CPP, "void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)")
        self.assertIn("GroundPetStance(bot, pet, this)", persist)
        self.assertIn("groundStance == kNoSavedStance && keepLiveHold", persist)
        self.assertIn("stance = groundStance", persist)
        interrupted = body(PLAYERBOT_CPP, "void PlayerbotAI::SpellInterrupted(uint32 spellid)")
        self.assertIn("GroundPetStance(bot, pet, this)", interrupted)
        saved = body(ONYXIA_CPP, "int GroundPetStance(")
        self.assertIn("PetNumber(pet) != state->petNumber", saved)
        self.assertIn("PetStanceOrderCount(state->petNumber) != state->petOrders", saved)
        tick = body(ONYXIA_CPP, "void GroundTick(Player* bot,PlayerbotAI* ai)")
        self.assertIn("!ai->WasPetStanceWritten(number)", tick)
        self.assertLess(tick.index("PetStanceOrderCount(state->petNumber) != state->petOrders"),
                        tick.index("NoteOutsidePetPark"))
        dead_pet = body(tick, "if (!pet->IsAlive())")
        self.assertIn("RestorePet(bot, *state);", dead_pet)
        self.assertIn("return;", dead_pet)


if __name__ == "__main__":
    unittest.main()
