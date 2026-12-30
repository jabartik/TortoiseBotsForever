---
id: play-dungeons-razorfen-kraul
title: Razorfen Kraul Guide
category: play
summary: The proven Razorfen Kraul route for the run leader, with its nine legs, six bosses, the level-30 full-run proof, its keys and its limits.
tags: [guide, dungeon, razorfen-kraul, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: razorfen_kraul
map: 47
dungeon: Razorfen Kraul
order: 5
reference_order: 17
level: 30
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 486 of 486 steps, 108 of 108 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The proven route, six bosses and the level-30 proof's limits."
guide_blurb: "the nine legs, 124 pulls and six bosses, proven at level 30"
---

# Razorfen Kraul Guide

**PROOF:** passed once, on 23 December 2026, at level 30 on core 0.1.44: all 486 steps, all 108 pulls and all six bosses,
with no deaths, no wipes, no pauses and no help, in 101 minutes.

Razorfen Kraul is a five-man instance on map 47. An earlier version of the `razorfen_kraul` plan has been run end to end:
a full self-driven run on core 0.1.44 finished all 486 steps and all 108 pulls, killed every one of the six boss
entries in plan order, and ended with 0 deaths, 0 wipes, 0 pauses and 0 helps, in 101 minutes.

- **Recommended level:** 30 (25-35 range, the band the plan's own LFG row uses). The proof ran a level-30 party.
- **Party:** one tank, one healer and three damage dealers, all host bots.
- **Plan:** `razorfen_kraul` (9 legs, 536 steps, 124 pulls).

Every row of the plan is a walk, a rest, a pull or a boss: the route carries no door, loot, object or gossip step, and
nothing has to be handed to the party.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Clear the entrance hall and pull the terrace packs from the top of the ramp. Give the healer time to fill up before
  **Roogug**. Kill his escort first.
- Go down the ramp and around the lower floor to **Aggem Thorncurse**. Let the healer drink after the long line of packs.
  Go up to **Death Speaker Jargba**. Kill his adds first and interrupt his casts if you can.
- Cross the terrace to the north floor for **Overlord Ramtusk**. Let the healer drink between those packs and kill the add
  that comes with him before the boss.
- Walk around to the pen floor. Pull its packed groups one at a time before fighting **Agathelos the Raging**.
- Clear the den east of the pens, then walk back down to the lower pit. Take the long way back up across the pens to
  **Charlga Razorflank** and finish her add first. Lead the bots around between floors. They won't pick the route themselves.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start razorfen_kraul`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> razorfen_kraul
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The party starts at the instance's entrance ramp
(1954.5 1582.3 82.6) and walks down into the first hall.

## The route

The plan is nine legs, one area each, and the run plays them in order. Steps and pulls are the plan's own rows.

| Legs | Area | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | The first hall and terrace | 99 | 36 | The entrance ramp's hall and its packs, the terrace packs pulled from the ramp's top, the terrace walk across the gap on exact hops with the packs beyond it, the mound pulled from the east, then Roogug (6168) with his escort. |
| 1 | The lower floor | 47 | 20 | Down the ramp and round the lower floor under the terrace, then Aggem Thorncurse (4424). |
| 2 | Death Speaker Jargba's room | 20 | 8 | The way up into Jargba's room; Death Speaker Jargba (4428) with 4515 and 4523 killed first. |
| 3 | Overlord Ramtusk's floor | 45 | 12 | Back across the terrace to the north floor; Overlord Ramtusk (4420) with 4438 killed first. Both Sages share a separate pull from a spot with a clear line of sight. |
| 4 | The way round to the pens | 128 | 6 | The walkable way round from Ramtusk to the pen floor (118 walk points) and the packs on it. |
| 5 | The pens and Agathelos | 26 | 10 | The pen floor's packs, then Agathelos the Raging (4422). |
| 6 | The den | 17 | 6 | The den east of the pens and its packs. |
| 7 | The lower pit | 77 | 22 | The walk back and down to the lower pit and its packs of Agam'ar (4511) and Raging Agam'ar (4514). |
| 8 | The way up and Charlga Razorflank | 77 | 4 | Back up to the top floor and across the pen floor, then Charlga Razorflank (4421) with 4517 killed first. |

The route is one continuous clear, but most of it is walking. Legs 4, 7
and 8 are the long way round, because the plan's own rows note that this world has no ledge route between
those floors; the run took 101 minutes in all.

## Bosses

Six boss steps ship, and the proof run killed all six. No Razorfen Kraul boss carries a row on the
[boss tactics](../boss-tactics.md) page, so each fight is the party's ordinary class AI: the tank holds, the
healer heals, and a kick is only what a class AI casts. What the plan does add is the escort each boss is
pulled with.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Roogug (6168) | 0 | Pulled with its escort; the plan kills 4516 and 4442 first. | The two escort units; no tactic row, so the fight is class AI. |
| Aggem Thorncurse (4424) | 1 | A plain boss step; the floor's packs are pulled before it. | Nothing scripts the fight; watch the healer's mana over the long trash run before it. |
| Death Speaker Jargba (4428) | 2 | Pulled with 4515 and 4523, which the plan kills first. | A caster boss with no interrupt row: a kick is only what a class AI casts. |
| Overlord Ramtusk (4420) | 3 | Pulled with 4438 first. | The adds; the boss's own damage is the party's AI to handle. |
| Agathelos the Raging (4422) | 5 | A plain boss step at the end of the pen floor's packs. | The pen floor's packs are dense; the run pulls them one at a time. |
| Charlga Razorflank (4421) | 8 | Pulled with 4517 first; it is the plan's last step. | The last fight: the run ends when she dies, so a member left dead afterwards stays dead. |

## Rows for core 0.1.44

The rows walk the way as it is played and cross gaps by direct steps. The leg 0 terrace walk crosses the gap on a chain of exact hops, pulls the packs on the far side and crosses back. The full run of 23 December played the earlier rows. Step numbers in the older runs on this page are those of the earlier rows.

## Known limits

- **Most of the time goes to walking.** Legs 4, 7 and 8 are long detours round the floors this world does not
  link directly, and the run of 10 December took 115 minutes. Do not read the step count as a short run.
- **The one pause was a pull that would not come.** At step 148 (leg 4) a pack unit spawned 1.9 yards from its
  pack's centre stood 51.5 yards out and did not close within 60 seconds; the run paused and named it.
  `.tb run resume <leader>` carried the run on without moving the party. A paused step names the unit: pull it
  yourself and resume, or move past the step with `.tb run skip <leader>`.
- **Members die to a pack's own joins.** The run of 10 December lost four members: two at step 9 and one at step 27 to the
  terrace's Agam'ar (4511) and Raging Agam'ar (4514) packs, and one at step 256 to a Quilguard Champion (4623).
  The run raised each by teleporting the released member next to the lead bot; the party is not left scattered.
- **Automatic crowd control was off on 10 December** (`AiPlayerbot.DungeonRunAutoCc = 0`), so the plan's own
  `cc_priority` and `cc_always` entry lists placed nothing.
- **The stand-before-pull search is not in this build.** `AiPlayerbot.DungeonRunStandPullPreCc` has no effect,
  so its value in that run (`0`) changes nothing.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk
  that is re-sent without motion and pauses a partial route as `stall:partial`.
- **The plan row still says `draft`.** The proof run is recorded on the [dungeon reference](../dungeon-reference.md)
  page; the plan's own `comment` column changes only when the plan is exported again.
- **If the run pauses,** read `.tb run status <leader>` for the step, fix the situation, or move past the step
  with `.tb run skip <leader>`. A pause is not a wipe: the proof run of 23 December had none.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 30 | 486 of 486 steps in 101 minutes, 108 of 108 pulls, all six bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. |
| Full run, 2026-12-10 | level 30 | Plan done end to end: 449 of 449 steps, 0 wipes, 1 pause and 1 help (step 148's 4623), four member deaths revived by the run, no ASSERT; 6895 seconds (about 115 minutes). |

The run's own minute cap was raised for the run of 10 December (205 instead of the default 180) so the cap could not end a
run before the run's own limit; the run finished well inside both.

## The keys of the 10 December run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | The setting has no effect in this build. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On: names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `205` | That run's time cap. The default is `720` since 1.0, so there is nothing to set. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the
whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
