---
id: play-dungeons-lower-blackrock-spire
title: "Lower Blackrock Spire Guide"
category: play
summary: "Draft Lower Blackrock Spire route for the run leader on map 229, with its eight legs, 438 steps, 112 pulls, 8 boss steps, the run keys, the weak spots and the open stops; the dungeon is not finished."
tags: [guide, dungeon, lower-blackrock-spire, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: lower_blackrock_spire
map: 229
dungeon: "Lower Blackrock Spire"
order: 31
reference_order: 13
level: 60
status: "Not finished. Segment from step 85 to the end on 2026-12-22: 1 wipe, 5 deaths, stops at steps 100, 101, 409 and 417, two fixes during the run, Gizrul skipped"
players_blurb: "The draft route, eight legs, 112 pulls and 8 boss steps, the run keys and the open stops; not finished."
guide_blurb: "the eight legs, 112 pulls and 8 boss steps, a draft with open stops"
---

# Lower Blackrock Spire Guide

**Draft. This dungeon is not finished.** No run has played the whole plan without wipes, pauses or helps. Lower Blackrock Spire is the level-60 dungeon on map 229. One segment that started at step 85 reached the end of the live plan with seven of its eight bosses killed.

- **Run level:** 60. Every recorded run used a level-60 party.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The recorded runs used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan on dev:** `lower_blackrock_spire` (8 legs, 438 steps, 112 pulls, 8 boss steps).
- **Live plan:** The plan on dev has 438 steps. The recorded runs used a longer live plan of 428 steps that carries fixes not yet on dev, so every step number below is a step of the live plan, not of the dev plan.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> lower_blackrock_spire
```

The plan's first step stands at 65.783 -259.308 60.706.

- **Starting the party takes care.** In the recorded setups a free party (no run started) attacks on sight and walks back to the commander, and pulled Highlord Omokk's group before the run began. What worked: put the GameMaster commander on the start point first, then the party, and start the run at once.
- **The first 85 steps have no full run.** The recorded segment started at step 85 with the party placed there; the entrance and bridge crossing before it have not been played to the end in one run. The progress notes of 2026-12-21 say the 59 to 63 crossing needs a run-code fix and that a live proof got four of five members across.
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The recorded runs set these. Keys not listed stay at their shipped values.

| Key | Recorded value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `720` | `720` | The cap the runs used. |
| `AiPlayerbot.DungeonRunStandPullLeash` | `1` | `1` | Same as shipped. |
| `AiPlayerbot.DungeonRunFightTetherYd` | `30` | `30` | Same as shipped. |
| `TortoiseBots.Run.LedgeHold` | `1` | `1` | Turned on for the ledge and bridge fights. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan on dev is eight legs, and the run plays them in order.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `highlord_omokk` | 126 | 22 | 22 pulls, boss step Highlord Omokk (9196) at seq 125. |
| 1 | `shadow_hunter_vosh` | 88 | 23 | 23 pulls, boss step Shadow Hunter Vosh'gajin (9236) at seq 87. |
| 2 | `war_master_voone` | 98 | 32 | 32 pulls, boss step War Master Voone (9237) at seq 97. |
| 3 | `mother_smolderweb` | 40 | 5 | 5 pulls, boss step Mother Smolderweb (10596) at seq 39. |
| 4 | `quartermaster_zigris` | 34 | 4 | 4 pulls, boss step Quartermaster Zigris (9736) at seq 33. |
| 5 | `halycon` | 41 | 22 | 22 pulls, boss step Halycon (10220) at seq 40. |
| 6 | `gizrul` | 1 | 0 | boss step Gizrul the Slavener (10268) at seq 0. |
| 7 | `overlord_wyrmthalak` | 10 | 4 | 4 pulls, boss step Overlord Wyrmthalak (9568) at seq 9. |

## The bosses

The shipped boss-tactic SQL carries no row for the bosses of this map: a boss step gives the party its target and the fight is ordinary class AI.

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Highlord Omokk (9196) | 0 / 125 | Boss step. |
| Shadow Hunter Vosh'gajin (9236) | 1 / 87 | Boss step with add 9240. |
| War Master Voone (9237) | 2 / 97 | Boss step. |
| Mother Smolderweb (10596) | 3 / 39 | Boss step. |
| Quartermaster Zigris (9736) | 4 / 33 | Boss step. The recorded segment wiped once at the pull before him (live step 353). |
| Halycon (10220) | 5 / 40 | Boss step. |
| Gizrul the Slavener (10268) | 6 / 0 | A summoned boss with no spawn row; the plan waits up to 300 s for him within 75 yd and pauses if he is not found, and the comment says a missing summon must pause, never be waived. |
| Overlord Wyrmthalak (9568) | 7 / 9 | Last boss step; the plan ends here. |

## Weak spots and open stops

These are the places the recorded runs stopped or lost members. Step numbers are live-plan steps. They do not show that the rest of the plan is safe.

- **Way down from Omokk's hall (live step 100).** After Omokk the party stood on the upper floor, about 51 yd above the point where leg 1 begins, and the skip teleport was refused because the point was held by hostiles. A live fix moved the leg 1 start; it is not yet on dev. The step-101 rest then paused once on low mana and resumed.
- **Way down, the shipped row (not proven live):** the plan now brings the bot party from the hall past Omokk to the pit stairs with a `portal` row (see [the run guide](../dungeon-run-leader.md)); no path leads there. A real player in the party pauses the run. The pit pulls after it are not in the plan yet, so watch the party from the stairs on.
- **Zigris (live step 353).** One wipe: all five members died at the Zigris pull (a Bloodaxe Veteran, Warmonger and Zigris himself). The run returned to step 344 and killed him at step 364.
- **Halycon platform (live step 409).** The packs on the separate island over the scorpid pit caused a back-off pause (8 member deaths in 5 minutes). A live fix turned those rows into a rest and moves and dropped seven trash units; it is not yet on dev.
- **Gizrul (live step 417).** The run paused for 300 s because he was not at his spot, and `.tb run skip` went past him. The status listed him dead but no kill is logged; he may have been summoned earlier when Halycon died. This is unconfirmed, so a skipped Gizrul is not a kill.

## Recorded runs

**No full run.** No run has played the whole plan with 0 wipes, 0 pauses and 0 helps.

- **Segment from step 85 (2026-12-22):** reached 428 of 428 live steps with Omokk, Vosh'gajin, Voone, Smolderweb, Zigris, Halycon and Wyrmthalak dead. Not a pass: 1 wipe (step 353), stops at steps 100, 101 and 409, 2 live fixes, 2 resumes and 1 skipped boss. The last restart (from step 409) took 1,038 s with 0 deaths and 0 wipes.
- **Entrance check (2026-12-22):** a check of steps 0 to 58 was started; no result is recorded in the notes I read.

## Known limits

- **Draft plan and fixes off dev.** The two live fixes (leg 1 start, Halycon platform) and the scout rows are on a branch, not on dev, so the dev plan will stop where those runs stopped.
- **No full run from the entrance.** The entrance and bridge crossing have not been run to the end.
- **Gizrul is a summoned boss.** The reference table lists him; the run needs his summon to happen first.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
