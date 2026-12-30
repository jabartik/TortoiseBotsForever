#!/usr/bin/env python3
"""Wiring pins for #1079: the boot line and the 12-level carry-XP rule.

The boot log and the dungeon fills cannot run without a server, so these pin the shape of the live side; the decisions
themselves are tested standalone by test_core_rules_line.cpp, test_group_finder_policy.cpp and test_lfg_fill_policy.cpp:
  1 TbScripts.cpp logs CoreRulesLine right after the module's own boot line, outside the SLICE1 block
  2 TbCoreRulesPure.h names all nine Classic.* keys, in the line's order
  3 both fill callers pass a mob level to PickCandidate (the minLevel of a dungeon, the player's level in the manual fill)
  4 the shared player-led start builds the carry-XP warning for both surfaces (the console command and `.bot run`), and
    never blocks the start
"""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
PURE = ROOT / "forever/src/host/TbCoreRulesPure.h"
PURE_LFG = ROOT / "forever/src/host/TbLfgFillPure.h"
GF_PURE = ROOT / "forever/src/host/TbGroupFinderPure.h"
SCRIPTS = ROOT / "forever/src/TbScripts.cpp"
BOTMGR = ROOT / "forever/src/TbBotMgr.cpp"
DASHBOARD = ROOT / "forever/src/TbDashboard.cpp"
PLAYER = ROOT / "forever/src/host/player/TbPlayerCmd.cpp"
HOOKS = ROOT / "forever/src/host/TbHostGroupFinder.cpp"
FILL = ROOT / "forever/src/host/TbHostLfgFill.cpp"
RUNCMD = ROOT / "forever/src/host/run/TbRunCommands.cpp"
RUNFILE = ROOT / "forever/src/host/run/TbRun.cpp"
PLAYCMD = ROOT / "forever/src/host/player/TbPlayerCmdRun.cpp"

KEYS = [
    "Classic.EnemyDamage.OutdoorPct",
    "Classic.EnemyDamage.HighDungeonPct",
    "Classic.CreatureHealth.RaiseAt60Pct",
    "Classic.CreatureHealth.RaiseFromLevel",
    "Classic.DungeonCarryXpBlock",
    "Classic.Respawn.Level1to10Pct",
    "Classic.Respawn.Level11to20Pct",
    "Classic.Respawn.Level21to30Pct",
    "Classic.Respawn.Level31to60Pct",
]


def read(path):
    return pathlib.Path(path).read_text()


def strip_comments(source):
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
    return re.sub(r"//[^\n]*", "", source)


