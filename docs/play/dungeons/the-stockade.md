---
id: play-dungeons-the-stockade
title: "The Stockade Guide"
category: play
summary: "The proven The Stockade route for the run leader on map 34, with its level-28 party, five legs, 96 steps, 34 pulls, five boss steps, the run keys, the weak spots and the proof."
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
proof: full run
proof_date: 2026-12-08
proof_note: "96/96 steps, five bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, five legs, 34 pulls, 5 boss steps, the run keys, the weak spots and the level-28 proof."
guide_blurb: "the five legs, 34 pulls and 5 boss steps, proven at level 28"
---

# The Stockade Guide

The Stockade is the level-28 Stormwind prison dungeon on map 34. The `stormwind_stockade` plan has been run end to end at level 28.

- **Recommended level:** 28 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `stormwind_stockade` (5 legs, 96 steps, 34 pulls, 5 boss steps).
- **Time:** about 31 min in the run.

## Before you start

The run leader is a GameMaster tool. Bring the party into the instance, wait for it to land, bind it to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stormwind_stockade
```

The plan's first step stands at 76.229 0.302 -25.523. It needs no key and no player hand.

- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The proven run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every proven run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 31 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every proven run used `0`. Set it to `0`; the proven runs used `0`. The shipped default is still to be decided. Keep `AiPlayerbot.DungeonSelfClear` on. `AiPlayerbot.DungeonRunStandPullPreCc` was also set to `0` in the run; it has no effect in this build.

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
| Hamhock (1717) | 3 / 4 | Boss step at the start of leg 3. |
| Bazil Thredd (1716) | 4 / 1 | Last boss step with adds 1715 and 1711; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the proven setting.

## Known weak spots

- **No weak spot was recorded.** The proof run had no death, wipe or pause.
- **Crowd control lists.** The plan names 1711, 1715 and 1706 as crowd-control targets and 1711 as always-crowd-control, and 1717 as the kill-first unit; automatic run crowd control stays off with the proven setting.

## Proof

- **Proof run (2026-12-08, level 28):** 96 of 96 steps in about 31 minutes, all five bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **One run.** The proof is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control is off in the proof.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
