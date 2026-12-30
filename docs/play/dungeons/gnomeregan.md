---
id: play-dungeons-gnomeregan
title: Gnomeregan Guide
category: play
summary: The 81-pull Gnomeregan route, the level-34 full-run proof, the run settings and known limits.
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
proof_note: "earlier route on core 0.1.44: 180 of 180 steps, 79 of 79 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The 81-pull route, its four bosses and what the earlier level-34 run proved."
guide_blurb: "five legs, 81 pulls and four bosses, with proof from an earlier route"
---

# Gnomeregan Guide

**PROOF:** passed once, on 23 December 2026, at level 34 on core 0.1.44: all 180 steps, all 79 pulls and all four bosses,
with no deaths, no wipes, no pauses and no help, in 64 minutes.

Gnomeregan is a five-man instance on map 90. The full run on core 0.1.44 used the earlier 180-step route.

- **Recommended level:** 34 (bot dungeon finder range 24-34). The proof ran a level-34 party.
- **Party:** one tank, one healer and three damage dealers, all host bots.
- **Plan:** `gnomeregan` (5 legs, 184 steps, 81 pulls).

The proof keeps the step and pull numbers of the runs it describes.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Follow the tunnels and caves to **Viscous Fallout**. Watch for Toxic Volley and clear the poison if you can.
- Take the two patrols in the lower tunnels and ramps separately. Fight **Electrocutioner 6000**. Stay out of his Megavolt
  cone and watch the healer's mana.
- Follow the passage to **Crowd Pummeler 9-60**. Casters should stand back from Crowd Pummel, which knocks back and
  interrupts anyone close.
- On the descent, take the two side packs below the wall separately, then pull the Mobile Alert System by itself.
  Let the healer fill up before the wall. Pull the wall and ramp packs back one at a time and finish each pack before moving.
- Clear the balcony packs and go down to the final room. Click the **Final Chamber door** yourself. The bots won't open
  it on their own. Clear the pack beyond it, then fight **Mekgineer Thermaplugg**. Watch for Walking Bombs and knockbacks.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

Bring the party into the instance near the first step (-350.933 13.867 -152.070).
A player who leads the party can start the run too: bring the party into the instance and type `.bot run start gnomeregan`. The party needs a bot that can tank. In game chat:

```text
.bot run start gnomeregan
```

GameMasters can also bind a bot party to its tank and start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> gnomeregan
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan clicks The Final Chamber door (142207) open and waits
for it before the fourth pull of the last leg. The other steps are 95 moves, 81 pulls, 4 boss steps, one `rest` before the
wall's packs and one `wait_clear` mid-route.

## The route

The plan is five legs, one per boss plus the long route to the last one, and the run plays them in order. Steps and
pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `viscous_fallout` | 39 | 24 | The entrance tunnels and the first caves, down to Viscous Fallout. |
| 1 | `electrocutioner_6000` | 47 | 30 | The lower tunnels and ramps, with two separate patrol pulls. |
| 2 | `crowd_pummeler_9-60` | 38 | 6 | The passage on to Crowd Pummeler 9-60. |
| 3 | `thermaplugg_route` | 52 | 17 | The long route down: the two side packs below the wall's stand, the Mobile Alert System 7849 pull, the wall's packs, the packs at the ramp foot and the balcony packs. |
| 4 | `mekgineer_thermaplugg` | 8 | 4 | Three pulls, the Final Chamber door click and wait, a fourth pull, then the boss. |

The route works downward from the instance entrance and clears the trash between the entrance and each boss. Legs 0
and 1 carry most of the pulls; leg 2 is mostly walking, with six pulls. Leg 3 is the one to watch: it first pulls
the two side packs below the wall's stand, then the Mobile Alert System 7849 alone, rests the party to full, and makes
the wall's and the ramp's packs stand pulls. Past the ramp foot it clears the balcony packs, and leg 4 starts east of
them and drops to the final room.

## Bosses

Four boss steps ship. The plan leaves out the Grubbis event. No tactic rows exist for the four bosses. A boss step
gives the party the target, and the fight itself is the party's ordinary class AI. The plan's kill-first list is
separate. Damage dealers switch to a listed trash unit when it joins a pull.

| Boss | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Viscous Fallout (7079) | 0 | The run clears 24 pulls, then pulls him as a boss step; the tank holds him and the party assists. | Toxic Volley is a poison area attack centred on him (45 yd), first 5-8 seconds into the fight and then every 11-14 seconds. Nothing scripts a cleanse; a poison dispel is only what the class AI casts. |
| Electrocutioner 6000 (6235) | 1 | The run clears 30 pulls on the way and pulls him as a boss step. | Megavolt is a 30-yard cone with a cast time, every 14.5-27.4 seconds. Shock hits a random attacker every 10-27 seconds, and Chain Bolt is a cast-time spell that cannot be kicked. Watch the healer's mana. |
| Crowd Pummeler 9-60 (6229) | 2 | The run walks the passage and pulls him as a boss step. | Crowd Pummel is a 10-yard knockback that interrupts casts, every 17.2-33.4 seconds; Trample and Arcing Smash add area melee damage. Casters lose casts to the knockback. |
| Mekgineer Thermaplugg (7800) | 4 | The door opens between pulls three and four. | Watch for Walking Bombs. |

Thermaplugg is fought with class AI. Knock Away throws the tank every 17-20 seconds. Below 50 percent a 10-yard
knock-away lands every 12 seconds instead. He activates the bomb faces, which spawn Walking Bombs (7915) that
follow him and explode. The plan has no orders to kill or avoid them, so keep an eye on the adds.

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
- **The stand-before-pull search is not wired.** `AiPlayerbot.DungeonRunStandPullPreCc` has no effect in this build.
  The approach row of a stand pull walks to the plan's point.
- **The two side packs below pull group 7's stand are plain pulls (steps 153 and 155).** The stand cannot see them and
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
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | This setting has no effect. The approach row walks to the plan's point. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
