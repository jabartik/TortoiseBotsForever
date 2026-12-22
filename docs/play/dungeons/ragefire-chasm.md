---
id: play-dungeons-ragefire-chasm
title: "Ragefire Chasm Guide"
category: play
summary: "The proven Ragefire Chasm route for the run leader on map 389, with its level-17 party, nine legs, 78 steps, 50 pulls, four boss steps, the run keys, the weak spots and the proof."
tags: [guide, dungeon, ragefire-chasm, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: ragefire_chasm
map: 389
dungeon: "Ragefire Chasm"
order: 19
reference_order: 1
level: 17
proof: full run
proof_date: 2026-12-09
proof_note: "78/78 steps, 50/50 pulls, all four bosses dead, 0 wipes, 0 pauses, 0 helps, 0 deaths"
players_blurb: "The route, nine legs, 50 pulls, 4 boss steps, the run keys, the weak spots and the level-17 proof."
guide_blurb: "the nine legs, 50 pulls and 4 boss steps, proven at level 17"
---

# Ragefire Chasm Guide

Ragefire Chasm is the Orgrimmar starter dungeon on map 389. The `ragefire_chasm` plan has been run end to end at level 17.

- **Recommended level:** 17 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `ragefire_chasm` (9 legs, 78 steps, 50 pulls, 4 boss steps).
- **Time:** about 33.8 min in the run.

## Before you start

The run leader is a GameMaster tool. Bring the party into the instance, wait for it to land, bind it to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> ragefire_chasm
```

The plan's first step stands at 0.800 -8.230 -15.530. It needs no key and no player hand.

- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The proven run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every proven run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 33.8 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every proven run used `0`. Set it to `0`; the proven runs used `0`. The shipped default is still to be decided. Keep `AiPlayerbot.DungeonSelfClear` on. `AiPlayerbot.DungeonRunStandPullPreCc` was also set to `0` in the run; it has no effect in this build.

## The route

The plan is nine legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `tunnel` | 6 | 5 | 5 pulls. |
| 1 | `tunnel_end` | 4 | 2 | 2 pulls. |
| 2 | `trogg_cave` | 10 | 7 | 7 pulls. |
| 3 | `oggleflint` | 4 | 1 | 1 pull, boss step Oggleflint (11517) at seq 3. |
| 4 | `trogg_west` | 17 | 6 | 6 pulls. |
| 5 | `molten_cave` | 9 | 8 | 8 pulls. |
| 6 | `taragaman` | 7 | 5 | 5 pulls, boss step Taragaman the Hungerer (11520) at seq 6. |
| 7 | `jergosh` | 10 | 8 | 8 pulls, boss step Jergosh the Invoker (11518) at seq 9. |
| 8 | `bazzalan` | 11 | 8 | 8 pulls, boss step Bazzalan (11519) at seq 10. |

## The bosses

The plan carries four boss steps. The shipped boss-tactic SQL carries rows for Oggleflint, Jergosh the Invoker and Bazzalan (not for Taragaman the Hungerer). 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Oggleflint (11517) | 3 / 3 | Boss step in the trogg cave after one pull. |
| Taragaman the Hungerer (11520) | 6 / 6 | Boss step after the molten cave pulls. |
| Jergosh the Invoker (11518) | 7 / 9 | Boss step after eight pulls. |
| Bazzalan (11519) | 8 / 10 | Last boss step; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the proven setting.

## Known weak spots

- **Hold events are normal.** The proof logged 12 hold events (a pack beside the route in which one unit never joined the fight, so the run waited 60 s). They resolved by themselves and are not pauses.
- **The mage's own crowd control runs.** The proof logged 10 crowd-control events (Polymorph and Moon) from the mage bot; automatic run crowd control stayed off.
- **An earlier run lost the healer once.** The previous run on the same build had one death at the Trogg pack (11318) at step 14; the proof run had none.

## Proof

- **Proof run (2026-12-09, level 17):** the plan ended at step 78 of 78 in 33.8 minutes with all four bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **One run.** The proof is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control is off in the proof.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
