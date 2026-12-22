---
id: play-dungeons-alcaz-prison
title: Alcaz Prison Guide
category: play
summary: The drafted Alcaz Prison route for the run leader on map 2994, with its level, four legs, 33 pulls, five boss steps including the Tidemistress Ca'zass step, the route in plain words, the bosses' data rows and its known limits; one clean full run on the 76-step plan, the Ca'zass step proved on steps 0-13.
tags: [guide, dungeon, alcaz-prison, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: alcaz_prison
map: 2994
dungeon: Alcaz Prison
reference_name: Alcaz Prison
order: 15
reference_order: 32
level: 55
group: dungeon
status: "Full run on the 76-step plan 2026-12-18 (0 wipes, 0 pauses, 0 helps); the 77-step plan's Ca'zass step proved separately on steps 0-13 (2 passes, 2026-12-19)"
players_blurb: "The drafted route, its four legs, 33 pulls, five bosses including the Tidemistress Ca'zass boss step, and its known limits; one clean full run on the 76-step plan, the Ca'zass step proved on steps 0-13."
guide_blurb: "the four legs, 33 pulls and five bosses including the Ca'zass boss step, one clean full run on the 76-step plan"
---

# Alcaz Prison Guide

Status: a clean full run exists on the 76-step plan (2026-12-18: 76 of 76 steps, 0 wipes, 0 pauses, 0 helps, 0 deaths; four bosses dead, Ca'zass was not part of that plan). The plan has 77 steps since the Ca'zass boss step was added; that step was proved separately on steps 0-13 (two passes on 2026-12-19, each with 0 wipes, 0 pauses, 0 deaths and 0 helps; Ca'zass died in the step-6 fight, before her own boss step). The 77-step plan has not been run from start to end.

Alcaz Prison is a Forever-only five-man dungeon on map 2994. The `alcaz_prison` plan has four legs, 77 steps, 33
pull groups, five boss steps and 81 unit rows. Its `ai_dungeon_plan` row is marked `plan v1, draft (not
live-checked)`, and the instance table's verdict is `untested`.

- **Recommended level:** 50–55. The core script's Katerina the Cleaner note tunes her Grievous Garrote bleed to 120 a
  tick for a level 50–55 group; no run has tested a lower level.
- **Group:** dungeon, a five-man party: one tank, one healer and three damage dealers, all host bots.
- **Plan:** `alcaz_prison` (4 legs, 77 steps, 33 pulls, 5 boss steps, 81 unit rows).

## Before you start

The run leader is a GameMaster tool. Bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> alcaz_prison
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key and no player hand: its first step is
the route point on the entrance side of the map (-8796.800 2838.100 29.900), and the plan has no door, object, loot
or event rows.

The pinned core restores Tidemistress Ca'zass's creature spawn (entry 255997, guid 48186004), and
`2026_12_19_01_tortoisebots_alcaz_prison_cazass_spawn.sql` carries the same row for a world without the core custom
file. Without one of them the Ca'zass boss step has no spawn to stand on.

## The route

The plan is four legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `questioner` | 25 | 13 | The entrance side of the map, five pull groups, the Tidemistress Ca'zass boss step at seq 11, then eight more pull groups to The Questioner. |
| 1 | `wrex` | 13 | 8 | The walk back from The Questioner's room, the guard and Slavering Hound packs, then Overseer Wrex. |
| 2 | `katerina` | 32 | 10 | The long walk back and down into the lower block, its corridor packs, then Katerina the Cleaner with her Chaplain. |
| 3 | `blazeroar` | 7 | 2 | The last two packs, then Blazeroar. |

Leg 0 opens at seq 0 (-8796.800 2838.100 29.900) and clears pull groups 0-4 before the Ca'zass step at seq 11: group
0 is one 255377; group 1 is 255995 and 255377; group 2 is two 255377; group 3 is two 255373, two 255995 and one
255377; group 4 is two 255995, one 255377 and one 255309. After Ca'zass it clears groups 5-12 (packs of 255995,
255373, 255309, 255377, 255276, 255367, 255364 and 255271) and closes on The Questioner at seq 24.

Leg 1 clears eight pull groups on the way to Overseer Wrex: packs of 255995, 255373, 255309, 255377 and Slavering
Hounds (255267), including a four-unit group 5 and a four-unit group 6. Leg 2 takes the walk to the lower block and
ten pull groups (255271, 255276, 255262, 255377, 255366, 255364 and 260386) across two corridor stretches before
Katerina the Cleaner at seq 31. Leg 3 clears two pulls before Blazeroar: group 0 is two 255377 and one 255262;
group 1 is 255377, 255271, 255369, 255364 and 255262.

## Bosses and the events

Five boss steps ship, one per listed encounter. Map 2994 has no `ai_boss_tactic` rows, and the plan's `cc_priority`,
`cc_always` and `kill_first` lists are empty; the tank picks each boss up and the party fights it with its ordinary
class AI.

| Encounter | Leg / step | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Tidemistress Ca'zass (255997) | 0 / seq 11 | Pulled as a boss step at her spawn (-8797.000 2965.600 18.700), radius 20, timeout 0, no `entries`. Class AI fights her. | Frostbolt Volley (8398, cast on herself and damaging enemies around her), Frost Nova (15532, self) and Blizzard (8364, random ground spell; the live 1271375 would make an area trigger no client or server data has). On engage two Strashaz Enchantresses (255373) within 15 yd join her. Timers are inferred. |
| The Questioner (256236) | 0 / seq 24 | Pulled as a boss step after pull groups 0-12; radius 20, 90 s timeout. He patrols two waypoint nodes and the boss step waits for him. Class AI fights him. | Rend (12054, tank, aura) and Drain Life (17620, random target within 30 yd). Timers are inferred. |
| Overseer Wrex (255391) | 1 / seq 12 | Pulled as a boss step after 8 pulls; radius 45, timeout 0, and `entries` 255267 (Slavering Hound). Class AI fights him. | Battle Shout (9128) on himself and Mortal Strike (16856) on the tank; on engage he calls any Slavering Hound (255267) within 15 yd. Timers are inferred. |
| Katerina the Cleaner (257016) | 2 / seq 31 | Pulled as a boss step after 10 pulls; radius 25, timeout 0, `entries` 255262 (Alcaz Chaplain), with one Chaplain (255262) as the boss step's `first` unit row. Class AI fights her. | Deadly Poison (3583) and Grievous Garrote (1271761) on the tank (the garrote bleed is raised to 120 a tick for a level 50-55 group); on engage the two Alcaz Chaplains (255262) within 15 yd join her. Timers are inferred. |
| Blazeroar (255702) | 3 / seq 6 | Pulled as a boss step after 2 pulls; radius 30, timeout 300 s, no `entries`. Class AI fights him. | Wears Illusion (1267176) as Zarla Ober (255707): Fireball (12466, random) and Flamestrike (18399, random ground). At 30% health he casts Reveal Form (1275847), which removes the illusion and heals him in full; from there he fights as the dragon: Thrash (3391), Flame Breath (9573, front cone), Searing Scales (1271604), Fear (1271593) and Enrage (15716; first at 28 s, matching the live emote). Timers are inferred. |

## The Ca'zass boss step

The base `alcaz_prison` export had four boss steps and left Tidemistress Ca'zass (255997) out because the older world
database had no spawn for her. The pinned core restores her creature row (guid 48186004, entry 255997, map 2994, at
-8797.0 2965.6 18.7), so `2026_12_19_00_tortoisebots_plan_alcaz_prison_cazass.sql` upserts the `ai_dungeon_boss` row
(2994, 255997, '') and inserts one boss step at leg 0 seq 11, right after the nearest route point leg 0 seq 10
(10.27 yd; seq 8 is 10.76 yd away and the old seq 12 move, now seq 13, is 11.53 yd away). The old leg 0 seq 11-23
shift to seq 12-24, and the step carries one boss unit row at her spawn, radius 20 and no `entries`.
`2026_12_19_01_tortoisebots_alcaz_prison_cazass_spawn.sql` carries the same creature row with `INSERT IGNORE` for a
world without the core custom file. The final plan is four legs, 77 steps, 33 pulls, 81 unit rows and five boss
upserts.

## Known limits

- **The 77-step plan is not proved end to end.** The plan row still reads `plan v1, draft (not live-checked)` and the instance verdict `untested`. The only full run used the 76-step plan; the Ca'zass step was proved on steps 0-13 only.
- **No boss tactic rows on map 2994.** All five bosses are fought by the general class AI; the plan has no
  `cc_priority`, `cc_always` or `kill_first` list, and the map has no stand, interrupt or other `ai_boss_tactic` rows.
- **Boss timers are inferred.** Every ability timer in the boss data rows comes from the instance script, not a sniff
  or combat log.
- **Ca'zass needs her spawn row.** On a world without the pinned core's custom spawn and without
  `2026_12_19_01_tortoisebots_alcaz_prison_cazass_spawn.sql`, the boss step has no spawn; the base four-boss plan
  left her alive.
- **Blazeroar changes form at 30% and heals in full.** The dragon phase starts after Reveal Form; the boss step
  carries a 300 s timeout.
- **The Questioner patrols.** The boss step carries a 90 s timeout while he walks his two waypoint nodes.
- **A boss the run cannot reach is waived, not killed.** `.tb run status <leader>` names a waived boss; do not read
  the end note as a kill.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