class Wiring(unittest.TestCase):
    def test_boot_line_is_logged_outside_the_slice_block(self):
        source = strip_comments(read(SCRIPTS))
        spike = source.index('TC_LOG_INFO("server.loading", "TortoiseBots ',
                             source.index("TortoiseBots::talents::LogStartupSelfCheck();"))
        call = source.index("corerules::CoreRulesLine", spike)
        slice_block = source.index("#ifdef TORTOISEBOTS_SLICE1", spike)
        self.assertLess(call, slice_block, "the core rules line is a core fact: it must sit outside the SLICE1 block")
        between = source[spike:call]
        self.assertIn("kCoreRuleKeys", between)
        self.assertIn("GetIntDefault", between)
        self.assertIn('TC_LOG_INFO("server.loading", "{}", TortoiseBots::corerules::CoreRulesLine', source[call - 120:call + 120])

    def test_start_line_uses_the_version_report(self):
        source = strip_comments(read(SCRIPTS))
        line = re.search(r'TC_LOG_INFO\("server\.loading", "TortoiseBots \{\}: \{\}",\s*'
                         r'TortoiseBots::VersionReport\(\),\s*'
                         r'BotMgr::Instance\(\)\.Enabled\(\) \? "enabled" : "disabled"\);', source)
        self.assertIsNotNone(line)

    def test_no_spike_label_in_log_chat_or_dashboard_text(self):
        for path in (SCRIPTS, BOTMGR, DASHBOARD, PLAYER):
            with self.subTest(path=path.name):
                strings = re.findall(r'"(?:\\.|[^"\\\n])*"', strip_comments(read(path)))
                labels = [value for value in strings if re.search(r"\bspike\b", value, re.I)
                          and value != '"TortoiseBots.Spike.FollowDistance"']
                self.assertEqual(labels, [])

    def test_key_array_names_all_nine_keys_in_order(self):
        pure = read(PURE)
        start = pure.index("kCoreRuleKeys")
        block = pure[start:pure.index("};", start)]
        self.assertEqual(re.findall(r'"(Classic\.[^"]+)"', block), KEYS)

    def test_both_fill_callers_pass_a_mob_level(self):
        hooks = strip_comments(read(HOOKS))
        fill = strip_comments(read(FILL))
        call = hooks.index("PickCandidate(facts, role, searcher->GetLevel()")
        self.assertIn("xpMobLevel", hooks[call:hooks.index(";", call)])
        self.assertIn("LowestInBandDungeonFloor", hooks[call - 400:call])
        self.assertIn("inline std::uint32_t LowestInBandDungeonFloor", read(GF_PURE))
        call = fill.index("PickCandidate(facts, need, player->GetLevel()")
        self.assertIn("XpMobLevel(entry, player)", fill[call:fill.index(";", call)])
        helper = fill.index("std::uint32_t XpMobLevel(Entry const& entry")
        body = fill[helper:fill.index("\n}\n", helper)]
        self.assertIn("entry.xpBands", body)
        self.assertIn("std::uint32_t const partyLevel = XpJudgeLevel(player)", body,
                      "a live listing's cap is recomputed against the group's lowest real player's current level")
        self.assertIn("EffectiveXpFloor(partyLevel, entry.xpBands)", body)
        judge = fill.index("std::uint32_t XpJudgeLevel(Player* player")
        judge_body = fill[judge:fill.index("\n}\n", judge)]
        self.assertIn("GetMemberSlots", judge_body)
        self.assertIn("IsBot(slot.guid)", judge_body, "a bot member never lowers the cap")
        self.assertIn("FindConnectedPlayer(slot.guid)", judge_body,
                      "a real member in a far teleport is still connected: its level must keep the party's cap")
        self.assertNotIn("FindPlayer(slot.guid)", judge_body,
                         "FindPlayer drops a member mid-teleport: the cap would vanish and clear the deferred run")
        self.assertIn("inline std::uint32_t LowestLevel", read(PURE_LFG))
        self.assertIn("DungeonMobBand(mapId)", body,
                      "a manual fill reads the dungeon's real mob band from the core's creature data")
        self.assertIn("LowestDungeonFloor", body)
        self.assertIn("HighestDungeonCeiling", body,
                      "the recommended activity band stays as the fallback when the core has no creature levels")
        self.assertIn("CarryXpBlockOn", body)
        self.assertIn('GetBoolDefault("Classic.DungeonCarryXpBlock"', fill)
        self.assertIn("inline std::uint32_t EffectiveXpFloor", read(PURE_LFG))
        self.assertIn("inline std::uint32_t HighestDungeonCeiling", read(GF_PURE))
        self.assertIn("inline bool MapHasSeparateDungeonBands", read(GF_PURE))
        band = fill[fill.index("std::map<std::uint32_t, lfgfill::XpBand> BuildDungeonMobBands()"):]
        band = band[:band.index("\n}\n")]
        self.assertEqual(band.count("GetAllCreatureData()"), 1,
                         "one spawn-store pass builds every dungeon's band, not a full scan per requested map")
        self.assertIn("MapEntry const* mapEntry = sMapStore.LookupEntry(activity.mapId);", band,
                      "a mob band is read only for a five-player dungeon map")
        self.assertIn("!mapEntry || !mapEntry->IsNonRaidDungeon() || !groupfinder::LowestDungeon(activity.mapId)", band,
                      "raids and maps with no five-player activity keep no cap: manual joins must not acquire one")
        self.assertIn("bands.emplace(activity.mapId, lfgfill::XpBand{});", band,
                      "every five-player dungeon is seeded, so an empty band is cached too")
        self.assertIn("auto itr = bands.find(data.mapId);", band,
                      "only the dungeon maps aggregate the spawn scan")
        self.assertIn("lfgfill::MobGivesKillXp(CreatureIsCivilianCompat(tmpl), CreatureNeverAggrosCompat(tmpl),", band,
                      "critters and CREATURE_FLAG_EXTRA_NO_XP creatures award no kill XP, as Creature::InitEntry")
        self.assertIn("tmpl->type == CREATURE_TYPE_CRITTER, (tmpl->flags_extra & CREATURE_FLAG_EXTRA_NO_XP) != 0,", band,
                      "the template's critter type and NO_XP flag are excluded before the band is accumulated")
        self.assertEqual(band.count("tmpl->ModExperience <= 0.0f)"), 2,
                         "zero-experience templates (ModExperience) are excluded in both aggregation paths")
        self.assertIn("sObjectMgr->GetCreatureClassicSpawnLevel(spawnId)", band,
                      "a spawn-specific classic level is read before the template's, as Creature::ApplyLevelScaling")
        self.assertLess(band.index("GetCreatureClassicSpawnLevel(spawnId)"), band.index("GetCreatureClassicLevel(data.id)"),
                        "the spawn override must win over the entry level")
        self.assertIn("lfgfill::MobLevelBand(", band,
                      "the spawn-first level choice lives in the pure policy")
        self.assertIn("lfgfill::MergeXpBand(itr->second, mob);", band,
                      "every spawn's band merges into its map's band")
        self.assertIn("for (lfgfill::EncounterMob const& mob : lfgfill::kEncounterOnlyMobs)", band,
                      "encounter-script bosses with no static spawn join the map's band")
        self.assertIn("sObjectMgr->GetCreatureClassicLevel(mob.entry)", band,
                      "an encounter-only boss reads its template's classic level")
        self.assertIn("lfgfill::MergeXpBand(itr->second,", band)
        dossier = fill[fill.index("lfgfill::XpBand DungeonMobBand(std::uint32_t mapId)"):]
        dossier = dossier[:dossier.index("\n}\n")]
        self.assertIn("static std::map<std::uint32_t, lfgfill::XpBand> const bands = BuildDungeonMobBands();", dossier,
                      "the whole map cache is built once")
        manual = body[body.index("LFGDungeonsEntry const* dungeon ="):]
        self.assertIn("if (!groupfinder::MapHasSeparateDungeonBands(mapId))", manual,
                      "a map whose wings have distinct bands keeps the recommended band in the manual fill too")
        self.assertLess(manual.index("MapHasSeparateDungeonBands(mapId)"), manual.index("DungeonMobBand(mapId)"),
                        "the map-wide band is consulted only when it can represent the manual dungeon")
        hook_body = hooks[hooks.index("OnGroupFinderListing"):hooks.index("OnGroupFinderSearch")]
        self.assertIn("FindListedActivity(id)", hook_body)
        self.assertIn("groupfinder::MapHasSeparateDungeonBands(other->mapId)", hook_body,
                      "a map whose wings have distinct bands keeps the advertised activity's own band")
        self.assertIn("lfg::DungeonMobBand(other->mapId)", hook_body,
                      "a listing's band comes from the dungeon's real mob levels (the recommended band is the fallback)")
        self.assertLess(hook_body.index("MapHasSeparateDungeonBands(other->mapId)"),
                        hook_body.index("lfg::DungeonMobBand(other->mapId)"),
                        "the map-wide band is consulted only when it can represent the advertised wing")
        self.assertIn("lfgfill::XpBand{ std::uint32_t(other->minLevel), std::uint32_t(other->maxLevel) }", hook_body,
                      "the fill needs every advertised floor and highest mob, not one: a level-up drops only the dungeons outgrown")
        self.assertIn("activity->size, xpBands", hook_body)
        self.assertIn("lfg::CarryXpBlockOn()", hooks)
        start = fill.index("ListingFill StartListingFill")
        repost = fill[fill.index("Entry& entry = itr->second;", start):fill.index("already-listed", start)]
        self.assertIn("entry.xpBands = xpBands", repost)
        self.assertIn("ReleaseClaimsAboveCap(entry, player, XpMobLevel(entry, player))", repost,
                      "a re-post whose cap drops must release the fill's own bots above it")
        release = fill[fill.index("void ReleaseClaimsAboveCap"):]
        release = release[:release.index("\n}\n")]
        self.assertIn("bot->GetGroup() != playerGroup", release,
                      "a solo re-post drops a stale claim without ungrouping a bot from the party it stayed with")
        self.assertIn("PartyInstance const partyInst = PartyInInstance(playerGroup)", release,
                      "a re-post must not take a member out of a party already inside an instance")
        pending = release[:release.index("bool const hasStored")]
        self.assertIn("lfgfill::ClaimOverCap(bot->GetLevel(), claim.owned, cap)", pending,
                      "an over-cap claim is pending regardless of whether its bot is still inside the instance")
        self.assertNotIn("ClaimAboveCap(", pending,
                         "the pending check must not depend on the bot already being outside the instance")
        self.assertIn("lfgfill::ClaimAboveCap(bot->GetLevel(), itr->owned, inInstance, cap)", release,
                      "the release still leaves a bot already inside its instance for the run to finish")
        self.assertIn("lfgfill::CapReleasePlan const plan = lfgfill::PlanCapRelease(pending, partyInside, hasStored, "
                     "storedRunning,", release,
                      "the stored-instance and deferral decisions live in the pure policy")
        self.assertIn("bool const defer = plan.defer;", release,
                      "the per-member deferral and the stored run come from the plan")
        self.assertIn("if (plan.remember)\n    {\n        entry.deferredMapId = partyInst.mapId;\n"
                      "        entry.deferredInstanceId = partyInst.instanceId;\n    }", release,
                      "the run's instance is stored only while an over-cap release is pending")
        self.assertIn("else if (plan.clear)\n    {\n        entry.deferredMapId = 0;\n"
                      "        entry.deferredInstanceId = 0;\n    }", release,
                      "the stored instance is cleared once nothing is pending or the run is gone")
        self.assertIn("if (pending && hasStored && !partyInside && !partyInst.defer && player)", release,
                      "the stored run is judged only while a release is pending and the party is outside")
        self.assertIn("sMapMgr->FindMap(entry.deferredMapId, std::uint32_t(entry.deferredInstanceId))", release,
                      "a loaded map keeps the deferred run alive")
        self.assertIn("GetRecentInstanceId(entry.deferredMapId)", release,
                      "an unloaded map still named by the party's recent instance is not a reset instance")
        self.assertNotIn("FindInstanceIdForPlayer", release,
                         "a temporary routing lock outlives a successful reset: it cannot prove a saved run exists")
        self.assertIn("lfgfill::StoredInstanceStillRunning(true, loaded, resolves)", release,
                      "the stored-instance rule lives in the pure policy and sees both the loaded map and the party's instance")
        self.assertLess(release.index("PartyInstance const partyInst = PartyInInstance(playerGroup)"),
                        release.index("for (auto itr = entry.claims.begin();"),
                        "the party is judged before any claim is released: a member inside defers the whole pass")
        party = fill[fill.index("PartyInstance PartyInInstance(Group* group)"):]
        party = party[:party.index("\n}\n")]
        self.assertIn("ObjectAccessor::FindConnectedPlayer(slot.guid)", party,
                      "a member in a far teleport is off its old map and FindPlayer misses it: the guard must see it")
        self.assertIn("BotMgr::Instance().IsBot(slot.guid)", party,
                      "a dead member or a corpse in the instance defers only for a bot, never for a real player's corpse")
        self.assertIn("        if (isBot && member->HasCorpse())\n"
                      "            if (MapEntry const* corpseMap = sMapStore.LookupEntry(member->GetCorpseLocation()"
                      ".GetMapId()))\n"
                      "                if (corpseMap->Instanceable())\n"
                      "                    corpseInInstance = true;", party,
                      "a bot's corpse left in the instance shows the run is not over even when its owner is outside")
        self.assertIn("lfgfill::MemberDefersCapRelease(isBot, teleporting, dead, corpseInInstance, "
                      "map && map->Instanceable(), !map)", party,
                      "the per-member deferral rule lives in the pure policy (a real player's corpse alone defers nothing)")
        self.assertIn("if (map && map->IsDungeon() && !out.mapId)", party,
                      "the remembered run is a dungeon, never a battleground or arena another member entered")
        self.assertIn("out.mapId = member->GetMapId();", party,
                      "the instance id of the run is read from a member standing inside it")
        self.assertIn("out.instanceId = member->GetInstanceId();", party)
        map_at = party.index("Map* const map = member->FindMap();")
        loop_at = party.index("for (Group::MemberSlot const& slot : group->GetMemberSlots())")
        self.assertLess(loop_at, map_at, "the member checks sit inside the member loop: only a member that is found is judged")
        self.assertIn("if (defer || bot->IsBeingTeleported())\n            break;", release,
                      "the instance check must stop the release, not just be computed")
        self.assertIn("member->FindMap()", party,
                      "WorldObject::GetMap() asserts on a member with no map (login, between maps): a member found by "
                      "FindConnectedPlayer may have none, so its map is read through FindMap()")
        self.assertNotIn("member->GetMap()", party,
                         "a party member found by FindConnectedPlayer may be off-map: GetMap() must never be asked")
        self.assertIn("Map* const map = member->FindMap();", party,
                      "WorldObject::GetMap() asserts on a member with no map (login, between maps): read it through "
                      "FindMap()")
        self.assertIn("map && map->Instanceable(), !map)", party,
                      "a member with no readable map may still be inside the run: defer the release like a teleport "
                      "and retry on the next pass, never read through the null")
        self.assertIn("bot->FindMap()", release,
                      "the release must read a claimed bot's map the same way: it too is found by FindConnectedPlayer "
                      "and may be off-map")
        self.assertNotIn("bot->GetMap()", release)
        self.assertIn("botMap && botMap->Instanceable()", release,
                      "the claimed bot's map must be null-checked before it is dereferenced")
        update = fill[fill.index("void Update(std::uint32_t diff)"):fill.index("bool ParseDungeonId")]
        self.assertIn("ReleaseClaimsAboveCap(entry, player, XpMobLevel(entry, player))", update,
                      "a re-post made inside an instance retries its cap release once the party is out")

    def test_an_unfillable_listing_stops_the_previous_fill(self):
        hooks = strip_comments(read(HOOKS))
        body = hooks[hooks.index("void OnGroupFinderListing"):hooks.index("void OnGroupFinderSearch")]
        self.assertEqual(body.count("lfg::CancelListingFill(player)"), 3,
                         "a delisted, unknown-activity or non-five-player relist must stop the previous listing's "
                         "fill: its dungeon is no longer listed and its cap must not keep releasing bots")

    def test_claim_cleanup_keeps_a_teleporting_bot(self):
        fill = strip_comments(read(FILL))
        for name in ("void ReleaseClaimsAboveCap", "void DropLostClaims"):
            body = fill[fill.index(name):]
            body = body[:body.index("\n}\n")]
            self.assertIn("ObjectAccessor::FindConnectedPlayer(itr->bot)", body,
                          name + " must find a bot in a far teleport: FindPlayer returns null for it and the claim "
                          "would be dropped with the bot still above the cap")
            self.assertIn("!bot->IsBeingTeleported() && !bot->IsInWorld()", body,
                          name + " must judge a missing bot by its own teleport state, not drop it mid-zone")
        release = fill[fill.index("void ReleaseClaimsAboveCap"):]
        release = release[:release.index("\n}\n")]
        self.assertIn("if (defer || bot->IsBeingTeleported())", release,
                      "a bot still zoning is judged on the next pass, not released from the wrong map")
        update = fill[fill.index("void Update(std::uint32_t diff)"):fill.index("bool ParseDungeonId")]
        self.assertIn("player->GetGroup()->isRaidGroup()", update,
                      "a party turned into a raid keeps no five-player listing: its cap release must stop")
        self.assertIn("ObjectAccessor::FindConnectedPlayer(entry.player)", update,
                      "a leader in a far teleport is off the world map: a fill pass must not read it as gone and "
                      "release the crew as the party enters its dungeon")
        self.assertIn("player->IsBeingTeleported()", update)

    def test_boot_line_rule_reads_are_quiet(self):
        scripts = strip_comments(read(SCRIPTS))
        self.assertIn("GetIntDefault(std::string(key), -1, true)", scripts,
                      "a conf without the key must not warn on the boot line")

    def test_carry_xp_switch_is_read_once_quietly(self):
        fill = strip_comments(read(FILL))
        helper = fill.index("bool CarryXpBlockOn()")
        body = fill[helper:fill.index("\n}\n", helper)]
        self.assertNotIn("GetBoolDefault", body, "the fill asks the switch every slot: cache it at config load")
        self.assertIn("carryXpBlock", body)
        load = fill.index("void LoadConfig()")
        load_body = fill[load:fill.index("\n}\n", load)]
        self.assertIn('GetBoolDefault("Classic.DungeonCarryXpBlock", true, true)', load_body)
        self.assertLess(load_body.index("Classic.DungeonCarryXpBlock"), load_body.index("engine::ConfigReady"),
                        "the world config load must set the cache even before the engine config is ready")

    def test_player_led_warning_obeys_the_switch(self):
        run = strip_comments(read(RUNFILE))
        start = run.index("StartOutcome StartPlayerLedRun")
        body = run[start:run.index("\n}\n", start)]
        self.assertIn("lfg::CarryXpBlockOn()", body, "with the core switch off a player-led start must not warn")
        self.assertLess(body.index("lfg::CarryXpBlockOn()"), body.index("LowestDungeonFloor"))

    def test_player_led_start_appends_the_warning(self):
        # One warning in the shared start, printed by both surfaces: `.tb run start` and `.bot run start`.
        run = strip_comments(read(RUNFILE))
        cmd = strip_comments(read(RUNCMD))
        play = strip_comments(read(PLAYCMD))
        start = run.index("StartOutcome StartPlayerLedRun")
        body = run[start:run.index("\n}\n", start)]
        self.assertIn("out.warn", body)
        self.assertIn('"; "', body)
        self.assertIn("Classic.DungeonCarryXpBlock on", body)
        tail = body[body.index("GiveNeeded"):]
        self.assertNotIn("return refuse", tail, "the warning rides a start that already succeeded")
        self.assertIn("started.warn", cmd)
        self.assertNotIn("LowestDungeonFloor", cmd, "the warning is built once, in the shared start")
        self.assertIn("started.warn", play)


if __name__ == "__main__":
    unittest.main()
