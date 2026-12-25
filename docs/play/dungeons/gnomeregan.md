---
id: play-dungeons-gnomeregan
title: Gnomeregan Guide
category: play
summary: The proven Gnomeregan route for the run leader, with its five legs, 79 pulls and four bosses, the level-34 full-run proof, its keys and its limits.
tags: [guide, dungeon, gnomeregan, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: gnomeregan
map: 90
dungeon: Gnomeregan
order: 1
reference_order: 10
level: 34
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 180 of 180 steps, 79 of 79 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The proven route, 79 pulls, four bosses and the level-34 proof's limits."
guide_blurb: "the five legs, 79 pulls and four bosses, proven at level 34"
---

# Gnomeregan Guide

**PROOF:** passed once, on 23 December 2026, at level 34 on core 0.1.44: all 180 steps, all 79 pulls and all four bosses,
with no deaths, no wipes, no pauses and no help, in 64 minutes.

Gnomeregan is a five-man instance on map 90. The `gnomeregan` plan is proven end to end: a full self-driven run on
core 0.1.44 finished all 180 steps and all 79 pulls, with 0 deaths, 0 wipes, 0 pauses and 0 helps, in 64 minutes.

- **Recommended level:** 34 (29-38 range). The proof ran a level-34 party.
- **Party:** one tank, one healer and three damage dealers, all host bots.
- **Plan:** `gnomeregan` (5 legs, 182 steps, 79 pulls; the proof ran the earlier 180-step rows).

## Before you start

The run leader is a GameMaster tool. Bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> gnomeregan
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan clicks The Final Chamber door (142207) open and waits
for it just before the last room's pulls; otherwise it has 95 moves, 79 pulls, 4 boss steps, one `rest` before the
wall's packs and one `wait_clear` mid-route.

## The route

The plan is five legs, one per boss plus the long route to the last one, and the run plays them in order. Steps and
pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `viscous_fallout` | 39 | 24 | The entrance tunnels and the first caves, down to Viscous Fallout. |
| 1 | `electrocutioner_6000` | 45 | 28 | The lower tunnels and ramps to Electrocutioner 6000. |
| 2 | `crowd_pummeler_9-60` | 38 | 6 | The passage on to Crowd Pummeler 9-60. |
| 3 | `thermaplugg_route` | 52 | 17 | The long route down: the two side packs below the wall's stand, the Mobile Alert System 7849 pull, the wall's packs, the packs at the ramp foot and the balcony packs. |
| 4 | `mekgineer_thermaplugg` | 8 | 4 | The Final Chamber door click and wait, the last room's four pulls, and Mekgineer Thermaplugg. |

The route works downward from the instance entrance and clears the trash between the entrance and each boss. Legs 0
and 1 carry most of the pulls; leg 2 is mostly walking, with six pulls. Leg 3 is the one to watch: it first pulls
the two side packs below the wall's stand, then the Mobile Alert System 7849 alone, rests the party to full, and makes
the wall's and the ramp's packs stand pulls. Past the ramp foot it clears the balcony packs, and leg 4 starts east of
them and drops to the final room.

## Bosses

Four boss steps ship. No per-boss tactic rows exist for this map: a boss step gives the party the target, and the
fight itself is the party's ordinary class AI. The plan's kill-first list is separate: damage dealers switch to a
listed trash unit when it joins a pull.

| Boss | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Viscous Fallout (7079) | 0 | The run clears 24 pulls, then pulls him as a boss step; the tank holds him and the party assists. | Toxic Volley is a poison area attack centred on him (45 yd), first 5-8 seconds into the fight and then every 11-14 seconds. Nothing scripts a cleanse; a poison dispel is only what the class AI casts. |
| Electrocutioner 6000 (6235) | 1 | The run clears 28 pulls on the way and pulls him as a boss step. | Megavolt is a 30-yard cone with a cast time, every 14.5-27.4 seconds. Shock hits a random attacker every 10-27 seconds, and Chain Bolt is a cast-time spell that cannot be kicked. Watch the healer's mana. |
| Crowd Pummeler 9-60 (6229) | 2 | The run walks the passage and pulls him as a boss step. | Crowd Pummel is a 10-yard knockback that interrupts casts, every 17.2-33.4 seconds; Trample and Arcing Smash add area melee damage. Casters lose casts to the knockback. |
| Mekgineer Thermaplugg (7800) | 4 | The run clicks The Final Chamber door (142207) open before the room's pulls, clears the four pulls and pulls him as a boss step. The fight is class AI; the Walking Bombs are ordinary targets. | Knock Away throws the tank every 17-20 seconds, and below 50 percent a 10-yard knock-away lands every 12 seconds instead. He activates the room's bomb faces, and each active face spawns a Walking Bomb (7915) that follows him and explodes; no row kills or avoids them, so keep an eye on the adds. |

## Known limits

- **No boss scripts for this map.** Interrupts, add control, dispels and movement come from the general class AI.
  The two Gnomeregan trash interrupt rows (the Irradiated Pillager's Radiation Bolt and the Holdout Medic's Heal) need
  `AiPlayerbot.DungeonRunInterruptOrder = 1`; it was off in the run of 10 December (on by default since 1.0), so a kick is then only
  the class AI's own.
- **The land mines are the real hazard.** A Dark Iron Agent summons a Dark Iron Land Mine (8035) at its feet; it arms
  for about 11 seconds, then blows up on anyone within 10 yards. Every bot but a tank in combat steps out of its
  ring; the tank waits until the walk out fits in the arming time left (about 2.5 seconds at normal run speed), then
  steps out before the mine can fire, dragging its target with it.
- **A fleeing straggler can pull the tank off the stand.** The tank death of the run of 10 December at step 155 came after an Agent
  fled at 6 percent health. If a low-health enemy runs, finish it before the next pull; a stand pull does not pause
  the run for it.
- **Automatic crowd control was off on 10 December** (`AiPlayerbot.DungeonRunAutoCc = 0`). The run placed no automatic
  mark, so the plan's crowd-control priority list was not used.
- **The stand-before-pull search was off** (`AiPlayerbot.DungeonRunStandPullPreCc = 0`). The approach row of a stand
  pull walks to the plan's point instead of holding outside the pack's reach for pre-pull crowd control.
- **The two side packs below pull group 7's stand are plain pulls (steps 151 and 153).** The stand cannot see them and
  on the newer core the run paused there, so the party now walks to each pack and pulls it. That stretch was tried twice
  on its own, with no death and no pause; the run on ForeverCore 0.1.44 is the first full run with the change.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk that is
  re-sent without motion and pauses a partial route as `stall:partial`.
- **Three deaths are not a wipe.** The run of 10 December lost the tank and the mage in one fight after a fleeing Agent and the
  rogue later to a Mechanized Guardian; the priest revived each, and the run carried on by itself.
- **If the run pauses,** read `.tb run status <leader>` for the step, fix the situation, or move past the step with
  `.tb run skip <leader>`. A pause is not a wipe: the run of 10 December had none.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 34 | 180 of 180 steps in 64 minutes, 79 of 79 pulls, all four bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. |
| Full run, 2026-12-10 | level 34 | Plan done end to end: 180 of 180 steps (last step 179), 79 of 79 pulls, 0 wipes, 0 pauses, 0 helps, no ASSERT, 4177 seconds (about 70 minutes); three member deaths, all revived by the priest. |

## The keys of the 10 December run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | Off, the shipped default: a stand pull's approach row does not hold outside the pack's reach for pre-pull crowd control. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
