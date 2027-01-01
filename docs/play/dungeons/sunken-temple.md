---
id: play-dungeons-sunken-temple
title: Sunken Temple Guide
category: play
summary: "The Sunken Temple route for the run leader, with its eight legs, 102 pull groups, six boss steps, the Jammal'an room and Hakkar patroller holds, the Eranikus sweep, the earlier level-54 full run, its keys, its known spots and its limits."
tags: [guide, dungeon, sunken-temple, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: sunken_temple
map: 109
dungeon: Sunken Temple
order: 3
reference_order: 26
level: 54
proof: "full run"
proof_date: "2026-12-23"
proof_note: "earlier route on core 0.1.44: 4357 of 4357 steps, 101 of 101 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, its eight legs, 102 pulls, six bosses, the Jammal'an room and the Eranikus sweep, and the earlier level-54 run's limits."
guide_blurb: "the eight legs, 102 pull groups and six bosses, with proof from an earlier route at level 54"
reference_bosses: >-
  Atal'alarion (8580, statue event), Jammal'an the Prophet (5710), Weaver (5720), Dreamscythe (5721), Morphaz (5719),
  Shade of Eranikus (5709)
---

# Sunken Temple Guide

**PROOF:** passed once, on 23 December 2026, at level 54 on core 0.1.44: all 4357 steps, all 101 pulls and all six
bosses, with no deaths, no wipes, no pauses and no help, in 452 minutes. The full run used the earlier 4357-step, 101-pull route.

The proof keeps the step and pull numbers of the runs it describes.

Sunken Temple is a five-man dungeon of map 109. The earlier 4357-step, 101-pull route has been run end to end: a full
self-driven run finished all 4357 steps and all 101 pull groups, with every boss dead, 0 wipes, 0 pauses, 0 helps and
0 assertions. Nobody died, the tank included (the Shade of Eranikus was killed without a death).

- **Recommended level:** 54 (the proof ran a level-54 party).
- **Party:** one tank, one healer and three damage dealers, all host bots. The proof ran a warrior tank, a priest, a
  mage, a rogue and a second mage.
- **Time:** plan on about seven and a half hours: the run on 0.1.44 took 452 minutes, inside the default time cap of 720.
- **Hunter:** the run on 0.1.44 had a marksmanship hunter and finished clean. In an earlier run on 0.1.43 a hunter's pet
  pulled an extra pack; if that happens, keep the pet passive or bring another damage dealer.
- **Plan:** `sunken_temple` (8 legs, 4464 steps, 102 pull groups).
- **Group 7 (leg 2).** The pack of 5259, 8318 and 5267 at -575.6 187.5 -69.4 stands on the middle floor at z -69.4.
  The route pulls it from leg 2 seq 97 (step 1389), where the party walks on the same floor at z -69.3.
- **West stairs (leg 2).** After the west protectors the walk reaches the west stairs point -589.1 57.9 -67.3 on
  foot by the upper ring and west stairs; a pull at the stair point fights the one 8318 wanderer that waits there.
- **West and south stairs (leg 5).** Steps 4039–4056 follow the detour, then step 4057 reaches the old step 4039.

- **Potions:** the run hands them out itself. The priest drank about 90 mana potions, the mage and the hunter about
  70 to 80 each, and nobody needed a healing potion.
- **Settings:** nothing to switch on; the settings the run used are the defaults.
- **Watch:** the healer's mana. At step 2935 of the 23 December run (Jammal'an room, groups 2 and 3 together) it fell
  to 16 %; nobody died. The lowest health of the whole run was the priest's 29 % at the last step.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Near the courtyard, pull each walking Spawn of Hakkar as it comes around. Then take the nearby courtyard packs
  separately so a patrol doesn't join them.
- Click the six statues around the lower ring yourself. Go south, north, southwest, southeast, northwest, then
  northeast. Look for a green light at each statue before moving on. Fight Atal'alarion when he appears.
- Take the east and west protector packs one at a time. Wait for the *Jammal'an barrier* to open after all six
  protectors die. The bots won't work the statues for you.
