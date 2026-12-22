---
id: play-dungeons-scarlet-armory
title: "Scarlet Monastery: Armory Guide"
category: play
summary: "The proven Scarlet Monastery: Armory route for the run leader on map 189, with its level-40 party, two legs, 75 steps, 35 pulls, 1 boss steps, the run keys, the weak spots and the proof."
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
proof: full run
proof_date: 2026-12-07
proof_note: "75/75 steps, 35/35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, two legs, 35 pulls, 1 boss steps, the run keys, the weak spots and the level-40 proof."
guide_blurb: "the two legs, 35 pulls and 1 boss steps, proven at level 40"
---

# Scarlet Monastery: Armory Guide

The Armory is the Scarlet Monastery wing on map 189 that ends with Herod. The `scarlet_armory` plan has been run end to end at level 40.

- **Recommended level:** 40 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_armory` (2 legs, 75 steps, 35 pulls, 1 boss steps).
- **Time:** about 25 min in the run.

## Before you start

The run leader is a GameMaster tool. Bring the party into the instance, wait for it to land, bind it to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_armory
```

The plan's first step stands at 1630.460 -333.896 18.091. It needs no key and no player hand.


- **The commander stays outside.** In the proof the GameMaster commander could not be teleported into the party's instance ('not in group') and stayed outside; the run does not need it inside.
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The proven run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every proven run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 25 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every proven run used `0`. Set it to `0`; the proven runs used `0`. The shipped default is still to be decided. Keep `AiPlayerbot.DungeonSelfClear` on. `AiPlayerbot.DungeonRunStandPullPreCc` was also set to `0` in the run; it has no effect in this build.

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

The plan's own target lists are in its data rows; automatic crowd control stays off with the proven setting.

## Known weak spots

- **Leg 0 packs.** The lowest party health of the run was 31%, at step 16 (a pack of 4290 and 4292, eight kills), with no death.
- **Kill-first list.** The plan names 4292, 4290 and 4297 as kill-first units.

## Proof

- **Proof run (2026-12-07, level 40):** 75 of 75 steps in about 25 minutes, all 35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **One run.** The proof is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control is off in the proof.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
