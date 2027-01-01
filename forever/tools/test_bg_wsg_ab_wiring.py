#!/usr/bin/env python3
"""Wiring test for BG3 (Warsong Gulch flags) and BG4 (Arathi Basin nodes).

  python3 forever/tools/test_bg_wsg_ab_wiring.py

What it pins:
  1 both rounds tick inside TickInside, after the death handling and before the leave decision, and each asks the shared objective
    layer for its step (no host file moves a bot or uses a game object itself)
  2 `.tb bg status` names the role and the objective of a WSG/AB bot instead of the old dash
  3 Alterac Valley's tactics ship on, and the code fallback is the template's 1
  4 no float literal lives outside BgLimits.h: positions come from the core's spawn data and distances from the named constants
  5 the pure policies' cases (both maps, both sides, a flipped node, a dropped flag) pass in a standalone C++ test
  6 the dropped-flag locator follows the live game object, not the carrier's last point, in a standalone C++ test
  7 the AB attacker's contest clock runs across the flickering column and gives the node up at the give-up window
  8 the AB roles are kept for each bot's stay (the guid rank on the first sight, joiners fill a short defender slot, an attacker
    is promoted after 30 s short of a defender, a bot the match's list lacks keeps its place), the host
    passes each node's last owner, the attacker's rank, the nodes a live defender guards and whether the bot is one of the
    side's two call responders
"""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOST = ROOT / "forever" / "src" / "host" / "bg"
POLICY = ROOT / "ai" / "playerbot" / "policy" / "bg"
QUEUE = "forever/src/host/bg/TbBgQueue.cpp"
CONF = ROOT / "forever" / "conf" / "tortoisebots.conf.dist"
WSG = "forever/src/host/bg/TbBgWsg.cpp"
WSG_H = "forever/src/host/bg/TbBgWsg.h"
AB = "forever/src/host/bg/TbBgAb.cpp"
AB_H = "forever/src/host/bg/TbBgAb.h"
PWSG = "ai/playerbot/policy/bg/WsgObjectivePolicy.h"
PAB = "ai/playerbot/policy/bg/AbObjectivePolicy.h"
PMOVE = "ai/playerbot/policy/bg/BgObjectiveMove.h"
MOVEMENT = "ai/playerbot/strategy/actions/MovementActions.cpp"


def read(path):
    return pathlib.Path(path).read_text(encoding="utf-8")


def sources(overrides=None):
    overrides = overrides or {}
    out = {}
    for path in sorted(HOST.glob("*.cpp")) + sorted(HOST.glob("*.h")) + sorted(POLICY.glob("*.h")):
        rel = path.relative_to(ROOT).as_posix()
        out[rel] = read(path) if rel not in overrides else overrides[rel]
    return out


FLOAT = re.compile(r"(?<![\w.])\d+\.\d+(?:[eE][+-]?\d+)?f?")
NAMED_FLOAT = re.compile(r"inline constexpr float k[A-Za-z0-9_]+ = \d+\.\d+f;")


def check_no_float_literal(src):
    for rel, text in src.items():
        if rel.endswith("BgLimits.h"):
            for line in text.splitlines():
                if FLOAT.search(line):
                    assert NAMED_FLOAT.search(line.strip()), f"float literal not a named constant in {rel}: {line.strip()}"
            continue
        for number, line in enumerate(text.splitlines(), 1):
            assert not FLOAT.search(line), f"float literal in {rel}:{number}: {line.strip()}"


def check_dispatch(src):
    text = src[QUEUE]
    guard = re.search(
        r"if \(!track\.leaving && player->IsAlive\(\) && \(status == STATUS_WAIT_JOIN \|\| status == STATUS_IN_PROGRESS\)\)\s*"
        r"\{\s*if \(!humanLike \|\| !track\.openingPause\.Pending\(now\)\)\s*"
        r"\{\s*TickAvTactics\(player, now\);\s*TickWsgTactics\(player, now\);\s*TickAbTactics\(player, now\);\s*\}\s*\}",
        text)
    assert guard, "the three objective rounds tick in the live, pre-leave branch"
    death = text.index("SpiritHealer(player, track, now);")
    tick = text.index("TickWsgTactics(player, now);")
    leave = text.index("BgLeaveAction const action = BgLeaveDecision(")
    assert death < tick < leave, "the rounds run after the death handling and before the leave decision"