- Pull the Deathwalker and mummy packs separately. Let the healer drink between them and interrupt Fear if you can.
  Then fight Jammal'an the Prophet with Ogom.
- Fight Weaver, Dreamscythe and Morphaz in that order. Before the Shade of Eranikus, check for respawned Nightmare
  dragonkin and clear them, or they can join the fight.
- Rest on the north side of the Shade's room. Get to full mana and have potions ready before you pull the Shade.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

### Player-led stair checks

On the lower route to (-372.7, 90.4, -172.8), the straight line between two walking-map corners passed about two
yards below connected floor around (-298.084, 125.925). A straight mesh check stopped at the wall edge where the leg
began. Half-yard steps along connected floor reached the far corner. This happens on the original walking map,
before the game adjusts corner heights. Dungeon walks skip corner smoothing.

On the route to (-507.4, 15.2, -90.8), the corners (-574.836, 120.91, -88.0834) and (-577.048, 113.619, -88.7585)
are the ends of a short connection marked on the walking map. The gap between them has no walking surface.
The first replay sample off the mesh was near (-575.113, 119.999, -88.168).
The replay checked the walking map. Game collision and final corner heights still need a live check.

- Follow can add up to 40 points along connected floor when a straight leg misses a hump or dip.
- Follow can cross a short marked connection in an allowed direction when both ends have floor and the way is clear.

In a live check, all four followers must reach the player on both stairs. Look for `follow-floor-points` on the
lower route and `follow-map-link` on the other. Verify that bots finish the crossing before stopping and still
refuse unsafe edges.

## Before you start

