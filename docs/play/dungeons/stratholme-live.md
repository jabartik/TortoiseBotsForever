---
id: play-dungeons-stratholme-live
title: Stratholme Live Guide
category: play
summary: The Stratholme live-side route for the run leader on map 329, with its level-60 party, three legs, 274 steps, 62 pulls, four boss steps (Timmy the Cruel, Archivist Galford, Balnazzar, Cannon Master Willey), the run keys, the route in plain words, the known stops and their fixes, the full-run proof and the rows changed since.
tags: [guide, dungeon, stratholme-live, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: stratholme_live
map: 329
dungeon: Stratholme (live side)
reference_name: Stratholme (live side)
order: 18
reference_order: 23
level: 60
proof: full run
proof_date: 2026-12-21
proof_note: "269/269, every boss dead, 0 wipes, 0 pauses, 0 fixes, 0 helps, one member death; rows changed since have no full run"
reference_bosses: "Timmy the Cruel (10808), Archivist Galford (10811), Balnazzar (10813), Cannon Master Willey (10997)"
players_blurb: "The route, three legs, 62 pulls and four boss steps at level 60, the run keys, the known stops and their fixes."
guide_blurb: "the three legs, 62 pulls and four boss steps, level 60"
---

# Stratholme Live Guide

Stratholme's live side is the Scarlet Crusade half of map 329. The `stratholme_live` plan has been run end to end:
full run 7 reached the plan's end (269 of 269 steps) with all four boss steps dead, 0 wipes, 0 pauses, 0 fixes and
0 helps; one party member died during the run. Rows changed after that run for core 0.1.43 have no full run yet
(see the rows for core 0.1.43 below).

- **Recommended level:** 60 (the level of the live run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander.
- **Plan:** `stratholme_live` (3 legs, 274 steps: 62 pull steps, 4 boss steps; 223 unit rows).

## Before you start

The run needs no key and no player hand. The run leader is a GameMaster tool: bring the party to the entrance,
bind the party to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stratholme_live
```

The plan's first step starts at the instance entrance (3392.800 -3364.400 143.000). Enter the instance before starting
and wait for the party to land.

**Run keys.** The proof run used these `aiplayerbot.conf` lines:

```text
AiPlayerbot.DungeonSelfClear = 1
AiPlayerbot.DungeonRunAutoCc = 0
AiPlayerbot.DungeonRunStallGuards = 1
AiPlayerbot.DungeonRunLosPull = 1
AiPlayerbot.DungeonRunMaxMinutes = 720
```

and these `tortoisebots.conf` lines:

```text
TortoiseBots.Run.PatrollerShotGate = 1
TortoiseBots.Run.StandPullShotLosAhead = 1
TortoiseBots.Run.StandPullBodyAfterLap = 1
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). `DungeonRunStallGuards`, `DungeonRunLosPull`,
`PatrollerShotGate`, `StandPullShotLosAhead` and `StandPullBodyAfterLap` were turned on for the proof;
`DungeonRunMaxMinutes = 720` is the run cap the proof used. `DungeonRunAutoCc` was set to `0` for the run.
Keep 12 free bag slots per member: a run refuses to start with fewer.

## The route

The plan is three legs. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `archivist_galford` | 230 | 56 | The street and Crimson camp packs, Timmy the Cruel, the hall behind him and Archivist Galford. |
| 1 | `dathrohan_balnazzar` | 2 | 0 | One move and the Balnazzar boss step. |
| 2 | `cannon_master_willey` | 42 | 6 | The ramp and courtyard packs, the Gallant pair and Cannon Master Willey. |

Leg 0 is the long leg: the street, road and Crimson camp are cleared pack by pack, with a rest before most pulls and
120 s waits where a waypoint patroller crosses a pull's way. The pull rows carry the exact stand, shot and way-clear
settings. After Timmy's row (leg 0 seq 157) the hall behind him is cleared pack by pack: the east mouth, the north trio by its
Conjuror, the hall pair at its north-east turn, the middle four, and the group 26 / west pair / hall-patroller sequence.
Group 29 follows, then the east trio of group 39, group 30, the rest of group 39 and groups 40 and 41, then
Archivist Galford at seq 229 and a rest before leg 1. Leg 1 walks to Dathrohan and fights
Balnazzar (leg 1 seq 1, entries 10812). Leg 2 descends the ramp, pulls the Gallant pair 10424 and 10425 at seq 21,
clears groups 0, 4, 3, 1 and 2 in that order, walks the approach path and fights Cannon Master Willey at seq 41.
The plan's `kill_first` is `10423,10421,10420,11032`; `cc_priority` is `10419,10425,10426,10422` and `cc_always`
is empty.

## The bosses

Four boss steps ship. Timmy the Cruel has no map spawn and is handled by the plan's waiver row.

| Boss | Leg / step | What the plan does |
| :--- | :---: | :--- |
| Timmy the Cruel (10808) | 0 / seq 157 | Summoned by the death of Crimson Guardsman 20054070 (row 142); the row waits 30 s and is waived when he is absent, and is pulled when he is alive at his spot. |
| Archivist Galford (10811) | 0 / seq 229 | Boss step after group 41; a full rest follows at the boss point before leg 1. |
| Balnazzar (10813) | 1 / seq 1 | Boss step after the leg 1 move, with entry 10812. |
| Cannon Master Willey (10997) | 2 / seq 41 | Boss step after the leg 2 approach path. |

## Committed migrations and known stops

The live runs stopped at the places below. Each fix is in a committed migration; a later migration may replace an
earlier row, so the newest file in name order wins.

- **The first live-edit chain** (`2026_12_13_05` through `2026_12_14_66`, then folded by
  `2026_12_19_06_tortoisebots_plan_stratholme_live_fold_chain.sql`): the hall's patrol pair and north trio order,
  the hall middle pair and west pair as plain pulls, the east-mouth floor seam move, the east skeleton plain pull,
  the patrol ghoul before group 2, and the post-boss hall east-mouth no-walk stand pull. The fold migration replaces
  the plan's step and unit rows with the post-chain rows.
- **Steps 238/239, the ramp pair** (`2026_12_20_06`): the Gallant 20054205 and its mate 10424/10425 were pulled with
  group 0 and drew group 4's Sorcerer; the pair got its own ramp stand pull. `2026_12_20_21_tortoisebots_plan_stratholme_live_strat_236_pair.sql`
  later made leg 2 seq 21 a plain pull on the Gallant lane's south end, which the full run proved.
- **Steps 166 and 207, the wipe spots** (`2026_12_20_22`): the middle formations are pulled before the north trio,
  and group 30 fights back at the 3543 -3070 rest point.
- **Step 180 and the hall patrollers** (`2026_12_20_19`, `2026_12_20_28`, `2026_12_21_05`,
  `2026_12_21_06`): the body-pull rows, the patroller 10419 first from S4, the move to the mid-S4/S5 stand, and the
  10418 pull on path 800540660 nodes 19-20. The final rows use stand pull + no-walk + fight-back + path clearance
  (flags 83894400, param 12) for the 10419 and 10418 pulls.
- **Full run 3 fixes** (`2026_12_21_02`): group 30 is a plain stand pull again, and a rest row follows the Archivist Galford boss row so the party is full before the Crimson Monks.
- **Full run 6b fixes** (`2026_12_21_08`): the patroller 10405 pull moves to the 3537 -3337 stand at step 58, a
  rest row at seq 168 precedes the middle-formation pull, and group 26 is pulled first at seq 187.

- **Rows for core 0.1.43** (`2026_12_23_09`), tried in segments, not in a full run:
  - *The hall behind Timmy (seq 165-178).* Passed three tries of three with 5 healing potions each, 5 mana potions for
    each mana user and a wait of 20 s, made by hand, before the run start. Three tries without that setup failed (a
    pause, a wipe, and 3 deaths with a pause). The wait only picks where the hall pair is on its lap when the party
    arrives, so a run that arrives at another moment can still meet the pair badly. Seq 184, now a wait, was not part
    of those tries.
  - *Groups 30 and 39 (seq 212-230).* Passed two tries of two with the same potions and wait; in one the healer's mana
    ran to almost nothing in three fights.
  - *Seq 120* is now a plain pull, because its stand cannot see the skeleton. Not tried.
  - These tries ran with `PatrollerShotGate` and `StandPullShotLosAhead` off, `StandPullBodyAfterLap` and
    `StandPullAdoptArrival` on, `StandHoldRecallSec = 6` and `RepullSharedSpawns` on. It replaces the middle-formation
    order of the bullet above.

## Proof

- **Full run 7 (2026-12-21, level 60):** reached the plan's end, 269 of 269 steps, every boss dead, 0 wipes,
  0 pauses, 0 fixes, 0 helps; one member died. It ran on the committed plan with no live edits.
- **Earlier full runs:** full run 1 reached step 236 and paused; full run 3 reached the plan end with every boss dead
  and supplied the group 30 and post-boss rest fixes; full runs 4b and 6b supplied the patroller and rest fixes named
  above.

## Known limits

- **Timmy the Cruel is a summoned boss.** He has no map spawn; if the Crimson Guardsman 20054070 dies without summoning
  him, the 30 s row is waived rather than killing him.
- **Patroller timing can recur.** Stand pulls wait up to 120 s (some earlier rows 152-228 s) for a waypoint patroller;
  if a patroller the plan expects does not come into shot, the run pauses with the step named. `.tb run resume
  <leader>` retries the step.
- **The proof needs the navmesh and the stand-pull knobs.** The body-pull and no-walk stand pulls depend on the
  stand's shot and way clearance; the proof used `PatrollerShotGate`, `StandPullShotLosAhead` and
  `StandPullBodyAfterLap` on. The rows for core 0.1.43 were tried with the first two off.
- **The stand-before-pull search is not wired.** `AiPlayerbot.DungeonRunStandPullPreCc` is not read by this build;
  the plan's authored stand pulls are rows, not this search.
- **Automatic crowd control was off in the proof** (`AiPlayerbot.DungeonRunAutoCc = 0`).
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
