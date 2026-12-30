---
id: play-dungeons-alcaz-prison
title: Alcaz Prison Guide
category: play
summary: The Alcaz Prison route for the run leader on map 2994, not live-checked yet, with its level, four legs, 36 pulls, five boss steps with Tidemistress Ca'zass first, the route in plain words, the bosses' data rows and its known limits.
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
status: "Draft (not live-checked)"
group: dungeon
players_blurb: "The route, its four legs, 36 pulls, five bosses with Ca'zass first, and its known limits."
guide_blurb: "the four legs, 36 pulls and five bosses at level 55, with a changed route not live-checked"
---

# Alcaz Prison Guide

**DRAFT.** The route was changed on 26 December 2026 so that nobody walks through a shut door: it now opens the cell
doors and gates and has 92 steps and 36 pulls. It is not live-checked yet. The older route passed one full run on
23 December 2026, at level 55 on core 0.1.44: all 80 steps, all 34 pulls and all five bosses, with no deaths, no
wipes, no pauses and no help, in 27.7 minutes.

Alcaz Prison is a Forever-only five-man dungeon on map 2994. The `alcaz_prison` plan has four legs, 92 steps, 36
pull groups, five boss steps and 81 unit rows. Its `ai_dungeon_plan` row is marked `plan v1, draft (not
live-checked)`; the plan row's own `comment` changes only when the plan is exported again.

- **Recommended level:** 55, the level of the older full run. The core script's Katerina the Cleaner note tunes her Grievous Garrote bleed to 120 a
  tick for a level 50–55 group; no run has tested a lower level.
- **Group:** dungeon, a five-man party: one tank, one healer and three damage dealers, all host bots.
- **Plan:** `alcaz_prison` (4 legs, 92 steps, 36 pulls, 5 boss steps, 81 unit rows).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Let the healer drink in the corridor before Tidemistress Ca'zass. Draw her to the corridor, watch for Blizzard
  and Frost Nova, and be ready for the Enchantresses that join her.
- Click the cell doors and prison gates on your way. The first gate shuts by itself after 3 seconds. The Maximum Security Door needs
  its key (item 263992) or Lockpicking 250.
- Pull the farther Enchantress on her own after the nearby pack. Wait for The Questioner to walk into reach.
  Watch for Drain Life. Go back through the guard and hound packs to Overseer Wrex. Nearby hounds can join him.
- Take the corridor pulls into the lower block. At Katerina the Cleaner, kill the Chaplain first and keep an eye
  on the tank's health through Grievous Garrote.
