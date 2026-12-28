---
id: play-dungeons-hall-of-thanes
title: Hall of Thanes Guide
category: play
summary: "The Hall of Thanes route for the run leader, with its five legs, 59 pulls, four bosses, the Magmatus Summoner stands, the way round by the north room, its keys and its limits."
tags: [guide, dungeon, hall-of-thanes, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: hall_of_thanes
map: 3065
dungeon: The Hall of Thanes
order: 10
reference_order: 12
level: 16
proof: "full run"
proof_date: "2026-12-27"
players_blurb: "The proven route, five legs, 59 pulls, four bosses, the Magmatus Summoner stands and the way round by the north room."
guide_blurb: "the five legs, 59 pulls, four bosses, the Magmatus Summoner stands and the way round by the north room, proven at level 16"
---

# Hall of Thanes Guide

**PROVEN.** The shipped route is the north way, round the shut Iron Door by the north room.

The Hall of Thanes is a Forever custom five-man on map 3065. The `hall_of_thanes` plan has four bosses: Faldrim
Anvilmar, Magmatus, Plunder and Durgen Dirgehammer.

- **Recommended level:** 16, the dungeon's top level (trash is 13-16). The earlier runs used a level-16 party.
- **Party:** one tank, one healer and three damage dealers, all host bots. The run of 14 December had a warrior tank with a priest,
  a mage, a rogue and a hunter.
- **Plan:** `hall_of_thanes` (5 legs, 80 steps, 59 pulls, 117 unit rows, 4 bosses).

## If you lead yourself

- Gather your four bots at the entrance before you go in. Wait until everyone is out of combat.
- The **Iron Door** across the entrance hall is shut. Clear the near side, then take the whole party down the stairs
  through the open portcullis into the north room.
- Clear the north room, climb the east ramp and clear the rest of the hall from its east end. Then kill
  **Faldrim Anvilmar** and wait for both **Portcullises** into the southern hall. Watch for Anvilmar's Curse and Mind
  Blast.
- Pull the standing Dark Iron Summoner away from the boss first. Shoot the first patrolling Summoner on the half of
  its walk farthest from the boss. Clear the corridor patrol and its pair, then shoot the second patrolling Summoner
  from the standing Summoner's spot.
- Let the healer fill up before **Magmatus**. Pull him and his Summoner away from the Engineers. Kill the Summoner first.
  Watch for Fire Nova and interrupt Combust, Fireball or Summon Fiery Assistant if you can.
- Clear the packs around and behind Magmatus, then climb to **Plunder**. Watch for Crush Armor, Knock Away and Charge.
  His death opens the **Iron Door**.
- Clear the east hall and open the **Vault Door** yourself. The bots won't open it on their own. Take the last room's packs,
  then fight **Durgen Dirgehammer**. Watch for Rend, Heroic Strike and Intimidating Shout.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

Bring the party into the instance near the first step (-95.620 -0.160 510.940). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start hall_of_thanes`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> hall_of_thanes
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key and no player hand: Faldrim's death
opens the two Portcullises, Plunder's death opens the Iron Door, and the plan opens the Vault Door itself. The
80 steps are 59 pulls, 4 boss steps, 12 moves, one `rest`, three `wait_object` waits and one `open` row.

## The route

The plan is five legs and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `faldrim_anvilmar` | 26 | 18 | The near side of the entrance hall (groups 0-3), the north room (groups 17 and 14-16), the east ramp, the rest of the hall from its east end (groups 10 down to 4, then 13, 12 and 11), Faldrim Anvilmar and the two Portcullis waits. |
| 1 | `magmatus` | 33 | 27 | The southern hall and side rooms (groups 0-12), the Summoner sequence, a full rest, Magmatus, then eight pulls around and behind him. |
| 2 | `plunder` | 10 | 7 | The climb and packs on the way to the vault, Plunder and the Iron Door wait. |
| 3 | `vault_approach` | 5 | 3 | The east hallway past the Iron Door, its three pulls and the Vault Door open row. |
| 4 | `durgen_dirgehammer` | 6 | 4 | The last room's four pulls and Durgen Dirgehammer. |

Leg 0 carries the opening trash and the north room; after Faldrim dies the two Portcullis rows wait for both doors
into the southern hall. Leg 1 is the longest leg, and the Magmatus sequence at its centre is the one to know. Legs 2
and 3 walk through the vault approach to the Iron Door and the Vault Door; leg 4 is the final room.

## Bosses and the events

Four boss steps ship. Four tactic rows ship in SQL for Magmatus and his Dark Iron Summoner, but they do not run on
map 3065 (the map is not in the boss-tactics map lists); the other three bosses have none. The party and the trash
use the ordinary class AI.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Faldrim Anvilmar (261306) | 0 | Pulled as a boss step after the leg's 18 pulls. His death opens the two Portcullises out of Anvilmar's Rest. | No tactic row: Anvilmar's Curse (1292602) and Mind Blast (13860) are class-AI business. The plan waits for both Portcullises (642024 and 642025) right after him. |
| Magmatus (261316) | 1 | Pulled from the S_MB stand after the Summoner sequence and a full rest. The party kills his Dark Iron Summoner (263438) first as part of the plan; any interrupt of Combust (1293228) on Magmatus or Fireball (20793) and Summon Fiery Assistant (1291218) on the Summoner is the ordinary class AI's, because the map 3065 tactic rows never run. | Fire Nova (11970) hits the party; a living Summoner keeps casting Fireball and summons Fiery Assistants. See the Magmatus section below. |
| Plunder (261311) | 2 | Pulled as a boss step after the leg's seven pulls. His death opens the Iron Door (645389), which the plan waits for before the east hallway. | No tactic row: Crush Armor (21055), Knock Away (11130) and Charge (22911) are class-AI business. |
| Durgen Dirgehammer (261319) | 4 | Pulled as the last boss step, after the leg's four pulls. | No tactic row: Rend (11977), Heroic Strike (25710) and Intimidating Shout (19134) are class-AI business. |

A waived boss gives no kill credit. `.tb run status <leader>` names it, so do not read the end note as
a kill. The proof runs killed all four.

## Magmatus and the Summoners

Magmatus's arena has two patrolling Dark Iron Summoners and one standing beside him. Pulling either patroller where it
turned near the boss brought Magmatus into the fight in an earlier run: the rogue and then the tank died there. The
plan's leg 1 sequence keeps Magmatus out of every Summoner pull:

- **The static Summoner first.** Pull group 14 is the static Dark Iron Summoner standing 49 yards from Magmatus, taken
  before the patroller whose lane passes 4.6 yards from it.
- **The first patrolling Summoner from S_A.** The plan moves to stand S_A and shoots the first patroller as a no-walk
  stand pull. Only the north half of its lane is inside the tank's 29-yard shot, and every shot point is at least 27.7
  yards from Magmatus; its south turn is only 13.6 yards from him.
- **The corridor pulls, then S_B.** The corridor patroller and its pair are pulled before the second patroller. The
  plan moves to stand S_B (the static Summoner's spot) and shoots the second patroller as a no-walk stand pull. Every
  shot point from S_B is at least 53.6 yards from Magmatus.
- **A full rest at S_MB, then Magmatus.** The plan rests the party to full lines at S_MB, 27.5 yards from Magmatus
  (inside the 29-yard shot), 25.1 yards from his Summoner and at least 30.3 yards from every other live pack. Magmatus
  is pulled from S_MB as a stand pull, so he and his Summoner come to the party, away from the Engineers around him.
- **Kill the Summoner first; interrupts are class AI only.** The plan kills the Summoner first; no boss tactic row
  runs. Four map 3065 rows exist in SQL (the Summoner (263438) kill-first order and the Combust, Fireball and Summon
  Fiery Assistant interrupts), but they are inactive because map 3065 is not in the boss-tactics map lists. There is
  no guarantee that Combust (1293228, a 3-second cast on a random player), Fireball (20793, a 3-second cast) or
  Summon Fiery Assistant (1291218, a 4-second cast) is interrupted beyond the ordinary class AI.
- **The trash around him follows his death.** The pulls around and behind Magmatus, and a row for a surviving
  Summoner, come after the boss is dead.

The exact stand points are plan rows; the party walks to them itself and shoots from there.

## The doors and the waits

The plan has no gossip, loot or event hold. One door in the entrance hall stays shut and the route goes round it, three
`wait_object` rows wait for doors that a death opens, and one `open` row opens the last door:

- **Iron Door 645392** (leg 0): it stands across the entrance hall and opens only with the Ancient Switch in the last
  room. The plan goes round it: down through Portcullis 642858, through the north room and up the east ramp through
  Portcullis 642026. Both are open from the start. Portcullis 642027 on the other ramp is shut.

- **Portcullis 642024 and Portcullis 642025** (leg 0): Faldrim Anvilmar's death opens both out of Anvilmar's Rest.
  The plan waits for each door active after the boss; a shut door keeps the way to Magmatus closed.
- **Iron Door 645389** (leg 2): Plunder's death opens it, the way east to Durgen Dirgehammer's hallway. The plan
  waits for it active after Plunder.
- **Vault Door 645393** (leg 3): the plan's `open` row opens it on the way to the last room.

## The way round by the north room

In leg 0 the upper hall stands at z 500 and the north room below it at z 489.6. The shut Iron Door divides the upper
hall, so the plan pulls the north room before the far side of the hall:

- After pull group 3 it moves to (-14.1, 15.2, 500.2), before Portcullis 642858, and then to the foot of the stairs
  (-12.0, 52.0, 489.5), where the party gathers on the north-room floor (leg 0 steps 5 and 6).
- It runs pull groups 17 and 14-16 eastward along the north room.
- It moves to the foot of the east ramp (81.8, 64.0, 489.5) and then to its head (82.0, 33.0, 500.2), off the pit
  between the ramps (leg 0 steps 11 and 12).
- It runs the hall pulls from the east end back toward the door.

The party changes floor together at the two pairs of move rows. An earlier full run stopped when part of the party
stayed on the upper hall while the tank pulled the north room below, and three members walked off the edge into the
pit.

## Known spots

- **The way round by the north room.** Two move rows take the party down before the north-room pulls and two take it up
  the east ramp before the hall pulls; see above. A run that stops there is naming a walk row, not a party problem.
- **The Magmatus Summoner stands.** The static Summoner is pulled first; both patrolling Summoners are no-walk stand
  pulls from S_A and S_B, and Magmatus is pulled from S_MB after a full rest. Do not move the stands closer to
  Magmatus's group: the shot windows and the 30.3-yard clearance from every other live pack are what keep him out of
  the patroller pulls.
- **Pulls named by group, not by spawn.** A pull row names its pack by creature entry and position; the unit rows
  under it are the bodies the run expects in that group. A patroller that joins a pull is ordinary class-AI business.
- **The doors wait on deaths, not on a player.** Faldrim and Plunder each open their doors when they die, and the plan
  reads each door with a `wait_object` row before walking on. The Vault Door is an `open` row.

## Known limits

- **The four map 3065 tactic rows never run.** Four map 3065 rows ship (the Summoner (263438) kill-first order and
  the Combust (1293228), Fireball (20793) and Summon Fiery Assistant (1291218) interrupts), and none runs, because
  map 3065 is absent from `FiveManMap` and `RaidTacticsMap` in `BossTacticsFiveManPolicy.h`. Magmatus is pulled and
  killed with class AI only. Faldrim, Plunder and Durgen have no rows: interrupts, add control, dispels and movement
  there come from the general class AI.
- **Automatic crowd control was off in the run of 14 December** (`AiPlayerbot.DungeonRunAutoCc = 0`, as a five-man run is without a line). The run
  placed no automatic mark.
- **The stand-before-pull search setting has no effect** (`AiPlayerbot.DungeonRunStandPullPreCc`). The approach row of a
  stand pull walks to the plan's point. The recorded run left it at `0`.
- **The stall guards and the sight pull were on in the run of 14 December** (`AiPlayerbot.DungeonRunStallGuards = 1` and
  `AiPlayerbot.DungeonRunLosPull = 1`, both on by default since 1.0). With the guards on, a walk re-sent without motion is
  named and a partial route pauses as `stall:partial`; with the sight pull on, a pack's ranged units that stand and
  shoot are pulled by stepping the party out of their sight and holding.
- **The run stayed inside the default time cap.** The run of 14 December took about 34 minutes against
  `AiPlayerbot.DungeonRunMaxMinutes = 180`; the default is `720` since 1.0.
- **No deaths and no wipe.** The run of 14 December had 0 member deaths, 0 wipes, 0 pauses and 0 helps; the tank stayed alive for
  the whole run.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe: that run had none.

## The proof runs

The two earlier runs below played the old order of leg 0.

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 16 | 78 of 78 steps in 31 minutes, 59 of 59 pulls, all four bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. |
| Full run, 2026-12-14 | level 16 | Plan done end to end: 78 of 78 steps, 59 of 59 pulls, all four bosses dead (Faldrim Anvilmar, Magmatus, Plunder, Durgen Dirgehammer), 0 deaths, 0 wipes, 0 pauses, 0 helps, no assertion, 2024 seconds (about 34 minutes). The tank never died. |

## The keys of the 14 December run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | This setting has no effect. The approach row walks to the plan's point. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | On (the default since 1.0): a pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
