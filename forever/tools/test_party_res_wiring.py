#!/usr/bin/env python3
"""Wiring pins for the player-led party death rules (design 24 Dec, R1/R2/R3).

The pure rules are tested in forever/tools/test_party_res_policy.cpp and
tools/test_run_release_hold_policy.cpp; these check the core glue names them
and puts them in the right actions.
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def text(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def body(src, start, end):
    i = src.index(start)
    return src[i:src.index(end, i + len(start))]


class PartyRaiseWiring(unittest.TestCase):
    def test_scope_and_pick_are_used_by_the_resurrect_value(self):
        src = text("ai/playerbot/strategy/values/PartyMemberToResurrect.cpp")
        self.assertIn("PartyRaisePolicy.h", src)
        self.assertIn("InPlayerLedDungeon()", src)
        self.assertIn("InPlayerLedOutdoors()", src)
        self.assertIn("PickRaiseTarget(", src)
        self.assertIn("PartyRaiseBlocked(", src)
        self.assertIn("RaiseScope::Dungeon", src)
        self.assertIn("RaiseScope::Outdoors", src)
        self.assertIn("NotePartyRaiseMemberState(member)", src)
        # a living member fighting limits the raise to SightDistance (policy facts)
        self.assertIn("livingMemberFighting", src)

    def test_scope_guards_bots_alone_run_raid_battleground(self):
        src = text("ai/playerbot/PlayerbotAI.cpp")
        scope = body(src, "TortoiseBots::partyraise::RaiseScope PlayerbotAI::PlayerPartyRaiseScope() const",
                     "bool PlayerbotAI::InPlayerLedDungeon() const")
        for needle in ("InBattleground()", "BotInLiveRun(bot)", "map->IsRaid()", "GetLiveMaster()",
                       "IsMember(master->GetGUID())", "RaiseScopeFor(", "inFiveManDungeon", "inRaid",
                       "inBattleground", "inLiveRun"):
            self.assertIn(needle, scope, needle)
        dungeon = body(src, "bool PlayerbotAI::InPlayerLedDungeon() const", "bool PlayerbotAI::InPlayerLedOutdoors() const")
        self.assertIn("RaiseScope::Dungeon", dungeon)
        out = body(src, "bool PlayerbotAI::InPlayerLedOutdoors() const", "bool PlayerbotAI::PartyRaiseCanRaise() const")
        self.assertIn("RaiseScope::Outdoors", out)

    def test_reach_action_walks_in_checked_legs_waits_for_mana_and_says_once(self):
        hdr = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        act = body(hdr, "class ReachPartyMemberToResurrectAction", "class ReachPartyMemberForTotemAction")
        self.assertIn("PartyRaiseManaShort(target)", act)
        self.assertIn("PartyRaiseSayManaOnce(target)", act)
        self.assertIn("PartyRaiseNoteBlocked(target, rangeYd, packs, walking)", act)
        self.assertIn("PartyRaiseSayEnemiesOnce(target, packs)", act)
        self.assertIn("RaiseWalkLegFor(ai, bot, target, stopYd, &packs)", act)
        # A body near by but out of sight is walked to (and its way checked) up to the body; after "follow" no walk back.
        self.assertIn("bool const seen = bot->IsWithinLOSInMap(body, LINEOFSIGHT_ALL_CHECKS);", act)
        self.assertIn("seen ? rangeYd : std::min(rangeYd, sPlayerbotAIConfig.contactDistance)", act)
        self.assertLess(act.index("PartyRaiseWalkPaused(target)"), act.index("RaiseWalkLegFor(ai, bot, target, stopYd, &packs)"))
        self.assertIn("if (leg.unreachable)", act)
        self.assertIn("PartyRaiseNoteUnreachable(target)", act)
        self.assertIn("PartyRaiseClearUnreachable(target)", act)
        self.assertIn("bool StepDownOffLedge(Unit* target, bool clearOfSleepers = false, bool clearSpellReach = false) override", act)
        self.assertIn("virtual bool StepDownOffLedge(Unit* target", text("ai/playerbot/strategy/actions/MovementActions.h"))
        cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        leg = body(cpp, "ai::RaiseWalkLeg ai::RaiseWalkLegFor", "bool ai::StandLeashRouteVetoed")
        self.assertIn("RaiseWalkLegYd(sPlayerbotAIConfig.sightDistance)", leg)
        self.assertIn("StandLeashScanIdlePacks(ai, bot, &prefix", leg)  # the whole way, not one leg
        self.assertIn("RaisePackStillOnWay(ai, bot, guid, prefix)", leg)
        self.assertIn("to.isPathTo(route", leg)
        # behind a thin wall: the way must reach the body, else the next stand, else the "cannot reach" line
        self.assertIn("RaiseWayReaches(", leg)
        self.assertIn("RaiseStand(ai, bot, target, body, to, route, dry, keepSearches)", leg)
        self.assertIn("if (!seen || bot->GetDistance(body) > (released ? range : stopYd))", act)
        unreachable = act[act.index("if (leg.unreachable)"):act.index("if (ai->PartyRaiseManaShort(target))")]
        # no way at all is not "enemies in between": its own line
        self.assertIn("PartyRaiseSayNoWayOnce(target)", unreachable)
        self.assertNotIn("PartyRaiseSayEnemiesOnce(target, packs)", unreachable)
        self.assertIn("out.unreachable = true", leg)
        self.assertIn("stopYd", leg)
        self.assertIn("out.wayYd", leg)
        self.assertIn("raiseStall_.Watch(ai->PartyRaiseDeathKey(target), leg.wayYd,", act)
        self.assertIn("ai->PartyRaiseSayNoWayOnce(target, true)", act)

    def test_a_blocked_way_is_held_and_read_again_without_walking(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        blocked = body(ai, "bool PlayerbotAI::PartyRaiseBlocked(Unit* target)", "void PlayerbotAI::PartyRaiseNoteUnreachable")
        self.assertIn("raiseBlocks_.Blocked(PartyRaiseDeathKey(target)", blocked)
        self.assertIn("RaiseWalkLegFor(this, bot, target, stopYd, &packs,", blocked)
        self.assertNotIn("MoveTo", blocked)
        note = body(text("forever/src/TbBotMgr.cpp"), "void BotMgr::NoteMovementOrder", "// A new engine starts")
        self.assertIn("ForgetPartyRaiseBlocks()", note)

    def test_each_tick_of_the_bot_has_its_own_few_path_searches(self):
        src = text("ai/playerbot/PlayerbotAI.cpp")
        tick = body(src, "void PlayerbotAI::UpdateAIInternal(uint32 elapsed, bool minimal)", "A creature that charms the bot")
        self.assertIn("partyWays_.NewTick();", tick)
        self.assertIn("TortoiseBots::partyraise::kSearchesKeptForWalk", src)

    def test_raise_path_clears_the_mana_hold_when_mana_is_enough(self):
        hdr = text("ai/playerbot/PlayerbotAI.h")
        self.assertIn("bool PartyRaiseManaShort(Unit* target) const;", hdr)
        self.assertIn("void PartyRaiseManaHoldReset();", hdr)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        reset = body(ai, "void PlayerbotAI::PartyRaiseManaHoldReset()", "\n}\n")
        self.assertIn("raiseManaHold_.Reset();", reset)
        act = body(text("ai/playerbot/strategy/actions/ReachTargetActions.h"),
                   "class ReachPartyMemberToResurrectAction", "class ReachPartyMemberForTotemAction")
        short_at = act.index("if (ai->PartyRaiseManaShort(target))")
        short_end = act.index("return false;", short_at)
        reset_at = act.index("ai->PartyRaiseManaHoldReset();")
        self.assertLess(act.index("RaiseWalkLegFor(ai, bot, target, stopYd, &packs)"), short_at)
        self.assertLess(act.index("PartyRaiseSayEnemiesOnce(target, packs)"), short_at)
        self.assertLess(act.index("PartyRaiseSayNoWayOnce(target)"), short_at)
        self.assertIn("raiseStall_.Reset();", act[short_at:short_end])
        self.assertLess(short_end, reset_at)
        self.assertLess(reset_at, act.index("raiseLeg_ = std::move(leg);"))

    def test_follow_stands_down_while_raising_or_waiting_for_mana(self):
        src = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(src, "bool FollowAction::isUseful()", "bool FollowAction::ObserveDungeonFollowStall")
        self.assertIn("PartyHoldFollow(followTarget)", useful)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        sup = body(ai, "bool PlayerbotAI::PartyRaiseShouldSuppressFollow()", "bool PlayerbotAI::PartyRaiserOnWay()")
        self.assertIn("PartyRaiseCanRaise()", sup)
        self.assertIn("PartyRaiseManaShort(target)", sup)
        self.assertIn("PartyRaiseManaHoldActive(target)", sup)
        self.assertIn("party member to resurrect", sup)
        self.assertIn("RaiseFollowHold(", sup)
        self.assertIn("PartyRaiseDeathKey(target)", sup)
        self.assertIn("PartyRaiseUnreachable(target)", sup)
        self.assertIn("RaiseFollowCapped(manaShort, PartyRaiseUnreachable(target))", sup)
        self.assertIn("RaiseFollowHold(raiseFollow_, key, now, want, capped)", sup)

    def test_release_side_reads_mana_const_and_the_healer_keeps_one_hold_start(self):
        hdr = text("ai/playerbot/PlayerbotAI.h")
        self.assertIn("bool PartyRaiseManaShort(Unit* target) const;", hdr)
        self.assertIn("TortoiseBots::partyraise::RaiseManaHold raiseManaHold_;", hdr)
        self.assertNotIn("raiseManaBodyKey_", hdr)
        self.assertNotIn("raiseManaBodyKey_", text("ai/playerbot/PlayerbotAI.cpp"))
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        short = body(ai, "bool PlayerbotAI::PartyRaiseManaShort(Unit* target) const",
                     "bool PlayerbotAI::PartyRaiseManaHoldActive")
        self.assertNotIn("raiseManaHold_", short)
        self.assertNotIn("WorldTimer::getMSTime()", short)  # pure read: no key and no timer
        hold = body(ai, "bool PlayerbotAI::PartyRaiseManaHoldActive(Unit* target)",
                    "void PlayerbotAI::PartyRaiseNoteBlocked")
        self.assertIn("raiseManaHold_.Active(", hold)
        self.assertIn("PartyRaiseManaShort(target)", hold)
        end = body(ai, "void PlayerbotAI::EndPartyRaiseFollowHold()", "float PlayerbotAI::GetLevelFloat")
        self.assertIn("raiseManaHold_.Reset()", end)
        state = text("forever/src/host/TbPartyState.cpp")
        can = body(state, "bool MemberCanCastOocResurrection(Player* member, Player* body)",
                   "namespace\n{")
        self.assertIn("ai->PartyRaiseManaShort(body)", can)
        self.assertNotIn("PartyRaiseManaHoldActive", can)
        policy = text("ai/playerbot/policy/death/PartyRaisePolicy.h")
        self.assertIn("struct RaiseManaHold", policy)

    def test_unreachable_follow_hold_is_capped_and_ended_by_follow_and_summon(self):
        policy = text("ai/playerbot/policy/death/PartyRaisePolicy.h")
        self.assertIn("kFollowHoldMs = 30000", policy)
        self.assertIn("kFollowAgainMs = 60000", policy)
        self.assertIn("RaiseFollowHold(", policy)
        self.assertIn("RaiseFollowEnd(", policy)
        self.assertIn("RaiseFollowCapped(bool manaShort, bool unreachable)", policy)
        self.assertIn("return !manaShort && unreachable;", policy)
        self.assertIn("bool capped = true", policy)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        move = body(ai, "void PlayerbotAI::SetMovementStrategy(const std::string& movement)",
                    "void PlayerbotAI::EnsureDefaultMovementStrategy")
        self.assertIn('if (movement == "follow")', move)
        self.assertIn("EndPartyRaiseFollowHold()", move)
        end = body(ai, "void PlayerbotAI::EndPartyRaiseFollowHold()", "float PlayerbotAI::GetLevelFloat")
        self.assertIn("RaiseFollowEnd(raiseFollow_", end)
        mgr = text("forever/src/TbBotMgr.cpp")
        note = body(mgr, "void BotMgr::NoteMovementOrder", "// A new engine starts")
        self.assertIn("EndPartyRaiseFollowHold()", note)
        self.assertIn('verb == "follow"', note)
        self.assertIn('verb == "summon"', note)
        summon = text("forever/src/host/TbHostSummon.cpp")
        self.assertIn('NoteMovementOrder(bot, "summon")', summon)

    def test_lines_are_per_death_and_the_agreed_ones(self):
        src = text("ai/playerbot/policy/death/PartyRaisePolicy.h")
        self.assertIn("I need mana first", src)
        self.assertIn("there are enemies in between.", src)
        self.assertIn("You can wait, or release and come back in.", src)
        self.assertIn("RaiseTargetKey = std::pair<std::uint64_t, std::uint64_t>", src)
        self.assertIn("RaiseLineFresh(", src)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        lines = body(ai, "void PlayerbotAI::PartyRaiseSayManaOnce", "bool PlayerbotAI::PartyRaiseShouldSuppressFollow")
        self.assertIn("PartyRaiseDeathKey(target)", lines)
        self.assertIn("RaiseLineFresh(raiseLinesSaid_, key, 1)", lines)
        self.assertIn("RaiseLineFresh(raiseLinesSaid_, key, 2)", lines)
        self.assertIn("RaiseManaLine(target->GetName())", lines)
        self.assertIn("RaiseEnemiesLine(target->GetName())", lines)
        self.assertIn("RaiseNoWayLine(target->GetName(), stalled)", lines)
        self.assertEqual(lines.count("IsRealPlayer(target) ? target->ToPlayer() : nullptr"), 2)
        self.assertEqual(lines.count("reader && InPlayerLedDungeon()"), 2)
        self.assertEqual(lines.count("TellPlayer(reader ? reader : master"), 2)
        chat = text("ai/playerbot/PlayerbotAIChat.cpp")
        self.assertIn("SayToParty(text.c_str(), false, player, recipientSuffix)", chat)
        self.assertIn("SayToRaid(text.c_str(), player, recipientSuffix)", chat)
        for start, end in (("SayToParty(", "SayToRaid("), ("SayToRaid(", "Yell(")):
            sender = body(chat, f"bool PlayerbotAI::{start}", f"bool PlayerbotAI::{end}")
            self.assertIn("receiver == recipient && !personalText.empty() ? personalText : msg", sender)
        member = body(ai, "void PlayerbotAI::NotePartyRaiseMemberState", "void PlayerbotAI::PartyRaiseSayManaOnce")
        self.assertIn("partyMemberDeadSinceMs_.erase(key)", member)
        self.assertIn("partyMemberDeadSinceMs_[key] =", member)
        self.assertIn("RaiseKeyFor(guid, deathTime)", member)

    def test_raiser_on_way_counts_only_a_bot_coming_nearer_or_casting(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        raiser = body(ai, "bool PlayerbotAI::PartyRaiserOnWay()", "bool PlayerbotAI::PartyHoldFollow")
        self.assertIn("PlayerbotAIStorage::Instance().GetAI(member)", raiser)
        self.assertIn("RaiserApproaching(", raiser)
        self.assertIn("IsResurrectRequestedBy", raiser)
        self.assertNotIn("PartyRaiseSpellFor(member)", raiser)
        self.assertNotIn("member->GetSession()", raiser)
        self.assertIn("RaiserApproaching(", text("ai/playerbot/policy/death/PartyRaisePolicy.h"))


class PartyReturnWiring(unittest.TestCase):
    def test_waiting_healer_checks_for_patrols_and_uses_a_checked_retreat(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "void PlayerbotAI::UpdateAIInternal(")
        self.assertRegex(update, r"if \(partyReturnSpline_ \|\| partyReturnBlocked_\)\s*UpdateHealerReturnWalk\(\);")
        watch = body(ai, "void PlayerbotAI::UpdateHealerReturnWalk()", "\n}\n")
        self.assertIn("PartyReturnPatrolNear(this, bot)", watch)
        self.assertIn("PartyReturnRetreatLeg(this, bot, entrance)", watch)
        self.assertIn("WalkPartyRaiseLeg(route, nullptr, false, true)", watch)
        self.assertIn("partyReturnDeaths_ >= 2", watch)
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        retreat = body(reach, "ai::PartyReturnRetreatLeg(", "\n}\n")
        for check in ("GetPathStepFrom(from, bot, true)", "kHealerRetreatYd", "PlayerDungeonShutDoorOnWay(",
                      "PlayerGroundRouteBlocked(", "HealerPackCheck::Retreat"):
            self.assertIn(check, retreat)

    def test_return_routes_wait_for_five_seconds_of_clear_checks_after_retreat(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        watch = body(ai, "void PlayerbotAI::UpdateHealerReturnWalk()", "\n}\n")
        self.assertIn("partyReturnClear_.Observe(", watch)
        self.assertIn("PartyReturnRouteBlocked(this, bot, partyReturnResumeRoute_)", watch)
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        for start in ("bool MovementAction::WalkPartyRaiseLeg(", "ai::RaiseWalkLeg ai::RaiseWalkLegFor("):
            self.assertIn("HealerReturnHoldsAdvance(", body(reach, start, "\n}\n"))

    def test_healer_return_reserve_depends_on_movement_and_spawn_needs_sight(self):
        policy = text("ai/playerbot/policy/death/PartyReturnPolicy.h")
        hazard = body(policy, "bool HealerRouteWakes(", "\n    }")
        self.assertIn("moving ? kHealerWakeReserveYd : kHealerWakeMarginYd", hazard)
        self.assertIn("sees(live, at) && sees(*stealthSpawn, at)", hazard)
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        packs = body(reach, "bool wholeDrop, bool healerReturn, HealerPackCheck check)\n{", "\n}\n")
        self.assertIn("!creature->movespline->Finalized()", packs)
        self.assertIn("WAYPOINT_MOTION_TYPE", packs)

    def test_released_healer_keeps_protection_when_walking_to_a_body(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        planner = body(reach, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(", "\n}\n")
        launch = body(reach, "bool MovementAction::WalkPartyRaiseLeg(", "\n}\n")
        for caller in (planner, launch):
            self.assertIn("bool const healerReturn = ai->HealerReturnActive();", caller)
        self.assertIn("RaiseRoutePacks(ai, bot, prefix, packs, drop, healerReturn)", planner)
        self.assertIn("ai->NotePartyRaiseMove(", launch)
        self.assertIn("ai->NoteHealerReturnSpline(", launch)

    def test_parked_healer_is_excluded_from_claims_takeover_and_company_distance(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        for caller in ("PartyRaiseCompanyHealer", "StartPartyRaiseCompany", "PartyRaiseOtherCanGo", "PartyRaiseCompanyWait"):
            with self.subTest(caller=caller):
                self.assertIn("PartyRaiseCanCome()", body(ai, f"PlayerbotAI::{caller}(", "\n}\n"))

    def test_new_landing_is_checked_before_parking(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        landing = body(ai, "void PlayerbotAI::NotePartyReturnLanding()", "\n}\n")
        self.assertIn("UpdateEntrance(", landing)
        self.assertIn("partyReturnDeaths_ = 0;", landing)
        active = body(ai, "bool PlayerbotAI::HealerReturnActive()", "\n}\n")
        self.assertIn("NotePartyReturnLanding();", active)

    def test_party_change_is_seen_even_with_no_spline_or_follow_action(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "void PlayerbotAI::UpdateAIInternal(")
        self.assertLess(update.index("SyncHealerReturnParty();"), update.index("UpdateOwnerSteps();"))
        sync = body(ai, "void PlayerbotAI::SyncHealerReturnParty()", "\n}\n")
        for check in ("GetGUID()", "GetLeaderGUID()", "partyReturnDeaths_ = 0;", "partyReturnToldMs_ = 0;"):
            self.assertIn(check, sync)

    def test_healer_return_checks_preview_launch_and_live_spline(self):
        reach = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        preview = body(reach, "bool ai::PartyWayWakes(", "\n}\n")
        planner = body(reach, "ai::RaiseWalkLeg ai::RaiseWalkLegFor(", "\n}\n")
        launch = body(reach, "bool MovementAction::WalkPartyRaiseLeg(", "\n}\n")
        for caller in (preview, planner, launch):
            self.assertIn("HealerReturnActive()", caller)
            self.assertIn("RaiseRoutePacks(", caller)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "void PlayerbotAI::UpdateAI(", "void PlayerbotAI::UpdateAIInternal(")
        self.assertLess(update.index("UpdateHealerReturnWalk();"), update.index("if (!UpdateAIReaction("))
        watch = body(ai, "void PlayerbotAI::UpdateHealerReturnWalk()", "\n}\n")
        self.assertIn("partyReturnSpline_ != bot->movespline->GetId()", watch)
        self.assertIn("PartyReturnSplineWakes(", watch)
        self.assertIn("StopMoving(false);", watch)

    def test_healer_return_survives_death_until_a_normal_raise_or_order(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        death = body(ai, "void PlayerbotAI::OnDeath()", "void PlayerbotAI::OnResurrected()")
        self.assertIn("PartyReturnMarkActive();", death)
        self.assertLess(death.index("deathHandled_ = true;"), death.index("PartyReturnMarkActive();"))
        mark = body(ai, "bool PlayerbotAI::PartyReturnMarkActive()", "bool PlayerbotAI::PartyReturnWayWakes")
        self.assertIn("++partyReturnDeaths_ == 2", mark)
        self.assertIn("ClearHealerReturnAttempt();", mark)
        raise_done = body(ai, "void PlayerbotAI::OnResurrected()", "ChatCommandHolder::ChatCommandHolder")
        self.assertRegex(raise_done, r"if \(!partyReturnWait_\)\s*ClearHealerReturnAttempt\(\);")
        order = body(ai, "void PlayerbotAI::NotePartyReturnOrder()", "void PlayerbotAI::NotePlayerOrder(")
        self.assertIn("ClearHealerReturnAttempt();", order)

    def test_a_committed_raise_rechecks_as_soon_as_the_leg_ends(self):
        trigger = text("ai/playerbot/strategy/triggers/HealthTriggers.cpp")
        dead = body(trigger, "bool PartyMemberDeadTrigger::needCheck", "bool PartyMemberDeadTrigger::IsActive")
        self.assertIn("PartyRaiseLegDue()", dead)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        wait = body(ai, "bool PlayerbotAI::PartyRaiseCompanyWait", "void PlayerbotAI::StopPartyRaiseMove")
        self.assertIn("partyRaiseWalkGoal_ == target->GetGUID()", wait)

    def test_company_leader_can_walk_to_another_body_when_player_way_is_blocked(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        start = body(ai, "bool PlayerbotAI::StartPartyRaiseCompany", "bool PlayerbotAI::PartyRaiseCompanyWait")
        self.assertIn("healer == bot && PartyRaiseBlocked(player)", start)

    def test_a_healer_claims_after_a_usable_part_of_the_way_and_a_refusal_releases_it(self):
        header = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        useful = body(header, "class ReachPartyMemberToResurrectAction :", "virtual bool MoveIntoRange")
        walk = useful.index("RaiseWalkLegFor(ai, bot, target, stopYd, &packs)")
        self.assertLess(useful.index("StartPartyRaiseCompany(target, false)"), walk)
        claim = useful.index("if (leg.hasLeg && !ai->StartPartyRaiseCompany(target))")
        self.assertLess(useful.index("if (leg.unreachable)"), claim)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        noted = body(ai, "void PlayerbotAI::PartyRaiseNoteBlocked", "\n}\n")
        self.assertIn("raiseCompanyRefused_ = true;", noted)
        start = body(ai, "bool PlayerbotAI::StartPartyRaiseCompany", "bool PlayerbotAI::PartyRaiseCompanyWait")
        self.assertIn("PartyRaiseCompanyHealer(true)", start)

    def test_a_stalled_claim_is_checked_every_update_and_given_back(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "if (raiseCompanyOrder_.first ||", "UpdateEvadeProbe();")
        self.assertIn("PartyRaiseStallCheck();", update)
        check = body(ai, "void PlayerbotAI::PartyRaiseStallCheck()", "\n}\n")
        self.assertIn("PartyRaiseOtherCanGo(player)", check)
        start = body(ai, "bool PlayerbotAI::StartPartyRaiseCompany", "bool PlayerbotAI::PartyRaiseCompanyWait")
        self.assertIn("PartyRaiseYields(death) && PartyRaiseOtherCanGo(player)", start)
        header = text("ai/playerbot/strategy/actions/ReachTargetActions.h")
        self.assertIn("ai->NotePartyRaiseWay(leg.way);", header)

    def test_a_dead_healer_holds_no_claim(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        update = body(ai, "if (raiseCompanyOrder_.first ||", "PartyRaiseStallCheck();")
        self.assertRegex(update, r"if \(!bot->IsAlive\(\)\)\s*raiseCompanyBody_ = \{\};")

    def test_player_order_ends_company_wait_but_keeps_checked_raise_walk(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        start = body(ai, "bool PlayerbotAI::StartPartyRaiseCompany", "bool PlayerbotAI::PartyRaiseCompanyWait")
        self.assertRegex(start, r"if \(raiseCompanyOrder_ == death\)\s*return true;")
        wait = body(ai, "bool PlayerbotAI::PartyRaiseCompanyWait", "void PlayerbotAI::StopPartyRaiseMove")
        self.assertLess(wait.index("raiseCompanyOrder_"), wait.index("LiveGroupMembers"))
        update = body(ai, "if (raiseCompanyOrder_.first ||", "UpdateEvadeProbe();")
        self.assertIn("solo = player && raiseCompanyOrder_ == PartyRaiseDeathKey(player)", update)
        self.assertRegex(update, r"\(partyRaiseWalkGoal_\.IsEmpty\(\) && !InPlayerLedOutdoors\(\) && !solo && "
                                 r"!PartyRaiseCompanyHealer\(\)\)\)\s*"
                                 r"StopPartyRaiseMove\(\);")

    def test_unreleased_players_get_a_checked_raise_company(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        company = body(ai, "Player* PlayerbotAI::PartyRaiseCompanyPlayer()", "bool PlayerbotAI::PartyHoldFollow")
        for needle in ("InPlayerLedDungeon()", "PLAYER_FLAGS_GHOST", "GetInstanceId()", "RaiseCompanyApplies(",
                       "PartyRaiseCanRaise()", "LiveGroupMembers(", "raiseCompanyWait_.Waiting(", "StopPartyRaiseMove()"):
            self.assertIn(needle, company)
        follow = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        self.assertIn("PartyRaiseCompanyHealer()", follow)
        self.assertIn("RaiseCompanyLegFor(", follow)
        triggers = text("ai/playerbot/strategy/triggers/RangeTriggers.h")
        self.assertIn("PartyRaiseCompanyFollowNeeded(healer)", triggers)
        self.assertIn("PartyRaiseCompanyWait(target)", text("ai/playerbot/strategy/actions/ReachTargetActions.h"))
        self.assertIn("NotePartyRaiseCompanyOrder()", ai)

    def test_raise_and_company_read_the_same_sleepers(self):
        cpp = text("ai/playerbot/strategy/actions/ReachTargetActions.cpp")
        self.assertIn("RaiseRouteWakes(", cpp)
        self.assertIn("RaiseRoutePacks(ai, bot, prefix,", cpp)
        self.assertIn("RaiseRoutePacks(ai, bot, route,", cpp)
        self.assertIn("StandPullIdlePackFloorYd(bot, unit, true)", cpp)
        self.assertIn('std::string qualifier = "raise route";', cpp)
        self.assertIn('"possible targets no los", qualifier', cpp)
        self.assertIn("if (wholeDrop)", cpp)
        possible = text("ai/playerbot/strategy/values/PossibleTargetsValue.cpp")
        self.assertIn('bool const raiseRoute = qualifier == "raise route"', possible)
        self.assertIn("bool shouldIgnoreValidate = raiseRoute", possible)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        self.assertIn("RaiseRetryMs(", ai)
        self.assertIn("RaiseBlockerLine(", ai)

    def test_the_wait_line_knows_whether_the_bot_left_the_entrance(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        follow = body(ai, "bool PlayerbotAI::PartyHoldFollow(Unit* followTarget)", "bool PlayerbotAI::PartyReturnMarkActive()")
        # the spot is read on the first look, before a raise (which short-circuits the wait) or a free way moves the bot
        self.assertLess(follow.index("NotePartyReturnLanding();"), follow.index("PartyRaiseShouldSuppressFollow() ||"))
        landing = body(ai, "void PlayerbotAI::NotePartyReturnLanding()", "\n}\n")
        self.assertIn("partyReturnSpotSet_ = true;", landing)
        hold = body(ai, "bool PlayerbotAI::PartyReturnHoldsMovement(bool withRaiser)",
                    "void PlayerbotAI::SetPartyReturnWait()")
        self.assertIn("ReturnWaitLine(bot->GetExactDist(partyReturnX_, partyReturnY_, partyReturnZ_))", hold)
        mark = body(ai, "void PlayerbotAI::SetPartyReturnWait()", "void PlayerbotAI::NotePartyReturnOrder()")
        self.assertIn("partyReturnSpotSet_ = false", mark)

    def test_entrance_mark_set_on_a_release_revive(self):
        src = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        repop = body(src, "static bool RepopRequest(", "\n        }")
        reloc = body(src, "static void RelocateDungeonRevive(", "\n        }")
        self.assertRegex(reloc, r"if \(ai && ai->InPlayerLedDungeon\(\) && bot->IsAlive\(\)\)\s*"
                                r"(?:\{\s*)?ai->SetPartyReturnWait\(\);")
        self.assertRegex(repop, r"if \(released\)\s*(?:\{\s*)?RelocateDungeonRevive\([^;]+, bot, ai\);")

    def test_mark_holds_follow_and_formation_station_with_one_shared_check(self):
        src = text("ai/playerbot/strategy/actions/FollowActions.cpp")
        useful = body(src, "bool FollowAction::isUseful()", "bool FollowAction::ObserveDungeonFollowStall")
        self.assertIn("PartyHoldFollow(followTarget)", useful)
        station = body(src, "bool FormationStationAction::isUseful()", "bool FleeToMasterAction::isUseful()")
        self.assertIn("PartyHoldFollow(", station)
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        hold = body(ai, "bool PlayerbotAI::PartyHoldFollow(Unit* followTarget)",
                    "bool PlayerbotAI::PartyReturnMarkActive()")
        for needle in ("PartyRaiseShouldSuppressFollow()", "PartyReturnHoldsMovement()",
                       "MayFollowDeadPlayer(PartyReturnWaitMarked()", "PartyReturnWayWakes(followTarget)",
                       "FOLLOW_MOTION_TYPE", "StopMoving()"):
            self.assertIn(needle, hold, needle)
        self.assertIn("PartyHoldFollow", text("ai/playerbot/PlayerbotAI.h"))

    def test_pull_join_and_caller_clears(self):
        pull = text("ai/playerbot/strategy/triggers/PullTriggers.cpp")
        active = body(pull, "bool ShouldPullTrigger::IsActive()", "return PullNearestTargetAction::FindPullTarget(ai) != nullptr;")
        self.assertIn("PartyReturnMarkActive()", active)
        self.assertIn("InPlayerLedDungeon()", active)
        self.assertIn("PullAllowed(", active)
        self.assertIn("master->IsAlive()", active)
        self.assertIn("master->GetMapId() == bot->GetMapId()", active)
        atk = text("ai/playerbot/strategy/values/AttackersValue.cpp")
        self.assertEqual(atk.count("JoinAllowed(ai->PartyReturnMarkActive())"), 2)
        mgr = text("forever/src/TbBotMgr.cpp")
        note = body(mgr, "void BotMgr::NoteMovementOrder", "// A new engine starts")
        self.assertIn("NotePartyReturnOrder()", note)
        self.assertNotIn("ClearPartyReturnWait()", note)

    def test_mark_is_cleared_for_every_reason(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        mark = body(ai, "bool PlayerbotAI::PartyReturnMarkActive()", "bool PlayerbotAI::PartyReturnWayWakes")
        self.assertIn("Clears(partyReturnWait_", mark)
        for needle in ("within", "partyReturnOrdered_", "dead", "leftMap", "scopeEnded",
                       "GetMapId() != partyReturnMapId_", "GetInstanceId() != partyReturnInstanceId_",
                       "kClearYd", "ClearPartyReturnWait()"):
            self.assertIn(needle, mark, needle)
        self.assertIn("ClearPartyReturnWait", text("ai/playerbot/PlayerbotAI.h"))
        self.assertIn("NotePartyReturnOrder", text("ai/playerbot/PlayerbotAI.h"))

    def test_entrance_line_waits_for_the_real_hold(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        setter = body(ai, "void PlayerbotAI::SetPartyReturnWait()", "void PlayerbotAI::NotePartyReturnOrder()")
        self.assertNotIn("TellPlayer(", setter)
        self.assertRegex(setter, r"if \(!IsHeal\(bot\)\)\s*ClearHealerReturnAttempt\(\);")
        clear = body(ai, "void PlayerbotAI::ClearHealerReturnAttempt()", "\n}\n")
        self.assertIn("partyReturnToldMs_ = 0;", clear)
        holds = body(ai, "bool PlayerbotAI::PartyReturnHoldsMovement(bool withRaiser)",
                     "void PlayerbotAI::SetPartyReturnWait()")
        self.assertIn("MessageDue(now, partyReturnToldMs_)", holds)
        self.assertIn("EntranceLine()", holds)

    def test_outdoor_revive_is_gated_by_the_enemy_check(self):
        src = text("ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp")
        block = body(src, "bool const freeReviveCheck =", "sLog.outDetail(\"[BOT CORPSE] %s: revive from corpse - RECLAIMING corpse now\"")
        self.assertIn("partyghost::Applies(ai->PlayerPartyRaiseScope()) && !PartyReviveSafeHere(bot)", block)
        self.assertIn("GetUnitsAggro", block)

    def test_wipe_wait_and_300_s_bound_are_wired_into_auto_release(self):
        hold = text("runtime/RunReleaseHold.h")
        self.assertIn("kPlayerLedDeadBoundMs = 300000", hold)
        self.assertIn("kPlayerWipeWaitMs = 60000", hold)
        self.assertIn("wipeComplete && !playerComing && (playerReleased || wipeMs >= kPlayerWipeWaitMs)", hold)
        src = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        useful = body(src, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        for needle in ("deathClock_.Observe(nowMs, ai->DeathSerial())", "deathClock_.DeadMs(nowMs)", "playerLed", "PartyRaiserOnWay()",
                       "wipeClock_.Tick(nowMs, allGroupDead, playerIsBody, crewCanCastNow, crewCombat)",
                       "wipeComplete = wipeClock_.Complete()", "allGroupDead", "wipeComplete", "playerReleased",
                       "playerComing", "PartyPlayerComingToRaise()", "wipeComplete, playerReleased, playerComing"):
            self.assertIn(needle, useful, needle)
        self.assertIn("PlayerMasterInstanceRelease(livingRezzer, crewCombat, playerIsBody, wipeMs, playerComing)", useful)
        self.assertIn("MemberCanCastOocResurrection(member, bot)", src)
        self.assertIn("wipeClock_.Reset()", src)
        # Each handled death gets its own number, so the clocks of the last one never run on.
        self.assertIn("deathHandled_ = true;\n        ++deathSerial_;", text("ai/playerbot/PlayerbotAI.cpp"))

    def test_living_raiser_is_the_spell_book_and_mana_is_asked_only_by_the_wipe_clock(self):
        src = text("ai/playerbot/strategy/actions/ReleaseSpiritAction.h")
        auto = body(src, "class AutoReleaseSpiritAction", "class CorpseRunAction")
        living = body(auto, "bool DungeonCrewHasLivingResurrecter() const", "bool DungeonCrewHasManaResurrecter() const")
        self.assertIn("MemberKnowsOocResurrection(member)", living)
        self.assertNotIn("MemberCanCastOocResurrection", living)
        mana = body(auto, "bool DungeonCrewHasManaResurrecter() const", "bool DungeonCrewInCombat() const")
        self.assertIn("MemberCanCastOocResurrection(member, bot)", mana)
        useful = body(auto, "virtual bool isUseful() override", "bool ShouldHoldFreeDeathRelease() const")
        self.assertIn("bool const livingRezzer = DungeonCrewHasLivingResurrecter();", useful)
        self.assertIn("bool const crewCanCastNow = playerIsBody && livingRezzer && DungeonCrewHasManaResurrecter();", useful)
        self.assertIn("wipeClock_.Tick(nowMs, allGroupDead, playerIsBody, crewCanCastNow, crewCombat)", useful)
        # Decide, PlayerMasterInstanceRelease and relhold all keep the spell-book raiser.
        self.assertIn("if (DungeonCrewHasLivingResurrecter())\n                    return \"rezzer\";", auto)
        self.assertIn("PlayerMasterInstanceRelease(livingRezzer, crewCombat, playerIsBody, wipeMs, playerComing)", useful)

    def test_player_stay_or_wait_word_latches_coming_to_raise(self):
        ai = text("ai/playerbot/PlayerbotAI.cpp")
        handler = body(ai, "void PlayerbotAI::HandleCommand(", "void PlayerbotAI::PublishChatGate()")
        self.assertIn('first == "stay"', handler)
        self.assertIn('first == "wait"', handler)
        self.assertIn("NotePartyPlayerComingToRaise()", handler)
        self.assertIn('filtered.compare(0, 15, "wait for attack") != 0', handler)
        # only somebody who may order this bot: another party member's word must not keep it lying dead
        self.assertIn("TortoiseBots::player::CallerVerdict(&fromPlayer, bot, TortoiseBots::player::Tier::Tactical) ==", handler)
        self.assertNotIn("fromPlayer.GetGroup() == bot->GetGroup()", handler)
        res = body(ai, "void PlayerbotAI::OnResurrected()", "void PlayerbotAI::HandleCommands()")
        self.assertIn("partyPlayerComingToRaise_ = false;", res)
        # Raised into a running fight: the combat engine takes over without the "resurrect" trigger, the update ends that death.
        alive = res[:res.index("if (IsStateActive(BotState::BOT_STATE_DEAD) && sServerFacade.IsAlive(bot))")]
        self.assertIn("deathHandled_ = false;", alive)
        self.assertIn('GetValue<bool>("corpse run")->Set(false);', alive)
        update = ai[ai.index("UpdateEvadeProbe();\n    TickCastEvents();"):]
        self.assertLess(update.index("if (deathHandled_ && sServerFacade.IsAlive(bot) && !IsStateActive(BotState::BOT_STATE_DEAD))\n        OnResurrected();"),
                        update.index("if (sServerFacade.IsAlive(bot) && IsStateActive(BotState::BOT_STATE_DEAD))"))

    def test_entrance_line_is_the_agreed_one(self):
        src = text("ai/playerbot/policy/death/PartyReturnPolicy.h")
        self.assertIn('"I am at the entrance, enemies are between us. Come here or use .bot summon."', src)


if __name__ == "__main__":
    unittest.main()