Bring the party into the instance near the first step (-398.033 93.817 -172.932). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start sunken_temple`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> sunken_temple
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key or player hand. It walks, pulls, rests,
clicks the six statues, waits for the Jammal'an barrier and runs every boss step itself.

## The route

The plan is eight legs, and the run plays them in order.

| Leg | Name | What it covers |
| :---: | :--- | :--- |
| 0 | `atalalarion` | The entrance walk, the ring of Spawn of Hakkar patrollers around groups 3 and 4, the pulls of the courtyard packs, and the Atal'alarion statue event. |
| 1 | `protectors_east` | The east protector packs, pulled one at a time from stands. |
| 2 | `protectors_west` | The west protector packs, pulled one at a time from stands. |
| 3 | `jammalan` | The Jammal'an room: the Atal'ai Deathwalker packs, groups 2 to 9, and Jammal'an the Prophet. |
| 4 | `weaver` | The Weaver's area and the Weaver. |
| 5 | `dreamscythe` | The Dreamscythe's area and the Dreamscythe. |
| 6 | `morphaz` | The Morphaz area and Morphaz. |
| 7 | `shade_of_eranikus` | The Nightmare dragonkin sweep, the rest north of the Shade, and the Shade of Eranikus. |

## Bosses and the events

The plan carries six boss steps, in this order. Each is a plain boss step: the party's ordinary class AI fights it.
The plan does not carry a per-boss tactic row for each one.

| Encounter | Leg | What the run does |
| :--- | :---: | :--- |
| Atal'alarion (8580) | 0 | Boss step after the six statue clicks. The run pauses if his summon is missing. |
| Jammal'an the Prophet (5710) | 3 | The Jammal'an room's boss step. Ogom (5711) is the step's add. |
| Weaver (5720) | 4 | The leg's boss step. |
| Dreamscythe (5721) | 5 | The leg's boss step. |
| Morphaz (5719) | 6 | The leg's boss step. |
| Shade of Eranikus (5709) | 7 | The leg's boss step, after the Nightmare dragonkin sweep and the rest. |

A waived boss gives no kill credit. `.tb run status <leader>` names it, so do not read the end note as
a kill. This proof reported every boss dead.

## The tricky parts

- **The Jammal'an room (leg 3).** The room holds the Atal'ai Deathwalkers, the High Priest and the mummified packs
  that stand next to each other. The plan pulls the packs from stands, so that a pack's neighbours do not join its
  fight. It rests to full before group 4 and before group 7. The Deathwalkers' Fear (Atal'ai Deathwalker 5271) is
  interrupted, so a feared tank does not run into the next pack.
- Bots leave the Deathwalker's Spirit alone and the run continues past it. With creature avoidance enabled, bots step out of its reach.
- **The Hakkar patroller wait (leg 0).** Two Spawn of Hakkar patrollers walk a long ring around groups 3 and 4. The
  plan pulls them from one point on that ring, as each walks by, before groups 3 and 4 are pulled. Left alone, one of
  them joins the group 3 fight and leashes off. The wait runs for two laps and then moves on.
- **The Eranikus sweep (leg 7).** The Shade's encounter zones in every living dragonkin of the Nightmare packs within
  300 yards of him, and those packs respawn. Before his pull, the run sweeps the ten pack spots, pulls
  each pack that has respawned, and rests to full 77 yards north of the Shade. Only then does it pull him.

## How to start a run

Start from a full party at level 54, with the tank bound to the lead bot. Check the status after the first few legs
with `.tb run status <leader>`. If the run pauses, read the status for the step and the reason, fix the situation and
retry with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the
run. A pause is not a wipe: the proof runs had none.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 54 | 4357 of 4357 steps and 101 of 101 pulls in 452 minutes, all six bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps, on the earlier route. |
| Full run, 2026-12-18 (started 2026-12-17) | level 54 | Plan done end to end, 4357 of 4357 steps, every boss dead, 0 wipes, 0 pauses, 0 helps, 0 assertions, the tank never died, 0 member deaths. |
| Full run, 2026-12-28 | level 54 | Completed the 4446-step route with 0 deaths, 0 wipes and one skip at step 4039. |

The 23 December run also pulled the leg 2 group 7 pack (101 pulls at the time). The current route has 102
pulls: it moves that pack's pull to its own floor at leg 2 seq 97 (step 1389) and adds a pull for the 8318 wanderer
on the west stairs.

## The keys the proof used

The table is of the 2026-12-18 run. All of these are the defaults now, so there is nothing to set.

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | On (the default since 1.0): a pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.

## Known limits

- **West and south stairs (leg 5).** The tank stopped at step 4038 to trace precision. The old step 4039 was
  41.7 yards away in a straight line. On that line, a floor near the tank's height disappears and the floor 4 yards out is over
  50 yards lower. The database has no door or other object within 15 yards. The core found a normal 928.7-yard walk
  and a 926.7-yard walk back. The other measured pairs from steps 4036–4038 to 4039–4042 also took over 928 yards.
  The run teleported the party after eight approach hops. The samples establish the drop along the line.
  The precise floor edge and the presence of a wall remain unverified.
- **Earlier routes.** The 4357-step route went directly from (-515.467, 149.333, -90.830) to
  (-589.070, 57.870, -67.330). Its full-run proof predates the stair points. The 28 December run also took
  a long route in the opposite direction at leg 3 step 2005 and reached the next point on foot.
- **Stairs detour check.** Steps 4039–4047 use tank positions from the east ring and stairs. The trace records
  the leg 5 boss dying before the tank passed its patrol lane. Steps 4048–4056 use points from the reconstructed
  core path. The two lower-floor stops at steps 4052 and 4053 use the nearest sampled points with at least 15 yards
  of clearance, at 646.5 and 735.7 yards along the path. The 89.2-yard walk between them passes spawn positions near
  the pack cleared in leg 2 and two wanderers. Three live walks of steps 4030–4064 remain to confirm that each leg
  completes on foot and the lower crossing draws no extra fights.
- **No member death.** Nobody died in either proof run, the tank included.
- **The Shade's first pull is the hard step.** The sweep and the rest before it are what keep his pull safe; a run that
  skips the sweep can meet respawned dragonkin during his fight.
- **Kill order is the party's own.** The plan carries no per-boss tactic rows for these bosses, so interrupts, add
  control and dispels come from the general class AI.
- **Automatic crowd control was off in the proof.** The run placed no automatic mark.
