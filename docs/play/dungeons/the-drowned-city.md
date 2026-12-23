---
id: play-dungeons-the-drowned-city
title: The Drowned City Guide
category: play
summary: "The Drowned City route for the run leader on map 2970, with its levels (run at 40 and 60), five legs, 65 pull steps, five boss steps, the run keys, the route in plain words, the known stops and their fixes, and the full-run and segment results."
tags: [guide, dungeon, the-drowned-city, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: the_drowned_city
map: 2970
dungeon: The Drowned City
order: 16
reference_order: 33
level: 40
status: "Full run to the end on 2026-12-20 at level 60: 0 wipes, 1 pause, 2 helps, 1 death (a setup drowning). An earlier full run at level 40: 0 wipes, 0 deaths."
reference_bosses: "Zul'Alai (258905), Var'Taka (258924, with two Brinescale Priestess 260096 as first adds), Captain Dreadrise (260042), Deathless Marrow (260202), Min'loth the Serpent (260243)"
players_blurb: "The route, five legs, 65 pulls and five bosses at levels 40 and 60, the run keys, the known stops and their fixes."
guide_blurb: "the five legs, 65 pulls and five bosses, run to the end at levels 40 and 60"
---

# The Drowned City Guide

The Drowned City is a Forever-only five-man dungeon on map 2970. The `the_drowned_city` plan has been run end to end
at two party levels: full run 3 at level 40 reached the plan's end with 0 deaths and 0 wipes, and full run 4 at level 60
reached the plan's end with every plan boss dead and 0 wipes. A later segment from step 60 to Var'Taka also passed on
the final route.

- **Recommended level:** the dungeon's own band, 37-40. The core sets the bosses at levels 37-40
  (`sql/custom/world/2026_11_19_67_world_forever_the_drowned_city_live.sql`, lines 88-93). Run it at 40, the top of the
  band; level 60 is also tested.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The proofs ran
  a protection warrior tank with a priest, a mage, a rogue and a hunter.
- **Plan:** `the_drowned_city` (5 legs, 166 steps: 96 moves, 65 pulls and 5 boss steps; 234 unit rows).
- **Tank needs a ranged opener.** Step 140, the group 13 stand pull at the shaft bottom, is the one stand pull where the
  tank's bow matters, so give the tank a bow or gun and ammunition (see the known stops).

## Before you start

The run leader is a GameMaster tool. Bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> the_drowned_city
```

**Entrance.** The dungeon is map 2970. The plan's first step is the route point at the entrance
(-13282.270 2243.870 -51.020) and the run starts there; teleport the party to it for a run from step 0
(`.tb tele party <LeadBot> 2970 -13282.3 2243.9 -49.5`). The plan has no door, object, loot or event rows and needs no
player key.

**Run keys.** The proof runs used these `aiplayerbot.conf` lines (the full run's own note reads
`KEYS (conf lines 2006-2010): DungeonRunStallGuards = 1; DungeonRunAutoCc = 0; DungeonRunStandPullPreCc = 0;
DungeonRunMaxMinutes = 240`):

```text
AiPlayerbot.DungeonSelfClear = 1
AiPlayerbot.DungeonRunStallGuards = 1
AiPlayerbot.DungeonRunAutoCc = 0
AiPlayerbot.DungeonRunStandPullPreCc = 0
AiPlayerbot.DungeonRunMaxMinutes = 240
```

The segment proof used the same four `AiPlayerbot.DungeonRun...` keys. `AiPlayerbot.DungeonSelfClear` must be on (default `1`).
`DungeonRunStallGuards` was already `1`; `DungeonRunAutoCc`, `DungeonRunStandPullPreCc` and `DungeonRunMaxMinutes` were
absent before the runs (their defaults) and were added for them, then removed again.

**Supplies.** The proofs gave the casters and the hunter drink (Moonberry Juice at level 40, water at level 60) and the
tank and the hunter 200 arrows or more. Keep 12 free bag slots per member: a run refuses to start with fewer.

## The route

The plan is five legs, one per boss, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `zul_alai` | 21 | 9 | The entrance, pull groups 0-4 and Zul'Alai. |
| 1 | `var_taka` | 52 | 29 | The start-area ramp to the deck packs, the group 25 island, the Undying Offerings bypass, the shaft route and Var'Taka. |
| 2 | `captain_dreadrise` | 44 | 13 | The south pack, Captain Dreadrise right after it, then the east and north packs. |
| 3 | `deathless_marrow` | 29 | 14 | The lower-floor packs, the shaft stand for group 13 and Deathless Marrow. |
| 4 | `minloth_the_serpent` | 20 | 0 | One walk to Min'loth the Serpent, no pulls. |

Leg 0 opens with three moves and pulls group 0 (258818) at its fourth step, then clears groups 1-4 (packs of 258897
and 258818) before the Zul'Alai boss step at seq 20. Leg 1 starts at the ramp (-13322.580 2479.200 2.760), climbs the
start-area ramp with nine via rows, takes one swim via on the near edge of the group 25 island and pulls its
packs on the way to Var'Taka at seq 51. Leg 2 puts Captain Dreadrise right after the south pack at seq 38 so the party
does not walk north past his adds. Leg 3 starts on the lower floor (-13109.760 2748.960 -33.090), pulls group 13 from a
stand at the shaft bottom and ends at Deathless Marrow at seq 28. Leg 4 has 19 moves and the Min'loth boss step at seq 19.

## The bosses

Five boss steps ship, one per plan boss. The plan's `cc_priority`, `cc_always` and `kill_first` lists are empty: the
tank picks each boss up and the party fights it with its ordinary class AI. The instance script has a sixth boss,
the Primeval Elemental (263886), which is an optional event boss; the plan has no step for it. Timers in the boss data
rows are inferred from the instance script, not from a sniff or combat log.

| Boss | Leg / step | What to watch |
| :--- | :---: | :--- |
| Zul'Alai (258905) | 0 / seq 20 | Monstrous Slam (1282504, around him) and Rotted Strike (1282519, around him, slows everyone within 10 yd; magic-dispellable). At 35% he casts Undying Oath (1282511). |
| Var'Taka (258924) | 1 / seq 51 | Cleaves the tank and Harpoons (1282615) a random non-tank standing 8 yd or more away. Her two Brinescale Priestesses (260096) join the fight. |
| Captain Dreadrise (260042) | 2 / seq 39 | Waterbolt Volley (1282860, everyone) and Embrine (1282842, a random non-tank). |
| Deathless Marrow (260202) | 3 / seq 28 | Bloodbolt (1283034, everyone), Poisoned Blood (1283027) and Blood Rite (1283033), which raises Deathless Watchers, Guardians and Sorcerers, up to nine in a fight; they despawn when she dies. A Watcher, Guardian and Sorcerer also stand beside her from the start. |
| Min'loth the Serpent (260243) | 4 / seq 19 | Naga form: Drench (1283250) on a random player and Deluge (1283233, four waves within 30 yd). At 0% she transforms with full health into the serpent: Poison Bolt Volley (1283313), Fatal Bite (1283327) on the tank and Fear (1313471) on a random non-tank. |

## Known stops and their fixes

The first full runs stopped at the places below. Each is fixed in the plan data; the migration that carries the fix is
named.

- **Leg 1 ramp and deck packs (steps 51-54).** From the lower floor every hop to the deck packs ended on the ledge
  at -13602.1 2681.1 -45.2, because the pack is not reachable from that floor. Fixed by nine via rows up the start-area
  ramp (leg 1 seq 29-37) and one swim via on the near edge of the group 25 island (seq 41):
  `2026_12_20_12_tortoisebots_plan_the_drowned_city_route_fold.sql`.
- **Step 65, the Undying Offerings (group 27).** The three Offerings (263899) stand on a platform the navmesh does not
  reach, so a plain pull walked the party to the west seam of the ramp and the priest fell 36 yd. The first fix pulled
  them from a stand on the ramp walkway (leg 1 seq 44), but the Offerings are passive and out of sight from the ramp, so
  that stand pull paused the run at step 66 and then left it stuck fighting at step 67. The final fix bypasses them:
  leg 1 seq 45 is now a move back along the ramp point and the Offerings are no longer a pull. They still come down
  as an add of the next group (258849) and die there:
  `2026_12_20_18_tortoisebots_plan_the_drowned_city_bypass_group27.sql`.
- **Step 139, group 13 at the shaft.** The pack of 263229 (two units) stood where a straight slope from the ledge
  stalled at -13328.2 2925.3. The plan now keeps the party on the lower floor: a stand at the shaft bottom (leg 3 seq
  22, -13331.5 2901.0 -31.818) and a no-walk stand pull shot from it (seq 23); the party never climbs the shaft:
  `2026_12_20_15_tortoisebots_plan_the_drowned_city_leg3_lower_stand.sql`. The proof run passed this step with no pause.
- **Tank needs a bow or gun in slot 17.** Step 140 (leg 3 seq 23, group 13) is the one stand pull on the route, and the
  tank shoots it, so it needs a bow or gun in slot 17 and ammunition. In earlier runs the bot swapped the bow for a weapon
  with no ammunition; it no longer does that by itself, and the run puts a weapon he can shoot back on from his bags
  before a stand pull. If a run still pauses with "the tank has no ranged opener", put the bow back
  (`.tb equip <tank> <bow item> replace`), check the tank has ammunition, and resume with `.tb run resume <tank>`.
- **The review fixes.** Zin'aka (263742, in no combat log) is out of the route, the two off-mesh packs 268462 and
  258804 are dropped, and Captain Dreadrise is fought right after the south pack:
  `2026_12_20_01_tortoisebots_plan_the_drowned_city_review.sql`.

## Proof

- **Full run 3 (level 40):** reached the plan's end with 0 deaths and 0 wipes.
- **Full run 4 (2026-12-20, level 60, the proof):** level 60 with gearup 60 for all five. The run used the
  committed plan with no live edits, reached the plan's end with all five plan bosses dead,
  and had 0 wipes, 1 pause (step 140, no ranged opener) and one member death (a setup drowning, not a fight). It needed two small GameMaster helps: step 4, where a member was moved off the instance
  map at the start, and step 140, where autogear had swapped the tank's bow out (see the known stops).
- **Segment `tdcseg60-1220-1117` (2026-12-20):** a level-60 party from step 60 to Var'Taka on the final route with the
  step-66 bypass: 0 pauses, 0 wipes, 0 deaths and no help. Var'Taka and her two Priestesses died in the fight at step
  72 (a second start from step 72, because the first was stopped before the boss by its own `until` step). The
  Offerings were killed as an add of the step-67 group, after the bypass.

## Known limits

- **Level.** The core sets the bosses at levels 37-40 (`sql/custom/world/2026_11_19_67_world_forever_the_drowned_city_live.sql`,
  lines 88-93). Full run 3 ran the plan at level 40 and full run 4 at level 60.
- **Boss timers are inferred.** Every ability timer in the boss data rows comes from the instance script.
- **The Primeval Elemental has no step.** It is an optional event boss; the run does not fight it.
- **An unreachable engaged unit can stall a fight.** A unit under water or on an unreachable platform that is engaged
  keeps a fight open; the run pauses with "a fight lasted more than 180 s". Kill or release the unit, then
  `.tb run resume <leader>`.
- **A boss the run cannot reach is waived, not killed.** `.tb run status <leader>` names a waived boss; do not read the
  end note as a kill.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
