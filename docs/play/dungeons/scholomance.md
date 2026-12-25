---
id: play-dungeons-scholomance
title: "Scholomance Guide"
category: play
summary: "Draft Scholomance route for the run leader on map 289, with its eleven legs, 639 steps, 132 pulls, 11 boss steps, the run keys, the weak spots and the open stops; the dungeon is not finished."
tags: [guide, dungeon, scholomance, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: scholomance
map: 289
dungeon: "Scholomance"
order: 32
reference_order: 21
level: 60
status: "Not finished. Segments only, no run to the end: the furthest run paused at step 559 of the live plan on 2026-12-22"
players_blurb: "The draft route, eleven legs, 132 pulls and 11 boss steps, the run keys and the open stops; not finished."
guide_blurb: "the eleven legs, 132 pulls and 11 boss steps, a draft with open stops"
---

# Scholomance Guide

**Draft. This dungeon is not finished.** No run has played the whole plan without wipes, pauses or helps. Scholomance is the level-60 dungeon on map 289. Only segments have been run; the Instructor Malicia room, the Jandice Barov leg and the legs after it are open.

- **Run level:** 60. Every recorded run used a level-60 party.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The recorded runs used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan on dev:** `scholomance` (11 legs, 639 steps, 132 pulls, 11 boss steps).
- **Live plan:** The plan on dev has 639 steps. The recorded runs used a longer live plan of 818 steps that carries fixes not yet on dev, so every step number below is a step of the live plan, not of the dev plan.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scholomance
```

The plan's first step stands at 190.819 126.329 137.227.

- **Clear the first hall in a full run.** A segment started at step 130 with part of leg 0 left alive wiped at step 169 when the party met those packs; a full run kills them in leg 0.
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The recorded runs set these. Keys not listed stay at their shipped values.

| Key | Recorded value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | `1` | Shipped at this value since 1.0. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `720` | `720` | The cap the runs used. |
| `AiPlayerbot.DungeonRunLowKillFirstPct` | `35` | `35` | A kill-first unit at or below 35% health gets priority. |
| `TortoiseBots.Run.StandHoldRecallSec` | `6` | `6` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.StandPullAdoptArrival` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.StandPullBodyAfterLap` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.PostClearTetherYd` | `12` | `12` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.BodyPullFloorFilter` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.FightBackRangedFollow` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.PatrolGateDirection` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.ChasePathCache` | `1` | `1` | Shipped at this value since 1.0. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan on dev is eleven legs, and the run plays them in order.

**A newer leg order, not yet played.** The newest plan files on this branch put the legs in a geographic order, so that no cleared hall is walked twice: Jandice Barov, Rattlegore, Vectus, Ras Frostwhisper, Instructor Malicia, The Ravenian, Lorekeeper Polkelt, Lady Illucia Barov, Doctor Theolen Krastinov, Lord Alexei Barov, Darkmaster Gandling (451 steps). No run has played it in this order. The hall Necrofiend is pulled a second time before the ghoul room; that needs `TortoiseBots.Run.RepullSharedSpawns` (on by default since 1.0; with `0` the row is skipped as not cleared). The table and the step numbers below are those of the older order.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `instructor_malicia` | 97 | 45 | 45 pulls, boss step Instructor Malicia (10505) at seq 96. |
| 1 | `the_ravenian` | 91 | 4 | 4 pulls, boss step The Ravenian (10507) at seq 90. |
| 2 | `lorekeeper_polkelt` | 69 | 1 | 1 pull, boss step Lorekeeper Polkelt (10901) at seq 68. |
| 3 | `lady_illucia_barov` | 96 | 14 | 14 pulls, boss step Lady Illucia Barov (10502) at seq 95. |
| 4 | `jandice_barov` | 61 | 18 | 18 pulls, boss step Jandice Barov (10503) at seq 60. |
| 5 | `rattlegore` | 32 | 23 | 23 pulls, boss step Rattlegore (11622) at seq 31. |
| 6 | `vectus` | 71 | 19 | 19 pulls, boss step Vectus (10432) at seq 70. |
| 7 | `ras_frostwhisper` | 20 | 3 | 3 pulls, boss step Ras Frostwhisper (10508) at seq 19. |
| 8 | `doctor_theolen_krastinov` | 69 | 2 | 2 pulls, boss step Doctor Theolen Krastinov (11261) at seq 68. |
| 9 | `lord_alexei_barov` | 32 | 3 | 3 pulls, boss step Lord Alexei Barov (10504) at seq 31. |
| 10 | `darkmaster_gandling` | 1 | 0 | boss step Darkmaster Gandling (1853) at seq 0. |

## The bosses

The shipped boss-tactic SQL carries rows for Instructor Malicia, The Ravenian, Lorekeeper Polkelt, Lady Illucia Barov, Rattlegore, Vectus, Ras Frostwhisper, Lord Alexei Barov and Darkmaster Gandling; Jandice Barov and Doctor Theolen Krastinov have none. For Darkmaster Gandling the rows always keep the tank on him and send the damage dealers at his Risen Guardians, a guardian on the healer first; they also walk a teleported member whose way back has no floor to the tank's spot instead of standing in the side room. With `TortoiseBots.Run.SideRoomGates = 1` (default off, not yet proven live) a bot never walks through a shut side-room gate during the fight: a member cut off from Gandling fights only what it can see, a healer included, and walks back when the gate opens, and the tank ignores the guardians at any distance.

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Instructor Malicia (10505) | 0 / 96 | Boss step. The room before him is still open. |
| The Ravenian (10507) | 1 / 90 | Boss step. |
| Lorekeeper Polkelt (10901) | 2 / 68 | Boss step after the Polkelt room pulls. |
| Lady Illucia Barov (10502) | 3 / 95 | Boss step. |
| Jandice Barov (10503) | 4 / 60 | Boss step. |
| Rattlegore (11622) | 5 / 31 | Boss step with add 10488. |
| Vectus (10432) | 6 / 70 | Boss step with adds 10433 and 10475. |
| Ras Frostwhisper (10508) | 7 / 19 | Boss step. |
| Doctor Theolen Krastinov (11261) | 8 / 68 | Boss step. |
| Lord Alexei Barov (10504) | 9 / 31 | Boss step with add 10489. |
| Darkmaster Gandling (1853) | 10 / 0 | Last boss step (timeout 180 s); the plan ends with him. |

## Weak spots and open stops

These are the places the recorded runs stopped or lost members. Step numbers are live-plan steps. They do not show that the rest of the plan is safe.

- **Hall patroller and lap guard (live steps 59 to 60).** The first run paused at step 59 ('a unit still fights at the firing stand of step 60') and near-wiped at step 60 (four of five died; the run recovered). After a live fix the second run passed steps 59 to 91 with no death.
- **Malicia room (live step 97).** A later segment stopped at the first centre pull on the 120 s timeout of an optional shot hold (since removed), with no death. The room has not been passed and Instructor Malicia has not been killed in a recorded run.
- **Polkelt room (live step 282).** A back-off pause with 8 deaths at the pull of the Spectral Researcher (10499); a later run passed step 282 and killed Polkelt.
- **Respawn wipe (live step 426).** The leg 0 lower hall packs respawn after two hours (7,200 s). A segment wiped at step 426 on packs killed two hours earlier; that was a setup effect, not a plan defect, and a full run slower than two hours will meet the same respawns.
- **Jandice Barov leg (live step 559).** A run from step 414 paused at step 559 with The Ravenian, Polkelt and Lady Illucia Barov dead; a fix request was written and is still open.

## Recorded runs

**No full run.** No run has played the whole plan with 0 wipes, 0 pauses and 0 helps.

- **Entrance segment, steps 0 to 91 (2026-12-22):** passed across two runs: run 1 stopped at step 59, run 2 passed step 59 to the room boundary after one live fix. 0 helps; no boss in that range.
- **Segment from step 130 (2026-12-22):** killed The Ravenian at step 220 (one death at step 218), paused at step 282, passed it on a later run and killed Lorekeeper Polkelt, then wiped at step 426 on respawned packs; a restart from step 414 killed Lady Illucia Barov and paused at step 559.
- **Earlier full runs (2026-12-20 to 21)** did not get past the first halls: one paused at step 13 on a patroller wait and one was ended at step 103.

## Known limits

- **Draft plan and fixes off dev.** The Polkelt room design, the hall patroller fixes and most of the run's changes are on a branch, not on dev; the dev plan is the older, shorter one and will stop where those runs stopped.
- **Legs 5 to 10 are unwalked in the recorded notes.** Rattlegore, Vectus, Ras Frostwhisper, Doctor Theolen Krastinov, Lord Alexei Barov and Darkmaster Gandling have boss rows but no recorded kill on the current plan.
- **The stand-pull keys were all on.** The eight `TortoiseBots.Run.*` keys above and `DungeonRunLosPull` shipped off then and are on by default since 1.0; the dev plan relies on them.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
