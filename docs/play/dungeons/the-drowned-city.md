---
id: play-dungeons-the-drowned-city
title: The Drowned City Guide
category: play
summary: "The Drowned City route for the run leader on map 2970, with its levels (run at 40 and 60), five legs, 59 pull steps, five boss steps, the run keys, the route in plain words, the known stops and their fixes, and the full-run and segment results."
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
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 159 of 159 steps, 59 of 59 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
reference_bosses: "Zul'Alai (258905), Var'Taka (258924, with two Brinescale Priestess 260096 as first adds), Captain Dreadrise (260042), Deathless Marrow (260202), Min'loth the Serpent (260243)"
players_blurb: "The route, five legs, 59 pulls and five bosses at levels 40 and 60, the run keys, the known stops and their fixes."
guide_blurb: "the five legs, 59 pulls and five bosses, run to the end at levels 40 and 60"
---

# The Drowned City Guide

**PROOF:** passed once, on 23 December 2026, at level 40 on core 0.1.44: all 159 steps, all 59 pulls and all five bosses,
with no deaths, no wipes, no pauses and no help, in 75 minutes. The flooded quarter is left out.

The Drowned City is a Forever-only five-man dungeon on map 2970. The `the_drowned_city` plan has been run end to end
at two party levels: full run 3 at level 40 reached the plan's end with 0 deaths and 0 wipes, and full run 4 at level 60
reached the plan's end with every plan boss dead and 0 wipes. A later segment from step 60 to Var'Taka also passed.

- **Recommended level:** the dungeon's own band, 37-40. The core sets the bosses at levels 37-40
  (`sql/custom/world/2026_11_19_67_world_forever_the_drowned_city_live.sql`, lines 88-93). Run it at 40, the top of the
  band; level 60 is also tested.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The earlier runs had
  a protection warrior tank with a priest, a mage, a rogue and a hunter.
- **Plan:** `the_drowned_city` (5 legs, 160 steps: 96 moves, 59 pulls and 5 boss steps, with 209 unit rows).
- **The shaft pull is gone.** Step 133 at the shaft bottom is a walk point. The old group 13 pull needed the
  tank's bow or gun and ammunition (see the known stops).

## If you lead yourself

- Gather your four bots at the entrance before you go in. Wait until everyone is out of combat.
- Clear the entrance packs to **Zul'Alai**. Watch for Monstrous Slam, the slow from Rotted Strike and Undying Oath at 35%.
- Take the ramp from the lower floor and go around through the shallows to the north packs. Give the healer time to drink
  on dry ground. Fight **Var'Taka** with her two Brinescale Priestesses. Watch for Cleave and Harpoon.
- Clear the south pack, then fight **Captain Dreadrise** before going north past his adds. Watch for Waterbolt Volley and
  Embrine.
- Follow the lower floor along the bottom of the shaft to **Deathless Marrow**. Watch for Bloodbolt and Poisoned Blood.
  Blood Rite raises more enemies until she dies.
- Rest before **Min'loth the Serpent**. Watch for Drench and Deluge. She changes into a serpent at full health, then uses
  Poison Bolt Volley, Fatal Bite and Fear. Lead the bots along this route yourself. Leave out the flooded quarter.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start the_drowned_city`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> the_drowned_city
```

**Entrance.** The dungeon is map 2970. The plan's first step is the route point at the entrance
(-13282.270 2243.870 -51.020) and the run starts there; teleport the party to it for a run from step 0
(`.tb tele party <LeadBot> 2970 -13282.3 2243.9 -49.5`). The plan has no door, object, loot or event rows and needs no
player key.

**Run keys.** Nothing to set. The earlier runs had `AiPlayerbot.DungeonRunStallGuards = 1` and
`AiPlayerbot.DungeonRunAutoCc = 0` (both what a five-man run does without a line since 1.0), `AiPlayerbot.DungeonRunStandPullPreCc = 0` and
`AiPlayerbot.DungeonRunMaxMinutes = 240` (the default is `720` now). `AiPlayerbot.DungeonSelfClear` must be on
(default `1`).

**Supplies.** The earlier runs gave the casters and the hunter drink (Moonberry Juice at level 40, water at level 60) and the
tank and the hunter 200 arrows or more. Keep 12 free slots for ordinary loot per bot. The run clears spare junk
first and refuses if that still leaves too few.

