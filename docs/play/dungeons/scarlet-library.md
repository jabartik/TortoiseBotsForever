---
id: play-dungeons-scarlet-library
title: "Scarlet Monastery: Library Guide"
category: play
summary: "The Scarlet Monastery: Library route for the run leader on map 189, with its level-34 party, three legs, 83 steps, 40 pulls, two boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, scarlet-library, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: scarlet_library
map: 189
dungeon: "Scarlet Monastery: Library"
order: 25
reference_order: 20
level: 34
status: "Full run to the end on 2026-12-08: 0 wipes, 0 pauses, 0 helps, 5 deaths."
players_blurb: "The route, three legs, 40 pulls, 2 boss steps, the run keys, the weak spots and the level-34 run."
guide_blurb: "the three legs, 40 pulls and 2 boss steps, run to the end at level 34"
---

# Scarlet Monastery: Library Guide

The Library is the second Scarlet Monastery wing, on map 189. The `scarlet_library` plan has been run end to end; the earlier Library runs were recorded at level 34.

- **Recommended level:** 34 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_library` (3 legs, 83 steps, 40 pulls, 2 boss steps).
- **Time:** about 35 min in the run.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_library
```

The plan's first step stands at 240.840 -229.627 18.614. It needs no key and no player hand.

- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every recorded run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 35 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every recorded run used `0`. Set it to `0`; the recorded runs used `0`. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is three legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `houndmaster_loksey` | 43 | 17 | 17 pulls, boss step Houndmaster Loksey (3974) at seq 42. |
| 1 | `brother_wystan` | 36 | 21 | 21 pulls. |
| 2 | `arcanist_doan` | 4 | 2 | 2 pulls, boss step Arcanist Doan (6487) at seq 3. |

## The bosses

The plan carries two boss steps. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Houndmaster Loksey (3974) | 0 / 42 | Boss step at the end of leg 0 (after 17 pulls). |
| Arcanist Doan (6487) | 2 / 3 | Last boss step after two pulls; the plan ends here. Brother Wystan's leg (leg 1) has pulls but no boss step. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Steps 52 to 58 hurt.** The tank died at step 52 (a Scarlet Chaplain, 4299) and three members died at step 58 (Scarlet Monks, 4540). After the revive the run returned to the point of step 50 and went on without a pause. Step 10 also cost the healer once (a Scarlet Gallant, 4287).
- **Crowd control lists.** The plan names 4299 and 4296 as crowd-control targets, 4299 as always-crowd-control and 4291 as the kill-first unit.
- **Older runs struggled here.** The progress notes record a run on 2026-12-04 that looped at step 52 with two helps; the 2026-12-08 run passed it.

## Proof

- **Proof run (2026-12-08):** 83 of 83 steps in about 35 minutes, 40 of 40 pulls, both bosses dead, 0 wipes counted, 0 pauses, 0 helps and 5 deaths. The run note does not repeat the party level; earlier Library runs were recorded at level 34.

## Rows for core 0.1.44

Scarlet Library: the court is fought through its door from inside the corridor, the last packs in smaller pulls. Proven by one full run on core 0.1.44 at level 35: 91 of 91 steps, both bosses, 0 deaths, 0 wipes and 0 pauses
in 34 minutes. The run had `TortoiseBots.Run.LedgeHold = 1`; with 0 the two fences at the court do nothing.

## Known limits

- **One run.** This is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
