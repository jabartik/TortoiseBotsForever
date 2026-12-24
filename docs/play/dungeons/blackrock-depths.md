---
id: play-dungeons-blackrock-depths
title: "Blackrock Depths Guide"
category: play
summary: "Draft Blackrock Depths route for the run leader on map 230, with its ten legs, 958 steps, 248 pulls, 11 boss steps, the run keys, the weak spots and the open stops; the dungeon is not finished."
tags: [guide, dungeon, blackrock-depths, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: blackrock_depths
map: 230
dungeon: "Blackrock Depths"
order: 30
reference_order: 5
level: 60
status: "Not finished. Run to the end of the live plan on 2026-12-21, played in five parts: 3 wipes, 4 pauses, 1 help; three fixes during the run"
players_blurb: "The draft route, ten legs, 248 pulls and 11 boss steps, the run keys and the open stops; not finished."
guide_blurb: "the ten legs, 248 pulls and 11 boss steps, a draft with open stops"
---

# Blackrock Depths Guide

**Draft. This dungeon is not finished.** No run has played the whole plan without wipes, pauses or helps. Blackrock Depths is the level-60 prison and city dungeon on map 230. One run, played in five parts with restarts, reached the end of the longer live plan, with wipes, pauses and one help.

- **Run level:** 60. Every recorded run used a level-60 party.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The recorded runs used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan on dev:** `blackrock_depths` (10 legs, 958 steps, 248 pulls, 11 boss steps).
- **Live plan:** The plan on dev has 958 steps. The recorded runs used a longer live plan of 953 steps that carries fixes not yet on dev, so every step number below is a step of the live plan, not of the dev plan.

## Horde quest "The Royal Rescue": read before the last leg

The run kills Princess Moira (8929) together with the Emperor, and the quest needs her alive. No setting or order spares her, so decide before the last leg, the throne room:

- To keep the run out of that leg, start it with `until leg emperor_dagran_thaurissan`, for example `.bot run start blackrock_depths until leg emperor_dagran_thaurissan` (bot-led runs only). The run stops before the leg's first step and the party stays where it stands.
- On a run that is already going, type `.bot run stop` before the last leg starts; `.bot run status` shows the step and the leg.
- `.bot run skip` does not spare her: it leaves out one step, and the plan still has steps in that room that can draw her.

After the stop the throne room is yours to play. This guide cannot promise that your bots leave her alone there: there is no order that keeps them off one creature.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> blackrock_depths
```

The plan's first step stands at 467.846 -14.689 -68.216.

- **Give every member coin for Rocknot's Ale.** The live plan buys it at the bar (quest 4295); the dev plan has no quest or vendor row for it. The recorded setups gave each member 10,000 copper or more, and the progress notes record a segment that stopped at step 703 for lack of that money.
- **`TortoiseBots.Run.LootAheadInCombat`**, which some run notes name, is on by default since 1.0 and is not listed
  above.
- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The recorded runs set these. Keys not listed stay at their shipped values.

| Key | Recorded value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | `1` | Shipped at this value since 1.0. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `720` | `720` | The runs used 720 (one earlier run used 420). The progress notes put a full run at about five hours. |
| `TortoiseBots.Run.TetherIdleGuard` | `1` | `1` | Shipped at this value since 1.0. |
| `TortoiseBots.Run.LootAheadOnDeath` | `1` | `1` | Turned on for the runs (the torch loot of leg 8). |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan on dev is ten legs, and the run plays them in order.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `high_interrogator_gerstahn` | 74 | 30 | 30 pulls, boss step High Interrogator Gerstahn (9018) at seq 73. |
| 1 | `houndmaster_grebmar` | 391 | 69 | 69 pulls, boss step Houndmaster Grebmar (9319) at seq 390. |
| 2 | `bael` | 42 | 5 | 5 pulls, boss step Bael'Gar (9016) at seq 41. |
| 3 | `general_angerforge` | 55 | 21 | 21 pulls, boss step General Angerforge (9033) at seq 54. |
| 4 | `golem_lord_argelmach` | 58 | 11 | 11 pulls, boss step Golem Lord Argelmach (8983) at seq 57. |
| 5 | `lord_incendius` | 65 | 24 | 24 pulls, boss step Lord Incendius (9017) at seq 64. |
| 6 | `fineous_darkvire` | 17 | 12 | 12 pulls, boss step Fineous Darkvire (9056) at seq 16. |
| 7 | `ambassador_flamelash` | 105 | 12 | 12 pulls, the bar door quest, boss step Phalanx (9502) at seq 34, boss step Ambassador Flamelash (9156) at seq 104. |
| 8 | `magmus` | 133 | 52 | 52 pulls, a gossip step at seq 22, an event hold at seq 23, the braziers at seq 60 and 66, an event hold at seq 103, boss step Magmus (9938) at seq 111. |
| 9 | `emperor_dagran_thaurissan` | 18 | 9 | 9 pulls, boss step Emperor Dagran Thaurissan (9019) at seq 16. |

## The bosses

The shipped boss-tactic SQL carries no row for the bosses of this map: a boss step gives the party its target and the fight is ordinary class AI. Leg 8 also runs the Seven event (Doomrel, gossip menu 1947 first option, then a hold of up to 900 s and a wait for the exit door 170577), loots the Flame Keeper torch (item 11885) three times, lights two braziers (174744 and 174745) and waits for both golem doors (170573 and 170574).

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| High Interrogator Gerstahn (9018) | 0 / 73 | Boss step with adds 8912, 8890 and 8921. |
| Houndmaster Grebmar (9319) | 1 / 390 | Boss step with add 8921. |
| Bael'Gar (9016) | 2 / 41 | Boss step. |
| General Angerforge (9033) | 3 / 54 | Boss step with add 8901. |
| Golem Lord Argelmach (8983) | 4 / 57 | Boss step with adds 8906 and 8907. |
| Lord Incendius (9017) | 5 / 64 | Boss step. |
| Fineous Darkvire (9056) | 6 / 16 | Boss step with adds 8897 and 8905. |
| Phalanx (9502) | 7 / 34 | Boss step (timeout 300 s) after the plan waits up to 120 s for the Bar Door (object 170571): the Phalanx event. |
| Ambassador Flamelash (9156) | 7 / 104 | Boss step. |
| Magmus (9938) | 8 / 111 | Boss step after both braziers and the golem doors. His death opens the throne door (object 170575), which the plan waits up to 120 s for. |
| Emperor Dagran Thaurissan (9019) | 9 / 16 | Last boss step; the plan ends here. |

## The group 14, arena and brazier rows on core 0.1.43

Leg 1 now fights pull group 14 on a point away from a patrol's lap after a full rest, and rests before the arena packs.
Leg 8 opens brazier 174745 straight after 174744 with the same torch, which lives 300 seconds; the old rows between
them stay behind as the fallback when the torch is missing, and the walk north after the braziers is gone. This order
needs `TortoiseBots.Run.DeferredOpenAnyStep = 1` (the shipped default since 1.0). With the key on, a later torch row is passed once no
brazier still needs a torch.

The braziers and Magmus are proven in three tries of 3 at level 60 (both braziers lit, Magmus dead, 0 wipes, 0 pauses;
the healer died twice in the third). The arena and group 14 rows were played twice each with 0 deaths, 0 wipes and
0 pauses. These are segment proofs: no full run has been played with these rows.

## The Anvilrage Patrols of core 0.1.44

ForeverCore 0.1.44 adds four standing Anvilrage Patrols (level 48 elite) inside four packs of leg 0 (steps 14, 36, 37
and 56). The plan names them in those pulls. Step 14 was three hounds and is now three hounds and an elite that can stun
the tank. These rows need ForeverCore 0.1.44 and were played live on it: steps 0-60 once.

## Weak spots and open stops

These are the places the recorded runs stopped or lost members. Step numbers are live-plan steps. They do not show that the rest of the plan is safe.

- **Leg 1, steps 190 and 325.** Step 190 paused for line of sight (the stand was moved). At step 325 a leg 1 pull wiped the party before the 8921 pull (Officers and Soldiers, 8893 and 8895).
- **Leg 2, step 479.** The group 2 and group 5 patrol pulls wiped the party once and paused the run; a live design fix gives the two pulls a stand with no walk.
- **Leg 7, steps 684 to 715.** A wipe on the way to the bar (step 686 in one run). In the run of 2026-12-22 two leg 1 patrols killed two hours earlier had respawned (the packs of this map have a respawn of 7,200 s), the plan rows for them found no matching spawn and were skipped, and the party wiped at step 692. A scout restart then wiped in the Grim Guzzler at step 715 (Hammered Patrons).
- **Leg 8, the torch chains (steps 819 to 884).** The run loots item 11885 from Flame Keepers to open the braziers. One run paused at step 872 because the torch was missing; a GameMaster item grant recovered it and counted as a help. Reservists (8901) around the braziers kill members while the torches are carried.
- **Throne room, step 944.** A scout from step 900 reached the end with Magmus and the Emperor dead, but wiped at step 944: after the first fight the run held the step on Princess Moira (8929), who is not a unit of the row, walked back in and drew the Ambassador, Captain, Senators and the Emperor.

## Recorded runs

**No full run.** No run has played the whole plan with 0 wipes, 0 pauses and 0 helps.

- **Full run 44 (2026-12-20 to 21), run in five parts started at steps 0, 190, 479, 684 and 872:** reached the end of the then 947-step live plan with the Emperor and Magmus dead. Strict result: failed. 3 wipes (steps 325, 479, 686), 4 pauses (steps 190, 479, 684, 872), 3 lead fix files and 1 helper action.
- **Full run 47 (2026-12-22):** wiped at step 692 (respawned patrols) and paused; the restart as a scout wiped again at step 715. A parallel full run was stopped at step 476 on the lead's order.
- **Scout from step 900 (2026-12-22):** reached 951 of 951 steps of the live plan in 1,211 s with no pause and no helper during the run, but with 1 wipe (step 944) and 5 deaths; Magmus and the Emperor died.
- Other scout segments ran on 2026-12-22; they are not quoted here.

## Rows for core 0.1.44

Blackrock Depths: the rows of the full run of 12-24. These rows are not proven yet.

## Known limits

- **Draft plan.** The plan comment on dev still reads `plan v1, draft (not mapped, not live-checked)`; treat a stuck step as expected.
- **The dev plan lacks the live fixes.** The Rocknot's Ale quest rows, the leg 2 stand design and the leg 8 refills are on a branch, not on dev, so a run of the dev plan differs from the recorded runs.
- **The Emperor fight also kills Princess Moira.** The group finishes the throne room fight and kills her as well. A Horde player who needs the quest *The Royal Rescue* should not let the bots finish that fight; there is no option to spare her yet.
- **Respawns can outlast a slow run.** The packs of this map respawn after two hours; a run that takes longer between the leg 1 kills and the bar can meet the same patrols again.
- **The time cap matters.** A full run takes hours; the default `AiPlayerbot.DungeonRunMaxMinutes = 720` covers it, so do not set it lower.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