## The route

The plan is five legs, one per boss, and the run plays them in order. Steps and pulls are the plan's own rows.
The flooded quarter is left out.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `zul_alai` | 21 | 9 | The entrance, pull groups 0-4 and Zul'Alai. |
| 1 | `var_taka` | 45 | 24 | The lower-floor packs, the start-area ramp, the north packs and Var'Taka. |
| 2 | `captain_dreadrise` | 45 | 13 | The lower stand, the south pack, Captain Dreadrise, then the east and north packs. |
| 3 | `deathless_marrow` | 29 | 13 | The lower-floor packs, the walk along the shaft bottom and Deathless Marrow. |
| 4 | `minloth_the_serpent` | 20 | 0 | Nineteen moves to Min'loth the Serpent, no pulls. |

Leg 0 opens with three moves and pulls group 0 (258818) at its fourth step, then clears groups 1-4 (packs of 258897
and 258818) before the Zul'Alai boss step at seq 20. Leg 1 starts at the ramp (-13322.580 2479.200 2.760), climbs the
start-area ramp with its via rows (seq 29-38) and pulls the north packs, group 30 first, on
the way to Var'Taka at seq 44. The walk from the ramp to the north packs goes about 580 yd round through shallow water
and the lower floor. Leg 2 puts Captain Dreadrise right after the south pack at seq 39 so the party
does not walk north past his adds. Leg 3 starts on the lower floor (-13109.760 2748.960 -33.090), walks along the shaft
bottom and ends at Deathless Marrow at seq 28. Leg 4 has 19 moves and the Min'loth boss step at seq 19.

## The bosses

Five boss steps ship, one per plan boss. The plan's `cc_priority`, `cc_always` and `kill_first` lists are empty: the
tank picks each boss up and the party fights it with its ordinary class AI. The instance script has a sixth boss,
the Primeval Elemental (263886), which is an optional event boss; the plan has no step for it. Timers in the boss data
rows are inferred from the instance script, not from a sniff or combat log.

| Boss | Leg / step | What to watch |
| :--- | :---: | :--- |
| Zul'Alai (258905) | 0 / seq 20 | Monstrous Slam (1282504, around him) and Rotted Strike (1282519, around him, slows everyone within 10 yd; magic-dispellable). At 35% he casts Undying Oath (1282511). |
| Var'Taka (258924) | 1 / seq 44 | Cleaves the tank and Harpoons (1282615) a random non-tank standing 8 yd or more away. Her two Brinescale Priestesses (260096) join the fight. |
| Captain Dreadrise (260042) | 2 / seq 40 | Waterbolt Volley (1282860, everyone) and Embrine (1282842, a random non-tank). |
| Deathless Marrow (260202) | 3 / seq 28 | Bloodbolt (1283034, everyone), Poisoned Blood (1283027) and Blood Rite (1283033), which raises Deathless Watchers, Guardians and Sorcerers, up to nine in a fight; they despawn when she dies. A Watcher, Guardian and Sorcerer also stand beside her from the start. |
| Min'loth the Serpent (260243) | 4 / seq 19 | Naga form: Drench (1283250) on a random player and Deluge (1283233, four waves within 30 yd). At 0% she transforms with full health into the serpent: Poison Bolt Volley (1283313), Fatal Bite (1283327) on the tank and Fear (1313471) on a random non-tank. |

## Known stops and their fixes

The first full runs stopped at the places below. Each is fixed in the plan data; the migration that carries the fix is
named.

- **The flooded quarter.** On core 0.1.43 its eighteen creatures stand deep under water. The run set two of the pulls
  aside, and the swim to the others left the party in the water, from where the walk back was refused. The five pulls,
  the swim step and the deck landing are out of the plan; the old Offerings stand stays as two walk points:
  `2026_12_23_01_tortoisebots_plan_the_drowned_city_dry_route.sql`.
- **Step 50, out of the pool.** The two creatures of pull group 19 are fought on a pool's surface, and the walk out is
  deep water. That row carries the swim flag again (`2026_12_23_36_tortoisebots_plan_the_drowned_city_pool_swim.sql`);
  it has not been played with the flag yet.