def check_status_roles(src):
    text = src[QUEUE]
    assert "WsgBotActivity(guid, role, objective, why, node);" in text, "status asks the WSG round for the bot's role and objective"
    assert "AbBotActivity(guid, role, objective, why, node);" in text, "status asks the AB round for the bot's role and objective"
    assert "matchMap->kind == BgMapKind::Wsg" in text, "the map the bot is in picks the round, not the list it queued in"
    assert "matchMap->kind == BgMapKind::Ab" in text, "a random-queue WSG or AB match still reports its role"
    assert '"bg bot={} role={} objective={} ' in text, "the status line prints the computed role and objective"
    assert "role=- objective=-" not in text, "the old dash line is gone"
    for rel in (WSG, AB):
        assert "BotActivity(" in src[rel], f"{rel} answers its own status question"
        assert '"human"' in src[rel] and '"orders"' in src[rel], f"{rel} names a human-commanded bot instead of a dash"
    assert "WsgStickyRoles(" in src[WSG] and "WsgRoleInRoster(" in src[WSG], \
        "the WSG role comes from the sticky roster, not a living rank that shifts on every death"


def check_av_default(src, conf):
    assert 'GetIntDefault("TortoiseBots.Bg.Av.Tactics", 1, true)' in src[QUEUE], "the code fallback is the template's 1"
    assert re.search(r"^TortoiseBots\.Bg\.Av\.Tactics = 1$", conf, re.M), "the template ships Tactics = 1"


def check_reload_clears(src):
    text = src[QUEUE]
    load = text[text.index("void LoadConfig()"):]
    load = load[:load.index("\nbool Enabled()")]
    assert "DrainMap(kRandomListId);" in load, "removing a map random needs drains the random queue"
    assert "bool const clearAll = wasEnabled && !s.enabled;" in load, "turning the round off still clears every objective"
    assert "if (clearAll || (wasAvTactics && !s.avTactics))" in load, \
        "AV tactics off clears the AV matches, and only the round off clears all of them"
    assert "if (clearAll || player->GetMapId() == kAvMapId)" in load, \
        "a WSG or AB match keeps playing while the round is on"


def check_shared_layer(src):
    for rel in (WSG, WSG_H, AB, AB_H):
        text = src[rel]
        assert "UseGameObject(" not in text, f"{rel} uses a game object instead of asking the shared layer"
        assert "MovePoint(" not in text, f"{rel} moves a bot instead of asking the shared layer"
    for rel in (WSG, AB):
        assert "ApplyBgObjective(player, step)" in src[rel], f"{rel} takes its step through the shared layer"
    for rel in (WSG, AB):
        assert "BgClickKind::" in src[rel], f"{rel} asks for a click through the shared click kinds"


def check_policies(src):
    wsg = src[PWSG]
    assert "enum class WsgRole" in wsg and "WsgRoleSplit(" in wsg, "the WSG role split is pure"
    assert "WsgStickyRoles(" in wsg and "WsgRoleInRoster(" in wsg, \
        "a role is kept through death and refilled only when its holder leaves"
    assert "if (facts.bound)" in wsg and "return WsgObjective();" in wsg, "a bound bot has no WSG objective"
    assert "carriesEnemyFlag" in wsg and "WsgWhy::CarryHome" in wsg, "a carrier runs the flag home"
    assert "WsgFlagState::Dropped" in wsg and "WsgClick::OwnDroppedFlag" in wsg, "a dropped flag is picked up or returned"
    ab = src[PAB]
    assert "enum class AbNodeState" in ab and "AbDecodeNodes(" in ab, "the AB node states are decoded from the world states"
    assert "if (facts.bound)" in ab and "return AbObjective();" in ab, "a bound bot has no AB objective"
    assert "enum class AbRole" in ab and "AbRoleInRoster(" in ab and "AbDefenderCount(" in ab, "the AB role split is pure"
    assert "kAbAllianceOrder" in ab and "kAbHordeOrder" in ab, "both sides have their own node order"
    assert "kAbContestGiveUpMs" in ab and "holdExpired" in ab, "an attacker gives up a node contested too long"
    assert "wasOurs" in ab and "AbAttackOpen(" in ab and "AbTakenCall(" in ab and "AbStandsOn(" in ab, \
        "an attacker skips a guarded node the enemy is taking from us, but answers the one it stands on"
    assert "AbDefenderAnswers(" in ab, "a defender answers only a node its side held or one near its post"
    assert "AbStickyRoles(" in ab and "AbRoleOf(" in ab, "the AB roles are kept for a bot's stay"
    assert "AbGuardedNodes(" in ab and "AbAtGraveyard(" in ab, "a node is guarded by a live defender not at its graveyard"
    assert "AbCallResponders(" in ab and "kAbCallResponders = 2" in ab, "an unguarded call sends the two lowest-ranked attackers"
    assert "kAbRefillMs = 30000" in ab and "AbRefillDefender(" in ab and "AbCarryRoster(" in ab and "AbStampDeath(" in ab, \
        "the AB role refill, the roster carry and the graveyard clock are pure"
    assert "AbCallKept(" in ab and "lastContestedMs" in ab, \
        "a held call is kept without asking the responder set, and the contest clock runs through held seconds"
    assert "kAbCaptureMs + kAbCaptureEdgeSlackMs" in ab and "kAbCaptureEdgeSlackMs = 1500" in ab, \
        "the capture edge allows for the sampling slack"
    assert "AbPrepareClickFacts(" in ab and "AbRecordClickAttempt(" in ab, "bounded click retries are tracked"
    move = src[PMOVE]
    assert "BgStepWantsMove(" in move and "movesInCombat" in move, "the combat gate is a pure rule"
    assert "BgStepEndsOtherWalk(" in move, "a walk to the step's own point is never ended"


