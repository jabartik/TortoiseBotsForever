---
id: play-dungeons-shadowfang-keep
title: "Shadowfang Keep Guide"
category: play
summary: "The Shadowfang Keep route for the run leader on map 33, with its level-22 party, ten legs, 314 steps, 64 pulls, eight boss steps, the run keys, the weak spots and the proof."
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
level: 22
status: "Plan end reached, level 22, 2026-12-08 (4 wipes, 10 pauses, 10 helps; not clean)"
players_blurb: "The route, ten legs, 64 pulls, 8 boss steps, the run keys, the weak spots and the level-22 proof."
guide_blurb: "the ten legs, 64 pulls and 8 boss steps, plan end reached at level 22"
---

# Shadowfang Keep Guide

Shadowfang Keep is the level-22 Silverpine dungeon on map 33. The `shadowfang_keep` plan has been run to its end at level 22 with all eight bosses dead, but that run was not clean: it wiped and paused several times. Read the weak spots before you start.

- **Recommended level:** 22 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `shadowfang_keep` (10 legs, 314 steps, 64 pulls, 8 boss steps).
- **Time:** about 115 min in the run.

## Before you start

The run leader is a GameMaster tool. Bring the party into the instance, wait for it to land, bind it to its tank, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> shadowfang_keep
```

The plan's first step stands at -231.683 2111.820 76.994. It needs no key and no player hand.


- **Faction matters at the courtyard door.** Leg 4 talks to Sorcerer Ashcrombe for an Alliance party (menu 301, line 1) or to Deathstalker Adamant for a Horde party, then waits up to 60 s for the Courtyard Door (object 18895).
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The proven run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | `1` | Set it to `0`: every proven run used `0` (see the note below). |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `0` | Turned on for the proof. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `180` | The run took 115 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` ships as `1` in the dev `aiplayerbot.conf.dist`, but every proven run used `0`. Set it to `0`; the proven runs used `0`. The shipped default is still to be decided. Keep `AiPlayerbot.DungeonSelfClear` on. `AiPlayerbot.DungeonRunStandPullPreCc` was also set to `0` in the run; it has no effect in this build.

## The route

The plan is ten legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `rethilgore` | 5 | 3 | 3 pulls, boss step Rethilgore (3914) at seq 4. |
| 1 | `razorclaw_the_butcher` | 32 | 16 | 16 pulls, boss step Razorclaw the Butcher (3886) at seq 31. |
| 2 | `baron_silverlaine` | 17 | 9 | 9 pulls, boss step Baron Silverlaine (3887) at seq 16. |
| 3 | `commander_springvale` | 16 | 4 | 4 pulls, boss step Commander Springvale (4278) at seq 15. |
| 4 | `courtyard_door` | 28 | 0 | a gossip step at seq 25, a gossip step at seq 26. |
| 5 | `odo_the_blindwatcher_yard` | 91 | 10 | 10 pulls. |
| 6 | `odo_the_blindwatcher` | 63 | 4 | 4 pulls, boss step Odo the Blindwatcher (4279) at seq 62. |
| 7 | `fenrus_the_devourer` | 40 | 13 | 13 pulls, boss step Fenrus the Devourer (4274) at seq 37. |
| 8 | `wolf_master_nandos` | 18 | 3 | 3 pulls, boss step Wolf Master Nandos (3927) at seq 17. |
| 9 | `archmage_arugal` | 4 | 2 | 2 pulls, boss step Archmage Arugal (4275) at seq 3. |

## The bosses

The plan carries eight boss steps. The shipped boss-tactic SQL carries a row for Archmage Arugal. 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Rethilgore (3914) | 0 / 4 | Boss step with adds 3861 and 3851, right after the first three pulls. |
| Razorclaw the Butcher (3886) | 1 / 31 | Boss step with adds 3875 and 2110. |
| Baron Silverlaine (3887) | 2 / 16 | Boss step. |
| Commander Springvale (4278) | 3 / 15 | Boss step. The back-off pauses of the proof happened in front of this boss (see below). |
| Odo the Blindwatcher (4279) | 6 / 62 | Boss step with adds 3866 and 3868. |
| Fenrus the Devourer (4274) | 7 / 37 | Boss step. His death summons four of Arugal's Voidwalkers: the plan waits up to 120 s for no hostile, then waits up to 90 s for the Sorcerer's Gate (object 18972), which opens on the fourth. |
| Wolf Master Nandos (3927) | 8 / 17 | Boss step. |
| Archmage Arugal (4275) | 9 / 3 | Last boss step; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the proven setting.

## Known weak spots

- **Commander Springvale's room (step 66, leg 3).** Three wipes and two back-off pauses happened here in the proof (8 member deaths in 5 minutes: Haunted Servitor, Wailing Guardsmen, Springvale and Wolfguard). The run then revived the party and went on.
- **Fenrus's leg (steps 257 to 285).** One wipe at step 257, a back-off pause at step 257, a stalled partial route at step 259, and at step 285 a pause because the pack could not be reached from that floor. The run passed step 285 on a retry.
- **Wipe returns can be refused.** In all five logged cases the run said the return was refused (the run was paused with the return owed, or every recent point was held by hostiles) and revived the party in place instead.
- **Arugal.** The last fight cost one more wipe in the proof (the return was refused because of the pack at step 312); the boss died at step 313.
- **A leg 6 check passed later.** The progress notes record that the leg 6 check passed on 2026-12-08; no clean full run is recorded.

## Proof

- **Plan-end run (2026-12-08, level 22):** 314 of 314 steps in 115 minutes, all 64 pulls, all eight bosses dead, but with 4 counted wipes (the run's own note says 5), 10 pauses (each resumed by a helper) and 42 deaths. It is not a clean pass. An earlier run killed Arugal with one help and started at step 276.

## Known limits

- **One run.** The proof is one run on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control is off in the proof.** Set `AiPlayerbot.DungeonRunAutoCc = 0` as above; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
