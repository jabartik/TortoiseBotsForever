---
id: play-dungeons-ruins-of-lordaeron
title: "Ruins of Lordaeron Guide"
category: play
summary: "The Ruins of Lordaeron route for the run leader on map 2999, with its level-60 party, five legs, 183 steps, 141 pulls, four boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, ruins-of-lordaeron, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: ruins_of_lordaeron
map: 2999
dungeon: "Ruins of Lordaeron"
order: 28
reference_order: 31
level: 60
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 183 of 183 steps, 141 of 141 pulls, all four bosses and the Abandoned hold, 0 deaths, 0 wipes, 0 pauses, 0 helps"
reference_bosses: "Witherfang (250483), The Baron (250660), Rath'mael (250657), The Abandoned (250631, event hold), Bjork (256097)"
players_blurb: "The route, five legs, 141 pulls, 4 boss steps, the run keys, the weak spots and the level-60 run."
guide_blurb: "the five legs, 141 pulls and 4 boss steps, run to the end at level 60"
---

# Ruins of Lordaeron Guide

**PROOF:** passed once, on 23 December 2026, at level 60 on core 0.1.44: all 183 steps, all 141 pulls, all four bosses and
the Abandoned hold, with no deaths, no wipes, no pauses and no help, in 55 minutes.
That full run used the pull radii from before the 26 December trials.

The Ruins of Lordaeron is a Forever-only dungeon on map 2999. The `ruins_of_lordaeron` plan has been run end to end at level 60 on its first full run.

- **Recommended level:** 60 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `ruins_of_lordaeron` (5 legs, 183 steps, 141 pulls, 4 boss steps).
- **Time:** about 55 min in the run on ForeverCore 0.1.44 (57 min in the earlier run).

## If you lead yourself

- Gather your four bots at the entrance before you go in. Wait until everyone is out of combat.
- Clear the opening packs to **Witherfang**. On the way to **The Baron**, watch for the wanderer joining the next pull.
- On the way to **Rath'mael**, wait for the patrols to come around and pull them separately. Watch for enemies that flee
  and stop between fights when the healer needs mana.
- Stay with the party for **The Abandoned** and finish its whole group before moving on.
- Clear the last packs and fight **Bjork**, who can flee when low on health. Lead the way. The bots won't follow the route
  on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start ruins_of_lordaeron`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> ruins_of_lordaeron
```

The plan's first step stands at 1804.150 149.174 71.596. It needs no key and no player hand.



- **Entrance.** The run of 7 December could not use `.tb enter`. The server-side entrance needs
  `TortoiseBots.Run.EnterServerAreaTriggers`, off by default. With the default, teleport the party onto the first step
  with `.tb tele party <LeadBot> 2999 1804.15 149.174 71.6`.
- **The commander stays outside.** In the run of 7 December the commander stood outside the instance at level 1; the run does not need it inside.
- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 7 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 7 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 57 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is five legs, and the run plays them in order. Steps and pulls are the plan's own rows.

On 26 December, the two pulls in leg 1 at seq 7 and 8 (run steps 26 and 27) changed from 10 to 6 yards
and from 15.5 to 39 yards. Both live attempts with the old rows and all five with the new rows finished without
a death. The second wait for the wanderer went away, and the trial took 115 to 125 seconds with the new
rows, down from 136 to 141 seconds. In two of the five trials the wanderer joined the next pack for a
four-enemy fight. The lowest party health was 95%.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `witherfang` | 19 | 16 | 16 pulls, boss step Witherfang (250483) at seq 18. |
| 1 | `the_baron` | 51 | 45 | 45 pulls, boss step The Baron (250660) at seq 50. |
| 2 | `rathmael` | 75 | 57 | 57 pulls, boss step Rath'mael (250657) at seq 74. |
| 3 | `the_abandoned` | 17 | 12 | 12 pulls, an event hold at seq 16. |
| 4 | `bjork` | 21 | 11 | 11 pulls, boss step Bjork (256097) at seq 20. |

## The bosses

The plan carries four boss steps. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Witherfang (250483) | 0 / 18 | Boss step at the end of leg 0, timeout 120 s. |
| The Baron (250660) | 1 / 50 | Boss step at the end of leg 1, timeout 120 s. |
| Rath'mael (250657) | 2 / 74 | Boss step at the end of leg 2. |
| The Abandoned (250631 and its pack) | 3 / 16 | The party fights the event on the spot, with a 600 s timeout. |
| Bjork (256097) | 4 / 20 | Last boss step, timeout 480 s. |

In the run of 7 December Bjork fled at 23% health and the run went on and killed him.

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **One pack ended outside its band.** At step 139 (leg 2) the pack ended with a unit 21.5 yd from the centre, outside the 20 yd band; it did not stop the run.
- **One pull was not taken.** The pull at step 120 (unit 250654) stayed alive at 100% and holds; another pack was fought instead.
- **Fleeing units.** Victims fled at 5 to 23% on steps 11, 45, 67, 105, 114, 120, 123, 149 and 167; the lowest party health of the run was 95%.

## Proof

- **Proof run (2026-12-23, level 60, core 0.1.44):** 183 of 183 steps in 55 minutes, 141 of 141 pulls, all four bosses and the Abandoned hold done, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-07, level 60):** 183 of 183 steps in about 57 minutes, all 141 pulls, the four boss steps and the Abandoned hold done, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## The patrol waits of leg 2

Run steps 104 and 106 now wait up to 180 seconds for their patrol, a whole lap, instead of 60. Steps 100 to 109 were
played 3 times of 3 at level 60 on core 0.1.43 with these rows: 0 deaths, 0 wipes, 0 pauses. A full run on core 0.1.44 with these
rows then finished 183 of 183 steps with all four bosses dead, 0 deaths, 0 wipes and 0 pauses.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