def check_ab_hold_window(src):
    ab = src[AB]
    assert "contestedSinceMs" in ab, "the AB node contest clock is kept per instance and node"
    assert "entry.tracks[index] = AbNextNodeTrack(entry.tracks[index], entry.nodes[index], now);" in ab, \
        "the contest clock runs across column changes and clears when the node settles or a capture edge shows"
    assert "facts.holdExpired[index] = AbContestGivenUp(instance.tracks[index].contestedSinceMs, now);" in ab, \
        "the attacker gives up a node contested for the give-up window"
    policy = src[PAB]
    assert "kAbContestGiveUpMs = 90000" in policy, "the give-up window is 90 s in milliseconds"
    assert "AbOursHeld(state, facts.side) || facts.routeBlocked[index] || facts.holdExpired[index]" in policy, \
        "the expiry leaves a node whichever contested column is live"


def check_wayout_wiring(src):
    wsg = src[WSG]
    objective = src["forever/src/host/bg/TbBgObjective.cpp"]
    assert "step.orderHolds = objective.action == WsgAction::Hold;" in wsg, \
        "a WSG hold order is marked so the way out never steps it"
    for call in ("BgWayOutEligible(", "BgWayOutObserve(", "BgWayOutRecordTry(", "TryWayOut("):
        assert call in objective, f"the shared objective layer uses {call}"
    assert 'WhyTraceService::Instance().Note(ai, "wsg-wayout"' in objective, \
        "starting a way out step writes the wsg-wayout trace line"


def check_wsg_midfield(src):
    wsg = src[WSG]
    objective = src["forever/src/host/bg/TbBgObjective.cpp"]
    assert "if (objective.why == WsgWhy::Midfield)" in wsg, "only the midfield order uses the host ground lookup"
    assert "WsgMidfieldStepPoint(player, player->GetMap(), objective.point, facts.position," in wsg, \
        "the midfield point is put on the map's ground before the shared layer sees it"
    assert wsg.index("if (objective.why == WsgWhy::Midfield)") < wsg.index("step.point = { objective.point.x"), \
        "the host resolves the midfield height before building the step"
    assert "mutable std::array<WsgMidfieldCache, 2> midfieldGround;" in wsg, \
        "each team keeps its own midfield point so opposing refusals cannot flip it"
    assert "flags.midfieldGround[own]" in wsg and "WsgMidfieldPointRefused(flags.midfieldGround[own]);" in wsg, \
        "a refused WSG midfield walk reopens that team's cached point"
    assert "step.midfield = objective.why == WsgWhy::Midfield;" in wsg, \
        "only the WSG midfield order is marked as a plan change for the shared layer"
    assert "if (step.midfield)" in objective and "!changed->walkMidfield && IsObjectiveWalkActive(bot, *changed)" in objective \
        and "state.walkMidfield = midfield;" in objective, \
        "entering the midfield order stops an old-plan walk, while a same-plan retarget keeps it"


