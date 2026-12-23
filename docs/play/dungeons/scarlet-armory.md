---
id: play-dungeons-scarlet-armory
title: "Scarlet Monastery: Armory Guide"
category: play
summary: "The Scarlet Monastery: Armory route for the run leader on map 189, with its level-40 party, two legs, 75 steps, 35 pulls, 1 boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, scarlet-armory, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: scarlet_armory
map: 189
dungeon: "Scarlet Monastery: Armory"
order: 27
reference_order: 18
level: 40
status: "Full run on ForeverCore 0.1.44 to the end on 2026-12-23 at level 40: 0 wipes, 0 pauses, 0 helps, 0 deaths."
players_blurb: "The route, two legs, 35 pulls, 1 boss steps, the run keys, the weak spots and the level-40 run."
guide_blurb: "the two legs, 35 pulls and 1 boss steps, run to the end at level 40"
---

# Scarlet Monastery: Armory Guide

The Armory is the Scarlet Monastery wing on map 189 that ends with Herod. The `scarlet_armory` plan has been run end to end at level 40.

- **Recommended level:** 40 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_armory` (2 legs, 75 steps, 35 pulls, 1 boss steps).
- **Time:** about 24 min in the run on ForeverCore 0.1.44 (25 min in the earlier run).

Played on ForeverCore 0.1.44 (2026-12-23, level 40): a full run of all 75 steps in 24 minutes, Herod dead, 0 deaths, 0 wipes, 0 pauses, 0 helps.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_armory
```

The plan's first step stands at 1630.460 -333.896 18.091. It needs no key and no player hand.


- **The commander stays outside.** In the proof the GameMaster commander could not be teleported into the party's instance ('not in group') and stayed outside; the run does not need it inside.
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every recorded run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 25 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every recorded run used `0`. Set it to `0`; the recorded runs used `0`. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is two legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `armory_quartermaster_daghelm` | 28 | 24 | 24 pulls. |
| 1 | `herod` | 47 | 11 | 11 pulls, boss step Herod (3975) at seq 46. |

## The bosses

The plan carries 1 boss step. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Herod (3975) | 1 / 46 | The plan's only boss step, at the end of leg 1 (47 steps). |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Leg 0 packs.** The lowest party health of the run was 31%, at step 16 (a pack of 4290 and 4292, eight kills), with no death.
- **Kill-first list.** The plan names 4292, 4290 and 4297 as kill-first units.

## Proof

- **Proof run (2026-12-07, level 40):** 75 of 75 steps in about 25 minutes, all 35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