- Let the healer drink before Blazeroar. At low health he turns into a dragon and heals to full. Stay out of his
  Flame Breath if you aren't tanking. Lead the corridors yourself. The bots won't take the route on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start alcaz_prison`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> alcaz_prison
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The first step is the route point on the entrance side of the
map (-8796.800 2838.100 29.900). The plan has door rows and no object, loot or event rows. One door needs a key; see
[Doors](#doors).

The pinned core restores Tidemistress Ca'zass's creature spawn (entry 255997, guid 48186004), and
`2026_12_19_01_tortoisebots_alcaz_prison_cazass_spawn.sql` carries the same row for a world without the core custom
file. Without one of them the Ca'zass boss step has no spawn to stand on.

## The route

The plan is four legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `questioner` | 36 | 16 | The entrance side of the map, three pull groups, the Tidemistress Ca'zass boss step at seq 7, then thirteen more pulls to The Questioner. |
| 1 | `wrex` | 14 | 8 | The walk back from The Questioner's room, the guard and Slavering Hound packs, then Overseer Wrex. |
| 2 | `katerina` | 35 | 10 | The long walk back and down into the lower block, its corridor packs, then Katerina the Cleaner with her Chaplain. |
| 3 | `blazeroar` | 7 | 2 | The last two packs, then Blazeroar. |

Leg 0 opens at seq 0 (-8796.800 2838.100 29.900) and clears pull groups 0-2 (group 0 is one 255377; group 1 is 255995
and 255377; group 2 is two 255377). The party then walks to a corridor stand (seq 6), shoots Tidemistress Ca'zass from
it (seq 7), goes back to it as the fight point (seq 8) and walks to a firing stand (seq 9). Group 3 is two pulls: two
255995, one 255373 and one 255377 (seq 10), then the far Enchantress (255373) alone behind a cell door (seq 12). Group 4
is two 255995 and one 255377 (seq 14), then the 255309 in the shut cell (seq 16). Group 5 is two 255995, one 255373 and
one 255309 (seq 18), then the 255995 in the shut cell (seq 20). After it come groups 6-12 (packs of 255995, 255309,
255377, 255276, 255367, 255364 and 255271), and the leg closes on The Questioner at seq 35.

Leg 1 goes back through a prison gate and clears eight pull groups on the way to Overseer Wrex: packs of 255995, 255373,
255309, 255377 and Slavering Hounds (255267), including a four-unit group 5 and a four-unit group 6. Leg 2 takes the walk
to the lower block and ten pull groups (255271, 255276, 255262, 255377, 255366, 255364 and 260386) across two corridor
stretches before Katerina the Cleaner at seq 34. Leg 3 clears two pulls before Blazeroar: group 0 is two 255377 and one
255262; group 1 is 255377, 255271, 255369, 255364 and 255262.

## Doors

The lead bot opens these doors in a bot-led run. At a plain-click door that shuts early, bots gather on their side before reopening it and crossing together.

| Leg / step | Door (object) | How it opens |
| :---: | :--- | :--- |
| 0 / seq 12 | Cell Door (650882) | a click |
| 0 / seq 16 | Cell Door (650881) | a click |
| 0 / seq 20 | Cell Door (650880) | a click |
| 0 / seq 28 | Prison Gate (649551) | a click; it shuts by itself after 3 seconds |
| 0 / seq 30, leg 1 / seq 1 | Prison Gate (649552) | a click |
| 2 / seq 13 | Maximum Security Door (649547) | its key (item 263992) or Lockpicking 250 |
| 2 / seq 19 | Cell Door (652329) | a click |

At doors that close after 3 seconds, the route uses these walk points:

- Leg 0, seq 29 stops farther before the second Prison Gate.
- Leg 1, seq 0 stops farther before the second Prison Gate on the way back.
- Leg 1, seq 1 walks farther past the second Prison Gate on the way back.
- Leg 2, seq 18 stops farther before the Cell Door.
- Leg 2, seq 20 walks out past the Cell Door.
- Leg 0, seq 31 walks through the second Prison Gate before the bow pull.

The Maximum Security Door is the only way to the second half of leg 2. With `AiPlayerbot.DungeonRunGiveItems = 1` (the
default) a bot-only run gives the bots the key at the start, if the server has the item; without it only a rogue with
Lockpicking 250 opens the door.

## Bosses and the events

Five boss steps ship, one per listed encounter. Map 2994 has no `ai_boss_tactic` rows, and the plan's `cc_priority`,
`cc_always` and `kill_first` lists are empty; the tank picks each boss up and the party fights it with its ordinary
class AI.

| Encounter | Leg / step | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Tidemistress Ca'zass (255997) | 0 / seq 7 | A stand pull from the corridor on her spawn (-8797.000 2965.600 18.700), radius 20, timeout 0, no `entries`, after a rest to 90 %. Class AI fights her. | Frostbolt Volley (8398, cast on herself and damaging enemies around her), Frost Nova (15532, self) and Blizzard (8364, random ground spell; the live 1271375 would make an area trigger no client or server data has). On engage two Strashaz Enchantresses (255373) within 15 yd join her. Timers are inferred. |
| The Questioner (256236) | 0 / seq 35 | Pulled as a boss step after pull groups 0-12; radius 20, 90 s timeout. He patrols two waypoint nodes and the boss step waits for him. Class AI fights him. | Rend (12054, tank, aura) and Drain Life (17620, random target within 30 yd). Timers are inferred. |
| Overseer Wrex (255391) | 1 / seq 13 | Pulled as a boss step after 8 pulls; radius 45, timeout 0, and `entries` 255267 (Slavering Hound). Class AI fights him. | Battle Shout (9128) on himself and Mortal Strike (16856) on the tank; on engage he calls any Slavering Hound (255267) within 15 yd. Timers are inferred. |
| Katerina the Cleaner (257016) | 2 / seq 34 | Pulled as a boss step after 10 pulls; radius 25, timeout 0, `entries` 255262 (Alcaz Chaplain), with one Chaplain (255262) as the boss step's `first` unit row. Class AI fights her. | Deadly Poison (3583) and Grievous Garrote (1271761) on the tank (the garrote bleed is raised to 120 a tick for a level 50-55 group); on engage the two Alcaz Chaplains (255262) within 15 yd join her. Timers are inferred. |
| Blazeroar (255702) | 3 / seq 6 | Pulled as a boss step after 2 pulls; radius 30, timeout 300 s, no `entries`. Class AI fights him. | Wears Illusion (1267176) as Zarla Ober (255707): Fireball (12466, random) and Flamestrike (18399, random ground). At 30% health he casts Reveal Form (1275847), which removes the illusion and heals him in full; from there he fights as the dragon: Thrash (3391), Flame Breath (9573, front cone), Searing Scales (1271604), Fear (1271593) and Enrage (15716; first at 28 s, matching the live emote). Timers are inferred. |

## The Ca'zass boss step

The base `alcaz_prison` export had four boss steps and left Tidemistress Ca'zass (255997) out because the older world
database had no spawn for her. The pinned core restores her creature row (guid 48186004, entry 255997, map 2994, at
-8797.0 2965.6 18.7), so `2026_12_19_00_tortoisebots_plan_alcaz_prison_cazass.sql` upserts the `ai_dungeon_boss` row
(2994, 255997, '') and inserts one boss step at leg 0 seq 11, right after the nearest route point leg 0 seq 10
(10.27 yd; seq 8 is 10.76 yd away and the old seq 12 move, now seq 13, is 11.53 yd away). The old leg 0 seq 11-23
shift to seq 12-24, and the step carries one boss unit row at her spawn, radius 20 and no `entries`.
`2026_12_19_01_tortoisebots_alcaz_prison_cazass_spawn.sql` carries the same creature row with `INSERT IGNORE` for a
world without the core custom file. That file left a plan of four legs, 77 steps, 33 pulls, 81 unit rows and five boss
upserts. `2026_12_23_24_tortoisebots_plan_alcaz_prison_cazass_first.sql` moves her boss step to leg 0 seq 7, ahead of
pull group 3, and splits that group into two pulls, giving 80 steps and 34 pulls. On core 0.1.43 group 3 hits much
harder, and from the old approach point Ca'zass stood 13.5 yards off and joined it.
`2026_12_26_10_tortoisebots_plan_alcaz_prison_doors.sql` then adds the walk rows at the cell doors and gates, splits pull
groups 4 and 5 for the enemy in a shut cell and adds the door rows, giving 91 steps and 36 pulls.
`2026_12_27_00_tortoisebots_plan_alcaz_prison_timed_doors.sql` moves the six walk points listed under [Doors](#doors)
and adds a walk through the second Prison Gate before the bow pull, giving 92 steps and 36 pulls.

## Known limits

- **The route changed on 26 December.** The door rows were added so that nobody walks through a shut door.
- **Two full runs before the door rows.** The 80-step plan has been run end to end twice, once on core 0.1.43 and once on 0.1.44, both at level 55, with `DungeonRunAutoCc = 0`, the sight
  pull and stall guards on and `DeferredOpenAnyStep = 1`.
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
- **A waived boss gives no kill credit.** `.tb run status <leader>` names a waived boss; do not read
  the end note as a kill.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