def check_both_sides_in_host(src):
    wsg = src[WSG]
    assert "map->flags[side == BgSide::Alliance ? 0 : 1]" in wsg, "a side's own flag stand is its own base's"
    assert "map->flags[side == BgSide::Alliance ? 1 : 0]" in wsg, "the enemy flag stand is the other base's"
    assert "side == BgSide::Alliance ? kWsgWarsongFlag : kWsgSilverwingFlag" in wsg, \
        "the Alliance takes the Horde's flag and the Horde the Alliance's"
    assert "side == BgSide::Alliance ? kWsgSilverwingFlagDropped : kWsgWarsongFlagDropped" in wsg, \
        "a side returns its OWN dropped flag"
    assert "side == BgSide::Alliance ? kWsgWarsongFlagDropped : kWsgSilverwingFlagDropped" in wsg, \
        "a side picks up the ENEMY's dropped flag"
    assert "WsgCarrierAuraOf(side)" in wsg, "a carrier is read from its side's carrier aura"
    ab = src[AB]
    assert "map->nodes[index]" in ab, "AB node points are the loaded spawn data"
    assert "AbRoleOf(instance.roles[SideIndex(side)], guid)" in ab, \
        "the AB role is read from the side's kept roles"
    assert "entry.roles[index] = AbStickyRoles(entry.rosters[index], entry.roles[index]);" in ab, \
        "the side's roles are carried from sample to sample"
    assert "% 5" not in ab, "no guid-modulo role split is left"
    assert "facts.attackerRank = role.attackerRank;" in ab, "the attacker's rank spreads the side over two nodes"
    assert "facts.wasOurs[index] = AbOursHeld(instance.tracks[index].owner, side);" in ab, \
        "each node's last owner is passed to the policy"
    assert "facts.guarded = instance.guarded[SideIndex(side)];" in ab and \
        "entry.guarded[index] = AbGuardedNodes(entry.roles[index], bots, points, now);" in ab, \
        "the nodes a live defender guards are passed to the policy"
    assert "facts.answersCall = AbAnswersCall(instance.responders[SideIndex(side)], guid);" in ab and \
        "entry.responders[index] = AbCallResponders(entry.roles[index], bots, now," in ab and \
        "&entry.preempted[index]);" in ab and "facts.dropCall = instance.preempted[SideIndex(side)] == guid;" in ab, \
        "whether the bot is one of the side's call responders is passed to the policy"
    assert "AbStampDeath(lastDeadMs, counter, player == nullptr || bot.alive, now)" in ab and \
        "AbPruneDeaths(entry.lastDeadMs, now);" in ab, \
        "a bot's last dead sample is kept for the graveyard window and pruned after it"
    assert "AbRoster(sample, battleground, side, entry.roles[index], entry.lastSeenMs, now, entry.rosters[index]);" in ab, \
        "the roster lists the side's free bots in the match, dead or alive"
    assert "AbCarryRoster(roster, previous, lastSeenMs," in ab, \
        "a rostered bot the match's player list lacks this second stays by the carried roles"
    assert "AbRefillDefender(entry.roles[index], entry.shortSinceMs[index], callHolders, now);" in ab and \
        "lane.memory.call >= 0" in ab, \
        "a side short of a defender for 30 s promotes an attacker that holds no call"
    assert "AbForgetCallOfDead(lane->second.memory, false);" in ab and "if (player && !bot.alive)" in ab, \
        "a bot the host sees dead drops its call, so its risen self does not walk back to it"
    assert "ObjectAccessor::FindConnectedPlayer(ObjectGuid::Create<HighGuid::Player>(counter))" in ab and \
        "AbPresence::Elsewhere" in ab, \
        "a rostered bot is looked up among all connected players: one that left the match frees its slot at once"
    assert "if (!other || !other->IsInWorld())" in ab and "other->GetMap() == player->GetMap() && !other->GetBattleground()" in ab, \
        "a bot still loading, or in the match's map with no battleground for a moment, reads Unknown (carried), not Elsewhere"
    assert "AbSampleCall(bot, holder->second.memory.call, nodes, nodePoints, side);" in ab, \
        "the call a bot holds is sampled, so a risen bot without one does not add a third answerer"

    # H1: the carrier's walk home outranks the fight, and the engine keeps off that walk.
    assert "objective.why == WsgWhy::CarryHome" in wsg and "step.movesInCombat" in wsg, \
        "the carrier's route home may start and keep its walk in combat"
    assert "step.movesInCombat = objective.why == WsgWhy::CarryHome;" in wsg, \
        "only the carrier's route home outranks the fight: a defender's chase stays with the engine's live chase"
    objective = src["forever/src/host/bg/TbBgObjective.cpp"]
    assert "BgStepWantsMove(atTarget, bot->IsInCombat(), step.movesInCombat" in objective, \
        "the shared layer reads the step's move-in-combat flag"
    assert "BgObjectiveWalkHolds(Player* bot)" in objective, "the layer answers whether its walk outranks a chase"
    movement = read(ROOT / MOVEMENT)
    assert "BgObjectiveWalkHolds(bot)" in movement, "the engine's own chase and point walks stay off the carrier's walk"
    reach = read(ROOT / "ai/playerbot/strategy/actions/ReachTargetActions.h")
    assert "!TortoiseBots::bg::BgObjectiveWalkHolds(bot)" in reach, "a ranged stop to cast does not end the carrier's walk"


