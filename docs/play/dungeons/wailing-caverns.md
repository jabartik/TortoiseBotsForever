---
id: play-dungeons-wailing-caverns
title: "Wailing Caverns Guide"
category: play
summary: "The proven Wailing Caverns route for the run leader on map 43, with its level-20 party, 31 legs, 302 steps, 87 pulls, seven boss steps, the run keys, the weak spots and the proof."
tags: [guide, dungeon, wailing-caverns, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: wailing_caverns
map: 43
dungeon: "Wailing Caverns"
order: 20
reference_order: 2
level: 20
proof: full run
proof_date: 2026-12-08
proof_note: "302/302 steps, 87/87 pulls, all seven bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, 31 legs, 87 pulls, 7 boss steps, the run keys, the weak spots and the level-20 proof."
guide_blurb: "the 31 legs, 87 pulls and 7 boss steps, proven at level 20"
---

# Wailing Caverns Guide

Wailing Caverns is the level-20 cave dungeon on map 43. The `wailing_caverns` plan has been run end to end at level 20, including the Naralex escort event and Mutanus the Devourer.

- **Recommended level:** 20 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `wailing_caverns` (31 legs, 302 steps, 87 pulls, 7 boss steps).
- **Time:** about 93.6 min in the run.

## Before you start

The run leader is a GameMaster tool. Bring the party into the instance, wait for it to land, bind it to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> wailing_caverns
```

The plan's first step stands at -117.200 159.600 -77.400. It needs no key and no player hand.

- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The proven run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every proven run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 93.6 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every proven run used `0`. Set it to `0`; the proven runs used `0`. The shipped default is still to be decided. Keep `AiPlayerbot.DungeonSelfClear` on. `AiPlayerbot.DungeonRunStandPullPreCc` was also set to `0` in the run; it has no effect in this build.

## The route

The plan is 31 legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `anacondra_a` | 13 | 10 | 10 pulls. |
| 1 | `anacondra_b` | 11 | 10 | 10 pulls. |
| 2 | `cobrahn_a` | 6 | 3 | 3 pulls. |
| 3 | `kresh` | 2 | 0 | boss step Kresh (3653) at seq 1. |
| 4 | `cobrahn_b` | 16 | 12 | 12 pulls. |
| 5 | `cobrahn_c` | 10 | 7 | 7 pulls, boss step Lord Cobrahn (3669) at seq 9. |
| 6 | `pythas_a` | 12 | 8 | 8 pulls. |
| 7 | `pythas_b` | 10 | 8 | 8 pulls. |
| 8 | `pythas_c` | 8 | 5 | 5 pulls, boss step Lord Pythas (3670) at seq 7. |
| 9 | `skum` | 14 | 11 | 11 pulls, boss step Skum (3674) at seq 13. |
| 10 | `west_column` | 11 | 9 | 9 pulls. |
| 11 | `serpentis` | 11 | 4 | 4 pulls, boss step Lord Serpentis (3673) at seq 10. |
| 12 | `verdan` | 2 | 0 | boss step Verdan the Everliving (5775) at seq 1. |
| 13-25 | `back_*` | 138 | 0 | The walk back out through the caverns, one leg per area, moves only. |
| 26 | `disciple` | 3 | 0 | an event hold at seq 1, a gossip step at seq 2. |
| 27 | `escort_ravagers` | 8 | 0 | an event hold at seq 7. |
| 28 | `escort_vipers` | 9 | 0 | an event hold at seq 8. |
| 29 | `escort_ritual` | 17 | 0 | an event hold at seq 15, an event hold at seq 16. |
| 30 | `mutanus` | 1 | 0 | boss step Mutanus the Devourer (3654) at seq 0. |

## The bosses

The plan carries seven boss steps. The shipped boss-tactic SQL carries rows for Lord Cobrahn, Lord Pythas, Skum, Lord Serpentis and Verdan the Everliving. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Kresh (3653) | 3 / 1 | Boss step with a 300 s timeout; Kresh walks a waypoint loop and the row is skipped, not cleared, when he is alive. |
| Lord Cobrahn (3669) | 5 / 9 | Boss step with entry 8886 as an add. |
| Lord Pythas (3670) | 8 / 7 | Boss step with adds 5761 and 3840. |
| Skum (3674) | 9 / 13 | Boss step. |
| Lord Serpentis (3673) | 11 / 10 | Boss step with adds 3840 and 5756, after a hop down with no mesh link. |
| Verdan the Everliving (5775) | 12 / 1 | Boss step. |
| Mutanus the Devourer (3654) | 30 / 0 | Last step. A script summons Mutanus at the end of the escort event; his death is the step's own read (timeout 300 s). |

The plan's own target lists are in its data rows; automatic crowd control stays off with the proven setting.

## Known weak spots

- **The route walks the cave twice.** After Verdan the plan walks back out through the caverns (legs 13 to 25: moves only, no pulls) to the escort start, which is why it has 31 legs.
- **The escort event is run by the plan.** Leg 26 waits (up to 60 s) until the four Fanglords are dead, then talks to the escort NPC (menu 202, option 1) to start the event. Legs 27 to 29 hold for each wave (up to 240 s) and for the ritual waves (up to 300 s); a dead Disciple stops the event at that stop.
- **Hold events resolve themselves.** The proof logged 12 hold events (steps 16, 18, 21, 69, 75 and 116 among them), none a pause.
- **The run ends when the escort NPC is gone.** The proof's last note was that the escort NPC despawned, the event ended and the run was done.

## Proof

- **Proof run (2026-12-08, level 20):** 302 of 302 steps in 93.6 minutes, 87 of 87 pulls, all seven bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **One run.** The proof is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control is off in the proof.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