- **The leg 2 pull of 259987.** A new lower stand at step 103 gives the tank a ranged pull from the party's floor.
  The pull at step 104 waits or pauses if the tank has no shot
  (`2026_12_28_01_tortoisebots_plan_the_drowned_city_lower_stand.sql`).
- **Step 132, the old group 13 pull at the shaft.** The pack of 263229 (two units) stood where a straight slope
  from the ledge stalled at -13328.2 2925.3. The fix kept the party on the lower floor, with a stand at the shaft bottom
  (leg 3 seq 22, -13331.5 2901.0 -31.818) and a no-walk stand pull shot from it (seq 23). The party never climbs the shaft:
  `2026_12_20_15_tortoisebots_plan_the_drowned_city_leg3_lower_stand.sql`. The run of 20 December passed this step with no pause.
- **The old shaft pull needed a bow or gun in slot 17.** Step 133 (leg 3 seq 23, group 13) was the one stand pull on
  the route. The tank needed a bow or gun in slot 17 and ammunition to shoot it. In earlier runs the bot swapped
  the bow for a weapon with no ammunition. The run now puts a ranged weapon the tank can shoot back on from its bags
  before a stand pull. If a run still pauses with "the tank has no ranged opener", put the bow back
  (`.tb equip <tank> <bow item> replace`), check the tank has ammunition, and resume with `.tb run resume <tank>`.
- **The review fixes.** Zin'aka (263742, in no combat log) is out of the route, the two off-mesh packs 268462 and
  258804 are dropped, and Captain Dreadrise is fought right after the south pack:
  `2026_12_20_01_tortoisebots_plan_the_drowned_city_review.sql`.

### Lower stand verification

On 28 December, both pull approaches ended at `(-13065.30, 2666.94, 0.32)` with the party near z -31.
The samples show the tank out of combat and at full health during both climbs. The stored partial path to the
pack, at leg 2 seq 37 before the change, follows the same climb and ends at the same point.
The pull approach can walk to the enemy's position when the tank has no shot. The breath move goes straight
up at the tank's current x and y. The samples have no action name, cast, liquid or breath readings.
They show no breath emergency, and whether the core reports air at z -31 still needs a live read.

The run sent a second pull after the first rescue. That pull also climbed and started no fight.
The ordinary trash pull moved on when its two tries were spent. The lower stand uses the existing
rule that keeps that enemy owed if the pull fails.

The 28 December full run finished all 160 steps without a death and killed 259987 from the lower stand at step 104.

Replay steps 100–107. Step 103 should reach the stand near z -29.4 and step 104 should draw and kill
259987 on the party's floor. The tank should pass neither recorded ascent point and need no rescue.
Check the liquid level, underwater status and breath timer on the approach and at the stand. If a bot
needs air, record the rise, refill and swim back to the group. Confirm that a failed opening is retried
or pauses with the enemy still owed before the run advances.

## Core 0.1.44

ForeverCore 0.1.44 removes the seven standing Drowned Spirits (263229). The plan no longer names them as pack units, and
the pull of group 13 at the shaft, which was two spirits only, is now a walk point. A spirit can still rise on a death
and attack by itself. These rows were played live on 0.1.44 in the full run of 2026-12-23.
Use the pinned ForeverCore 0.1.45.2 for this release.

## Proof

- **Proof run (2026-12-23, level 40, core 0.1.44):** 159 of 159 steps in 75 minutes, 59 of 59 pulls, all five bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps. The flooded quarter is left out.

The full runs 3 and 4 and the segment of 20 December below played the plan with the flooded quarter still in it, and their
step numbers are that plan's.

- **Segment on core 0.1.43 (2026-12-23, level 40):** steps 50 to 66 of the plan as it is now, four tries (two with
  group 30 first, lowest party health 62 and 66 %): no death, wipe, pause or help. Var'Taka's pack joined early in every
  try.
- **Full run 3 (level 40):** reached the plan's end with 0 deaths and 0 wipes.
- **Full run 4 (2026-12-20, level 60):** level 60 with gearup 60 for all five. The run used the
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
- **A waived boss gives no kill credit.** `.tb run status <leader>` names a waived boss; do not read the
  end note as a kill.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
