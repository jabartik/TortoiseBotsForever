---
id: play-dungeons-the-stockade
title: "The Stockade Guide"
category: play
summary: "The Stockade route for the run leader on map 34, with its level-28 party, five legs, 96 steps, 34 pulls, five boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, the-stockade, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: stormwind_stockade
map: 34
dungeon: "The Stockade"
order: 23
reference_order: 22
level: 28
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 96 of 96 steps, 34 of 34 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, five legs, 34 pulls, 5 boss steps, the run keys, the weak spots and the level-28 run."
guide_blurb: "the five legs, 34 pulls and 5 boss steps, run to the end at level 28"
---

# The Stockade Guide

**PROOF:** passed once, on 23 December 2026, at level 28 on core 0.1.44: all 96 steps, all 34 pulls and all five bosses,
with no deaths, no wipes, no pauses and no help, in 26 minutes.

The Stockade is the Stormwind prison dungeon on map 34. The bot dungeon finder offers it to Alliance players at
levels 22-30. The `stormwind_stockade` plan has been run end to end at level 28.

- **Recommended level:** 28 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `stormwind_stockade` (5 legs, 96 steps, 34 pulls, 5 boss steps).
- **Time:** about 26 min in the run on ForeverCore 0.1.44 (31 min in the earlier run).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Clear the packs to **Targorr the Dread**, then **Dextren Ward** and **Kam Deepfury**. These bosses have enemies with them.
- Let the healer drink before **Hamhock**. Interrupt his Chain Lightning if you can.
- Finish with **Bazil Thredd** and the enemies with him.
- Lead the way between fights. The bots won't follow the route on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start stormwind_stockade`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stormwind_stockade
```

The plan's first step stands at 76.229 0.302 -25.523. It needs no key and no player hand.

- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 8 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 8 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 31 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is five legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `targorr_the_dread` | 27 | 14 | 14 pulls, boss step Targorr the Dread (1696) at seq 26. |
| 1 | `dextren_ward` | 18 | 8 | 8 pulls, boss step Dextren Ward (1663) at seq 17. |
| 2 | `kam_deepfury` | 44 | 9 | 9 pulls, boss step Kam Deepfury (1666) at seq 43. |
| 3 | `hamhock` | 5 | 3 | 3 pulls, boss step Hamhock (1717) at seq 4. |
| 4 | `bazil_thredd` | 2 | 0 | boss step Bazil Thredd (1716) at seq 1. |

## The bosses

The plan carries five boss steps. The shipped boss-tactic SQL carries a row for Hamhock. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Targorr the Dread (1696) | 0 / 26 | Boss step with adds 1706 and 1707. |
| Dextren Ward (1663) | 1 / 17 | Boss step with adds 1706 and 1708. |
| Kam Deepfury (1666) | 2 / 43 | Boss step with adds 1715 and 1708. |
| Hamhock (1717) | 3 / 4 | Boss step at the end of leg 3, after three pulls. |
| Bazil Thredd (1716) | 4 / 1 | Last boss step with adds 1715 and 1711; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **No weak spot was recorded.** The proof run of 23 December had no death, wipe or pause.
- **Crowd control lists.** The plan names 1711, 1715 and 1706 as crowd-control targets and 1711 as always-crowd-control, and 1717 as the kill-first unit; automatic run crowd control stays off with the recommended setting.

## Proof

- **Proof run (2026-12-23, level 28, core 0.1.44):** 96 of 96 steps in 26 minutes, 34 of 34 pulls, all five bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-08, level 28):** 96 of 96 steps in about 31 minutes, all five bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
