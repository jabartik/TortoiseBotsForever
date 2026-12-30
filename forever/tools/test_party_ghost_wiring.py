#!/usr/bin/env python3
"""Wiring pins: a player's party outdoors takes its body back only where no enemy would wake on it.

The pure rules are tools/test_party_ghost_policy.cpp; the world reads cannot run without a server.

Run:
  python3 forever/tools/test_party_ghost_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = "ai/playerbot/strategy/actions/"


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(src, start, end):
    at = src.index(start)
    return src[at:src.index(end, at)]


class PartyGhostWiring(unittest.TestCase):
    def test_reclaim_has_no_timed_way_into_the_pack(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        gate = between(src, "bool ReviveFromCorpseAction::Execute", "session->HandleReclaimCorpse(packet)")
        self.assertIn("partyghost::Applies(ai->PlayerPartyRaiseScope()) && !PartyReviveSafeHere(bot)", gate)
        self.assertNotIn("OutdoorReviveWaitExpired", src)
        self.assertNotIn("kOutdoorReviveWaitMs", read("ai/playerbot/policy/death/PartyReturnPolicy.h"))

    def test_enemy_check_uses_the_same_aggro_range_and_includes_evading_packs(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        world = read("ai/playerbot/WorldPosition.cpp")
        aggro = between(world, "uint32 WorldPosition::getUnitsAggro(", "bool FindPointCreatureData::")
        self.assertIn("ReviveAggroRange(unit, bot)", aggro)
        foes = between(src, "std::list<ObjectGuid> PartyFoesAround", " PartyFoeMovementAround(")
        self.assertIn("UnfriendlyNearPointCheck", foes)
        self.assertNotIn("IsInEvadeMode", foes)

    def test_corpse_checks_share_the_movement_scan_and_aggro_range(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        scan = between(src, "std::vector<TortoiseBots::partyghost::EnemyMovement> PartyFoeMovementAround",
                       "// One \"I wait as a ghost\"")
        for needle in ("WorldPosition::ReviveAggroRange(", "GetRespawnPosition(", "GetHomePosition()",
                       "sWaypointMgr->GetPath("):
            self.assertIn(needle, scan)
        policy = read("ai/playerbot/policy/death/PartyGhostPolicy.h")
        self.assertIn("EnemyWakesAt(spot, enemy)", between(policy, "inline bool PartySpotClear(", "kReclaimHoldYd"))
        safe = between(src, "bool ai::PartyReviveSafeHere", "bool ReviveFromCorpseAction::Execute")
        pick = between(src, "bool FindCorpseAction::PartyGhost", "bool FindCorpseAction::Execute")
        for check in (safe, pick):
            self.assertIn("PartyFoeMovementAround(", check)
            self.assertIn("PartySpotClear(", check)

    def test_a_successful_body_reclaim_starts_the_movement_hold(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        reclaim = between(src, "bool ReviveFromCorpseAction::Execute", "bool FindCorpseAction::PartyGhost")
        self.assertLess(reclaim.index("if (!reclaimed)"), reclaim.index("ai->StartPartyReclaimHold()"))
        self.assertEqual(src.count("StartPartyReclaimHold()"), 1)
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        start = between(ai, "void PlayerbotAI::StartPartyReclaimHold()", "bool PlayerbotAI::PartyReclaimHeld()")
        self.assertIn("partyghost::Applies(PlayerPartyRaiseScope())", start)
        hold = between(ai, "bool PlayerbotAI::PartyReclaimHeld()", "bool PlayerbotAI::PartyHoldFollow(")
        self.assertIn("PlayerPartyRaiseScope()", hold)
        self.assertIn("PLAYER_FLAGS_GHOST", hold)

    def test_formation_members_use_the_living_leaders_path_once_per_search(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        scan = between(src, "std::vector<TortoiseBots::partyghost::EnemyMovement> PartyFoeMovementAround",
                       '// One "I wait as a ghost"')
        self.assertIn("group ? group->GetLeader() : nullptr", scan)
        self.assertIn("leader && leader != creature && leader->IsAlive()", scan)
        self.assertIn("followsLeader ? leader : creature", scan)
        self.assertLess(scan.index("paths;"), scan.index("for (ObjectGuid const& guid"))
        self.assertLess(scan.index("paths.try_emplace(source)"), scan.index("sWaypointMgr->GetPath("))
        self.assertIn("source->GetRespawnPosition(", scan)
        self.assertIn("source->GetHomePosition()", scan)
        self.assertIn("followsLeader ? creature->GetExactDist(leader) : 0.0f", scan)
        self.assertIn("EnemyOnPath(", scan)

    def test_assist_only_formation_member_keeps_its_own_movement(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        scan = between(src, "CreatureGroup* const group = creature->GetFormation();", "auto const [it, inserted]")
        self.assertIn("sFormationMgr->GetFormationInfo(creature->GetSpawnId())", scan)
        self.assertRegex(scan, r"bool const followsLeader = leader && leader != creature && leader->IsAlive\(\) &&"
                               r"\s+formation && \(formation->GroupAI & FLAG_IDLE_IN_FORMATION\);")
        self.assertIn("followsLeader ? leader : creature", scan)

    def test_ordinary_movement_is_held_even_when_a_healer_has_a_target(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        movement = between(ai, "bool PlayerbotAI::CanMove(", "\n}\n")
        self.assertIn("purpose != MovePurpose::Hazard", movement)
        self.assertIn("purpose == MovePurpose::PartyRaise && !reclaimBreath_.surfaceSinceMs && PartyRaiseOwnsWalk()",
                      movement)
        self.assertIn("if (!ignoreReturnHold && sPlayerbotAIConfig.dungeonReviveHoldYd", movement)
        self.assertIn("IsInRoots(bot)", movement)

    def test_only_the_resurrection_approach_requests_the_raise_permission(self):
        header = read(ACTIONS + "MovementActions.h")
        self.assertIn("virtual bool IsPartyRaiseWalk() const { return false; }", header)
        reach = read(ACTIONS + "ReachTargetActions.h")
        action = between(reach, "class ReachPartyMemberToResurrectAction", "\n    };")
        self.assertIn("bool IsPartyRaiseWalk() const override { return true; }", action)
        moves = read(ACTIONS + "MovementActions.cpp")
        possible = between(moves, "bool MovementAction::isPossible()", "\n}\n")
        self.assertIn("ai->CanMove(false, WalkPurpose())", possible)
        purpose = between(moves, "PlayerbotAI::MovePurpose MovementAction::WalkPurpose()", "\n}\n")
        self.assertIn("IsPartyRaiseWalk() ? PlayerbotAI::MovePurpose::PartyRaise", purpose)
        launch = between(moves, "bool MovementAction::MoveTo2(", "\n}\n")
        self.assertIn("ai->CanMove(lastMove.exitLatch.own, WalkPurpose())", launch)

    def test_ground_effect_escape_has_permission_at_selection_and_launch(self):
        header = read(ACTIONS + "MovementActions.h")
        avoid = between(header, "class AvoidAoeAction", "enum class AoeStepOutcome")
        self.assertIn("ai->CanMove(false, PlayerbotAI::MovePurpose::Hazard)", avoid)
        moves = read(ACTIONS + "MovementActions.cpp")
        purpose = between(moves, "PlayerbotAI::MovePurpose MovementAction::WalkPurpose()", "\n}\n")
        self.assertIn("if (leashSource == ai::StandLeashSource::Hazard)\n        return PlayerbotAI::MovePurpose::Hazard;",
                      purpose)
        escape = between(moves, "bool AvoidAoeAction::StrafeToSafety(", "\n}\n")
        self.assertNotIn("ai->CanMove()", escape)

    def test_the_movement_stop_check_uses_the_live_splines_purpose(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        stop = between(ai, "// force stop if moving but should not", "// land after knockback/jump")
        self.assertIn("CanMove(false, CurrentReclaimWalkPurpose())", stop)
        purpose = between(ai, "PlayerbotAI::MovePurpose PlayerbotAI::CurrentReclaimWalkPurpose()", "\n}\n")
        self.assertIn("bot->movespline->GetId() == partyRaiseSpline_", purpose)
        self.assertIn("avoid->OwnsHazardWalk()", purpose)
        moves = read(ACTIONS + "MovementActions.cpp")
        checked = between(moves, "bool MovementAction::WalkChecked(", "\n}\n")
        self.assertIn("ai->CanMove(false, WalkPurpose())", checked)
        escape = between(moves, "bool AvoidAoeAction::Execute(", "\n}\n")
        self.assertIn("uint32 const splineId = bot->movespline->GetId();", escape)
        self.assertIn("splineId != splineBefore", escape)
        reach = read(ACTIONS + "ReachTargetActions.h")
        raise_action = between(reach, "class ReachPartyMemberToResurrectAction", "\n    };")
        self.assertIn("bot->movespline->GetId() != splineBefore", raise_action)
        self.assertIn("ai->NotePartyRaiseMove(bot->movespline->GetId())", raise_action)

    def test_disallowed_raise_movement_resets_the_stall_watch(self):
        src = read(ACTIONS + "ReachTargetActions.h")
        action = between(src, "class ReachPartyMemberToResurrectAction", "class ReachPartyMemberForTotemAction")
        guard = (r"if \(ai->PartyRaiseWalkPaused\(target\) \|\| !MovementAction::isPossible\(\)\)"
                 r"\s*\{\s*raiseStall_\.Reset\(\);")
        self.assertRegex(action[:action.index("raiseStall_.Watch(")], guard + r"\s*return false;")

    def test_catch_up_bypasses_only_the_sight_wait_and_ends_on_success(self):
        src = read("forever/src/TbBotMgr.cpp")
        catch_up = between(src, "// N2 (package N): the catch-up teleport", "// The engine: once the bot")
        self.assertIn("far && bot.outOfSightMs < 10000 && !reclaimHeld", catch_up)
        landing = between(catch_up, "if (me->TeleportTo(landing))", 'reason = "Player::TeleportTo refused')
        self.assertIn("ClearPartyReclaimHold()", landing)

    def test_a_reclaimed_bot_waits_for_a_living_player_and_can_defend_across_maps(self):
        src = read("forever/src/TbBotMgr.cpp")
        catch_up = between(src, "// N2 (package N): the catch-up teleport", "// The engine: once the bot")
        teleport = catch_up.index("if (me->TeleportTo(landing))")
        self.assertLess(catch_up.index("!master->IsAlive()"), teleport)
        self.assertLess(catch_up.index("reclaimHeld && master->HasPlayerFlag(PLAYER_FLAGS_GHOST)"), teleport)
        self.assertIn("bool kept = reclaimHeld;", catch_up)
        self.assertIn("if (!sameMap && !kept)", catch_up)

    def test_a_player_order_ends_the_hold_before_its_action(self):
        ai = read("ai/playerbot/PlayerbotAI.cpp")
        commands = between(ai, "void PlayerbotAI::HandleCommands()", "void PlayerbotAI::UpdateAIInternal(")
        queued = between(commands, 'if (holder.IsLinked() && command.compare(0, 3, "do ") == 0)',
                         "else if (helper.ParseChatCommand")
        self.assertRegex(queued, r"if \(realSender\)\s+ClearPartyReclaimHold\(\);\s+DoSpecificAction\(")
        other = between(commands, "else if (helper.ParseChatCommand", "else if (holder.GetType() == CHAT_MSG_WHISPER)")
        self.assertIn("ClearPartyReclaimHold();", other)
        immediate = between(ai, 'if (filtered.compare(0, 3, "do ") == 0 ||',
                            'else if (filtered == "reset")')
        self.assertIn('(!order->linked && filtered.compare(0, 2, "d ") == 0)', immediate)
        self.assertRegex(immediate, r"if \(fromRealPlayer\)\s+ClearPartyReclaimHold\(\);\s+DoSpecificAction\(")
        order = between(ai, "void PlayerbotAI::NotePlayerOrder(", "void PlayerbotAI::ClearPartyReturnWait()")
        self.assertIn("ClearPartyReclaimHold()", order)
        host = read("forever/src/host/TbOrders.cpp")
        queue = between(host, "bool Enqueue(Player* bot, Order order", "std::string JoinFrom(")
        self.assertRegex(queue, r'if \(!order\.fromRun && !order\.placeMaintenance && order\.verb != "rekit"\)'
                                r"\s+ai->ClearPartyReclaimHold\(\);")
        self.assertLess(queue.index("if (rec.queue.size() >= OrderQueueMax)"), queue.index("ClearPartyReclaimHold()"))

    def test_find_corpse_walks_to_a_free_spot_or_waits(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        execute = between(src, "bool FindCorpseAction::Execute", "bool FindCorpseAction::isUseful")
        self.assertLess(execute.index("PartyGhost(corpse, manualCorpseRun, result)"),
                        execute.index("Bounded wait for a nearby resurrect-capable master"))
        ghost = between(src, "bool FindCorpseAction::PartyGhost", "bool FindCorpseAction::Execute")
        self.assertIn("partyghost::PickSpot(", ghost)
        self.assertIn('false, false, false, true, "move_revive"', ghost)
        self.assertIn('DoSpecificAction("spirit healer"', ghost)
        self.assertIn("sPlayerbotAIConfig.playerGraveyardRevive", ghost)

    def test_wait_is_told_and_ends(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        ghost = between(src, "bool FindCorpseAction::PartyGhost", "bool FindCorpseAction::Execute")
        self.assertIn("partyghost::SpotHeight(", ghost)
        self.assertIn("partyghost::NoteWait(ghostWait_", ghost)
        self.assertIn("TellPartyGhostWait(ai, bot, master, 0)", ghost)
        self.assertIn("ScanReviveSpot(ai, bot, WorldPosition(grave), true).hostiles == 0", ghost)
        self.assertIn("MayRevive(master, bot)", src)

    def test_auto_release_and_self_resurrect(self):
        src = read(ACTIONS + "ReleaseSpiritAction.h")
        useful = between(src, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        self.assertIn("if (DeadAtGraveyardBesidePlayer())", useful)
        self.assertIn("partyghost::ReleaseAtGraveyard(", useful)
        self_res = between(src, "class SelfResurrectAction", "bool isPossible() override")
        self.assertIn("!event.GetOwner() && TortoiseBots::partyghost::Applies", self_res)
        self.assertIn("!PartyReviveSafeHere(bot)", self_res)
        self.assertRegex(self_res, r"session->HandleSelfResOpcode\(packet\);\s*"
                                   r"if \(bot->IsAlive\(\) && !event.GetOwner\(\)\)\s*ai->StartPartyReclaimHold\(\);")

    def test_the_line_names_revive_when_it_works_for_any_dead_bot(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        tell = between(src, "void TellPartyGhostWait(", "bool SpawnInEmptyPhase(")
        self.assertIn("for (Player* member : LiveGroupMembers(group))", tell)
        self.assertIn("!member->IsAlive() && TortoiseBots::player::MayRevive(master, member)", tell)

    def test_the_offer_uses_the_same_summon_wait_as_revive_here(self):
        src = read(ACTIONS + "ReviveFromCorpseAction.cpp")
        tell = between(src, "void TellPartyGhostWait(", "bool SpawnInEmptyPhase(")
        self.assertIn("ReviveHereSummonWait(master, member)", tell)
        self.assertIn("partyghost::WaitLine(canRevive, summonWait)", tell)
        cmd = read("forever/src/host/player/TbPlayerCmd.cpp")
        here = between(cmd, "bool HereDestinationRefused(", "char const* ReviveText(")
        offer = between(cmd, "std::uint32_t ReviveHereSummonWait(", "void LoadConfig(")
        self.assertIn("SummonWaitLeft(caller, bot, nowMs)", here)
        self.assertIn("SummonWaitLeft(caller, bot, NowMs())", offer)

    def test_key_is_off_by_default(self):
        self.assertIn('GetBoolDefault("AiPlayerbot.PlayerGraveyardRevive", false)', read("ai/playerbot/PlayerbotAIConfig.cpp"))
        self.assertIn("AiPlayerbot.PlayerGraveyardRevive = 0", read("forever/conf/aiplayerbot.conf.dist"))


if __name__ == "__main__":
    unittest.main()
