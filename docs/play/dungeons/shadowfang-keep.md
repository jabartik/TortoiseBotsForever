---
id: play-dungeons-shadowfang-keep
title: "Shadowfang Keep Guide"
category: play
summary: "The Shadowfang Keep route on map 33, with 324 steps, 62 pulls, eight bosses and the level-24 run."
tags: [guide, dungeon, shadowfang-keep, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: shadowfang_keep
map: 33
dungeon: "Shadowfang Keep"
order: 22
reference_order: 24
level: 24
proof: "full run"
proof_date: "2026-12-27"
proof_note: "324 of 324 steps, all eight bosses, no deaths, wipes, pauses or help, and no one under a floor for more than 2 seconds"
players_blurb: "The route, ten legs, 62 pulls, 8 boss steps, the run keys, the weak spots and the level-24 full-run proof."
guide_blurb: "the ten legs, 62 pulls and 8 boss steps, with full-run results"
---

# Shadowfang Keep Guide

**PROOF** The strict run on 27 December 2026, on the shipped rows, completed all 324 steps and defeated all eight bosses, with no deaths,
wipes, pauses or help, and nobody went through a shut door. Known fault in looks: near the last stairs some bots climb a few yards through the air or a floor to reach the tank.

Shadowfang Keep is the Silverpine dungeon on map 33. The `shadowfang_keep` plan has been run to the end at level 24 with all eight bosses dead and 0 wipes. An earlier run at level 22 was much rougher; see the weak spots.

- **Recommended level:** 24 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan** `shadowfang_keep` (10 legs, 324 steps, 62 pulls, 8 boss steps).
- **Time** About 56 minutes in the 25 December run.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Pull the lever at the **Cell Door** and enter the corridor to fight **Rethilgore**.
- Open your faction's cell with its lever and ask the prisoner to open the **Courtyard Door**. Wait for it to open.
- Fight **Razorclaw the Butcher**, **Baron Silverlaine** and **Commander Springvale** in that order. Let the healer drink
  before entering Springvale's room.
- Use the lever on your side of the **Courtyard Door**. Lead the bots across the yard and on to **Odo the Blindwatcher**.
  Click the levers yourself when you lead.
- Let the healer fill up below the stair to **Fenrus the Devourer**. Climb together and clear the packs on the way up.
- After Fenrus, wait for the four Voidwalkers and kill them all. The last one opens the **Sorcerer's Gate**.
- Clear the pack behind the gate and kill **Wolf Master Nandos** to open **Arugal's Lair**. Fight **Archmage Arugal** and
  interrupt Void Bolt if you can.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start shadowfang_keep`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> shadowfang_keep
```

The plan's first step stands at -231.683 2111.820 76.994. It needs no key and no player hand.


- **Cell doors.** Leg 0 uses lever 101811 and waits for gate 18935 before the first boss.
- **Alliance prisoner.** Leg 1 uses lever 18901, waits for gate 18936, then speaks to prisoner 3850 at his cell.
- **Horde prisoner.** Leg 1 uses lever 18900, waits for gate 18934, then speaks to prisoner 3849 at his cell.
- **Courtyard Door.** The party waits up to 90 seconds for the prisoner to open door 18895, then walks through it into
  the yard. Leg 4 uses lever 101812 on the yard side for the later crossing.
- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `720` | `720` | The 25 December run took 56 minutes. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | `1` | The sight pull. |
| `TortoiseBots.Run.OwnStepsShutDoors` | `1` | `1` | Holds certain bot moves at shut doors, up to a time limit. |
| `TortoiseBots.Run.RetryRefusedMove` | `1` | `1` | A refused move is tried again. |
| `TortoiseBots.Run.DeferredOpenAnyStep` | `1` | `1` | Shipped at this value. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is ten legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `rethilgore` | 10 | 4 | 4 pulls, lever 101811 and the Cell Door 18935 wait at seq 7-8, boss step Rethilgore (3914) at seq 9. |
| 1 | `razorclaw_the_butcher` | 47 | 17 | Cell gate, prisoner and yard door, then 17 pulls and the boss at seq 46. |
| 2 | `baron_silverlaine` | 17 | 9 | 9 pulls, boss step Baron Silverlaine (3887) at seq 16. |
| 3 | `commander_springvale` | 16 | 3 | 3 pulls, boss step Commander Springvale (4278) at seq 15. |
| 4 | `courtyard_door` | 24 | 0 | lever 101812 and its Courtyard Door wait at seq 22-23. |
| 5 | `odo_the_blindwatcher_yard` | 79 | 8 | 8 pulls, no cell detour. |
| 6 | `odo_the_blindwatcher` | 63 | 4 | 4 pulls, boss step Odo the Blindwatcher (4279) at seq 62. |
| 7 | `fenrus_the_devourer` | 45 | 12 | 12 pulls up the stair, boss step Fenrus the Devourer (4274) at seq 35, the Sorcerer's Gate wait at seq 37 and the pack behind the gate at seq 38-44. |
| 8 | `wolf_master_nandos` | 14 | 2 | 2 pulls, boss step Wolf Master Nandos (3927) at seq 13. |
| 9 | `archmage_arugal` | 9 | 3 | the Arugal's Lair (18971) wait at seq 0, 3 pulls, boss step Archmage Arugal (4275) at seq 8. |

Eight courtyard walk points now cross solid floor (leg 4 steps 17–18, leg 5 steps 9–10 and 70–71, leg 6 steps 8–9).
Three northern yard pulls start from solid paving in leg 1, with one enemy pulled separately at step 43.
Four pulls leave the Black Rat (2110) alone.

## The bosses

The plan carries eight boss steps. The shipped boss-tactic SQL carries a row for Archmage Arugal. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Rethilgore (3914) | 0 / 9 | Boss step with adds 3861 and 3851 after four pulls and the Cell Door lever. |
| Razorclaw the Butcher (3886) | 1 / 46 | Boss step with adds 3875 and 2110. |
| Baron Silverlaine (3887) | 2 / 16 | Boss step. |
| Commander Springvale (4278) | 3 / 15 | Boss step. Springvale's room is the worst spot of the earlier run (see below). |
| Odo the Blindwatcher (4279) | 6 / 62 | Boss step with adds 3866 and 3868. |
| Fenrus the Devourer (4274) | 7 / 35 | Boss step. His death summons four of Arugal's Voidwalkers: the plan waits up to 120 s for no hostile, then waits up to 90 s for the Sorcerer's Gate (object 18972), which opens on the fourth, before pulling the pack behind it. |
| Wolf Master Nandos (3927) | 8 / 13 | Boss step. His death opens Arugal's Lair (object 18971). |
| Archmage Arugal (4275) | 9 / 8 | Last boss step; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Fenrus's leg in the 314-step run.** The run paused at step 281 after a pull spent more than 300 seconds out of
  combat with a rat still present. The tank died just before the pause and was revived in place.
- **Deaths in the 314-step run.** All four fallen party members were revived in place. The run counted no wipes.
- **Warning from the earlier run (level 22).** That run also reached the plan end but with 4 counted wipes, 10 pauses and 42 deaths. It wiped three times in Commander Springvale's room (step 66; 8 member deaths in 5 minutes triggered back-off pauses), again in Fenrus's leg at step 257, and once more at Arugal. Its wipe returns were refused in every logged case and the run revived the party in place. If your party is weaker than the party of the better run, expect trouble in those two rooms.
- **A leg 6 check passed later.** The progress notes record that the leg 6 check passed on 2026-12-08.

## The Fenrus stair on core 0.1.43

The walking data has two breaks of 1.5 and 2 yards on the stair of leg 7. The rows now walk the stair from the bottom
up, cross each break with a direct step, and rest and climb into the room of pull group 8 before fighting it. Run steps
236 to 300 were played 4 times of 4 at level 24 with these rows: 0 wipes, 0 pauses, 0 skips and one death in all (the
tank at step 236, before the changed rows). Once the priest went back by the ground floor at the first direct step and
caught up 36 seconds after the tank. A full run with these rows followed; see Proof.

## Proof

- **Strict full run (2026-12-27).** All 324 steps and eight bosses, no deaths, wipes, pauses or help, and no one under
  a floor for more than 2 seconds.
- **Full run with the rat walks (2026-12-26).** Completed 309 of 309 steps with one death, no wipes and no pauses.
  Two combat drops and three climbs were flagged during review.
- **Full run with the door rows (2026-12-25, level 24, core 0.1.44):** 309 of 309 steps in 56 minutes, all eight bosses
  dead, 0 deaths, 0 wipes, 0 pauses, 0 helps; a protection warrior, a priest, a mage, a rogue and a hunter. This run still
  had the three rat pulls.
- **Full run with the new leg 0 order (2026-12-23, level 24):** 319 of 319 steps in 64 minutes, 64 of 64 pulls, all eight
  bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps and no skipped pack. Leg 0 now fights the two packs on the way before
  the pack behind them (steps 0 to 39 were also played 3 times of 3). Legs 1 to 5 count two steps later than in the runs
  below.
- **Full run on core 0.1.43 (2026-12-23, level 24):** 319 of 319 steps in 61 minutes, all eight bosses dead, 63 of 64
  pulls, 0 deaths, 0 wipes, 0 pauses, 0 helps. The run skipped one pack itself in leg 0 (pull group 1).
  Unlike the older run below, it also had the sight pull on (`AiPlayerbot.DungeonRunLosPull = 1`), a time cap of 720
  minutes and `TortoiseBots.Run.DeferredOpenAnyStep = 1`.
- **Full run (2026-12-08, level 24):** 314 of 314 steps (the plan of that date) in 97.5 minutes, all eight bosses dead, 0 wipes, 1 pause (step 281) ended by one plain resume, 4 member deaths, no other help.

## Known limits

- **One full run per plan version.** Each is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
