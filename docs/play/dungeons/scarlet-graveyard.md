---
id: play-dungeons-scarlet-graveyard
title: "Scarlet Monastery: Graveyard Guide"
category: play
summary: "The Scarlet Monastery: Graveyard route for the run leader on map 189, with its level-34 party, three legs, 80 steps, 37 pulls, two boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, scarlet-graveyard, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: scarlet_graveyard
map: 189
dungeon: "Scarlet Monastery: Graveyard"
order: 24
reference_order: 19
level: 34
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 80 of 80 steps, 37 of 37 pulls, both bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, three legs, 37 pulls, 2 boss steps, the run keys, the weak spots and the level-34 run."
guide_blurb: "the three legs, 37 pulls and 2 boss steps, run to the end at level 34"
---

# Scarlet Monastery: Graveyard Guide

**PROOF:** passed once, on 23 December 2026, at level 34 on core 0.1.44: all 80 steps, all 37 pulls and both bosses,
with no deaths, no wipes, no pauses and no help, in 29 minutes.

The Graveyard is the first Scarlet Monastery wing, on map 189. The `scarlet_graveyard` plan has been run end to end at level 34.

- **Recommended level:** 34 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_graveyard` (3 legs, 80 steps, 37 pulls, 2 boss steps).
- **Time:** about 29 min in the run on ForeverCore 0.1.44 (34.4 min in the earlier run).

## If you lead yourself

- Gather your four bots within 40 yards of the Graveyard portal. Wait until everyone is out of combat before you go in.
- Clear the opening packs and fight **Interrogator Vishas**.
- Lead the bots through the graveyard hall. Let the healer drink before the last room.
- Watch for Haunting and Illusionary Phantasms as you clear the room on the way to **Bloodmage Thalnos**.
- Lead the way between fights. The bots won't follow the route on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start scarlet_graveyard`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_graveyard
```

The plan's first step stands at 1689.600 1051.467 18.784. It needs no key and no player hand.


- **The Monastery wings share one map.** Start the run at the Graveyard door; the plan's first step stands at the Graveyard entrance.
- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 8 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 8 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 34.4 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is three legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `interrogator_vishas` | 18 | 8 | 8 pulls, boss step Interrogator Vishas (3983) at seq 17. |
| 1 | `graveyard_hall` | 31 | 19 | 19 pulls. |
| 2 | `bloodmage_thalnos` | 31 | 10 | 10 pulls, boss step Bloodmage Thalnos (4543) at seq 30. |

## The bosses

The plan carries two boss steps. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Interrogator Vishas (3983) | 0 / 17 | Boss step at the end of leg 0. |
| Bloodmage Thalnos (4543) | 2 / 30 | Last boss step; the plan ends here. The Haunting and Illusionary Phantasms (6427, 6493) are the danger in this room. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Bloodmage Thalnos's room (step 53).** All six deaths of the run of 8 December happened here, to the two phantasms (6427 and 6493). The tank died twice, the healer twice, the mage and hunter once each; the rogue survived. The run revived the party, returned to the point of step 50 and passed step 53 on the second try. It counted this as 1 near wipe and 2 lead deaths.
- **An earlier run died at step 11.** The run before this one lost three members to the Torturer at step 11; the run of 8 December had no death before step 53.
- **Kill first:** the plan names 6490 as the kill-first unit.

## Proof

- **Proof run (2026-12-23, level 34, core 0.1.44):** 80 of 80 steps in 29 minutes, 37 of 37 pulls, both bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-08, level 34):** 80 of 80 steps in 34.4 minutes, both bosses dead, 0 wipes counted, 0 pauses, 0 helps, with 6 deaths all at step 53.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