class BgWsgAbWiringTest(unittest.TestCase):
    def test_ab_plan_wiring(self):
        ab = read(ROOT / AB)
        tick = ab.split("void TickAbTactics(", 1)[1].split("bool AbBotActivity(", 1)[0]
        self.assertIn("if (AbPlanEnabled()) entry.plans[index].bots = bots;", ab)
        self.assertIn('GetIntDefault("TortoiseBots.Bg.Ab.Plan", 0', read(ROOT / "forever/src/host/bg/TbBgQueue.cpp"))
        self.assertIn("TortoiseBots.Bg.Ab.Plan = 0", read(CONF))
        self.assertIn("kAbResourcesAlliance", ab)
        self.assertIn("kAbResourcesHorde", ab)
        self.assertIn("AbPlanDue(", ab)
        self.assertIn("IsFreeBot(", ab)
        self.assertIn("AbPlanStep(", tick)
        self.assertRegex(ab, r"goal=\{\}.*defenders=\{\}.*groups=\{\}")

    def test_ab_fight_target_priority(self):
        ab = read(ROOT / AB)
        fight = ab.split("bool AbBaseFight(", 1)[1].split("void Prune(", 1)[0]
        self.assertIn("!local || rank(other) < rank(local)", fight)
        self.assertIn("bot->GetVictim()", fight)
        self.assertIn("cast->GetTimer()", fight)
        self.assertIn("GetHealthPct()", fight)
        self.assertIn("PlayerbotAI::IsHeal(bot)", fight)
        self.assertIn("if (opener && !healing)", fight)

    def test_ab_fight_respects_unreachable_target_cooldown(self):
        ab = read(ROOT / AB)
        fight = ab.split("bool AbBaseFight(", 1)[1].split("void Prune(", 1)[0]
        self.assertRegex(fight, r"if \(!ai::EnemyPlayersValue::IsValid\(other, bot\)\)\s*continue;")
        self.assertLess(fight.index("EnemyPlayersValue::IsValid("), fight.index("local = other;"))
        self.assertLess(fight.index("EnemyPlayersValue::IsValid("), fight.index("opener = other;"))
        targeting = read(ROOT / "ai/playerbot/strategy/values/EnemyPlayerValue.cpp")
        valid = targeting.split("bool EnemyPlayersValue::IsValid(", 1)[1].split("\n}", 1)[0]
        self.assertIn("WorldTimer::getMSTime() < givenUp->second", valid)
        self.assertIn("target->GetVictim() != player || !player->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)", valid)

    def test_ab_fight_origin_expires_or_clears_on_death(self):
        ab = read(ROOT / AB)
        fight = ab.split("bool AbBaseFight(", 1)[1].split("void Prune(", 1)[0]
        self.assertIn("kAbFightQuietMs = 5000;", ab)
        self.assertIn("victim && victim->IsAlive()", fight)
        self.assertIn("currentTarget && currentTarget->IsAlive()", fight)
        self.assertRegex(fight, r"if \(hasLivingTarget\)\s*lane.lastFightTargetMs = now;\s*"
                         r"else if \(now - lane.lastFightTargetMs >= kAbFightQuietMs\)\s*lane.fightOrigin.reset\(\);")
        self.assertEqual(fight.count("lane.fightOrigin.reset()"), 1)
        self.assertLess(fight.index("lane.fightOrigin.reset()"), fight.index("lane.fightOrigin.value_or(facts.position)"))
        self.assertRegex(fight, r"if \(target\)\s*lane.lastFightTargetMs = now;")
        self.assertRegex(fight, r"if \(target && target == local\)\s*lane.fightOrigin = origin;")
        queue = read(ROOT / QUEUE)
        death = queue.split("// A dead bot releases and waits at the spirit healer.", 1)[1]
        self.assertRegex(death, r"if \(!player->IsAlive\(\)\)\s*\{[^{}]*TickAbTactics\(player, now\);")
        tick = ab.split("void TickAbTactics(", 1)[1].split("bool AbBotActivity(", 1)[0]
        dead_tick = tick.split("if (!player->IsAlive())", 1)[1].split("BgMapInfo const*", 1)[0]
        self.assertIn("fightOrigin.reset();", dead_tick)
        self.assertIn("return;", dead_tick)

    def test_ab_base_fight(self):
        ab = read(ROOT / AB)
        targeting = read(ROOT / "ai/playerbot/strategy/values/EnemyPlayerValue.cpp")
        tick = ab.split("void TickAbTactics(", 1)[1].split("bool AbBotActivity(", 1)[0]
        self.assertIn("AbBaseFight(", tick)
        self.assertRegex(tick, r"facts.inProgress && !facts.bound &&\s*\(AbBaseFight\(")
        self.assertLess(tick.index("AbBaseFight("), tick.index("ApplyBgObjective(player, step)"))
        self.assertIn("step.deferWalk = ", tick)
        self.assertIn("objective.action == AbAction::Click && !step.deferWalk && player->getAttackers().empty()", tick)
        self.assertIn("ai->CastSpell(spell, opener)", ab)
        self.assertIn("AbCanHit(bot, target)", targeting)
        self.assertIn("AbOurs(facts.nodes[node], facts.side)", ab)
        self.assertIn("AbWaitForBackup(", ab)
        self.assertIn("AbFightInRange(", ab)

    def test_dispatch(self):
        check_dispatch(sources())

    def test_carrier_does_not_fail_the_update_stop_gate(self):
        ai = read(ROOT / "ai/playerbot/PlayerbotAI.cpp")
        gate = ai.split("bool PlayerbotAI::CanMove(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("BgObjectiveWalkHolds", gate)
        movement = read(ROOT / MOVEMENT)
        for name in ("isPossible", "LaunchLandWalk", "MoveTo2", "ChaseTo", "Flee"):
            body = movement.split("bool MovementAction::" + name + "(", 1)[1].split("\n}", 1)[0]
            self.assertIn("BgObjectiveWalkHolds(bot)", body, name)
    def test_carrier_hazard_reactions_stay_off_the_home_walk(self):
        movement = read(ROOT / MOVEMENT)
        header = read(ROOT / "ai/playerbot/strategy/actions/MovementActions.h")
        expected_header = {
            "AvoidAoeAction": "bool isPossible() override { return ai->CanMove(false, PlayerbotAI::MovePurpose::Hazard); }",
            "LeaveMagmaAction": "virtual bool isPossible() override { return ai->CanMove(true); }",
            "SurfaceForBreathAction": "bool isPossible() override { return ai->CanSurfaceForBreath(); }",
        }
        for cls, line in expected_header.items():
            header_class = header.split("class " + cls + " : public MovementAction", 1)[1].split("\n    };", 1)[0]
            self.assertIn(line, header_class, cls)
            if cls != "SurfaceForBreathAction":
                body = movement.split("bool " + cls + "::isUseful()", 1)[1].split("\n}", 1)[0]
                self.assertIn("BgObjectiveWalkHolds(bot)", body, cls)

    def test_carrier_keeps_player_go_order(self):
        manager = read(ROOT / "forever/src/TbBotMgr.cpp")
        walk_by = manager.split("bool BotMgr::WalkBy(", 1)[1].split("\n}", 1)[0]
        self.assertIn("NoteBgObjectivePlayerOrder(me)", walk_by)
        objective = read(ROOT / "forever/src/host/bg/TbBgObjective.cpp")
        self.assertIn("if (!crowdControlled && mm && !home.holdReleased && !playerWalk)", objective)
        self.assertIn("if (wantsMove && !refused && !playerWalk && ShouldStartObjectiveMove", objective)

    def test_carrier_healer_drops_out_of_range_allies_when_held(self):
        heal = read(ROOT / "ai/playerbot/strategy/values/PartyMemberToHeal.cpp")
        self.assertIn("candidate.inRange = bot->GetDistance(target) <= std::max(HealReachLimit(ai), kHeldHealerReachYd);", heal)
        self.assertIn("DropUnreachableRangeCandidates(candidates, !bgCarrierHeld);", heal)
        self.assertLess(heal.index("DropUnreachableRangeCandidates"), heal.index("FilterHealingLineOfSight"))


    def test_carrier_facing_keeps_the_home_spline(self):
        facade = read(ROOT / "ai/playerbot/ServerFacade.cpp")
        facing = facade.split("void ServerFacade::SetFacingTo(", 1)[1].split("\n}", 1)[0]
        self.assertIn("BgCarrierWalkActive(unit->ToPlayer())", facing)
        self.assertLess(facing.index("BgCarrierWalkActive"), facing.index("unit->SetFacingTo"))
        self.assertNotIn("BgObjectiveWalkHolds", facing)
    def test_local_fight(self):
        enemy = read(ROOT / "ai/playerbot/strategy/values/EnemyPlayerValue.cpp")
        attack = read(ROOT / "ai/playerbot/strategy/actions/ChooseTargetActions.cpp")
        action = attack[attack.index("bool AttackEnemyPlayerAction::Execute"):].split("\n}", 1)[0]
        host = sources()[WSG]
        self.assertIn("WsgEngagement(bot, target)", enemy.split("bool EnemyPlayersValue::CanEngageFromHere")[1].split("\n}", 1)[0])
        self.assertIn("candidate.localFight = fight == TortoiseBots::bg::WsgEngage::Local", enemy)
        self.assertIn("player->GetMapId() != kWsgMapId", host)
        self.assertIn("player->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS)", host)
        self.assertLess(action.index("WsgEngagement("), action.index("AttackAction::Execute(event)"))
        self.assertLess(action.index("AttackAction::Execute(event)"), action.index("StartWsgFight("))
        self.assertLess(action.index("StartWsgFight("), action.index("CommitEnemyPlayerOrder("))
        self.assertIn("KeepWsgFight(player, lane.fight, now)", host)
        release = host.split("fight.Stop(now);", 1)[1].split("\n}", 1)[0]
        for call in ("order->Set(ObjectGuid::Empty)", "current->Set(nullptr)", "AttackStop()", "StopMoving()"):
            self.assertIn(call, release)

    def test_local_fight_release_stops_repeat_and_pet(self):
        host = sources()[WSG]
        release = host.split("fight.Stop(now);", 1)[1].split("\n}", 1)[0]
        self.assertIn("GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL)", release)
        self.assertIn("m_targets.GetUnitTargetGUID() == enemy->GetGUID()", release)
        self.assertIn("InterruptSpell(CURRENT_AUTOREPEAT_SPELL)", release)
        self.assertIn("Pet* pet = bot->GetPet()", release)
        self.assertIn("pet->GetVictim() == enemy", release)
        self.assertIn("pet->AttackStop()", release)
        self.assertIn("MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle())", release)

    def test_local_fight_uses_center_distance_for_leash(self):
        src = sources()
        host = src[WSG]
        stopped = host.split("if (fight.stopped)", 1)[1].split("\n    }", 1)[0]
        self.assertIn("bot->GetDistance(old) > kBgNearYd", stopped)
        self.assertNotIn("GetExactDist", stopped)
        engagement = host.split("WsgEngage WsgEngagement(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("GetExactDist", engagement)
        # only a cheap first check before the sight ray; the range itself is measured center to center
        self.assertIn("player->GetDistance(enemy) <= kBgNearYd && player->IsWithinLOSInMap", engagement)
        self.assertIn("IsWithinLOSInMap", engagement)
        policy = src[PWSG].split("WsgEngage Engagement(", 1)[1].split("\n    }", 1)[0]
        self.assertIn("centerDistance", policy)
        self.assertIn("WsgInFightRange(centerDistance", policy)
        self.assertIn("enemy->GetDistance(bot)", read(ROOT / "ai/playerbot/strategy/values/EnemyPlayerValue.cpp"))

    def test_disabling_bg_round_clears_wsg_fights(self):
        src = sources()
        queue = src[QUEUE]
        load = queue[queue.index("void LoadConfig()"):]
        load = load[:load.index("\nbool Enabled()")]
        self.assertIn("ClearWsgFights();", load)
        host = src[WSG]
        engagement = host.split("WsgEngage WsgEngagement(", 1)[1].split("\n}", 1)[0]
        self.assertIn("if (!Enabled()", engagement)
        active = host.split("bool WsgLocalFightActive(", 1)[1].split("\n}", 1)[0]
        self.assertIn("if (!Enabled()", active)
        self.assertIn("void ClearWsgFights()", host)
        self.assertIn("entry.second.fight = {};", host.split("void ClearWsgFights()", 1)[1].split("\n}", 1)[0])

    def test_server_pause_keeps_fight_start(self):
        host = sources()[WSG]
        tick = host.split("void TickWsgTactics(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("now - lane.lastTickMs > 3000", tick)
        self.assertNotIn("if (now - lane.lastTickMs > 3000)", host)

    def test_local_fight_keeps_flag_steps(self):
        host = sources()[WSG]
        tick = host.split("void TickWsgTactics(", 1)[1].split("\n}", 1)[0]
        self.assertNotRegex(tick, r"if \(KeepWsgFight.*\)\s*return;")
        self.assertIn("ApplyBgObjective(player, step)", tick)
        self.assertNotIn("ClearBgObjective(player)", host.split("void StartWsgFight(", 1)[1].split("\n}", 1)[0])

    def test_local_fight_checks_passing_carrier(self):
        enemy = read(ROOT / "ai/playerbot/strategy/values/EnemyPlayerValue.cpp")
        scan = enemy.split("EnemyPlayersValue::Calculate()", 1)[1].split("\n}", 1)[0]
        self.assertIn("WsgLocalFightActive(bot)", scan)
        self.assertIn("WsgEnemyCarrierAura", scan)

    def test_priority_objectives_keep_standard_engagement(self):
        host = sources()[WSG]
        engagement = host.split("WsgEngage WsgEngagement(", 1)[1].split("\n}", 1)[0]
        self.assertIn("found->second.why == WsgWhy::ReturnFlag", engagement)
        self.assertIn("found->second.why == WsgWhy::Chase", engagement)

    def test_stopped_fight_has_timed_release(self):
        host = sources()[WSG]
        stopped = host.split("if (fight.stopped)", 1)[1].split("\n    }", 1)[0]
        self.assertIn("fight.StoppedExpired(now)", stopped)
        self.assertIn("fight.Stop(now)", host)

    def test_status_roles(self):
        check_status_roles(sources())

    def test_av_default(self):
        check_av_default(sources(), CONF.read_text(encoding="utf-8"))

    def test_reload_clears(self):
        check_reload_clears(sources())

    def test_shared_layer(self):
        check_shared_layer(sources())

    def test_policies(self):
        check_policies(sources())
        check_ab_hold_window(sources())

    def test_ab_hold_window_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "entry.tracks[index] = AbNextNodeTrack(entry.tracks[index], entry.nodes[index], now);",
            "entry.tracks[index].state = entry.nodes[index];", 1)
        self.assertFails(check_ab_hold_window, mutated)

    def test_wayout_wiring(self):
        check_wayout_wiring(sources())

    def test_wsg_midfield(self):
        check_wsg_midfield(sources())

    def test_both_sides_in_host(self):
        check_both_sides_in_host(sources())

    def test_ab_owner_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "facts.wasOurs[index] = AbOursHeld(instance.tracks[index].owner, side);", "", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_role_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "AbRoleOf(instance.roles[SideIndex(side)], guid)", "AbRoleSlot{ guid % 5 == 0, 0 }", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_sticky_roles_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "entry.roles[index] = AbStickyRoles(entry.rosters[index], entry.roles[index]);",
            "entry.roles[index] = AbStickyRoles(entry.rosters[index], {});", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_refill_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "AbRefillDefender(entry.roles[index], entry.shortSinceMs[index], callHolders, now);", "", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_carry_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace("AbCarryRoster(roster, previous, lastSeenMs,", "(void)(previous, lastSeenMs,", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_dead_call_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace("AbForgetCallOfDead(lane->second.memory, false);", "", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_presence_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "ObjectAccessor::FindConnectedPlayer(ObjectGuid::Create<HighGuid::Player>(counter))",
            "ObjectAccessor::GetPlayer(*player, ObjectGuid::Create<HighGuid::Player>(counter))", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_presence_loading_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace("if (!other || !other->IsInWorld())", "if (!other)", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_call_holder_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "AbSampleCall(bot, holder->second.memory.call, nodes, nodePoints, side);", "", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_home_preempt_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace("facts.dropCall = instance.preempted[SideIndex(side)] == guid;", "", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_ab_guard_mutation(self):
        mutated = sources()
        mutated[AB] = mutated[AB].replace(
            "facts.answersCall = AbAnswersCall(instance.responders[SideIndex(side)], guid);", "facts.answersCall = true;", 1)
        self.assertFails(check_both_sides_in_host, mutated)

    def test_no_float_literal(self):
        check_no_float_literal(sources())

    def test_policy_cases(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        source = ROOT / "forever/tools/test_bg_wsg_ab_objective_policy.cpp"
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_bg_wsg_ab_objective_policy"
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(ROOT),
                 "-I", str(ROOT / "forever" / "src"), str(source), "-o", str(exe)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("0 failed", run.stdout)

    def test_dropped_flag_lookup(self):
        if shutil.which("g++") is None:
            self.skipTest("no g++")
        source = ROOT / "forever/tools/test_bg_dropped_flag.cpp"
        fakes = ROOT / "forever" / "tools" / "bg_objective_fakes"
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "test_bg_dropped_flag"
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-I", str(fakes), "-I", str(ROOT),
                 "-I", str(ROOT / "forever" / "src"), str(source), "-o", str(exe)],
                capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("0 failed", run.stdout)

    def test_dispatch_mutation(self):
        mutated = sources()
        mutated[QUEUE] = mutated[QUEUE].replace("            TickWsgTactics(player, now);\n", "", 1)
        self.assertFails(check_dispatch, mutated)

    def test_status_mutation(self):
        mutated = sources()
        mutated[QUEUE] = mutated[QUEUE].replace("WsgBotActivity(guid, role, objective, why, node);", "role = \"-\";", 1)
        self.assertFails(check_status_roles, mutated)

    def test_av_default_mutation(self):
        mutated = sources()
        mutated[QUEUE] = mutated[QUEUE].replace(
            'GetIntDefault("TortoiseBots.Bg.Av.Tactics", 1, true)', 'GetIntDefault("TortoiseBots.Bg.Av.Tactics", 0)')
        self.assertFails(check_av_default, mutated, CONF.read_text(encoding="utf-8"))

    def test_reload_clears_mutation(self):
        mutated = sources()
        mutated[QUEUE] = mutated[QUEUE].replace(
            "    if (wasRandomPlayed && s.mapOn[3] && !PlayedMap(kRandomListId))\n        DrainMap(kRandomListId);\n", "", 1)
        self.assertFails(check_reload_clears, mutated)

    def assertFails(self, check, *args):
        with self.assertRaises(AssertionError):
            check(*args)


if __name__ == "__main__":
    unittest.main()
