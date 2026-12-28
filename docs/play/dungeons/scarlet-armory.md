---
id: play-dungeons-scarlet-armory
title: "Scarlet Monastery: Armory Guide"
category: play
summary: >-
  The Scarlet Monastery: Armory route for the run leader on map 189, with its level-40 party, two legs, 75 steps,
  35 pulls, 1 boss step, the run keys, the weak spots and the run.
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
proof: "full run"
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 75 of 75 steps, 35 of 35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses, 0 helps, the locked Herod's Door open at each crossing"
players_blurb: "The route, two legs, 35 pulls, 1 boss step, the run keys, the weak spots and the level-40 run."
guide_blurb: "the two legs, 35 pulls and 1 boss step, run to the end at level 40"
---

# Scarlet Monastery: Armory Guide

**PROOF:** passed once, on 25 December 2026, at level 40 on core 0.1.44: all 75 steps, all 35 pulls and Herod,
with no deaths, no wipes, no pauses and no help, in 23 minutes. Herod's Door was open each time a bot crossed it.

The Armory is the Scarlet Monastery wing on map 189 that ends with Herod. The `scarlet_armory` plan has been run end to end at level 40.

- **Recommended level:** 40 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_armory` (2 legs, 75 steps, 35 pulls, 1 boss step).
- **Time:** about 23 min in the run on ForeverCore 0.1.44.

## If you lead yourself

- Gather your four bots within 40 yards of the Armory portal. Wait until everyone is out of combat before you go in.
- Bring the Scarlet Key from the chest by Arcanist Doan in the Library, or bring Lockpicking skill of 175.
- Take the opening packs one at a time. Let the healer drink after the larger groups.
- Open **Herod's Door** with the key or Lockpicking. The bots won't unlock it on their own.
- Let the healer fill up before fighting **Herod**.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start scarlet_armory`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_armory
```

The plan's first step stands at 1630.460 -333.896 18.091. Herod's Door (101854) takes The Scarlet Key
(7146) or Lockpicking 175. With `AiPlayerbot.DungeonRunGiveItems = 1` (the default), the run lends missing keys to
a bot-only party. In the proof run the tank carried it. If you join the party, bring the key or use your own
Lockpicking. The Scarlet Key is in a chest by Arcanist Doan in the Library. The start needs no other player hand.


- **The commander stays outside.** In an earlier run the GameMaster commander could not be teleported into the party's instance ('not in group') and stayed outside; the run does not need it inside.
- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run set these in `aiplayerbot.conf` and `tortoisebots.conf`. The other version 1.0 settings stayed at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 23 min, inside the shipped cap. |
| `TortoiseBots.Run.HoldClearOfIdle` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.IdlePackFloor` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.StandPullLeaveLaterRow` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.SideRoomGates` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.OwnStepsShutDoors` | `1` | `1` | Holds certain bot moves at shut doors, up to a time limit. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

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

- **Leg 0 packs.** In an older run the lowest party health was 31%, at step 16 (a pack of 4290 and 4292, eight kills), with no death. In the proof run of 25 December the lowest party health was 64%, at step 74.
- **Kill-first list.** The plan names 4292, 4290 and 4297 as kill-first units.

## Proof

- **Proof run (2026-12-25, level 40):** 75 of 75 steps in about 23 minutes, all 35 pulls, Herod dead, 0 deaths, 0 wipes, 0 pauses and 0 helps. The run opened Herod's Door (101854) and it read open at every crossing. An earlier run of 23 December does not count, because the bots went through the locked door.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
