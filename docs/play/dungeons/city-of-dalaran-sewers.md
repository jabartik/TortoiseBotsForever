---
id: play-dungeons-city-of-dalaran-sewers
title: City of Dalaran Sewers Guide
category: play
summary: The proven City of Dalaran route for the run leader on map 2959, with its level-33 party, eight legs, 34 pulls, eight boss steps, the run keys, the route in plain words, the known stops and their fixes, and the full-run proof.
tags: [guide, dungeon, city-of-dalaran, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: city_of_dalaran
map: 2959
dungeon: City of Dalaran
reference_name: City of Dalaran
order: 17
reference_order: 7
level: 33
proof: full run
proof_date: 2026-12-23
proof_note: "eight bosses dead, 0 deaths, 0 wipes, 0 pauses"
reference_bosses: "Atrexis (247126), Lyn the Ignored (247032), Unstable Sentinel (246017), Arcanic Enigma (246016), Arcane Anomaly (245999), Mana Devourer (246008), Fel Ancient (246003), Shade of the Archmage (246020)"
players_blurb: "The proven route, eight legs, 34 pulls and eight bosses at level 33, the run keys, the known stops and their fixes."
guide_blurb: "the eight legs, 34 pulls and eight bosses, proven at level 33"
---

# City of Dalaran Sewers Guide

City of Dalaran is a Forever-only five-man dungeon on map 2959. The `city_of_dalaran` plan has been run end to end.

Played on ForeverCore 0.1.44 (2026-12-23): full run without a wipe or pause.

- **Recommended level:** the dungeon's own band, 28-33. The core lists the dungeon at levels 28-33 and sets the bosses
  at levels 29-33 (`sql/custom/world/2026_11_07_97_world_forever_city_of_dalaran.sql`, lines 1 and 41-43). The proof
  ran a level-33 party.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander.
- **Plan:** `city_of_dalaran` (8 legs, 175 steps: 34 pulls, 8 boss steps; 137 unit rows).

## Before you start

The run needs the **Dalaran Sewer Key (277507)** and the **Tome of Dalaran (275989)**; one bot must carry the Tome.
The run leader is a GameMaster tool. Enter the instance through the Sewer Grate first, then bind the party and start
the plan:

```text
.tb enter party map 2959 object 656283 key 277507
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> city_of_dalaran
```

Gather at the grate in click range before starting, and wait for the party to land inside before starting the run
(see the [run leader](../dungeon-run-leader.md) for the object entry). The plan's first step is
the sewer landing at 309.800 384.000 67.500. The portal crossing in the Purple Parlor is step 173 (leg 7 seq 18),
right before the final Shade of the Archmage boss step 174 (seq 19).

**Entrance.** In this version a bot can walk out at the entrance while you stand there; the fix comes with the next
version. In the proof run you and the whole party stood together on 294.8 370.8 when the run started. Check after the
start that all five are inside.

**Run keys.** The proof run used these `aiplayerbot.conf` lines:

```text
AiPlayerbot.DungeonRunStallGuards = 1
AiPlayerbot.DungeonRunMaxMinutes = 720
AiPlayerbot.DungeonRunLosPull = 1
AiPlayerbot.DungeonRunLowKillFirstPct = 35
AiPlayerbot.DungeonRunAutoCc = 0
AiPlayerbot.DungeonRunGiveItems = 1
AiPlayerbot.DungeonRunInterruptOrder = 1
AiPlayerbot.DungeonRunAuraTactics = 1
```

and these `tortoisebots.conf` lines:

```text
TortoiseBots.Run.LootAheadOnDeath = 1
TortoiseBots.Run.LootAheadInCombat = 1
TortoiseBots.Run.StandHoldRecallSec = 6
TortoiseBots.Run.StandPullBodyAfterLap = 1
TortoiseBots.Run.RepullSharedSpawns = 1
TortoiseBots.Run.LedgeHold = 1
TortoiseBots.Run.HazardRest = 1
TortoiseBots.Run.StandPullWanderWaitSec = 20
TortoiseBots.Run.TetherIdleGuard = 1
TortoiseBots.Run.StandPullAdoptArrival = 1
TortoiseBots.Run.PostClearTetherYd = 12
TortoiseBots.Run.BodyPullFloorFilter = 1
TortoiseBots.Run.FightBackRangedFollow = 1
TortoiseBots.Run.PatrolGateDirection = 1
TortoiseBots.Run.ChasePathCache = 1
TortoiseBots.Run.DeferredOpenAnyStep = 1
TortoiseBots.Run.PatrolGateEndPull = 1
TortoiseBots.Run.StandHoldOwnsTank = 1
TortoiseBots.Run.StockPotions = 1
TortoiseBots.Run.PackMopUp = 1
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). Most of the other keys ship off; this is the set the run was
played with, not a list of what this plan needs.

**Supplies.** Give the tank a ranged weapon in slot 17 with ammunition (the proof used 600) and give mana
users water. With `TortoiseBots.Run.StockPotions = 1` the run lends the party its potions. Keep 12 free bag slots per member: a run refuses to start with fewer.

## The route

The plan is eight legs, one per boss. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `sewers` | 16 | 3 | The Sewer Grate landing, the landing pulls and Atrexis the Grave Knight. |
| 1 | `summoning_circle` | 28 | 7 | The Summoning Circle packs, the Tome ritual at the circle and Lyn the Ignored. |
| 2 | `city_gate` | 41 | 6 | The climb to the city gate, the door event and Unstable Sentinel. |
| 3 | `enigma` | 17 | 4 | The southern square and Arcanic Enigma. |
| 4 | `anomaly` | 24 | 6 | The remaining square packs and Arcane Anomaly. |
| 5 | `devourer` | 19 | 5 | The northern packs and Mana Devourer. |
| 6 | `fel_ancient` | 10 | 0 | The Prismatic Door wait and Fel Ancient. |
| 7 | `purple_parlor` | 20 | 3 | The climb to the Violet Chamber portal, the portal crossing and Shade of the Archmage. |

Leg 0 opens on the sewer landing and pulls groups at seq 3, 6 and 10 before the Atrexis boss step at seq 15 (a stand
pull from the dry stand at 235.023 312.993 58.591). Leg 1 crosses the Summoning Circle area, uses the dry ramp and
stand route around the sewer pits, clears the Tome circle at seq 24, burns the Tome at seq 26 and fights Lyn at seq 27.
Leg 2 climbs to the city gate, waits for the door opened by Atrexis at seq 27 and ends at Unstable Sentinel at seq 40. Legs 3 and 4 clear
the two squares, each ending in its square boss. Leg 5 takes the Mana Devourer at the north lock; leg 6 waits for the
three square bosses to remove the Prismatic Doors (seq 6) and takes Fel Ancient (seq 9). Leg 7 climbs to the Violet
Chamber, gathers at the Purple Parlor portal (seq 18) and fights Shade of the Archmage (seq 19). The plan's
`kill_first` is `269134`: Kirin Tor Necromancers are focused first so they do not raise more Skeletons.

## The bosses

Eight boss steps ship, one per plan boss.

| Boss | Leg / step | What the plan does |
| :--- | :---: | :--- |
| Atrexis the Grave Knight (247126) | 0 / seq 15 | Stand pull from the dry stand west of the pit; `kill_first` 269134. |
| Lyn the Ignored (247032) | 1 / seq 27 | Summoned by burning the Tome at the cleared circle (seq 26); wait for the Tome use before the boss row. |
| Unstable Sentinel (246017) | 2 / seq 40 | Boss step after the city-gate packs and the door wait. |
| Arcanic Enigma (246016) | 3 / seq 16 | Boss step after the southern-square packs; `kill_first` 269475. |
| Arcane Anomaly (245999) | 4 / seq 23 | Boss step after the remaining square packs. |
| Mana Devourer (246008) | 5 / seq 18 | Boss step after the northern packs. |
| Fel Ancient (246003) | 6 / seq 9 | Boss step after the three-square Prismatic Door wait (seq 6). |
| Shade of the Archmage (246020) | 7 / seq 19 | Boss step after the party gathers at the Purple Parlor portal (seq 18) and proves the landing. |

## Known stops and their fixes

The plan's live runs stopped at the places below. Each fix is in the committed migrations named.

- **Step 35 (leg 1 seq 19), the first Circle stand pull.** The Mindless Horror 255068 wandered off its spawn and could
  not be shot from the stand (it was 24.8 yd out after the 30 s wander wait). The pull now drops 255068 from its
  entries and removes its unit row (idx 5); the second stand pull (leg 1 seq 22) keeps 255068 and all six unit rows:
  `2026_12_21_04_tortoisebots_plan_city_of_dalaran_full7_stand_pull.sql`.
- **Leg 2 seq 20, the pack below the city gate.** It was a stand pull that shot once and paused, because the party does
  not see the patrols' laps from the landing under the stair. It is a plain pull now:
  `2026_12_23_22_tortoisebots_plan_city_of_dalaran_gate_plain_pull.sql`.
- **Step 30 (leg 1 seq 15), the Circle pull beside the sewer pit (historical).** This pull was once a stand pull
  (flag 8192) so the tank no longer chased a pack member into the pit, with the party holding the dry stand at leg 1
  seq 14 (`2026_12_20_13_tortoisebots_plan_city_of_dalaran_circle_stand_pull_1220.sql`). Step 30 is a move now; the
  Circle pulls are steps 35 and 38 (leg 1 seq 19 and 22, flags 83894272).
- **Steps 21, 36, 41 and 47/48, dry points around the sewer pits.** Run 5's four route fixes added dry points east
  and west of the pits, the dry Lyn stand and bank, and one `move_direct` up the ramp instead of a wading hop:
  `2026_12_20_10_tortoisebots_plan_city_of_dalaran_run5_route_fold.sql`.
- **Run 6's bridge and Circle fixes.** The Circle fight point and firing stands, the second Circle stand pull and the
  Atrexis boss stand were folded into legs 0 and 1:
  `2026_12_20_30_tortoisebots_plan_city_of_dalaran_full6_rows_1221.sql`. The earlier dry stands and island crossings
  are `2026_12_16_01_tortoisebots_plan_city_of_dalaran_dry_stands.sql` and
  `2026_12_16_02_tortoisebots_plan_city_of_dalaran_island.sql`; the necromancer focus is
  `2026_12_16_00_tortoisebots_plan_city_of_dalaran_necromancers.sql`.

## Proof

- **Full run on ForeverCore 0.1.44 (2026-12-23, level 33):** 175 of 175 steps in 48 minutes, all eight plan bosses
  dead, 0 deaths, 0 wipes and 0 pauses. The lowest health was 68 % on the tank. Mana potions drunk: priest 15, mage 3,
  hunter 12; no healing potion. Two earlier tries did not count: a bot walked out at the entrance.
- **Earlier run (2026-12-21, level 60, older core):** reached the plan's end with all eight bosses dead, with one live fix
  at step 35 and one resume. The plan comment is live-checked in
  `2026_12_23_50_tortoisebots_plan_city_of_dalaran_live_checked.sql`.

## Known limits

- **The Tome must be carried.** One party bot needs the Tome of Dalaran (275989); the plan burns it at the Summoning
  Circle and waits for the clear check before it.
- **The portal crosses the whole party.** The Purple Parlor portal row requires every member to gather and land; a
  member left on the wrong side pauses the run at the portal.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
