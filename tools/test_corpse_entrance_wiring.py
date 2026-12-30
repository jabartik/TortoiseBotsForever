"""The corpse run's door (Scarlet Monastery r20-19z39 slot 7, CorpseEntrancePolicy.h).

The ghosts of a Library wipe walked to the door nearest the GHOST (the
Graveyard wing's) and were raised in a wing with no way back. The rule (the
destination nearest the corpse wins) is tested in tools/test_corpse_entrance_policy.cpp;
the stall rule in tools/test_ghost_stall_policy.cpp. This file pins the wiring
that uses them: the door scan, the cross-map walk, the five-minute entrance
revive, the release door of the core's repop, and the stall hop, which replaces
the old hand-off to the spirit healer after 60 s.
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
POLICY = (ROOT / "ai/playerbot/CorpseEntrancePolicy.h").read_text()
ACTION = (ROOT / "ai/playerbot/strategy/actions/ReviveFromCorpseAction.cpp").read_text()
RELEASE = (ROOT / "ai/playerbot/strategy/actions/ReleaseSpiritAction.h").read_text()
DEAD = (ROOT / "ai/playerbot/strategy/values/DeadValues.cpp").read_text()
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()


def body(text, start, end):
    i = text.index(start)
    j = text.index(end, i + len(start))
    return text[i:j]


def func(text, signature):
    i = text.index(signature)
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError(signature)


class CorpseEntranceWiringTest(unittest.TestCase):
    def test_the_policy_header_is_included(self):
        self.assertIn('#include "playerbot/CorpseEntrancePolicy.h"', ACTION)

    def test_the_scan_reads_every_external_door_and_lets_the_policy_pick(self):
        find = body(ACTION, "static bool FindEntranceTriggerByRules(", "// The corpse run:")
        self.assertIn("sAreaTriggerStore.GetNumRows()", find)
        self.assertIn("sObjectMgr->GetAreaTrigger(i)", find)
        self.assertIn("at->Loc.GetMapId() != corpseMapId", find)
        self.assertIn("atEntry->ContinentID", find)
        self.assertIn("MapEntry const* sourceMap = sMapStore.LookupEntry(atMap);", find)
        self.assertIn("c.sourceInstanceable = !sourceMap || sourceMap->Instanceable();", find)
        self.assertIn("c.ghostSqYd = onGhostMap ? botPos.sqDistance2d(", find)
        self.assertIn("PickCorpseEntrance(candidates, corpsePos.getX(), corpsePos.getY(), corpsePos.getZ(), rules)", find)
        # No nearest-to-the-ghost pick of its own.
        self.assertNotIn("bestDist", find)

    def test_the_repop_pick_answers_the_world_safe_locs_id_on_validated_maps(self):
        repop = func(ACTION, "uint32 ai::PickRepopEntrance(")
        self.assertIn("RepopDoorMapValidated(dungeonMapId)", repop)
        at = func(ACTION, "static uint32 PickRepopEntranceAt(")
        self.assertIn("dungeonMap->CorpseMapID", at)
        self.assertIn("RepopEntranceRules(dungeonMapId, dungeonMap->CorpseMapID)", at)
        self.assertIn("return at->ID;", at)
        # The id is the one the core's RepopAtGraveyard hands to GetWorldSafeLoc, not the trigger's.

    def test_closed_or_missing_door_is_filtered_before_ranking(self):
        gates = body(POLICY, "kRepopEntranceGates[]", "};")
        self.assertEqual(re.findall(r"\{ (\d+), (\d+), (\d+), (\d+) \}", gates),
                         [("70", "1100902", "124370", "30033223")])
        scan = func(ACTION, "static bool FindEntranceTriggerByRules(")
        self.assertIn("!RepopEntranceOpen(corpseMapId, at->ID, instanceId)", scan)
        self.assertLess(scan.index("!RepopEntranceOpen("), scan.index("candidates.push_back(c)"))
        gate = func(ACTION, "static bool RepopEntranceOpen(")
        self.assertIn("sMapMgr->FindMap(mapId, instanceId)", gate)
        self.assertIn("return go && go->IsInWorld()", gate)
        self.assertIn("go->GetGoState() != GO_STATE_READY", gate)

    def test_a_closed_door_is_removed_from_the_wipe_memo(self):
        repop = func(ACTION, "uint32 ai::PickRepopEntrance(")
        self.assertIn("if (RepopEntranceOpen(dungeonMapId, door, instanceId))", repop)
        self.assertIn("RepopDoorMemoDrop(g_repopDoorMemos, instanceId, groupKey);", repop)
        self.assertEqual(repop.count("lookupDoor()"), 2)  # initial and raced memo reads

    def test_the_ghost_scan_uses_the_corpses_instance_for_the_door_check(self):
        find = func(ACTION, "bool FindCorpseAction::Execute(")
        self.assertIn("uint32 const corpseInstanceId = corpse->GetInstanceId();", find)
        self.assertEqual(find.count("entranceTrigger, entranceTeleport, corpseInstanceId)"), 3)
        wrapper = func(ACTION, "static bool FindInstanceEntranceTrigger(")
        self.assertIn("rules, outAtEntry, outAt, instanceId)", wrapper)

    def test_a_group_shares_one_door_for_one_wipe_nearest_its_leader(self):
        repop = func(ACTION, "uint32 ai::PickRepopEntrance(")
        # No group: the bot's own pick, as before.
        self.assertIn("if (!group || !map)\n        return PickRepopEntranceAt(bot, dungeonMapId, corpseX, corpseY, corpseZ);", repop)
        # A live memo for (instance, group) is answered before any pick.
        lookup = repop.index("RepopDoorMemoLookup(g_repopDoorMemos, instanceId, mapId, identity, groupKey, now)")
        pick = repop.index("PickRepopEntranceAt(bot, dungeonMapId, refX, refY, refZ)")
        self.assertLess(lookup, pick)
        self.assertIn("group->GetGUID().GetCounter()", repop)
        self.assertIn("bot->GetInstanceId()", repop)
        # The reference is the leader's body (corpse, else position); self when he is the bot or off the map.
        self.assertIn("ObjectAccessor::FindPlayer(group->GetLeaderGUID())", repop)
        self.assertIn("RepopDoorReference(leader != nullptr, leaderIsSelf, leaderOnMap,", repop)
        self.assertIn("leaderCorpse->GetPositionX()", repop)
        self.assertIn("leader->GetPositionX()", repop)
        self.assertIn("RepopDoorMemoStore(g_repopDoorMemos, instanceId, mapId, identity, groupKey, door, now);", repop)
        self.assertIn("std::lock_guard<std::mutex> lock(g_repopDoorMutex);", repop)
        # A leader that cannot be read fixes nothing; the instance's creation is part of the key.
        self.assertIn("leader && leader->IsBeingTeleported()", repop)
        self.assertIn("if (door && ref != RepopRef::OwnBodyNoMemo)", repop)
        self.assertIn("reinterpret_cast<std::uintptr_t>(map)", repop)

    def test_the_group_door_is_dropped_when_the_wipe_is_over_or_the_group_is_gone(self):
        watch = func(MGR, "void BotMgr::RepopDoorWatch(")
        # A leaver ends nothing; only a disband does (played out in test_repop_door_leave.py).
        self.assertNotIn("RepopDoorDropGroup", watch)
        self.assertIn('#include "ai/playerbot/CorpseEntrancePolicy.h"', MGR)
        scripts = (ROOT / "forever/src/TbScripts.cpp").read_text()
        self.assertIn("ai::RepopDoorDropGroup(group->GetGUID().GetCounter());", func(scripts, "void OnDisband(Group* group) override"))
        # Declared before the file's unnamed namespace: inside it the call names a function nobody defines (a link error).
        self.assertLess(scripts.index("namespace ai { void RepopDoorDropGroup(uint64 groupKey); }"), scripts.index("\nnamespace\n{"))
        self.assertIn("RepopDoorCalmAdvance(bot.calmMs, inGroupInstance && me->IsAlive(), me->IsInCombat(), ThinkIntervalMs)", watch)
        self.assertIn("ai::RepopDoorDrop(me->GetInstanceId(), key)", watch)
        self.assertLess(MGR.index("DeadBackstop(bot, me);\n            RepopDoorWatch(bot, me);"), MGR.index("Think(bot, me);\n        }"))
        # Every release path asks the one function: normal release, stale-corpse wake, the late rescue.
        self.assertIn("PickRepopEntrance(bot, bot->GetMapId(),", RELEASE)
        self.assertIn("door = PickRepopEntrance(bot, corpse->GetMapId(),", RELEASE)
        self.assertIn("ai::PickRepopEntrance(me, map->GetId(),", MGR)

    def test_the_cross_map_leg_walks_to_the_door_on_the_ghost_map(self):
        find = func(ACTION, "bool FindCorpseAction::Execute(")
        self.assertRegex(find, r"FindInstanceEntranceTrigger\(corpsePos.GetMapId\(\), botPos.GetMapId\(\), "
                               r"botPos, corpsePos, false,\s+entranceTrigger, entranceTeleport, corpseInstanceId\)")
        self.assertIn("float const triggerRadius = std::max(5.0f, entranceTrigger->Radius);", find)
        self.assertIn("moveToPos = portalPos;", find)
        self.assertIn("using instance entrance portal", find)

    def test_the_five_minute_timeout_revives_before_the_teleport(self):
        find = func(ACTION, "bool FindCorpseAction::Execute(")
        gate = "if (corpseInDungeon && !returnDoor && deadTime >= 5 * MINUTE)"
        timeout = body(find, gate, "if (botPos.GetMapId() != corpsePos.GetMapId())")
        pick = timeout.index("FindInstanceEntranceTrigger(dungeonMapId, botPos.GetMapId(), botPos, corpsePos, true,")
        fallback = timeout.index("entranceTeleport = sObjectMgr->GetMapEntranceTrigger(dungeonMapId);")
        self.assertLess(pick, fallback)
        self.assertRegex(timeout, r"if \(!FindInstanceEntranceTrigger\([^;]*\)\)\s*entranceTeleport = sObjectMgr->GetMapEntranceTrigger")
        # Resurrect before the teleport: a mapless player asserts in ResurrectPlayer.
        self.assertIn("if (!bot->FindMap())", timeout)
        self.assertLess(timeout.index("bot->ResurrectPlayer(0.5f, false);"), timeout.index("bot->TeleportTo("))
        self.assertIn("bot->SpawnCorpseBones();", timeout)
        self.assertEqual(find.count("sObjectMgr->GetMapEntranceTrigger("), 1)  # once in this path; MapEntranceFallbackDoor (a6bcdb7f2) has its own call

    def test_return_copy_only_skips_the_timeout_when_its_door_is_known(self):
        find = func(ACTION, "bool FindCorpseAction::Execute(")
        self.assertRegex(find, r"bool const returnDoor = returnCopy && botPos.GetMapId\(\) != corpsePos.GetMapId\(\) &&\s*"
                               r"FindInstanceEntranceTrigger\(corpsePos.GetMapId\(\), botPos.GetMapId\(\), "
                               r"botPos, corpsePos, false,\s*entranceTrigger, entranceTeleport, corpseInstanceId\);")
        self.assertIn("if (corpseInDungeon && !returnDoor && deadTime >= 5 * MINUTE)", find)
        self.assertIn("if (returnCopy ? returnDoor : FindInstanceEntranceTrigger(", find)

    def test_a_map_with_several_doors_and_none_recorded_asks_for_the_partys_wing(self):
        fallback = func(ACTION, "uint32 ai::MapEntranceFallbackDoor(")
        # a recorded entrance wins: the pick is only for an instance without one
        self.assertLess(fallback.index("sObjectMgr->GetWorldSafeLoc(script->GetEntranceLocation())"),
                        fallback.index("SeveralDoors(map->GetId())"))
        for part in ("TortoiseBots::run::PlanStartFor(", "g_arrivals.Find(", "UnrecordedDoorRef(", "FindEntranceTriggerByRules("):
            self.assertIn(part, fallback)
        ensure = func(MGR, "void BotMgr::EnsureEntrance(")
        self.assertLess(ensure.index("ai::NoteDungeonArrival(me);"), ensure.index("IsCommandedHere("))
        # both memos die with their map: the core gives a freed instance id to the next instance
        self.assertIn("PerInstance<Trinity::unique_weak_ptr<Map>, DoorRef> g_arrivals;", ACTION)
        self.assertIn("g_arrivals.Set(map->GetId(), bot->GetInstanceId(), map->GetWeakPtr(),", ACTION)
        self.assertIn("PerInstance<Trinity::unique_weak_ptr<Map>, uint32> s_entryTriggers;", MGR)
        self.assertIn("s_entryTriggers.Set(me->GetMapId(), instanceId, me->GetMap()->GetWeakPtr(), e.triggerId);", MGR)
        self.assertNotIn("_entryTriggerByInstance", MGR)
        # the recorded entry trigger is still written; only a guess on such a map is not
        self.assertIn("if (!usedByEntry && ai::SeveralDoors(mapId))", ensure)
        self.assertLess(ensure.index("usedByEntry = used->ID;"), ensure.index("ai::SeveralDoors(mapId)"))

    def test_the_release_answers_the_door_nearest_the_body(self):
        # The pick runs before the corpse is woken, because waking drops the corpse and its position.
        wake = func(RELEASE, "static uint32 WakeStaleCorpseBones(Player* bot)")
        self.assertIn("door = PickRepopEntrance(bot,", wake)
        self.assertLess(wake.index("door = PickRepopEntrance("), wake.index("bot->SpawnCorpseBones();"))
        release = func(RELEASE, "static bool RepopRequest(")
        self.assertIn("script->SetTemporaryEntranceLocation(door);", release)
        self.assertIn("PickRepopEntrance(bot, bot->GetMapId(),", release)
        self.assertIn("script->SetTemporaryEntranceLocation(0);", release)
        self.assertLess(release.index("SetTemporaryEntranceLocation(door)"), release.index("HandleRepopRequest(packet)"))
        self.assertLess(release.index("HandleRepopRequest(packet)"), release.index("SetTemporaryEntranceLocation(0)"))
        # The host's bounded release (DeadBackstop) uses the same pick.
        self.assertIn("ai::PickRepopEntrance(me, map->GetId(),", MGR)
        self.assertIn("script->SetTemporaryEntranceLocation(door);", MGR)

    def test_a_stalled_ghost_is_hopped_toward_the_body(self):
        find = func(ACTION, "bool FindCorpseAction::Execute(")
        self.assertIn("ShouldGhostStallTeleport(", find)
        self.assertIn('"ghost stall anchor"', find)
        self.assertIn('"ghost stall best"', find)
        self.assertIn("hopping toward the corpse", find)
        # The healer is only for a long dead time and the explicit nothing-to-lose cases.
        self.assertNotIn("ghost walk anchor", DEAD)
        self.assertNotIn("ghost walk best", DEAD)
        self.assertNotIn("reviving at the spirit healer", DEAD)
        self.assertIn("deadTime > 10 * MINUTE", DEAD)
        self.assertIn("deadTime > 20 * MINUTE", DEAD)


if __name__ == "__main__":
    unittest.main()
