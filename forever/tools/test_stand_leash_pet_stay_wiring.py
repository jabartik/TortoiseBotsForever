#!/usr/bin/env python3
"""Wiring pins for the stand-pull pet stay (fu-pet-stays-at-stand-1215): a party pet is kept at the stand during a stand pull's leash.

Run:
    python3 forever/tools/test_stand_leash_pet_stay_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
KEY = "AiPlayerbot.DungeonRunStandPullPetStay"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(text, signature):
    start = text.index(signature)
    end = text.find("\n}\n", start)
    assert end > start, signature
    return text[start:end]


class StandLeashPetStayWiring(unittest.TestCase):
    def setUp(self):
        self.supervise_src = read("ai/playerbot/strategy/actions/GenericActions.cpp")
        self.attack_src = read("ai/playerbot/strategy/actions/AttackAction.cpp")
        self.pethold_src = read("ai/playerbot/policy/combat/PetHoldPolicy.h")
        self.policy_src = read("ai/playerbot/policy/combat/StandPullLeashPolicy.h")
        self.playerbot_ai_src = read("ai/playerbot/PlayerbotAI.cpp")
        self.playerbot_ai_h = read("ai/playerbot/PlayerbotAI.h")
        self.config_h = read("ai/playerbot/PlayerbotAIConfig.h")
        self.config_cpp = read("ai/playerbot/PlayerbotAIConfig.cpp")
        self.bot_mgr_src = read("forever/src/TbBotMgr.cpp")
        self.engine_src = read("forever/src/host/TbEngineBrain.cpp")
        self.engine_h = read("forever/src/host/TbEngineBrain.h")
        self.scripts_src = read("forever/src/TbScripts.cpp")
        self.pull_actions_src = read("ai/playerbot/strategy/actions/PullActions.cpp")
        self.docs = read("docs/server/settings/dungeons-raids.md")
        self.conf = read("forever/conf/aiplayerbot.conf.dist")

    def test_supervise_uses_the_member_leash_not_the_phase_gated_facts(self):
        body = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("StandLeashOfMember(", body)
        self.assertIn("StandLeashPetStayJudge(", body)
        self.assertNotIn("StandLeashFacts(", body)
        self.assertIn("StandLeashPetStayStep(ai, bot, lastRecall", self.supervise_src)

    def test_restore_is_called_on_supervise_release_and_logout(self):
        # The supervise's Release and Park go through the step; logout is NOT wired (the core removes the pet before OnPlayerLogout,
        # WorldSession.cpp LogoutPlayer: RemovePet at line 694, sScriptMgr OnPlayerLogout at 742, see the report's ESCALATE).
        body = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("RestoreStandLeashPet()", body)
        self.assertIn("ParkPetForStandLeash()", body)

    def test_the_parked_stance_never_reaches_a_save(self):
        # The core removes and saves the pet (with its stance) in WorldSession::LogoutPlayer BEFORE OnPlayerLogout, and Player::SaveToDB
        # saves it again at its end: a restore after the logout is too late. Every drop of the brain, every kick and every save goes first.
        self.assertIn("void RestoreStandLeashPet(Player* bot);", self.engine_h)
        impl = function_body(self.engine_src, "void RestoreStandLeashPet(Player* bot)\n{")
        self.assertIn("->RestoreStandLeashPet()", impl)
        # (a) the brain's drop (BotMgr::DropBrain -> reset -> Destroy), which runs before the Player's logout starts.
        destroy = function_body(self.engine_src, "void Destroy(Brain* brain)\n{")
        self.assertIn("RestoreStandLeashPet(brain->bot)", destroy)
        self.assertLess(destroy.index("RestoreStandLeashPet(brain->bot)"), destroy.index("Dispose(brain)"))
        # The stance the holds kept goes on the pet before the restore (a pull or charm hold outlives the leash's release).
        self.assertLess(destroy.index("PersistStandLeashPetStance(brain->bot)"), destroy.index("RestoreStandLeashPet(brain->bot)"))
        # (b) a logout of ours drops the brain before Tick logs the player out; a kick or core logout is read in Tick itself, so it restores first.
        update = self.bot_mgr_src[self.bot_mgr_src.index("            DropBrain(bot);   // Destroy puts a parked pet"):]
        update = update[: update.index("bot.session->Tick(diff)")]
        self.assertIn("IsKickRequested()", update)
        self.assertIn("isLogingOut()", update)
        self.assertIn("engine::RestoreStandLeashPet(bot.session->GetPlayer())", update)
        self.assertLess(update.index("engine::PersistStandLeashPetStance(bot.session->GetPlayer())"),
                        update.index("engine::RestoreStandLeashPet(bot.session->GetPlayer())"))
        # (c) the core's save hook keeps live pull/charm holds on autosave, but drops keepLiveHold when logging out or kicked.
        save = function_body(self.scripts_src, "void OnSave(Player* player) override")
        self.assertIn("engine::PersistStandLeashPetStance(player, keepLiveHold)", save)
        self.assertNotIn("engine::PersistStandLeashPetStance(player, true)", save)
        self.assertIn("!session->PlayerLogout()", save)
        self.assertIn("!session->isLogingOut()", save)
        self.assertIn("!session->IsKickRequested()", save)
        self.assertIn("!BotMgr::Instance().LogoutRequested(player->GetGUID())", save)
        self.assertNotIn("RestoreStandLeashPet", save)

    def test_the_autosave_keeps_a_live_pull_or_charm_hold(self):
        # Codex r3 high 1: the core's save writes the live stance, so an autosave must not write a held stance over a passive pet that a
        # pull or charm hold owns (that release lasts until the next tick). The save keeps the passive stance; the holds restore at their end.
        impl = function_body(self.playerbot_ai_src, "void PlayerbotAI::PersistStandLeashPetStance(bool keepLiveHold)")
        self.assertIn("ai::StandLeashSaveKeepsLiveHold(keepLiveHold, pullHoldPetStance_ != kNoSavedStance, charmHeld)", impl)
        self.assertLess(impl.index("StandLeashSaveKeepsLiveHold"), impl.index("int stance = kNoSavedStance;"))
        engine = function_body(self.engine_src, "void PersistStandLeashPetStance(Player* bot, bool keepLiveHold)\n{")
        self.assertIn("->PersistStandLeashPetStance(keepLiveHold)", engine)

    def test_the_owner_death_writes_the_held_stance_before_the_core_removes_the_pet(self):
        # Unit::Kill runs OnUnitDeath before the core's setDeathState(JUST_DIED), whose Player::RemovePet saves the pet with its stance.
        death = function_body(self.scripts_src, "void OnUnitDeath(Unit* victim, Unit* killer) override")
        self.assertIn("engine::PersistStandLeashPetStance(player)", death)
        self.assertLess(death.index("engine::PersistStandLeashPetStance(player)"), death.index("CancelPetLoadBeforeDeath(player)"))
        impl = function_body(self.engine_src, "void PersistStandLeashPetStance(Player* bot, bool keepLiveHold)\n{")
        self.assertIn("->PersistStandLeashPetStance(keepLiveHold)", impl)

    def test_the_pet_death_writes_the_held_stance_before_the_core_removes_the_pet(self):
        # Codex r3 high 2: a demon that dies is removed by the core's corpse update and saved with its stance; the owner's own death was
        # the only case covered. The death hook writes the held stance of a bot's own pet before that save.
        death = function_body(self.scripts_src, "void OnUnitDeath(Unit* victim, Unit* killer) override")
        self.assertIn("victim->GetTypeId() == TYPEID_UNIT", death)
        self.assertIn("ObjectAccessor::FindPlayer(victim->GetOwnerGUID())", death)
        self.assertIn("owner->GetPet() == victim", death)
        self.assertLess(death.index("TYPEID_UNIT"), death.index("TYPEID_PLAYER"))
        self.assertLess(death.index("PersistStandLeashPetStance(owner)"), death.index("TYPEID_PLAYER"))

    def test_the_pull_end_defers_to_a_leash_park_that_still_holds_the_pet(self):
        body = function_body(self.playerbot_ai_src, "void PlayerbotAI::RestorePullHoldPet()")
        self.assertIn("standLeashPetStance_ != kNoSavedStance && standLeashPetGuid_ == pet->GetGUID()", body)
        self.assertLess(body.index("standLeashPetGuid_ == pet->GetGUID()"), body.index("pet->SetReactState(stance)"))

    def test_the_hand_offs_keep_the_leash_park(self):
        # The pull hold and the charm hold copy the leash's saved stance; the leash keeps its own record until it releases the pet.
        pull = function_body(self.playerbot_ai_src, "void PlayerbotAI::ParkPetForPullHold()")
        charm = function_body(self.playerbot_ai_src, "void PlayerbotAI::UpdateCharmedAllyPetHold()")
        self.assertNotIn("standLeashPetStance_ = kNoSavedStance", pull)
        self.assertNotIn("standLeashPetStance_ = kNoSavedStance", charm)

    def test_an_owner_off_the_stand_releases_the_park(self):
        judge = function_body(self.policy_src, "inline StandLeashPetStay StandLeashPetStayJudge(")
        self.assertIn("f.ownerDistYd > kStandPullPetBackYd", judge)
        self.assertLess(judge.index("f.ownerDistYd > kStandPullPetBackYd"), judge.index("StandLeashPetStay::Keep"))
        # The owner check comes before the park rule too, so an unparked pet is not parked for an owner off the stand.
        self.assertLess(judge.index("f.ownerDistYd > kStandPullPetBackYd"), judge.index("StandLeashPetStay::Park"))
        # A pet beside its owner at the stand is released only when inside the stray edge too (no Park <-> Release cycle).
        self.assertIn("f.petBesideOwner && !victimOut && f.petDistYd <= kStandPullPetStrayYd", judge)
        step = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("f.petBesideOwner = pet->GetDistance(bot) <= ai::kStandPullPetBackYd", step)
        step = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("f.ownerDistYd = ai::StandPullLeashDistance(bot->GetPositionX()", step)

    def test_an_explicit_stance_order_yields_the_holds(self):
        # Each of the three player stance orders in SetPetAction gives the pet up to the player (the holds put nothing back).
        self.assertEqual(3, self.supervise_src.count("ai->YieldPetStanceHolds();"))
        self.assertIn("void YieldPetStanceHolds();", self.playerbot_ai_h)

    def test_an_explicit_pet_order_is_yielded_by_the_leash(self):
        # Codex r3 medium: a player's attack or stay order on the pet (SetPetAction) is recorded by the pet, not only by the owner's target;
        # the leash's judge and the legacy recall both read it. A follow order hands the pet back.
        self.assertEqual(6, self.supervise_src.count("ai->NotePlayerPetOrder("))
        self.assertIn("ai->NotePlayerPetOrder(ObjectGuid());", self.supervise_src)
        step = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("ai->PlayerPetOrdered(pet->GetGUID())", step)
        recall = function_body(self.supervise_src, "void ai::StandLeashPetSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("ai->PlayerPetOrdered(pet->GetGUID())", recall)
        self.assertIn("void NotePlayerPetOrder(ObjectGuid const& petGuid)", self.playerbot_ai_h)

    def test_rejected_pet_orders_never_record_exemption_or_yield_holds(self):
        pet_helpers = read("forever/src/host/TbPetHelpers.h")
        order_fn = function_body(pet_helpers, "inline bool HandlePetOrder(")
        self.assertIn("bot->IsMounted()", order_fn)
        self.assertIn("!pet->IsAlive()", order_fn)
        self.assertIn("bot->GetFirstControlled()", order_fn)
        self.assertIn("IsValidAttackTarget(", order_fn)
        set_pet = function_body(self.supervise_src, "bool SetPetAction::Execute(")
        self.assertEqual(6, set_pet.count("tbhost::pet::HandlePetOrder("))
        # Every YieldPetStanceHolds and NotePlayerPetOrder sits after HandlePetOrder succeeds, never before.
        for branch in ('"aggressive"', '"defensive"', '"passive"', '"follow"', '"stay"', '"attack"'):
            pos = set_pet.index(f"command == {branch}")
            chunk = set_pet[pos : set_pet.index("return true;", pos)]
            self.assertLess(chunk.index("HandlePetOrder("), chunk.index("NotePlayerPetOrder("))
            if branch in ('"aggressive"', '"defensive"', '"passive"'):
                self.assertLess(chunk.index("HandlePetOrder("), chunk.index("YieldPetStanceHolds("))

    def test_the_stance_pin_leaves_a_parked_pet_alone(self):
        stance = function_body(self.supervise_src, "bool SetPetStanceAction::Execute(")
        self.assertIn("IsStandLeashPetParked()", stance)
        self.assertLess(stance.index("IsStandLeashPetParked()"), stance.index("SetReactState(REACT_DEFENSIVE)"))

    def test_restore_is_not_called_at_pull_window_end(self):
        self.assertNotIn("RestoreStandLeashPet", function_body(self.playerbot_ai_src, "PlayerbotAI::EndPullWindow("))
        pull_end = self.pull_actions_src[self.pull_actions_src.index("PullEndAction::Execute"):]
        pull_end = pull_end[: pull_end.find("\n}\n")]
        self.assertNotIn("RestoreStandLeashPet", pull_end)

    def test_passive_to_defensive_flips_respect_the_parked_pet(self):
        # Both PASSIVE -> DEFENSIVE flips (AttackAction and PetAttackAction::Execute) carry the parked check.
        attack_flip = self.attack_src[self.attack_src.index("REACT_DEFENSIVE") - 400 : self.attack_src.index("REACT_DEFENSIVE") + 1]
        self.assertIn("IsStandLeashPetParked()", attack_flip)
        pet_attack = function_body(self.supervise_src, "PetAttackAction::Execute(")
        self.assertIn("IsStandLeashPetParked()", pet_attack)
        # PetHoldPolicy reads the parked flag and PlayerbotAI fills it.
        self.assertIn("petParkedByStandLeash", self.pethold_src)
        self.assertIn("petParkedByStandLeash", self.playerbot_ai_src)

    def test_parked_pet_blocks_hostile_spells_and_stops_victim_during_keep(self):
        spells_src = read("ai/playerbot/PlayerbotAISpells.cpp")
        can_cast = function_body(spells_src, "bool PlayerbotAI::CheckCanCastSpell(")
        self.assertIn("IsStandLeashPetParked() && target && !bot->IsFriendlyTo(target)", can_cast)
        cast_pet = function_body(spells_src, "bool PlayerbotAI::CastPetSpell(")
        self.assertIn("IsStandLeashPetParked() && target && !bot->IsFriendlyTo(target)", cast_pet)
        step = function_body(self.supervise_src, "static bool StandLeashPetStayStep(")
        self.assertIn("StandLeashPetShouldStopNow(", step)
        self.assertIn("StandLeashPetShouldThrottleFollow(", step)
        self.assertLess(step.index("StandLeashPetShouldStopNow("), step.index("StandLeashPetShouldThrottleFollow("))

    def test_dismissing_a_parked_demon_restores_held_stance_and_reinstates_on_failure(self):
        prep = function_body(self.playerbot_ai_src, "int PlayerbotAI::PreparePetStanceForDismiss()")
        self.assertIn("PersistStandLeashPetStance()", prep)
        finish = function_body(self.playerbot_ai_src, "void PlayerbotAI::FinishPetDismiss(")
        self.assertIn("RestoreStandLeashPet()", finish)
        self.assertIn("SetReactState(static_cast<ReactStates>(prevReact))", finish)
        set_pet = function_body(self.supervise_src, "bool SetPetAction::Execute(")
        self.assertIn("ai->PreparePetStanceForDismiss()", set_pet)
        self.assertLess(set_pet.index("PreparePetStanceForDismiss()"), set_pet.index("tbhost::pet::DismissCommand("))
        self.assertLess(set_pet.index("tbhost::pet::DismissCommand("), set_pet.index("FinishPetDismiss("))
        tb_pet = read("forever/src/host/TbPet.cpp")
        handle_pet = function_body(tb_pet, "bool HandlePet(")
        self.assertIn("ai->PreparePetStanceForDismiss()", handle_pet)
        self.assertLess(handle_pet.index("PreparePetStanceForDismiss()"), handle_pet.index("PetDismissCommandCompat("))
        self.assertLess(handle_pet.index("PetDismissCommandCompat("), handle_pet.index("FinishPetDismiss("))

    def test_dismissing_a_parked_hunter_pet_restores_held_stance_and_reinstates_on_failure(self):
        on_cast = self.scripts_src[self.scripts_src.index("void OnSpellCast("):self.scripts_src.index("void OnTextEmote(")]
        self.assertIn("SPELL_EFFECT_DISMISS_PET", on_cast)
        self.assertIn("TortoiseBots::engine::PersistStandLeashPetStance(player)", on_cast)
        self.assertLess(on_cast.index("SPELL_EFFECT_DISMISS_PET"), on_cast.index("PersistStandLeashPetStance(player)"))
        interrupted = function_body(self.playerbot_ai_src, "void PlayerbotAI::SpellInterrupted(uint32 spellid)")
        self.assertIn("SPELL_EFFECT_DISMISS_PET", interrupted)
        self.assertIn("pet->SetReactState(REACT_PASSIVE)", interrupted)
        self.assertLess(interrupted.index("SPELL_EFFECT_DISMISS_PET"), interrupted.index("pet->SetReactState(REACT_PASSIVE)"))

    def test_legacy_recall_respects_player_ordered_attack_target(self):
        recall = function_body(self.supervise_src, "void ai::StandLeashPetSupervise(PlayerbotAI* ai, Player* bot)")
        self.assertIn("ai::StandPullPlayerOrdered(ai, victim)", recall)
        self.assertLess(recall.index("ai::StandPullPlayerOrdered(ai, victim)"), recall.index("StandLeashPetHeld(ai, bot, victim)"))

    def test_key_is_read_with_default_false(self):
        self.assertIn(f'GetBoolDefault("{KEY}", false)', self.config_cpp)
        self.assertIn("dungeonRunStandPullPetStay", self.config_h)

    def test_docs_name_the_key(self):
        self.assertIn(KEY, self.docs)
        self.assertIn(KEY, self.conf)


if __name__ == "__main__":
    unittest.main()
