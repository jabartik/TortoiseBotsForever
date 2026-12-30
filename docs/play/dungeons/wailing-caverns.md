---
id: play-dungeons-wailing-caverns
title: "Wailing Caverns Guide"
category: play
summary: "The Wailing Caverns route for the run leader on map 43, with its level-20 party, 31 legs, 303 steps, 87 pulls, seven boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, wailing-caverns, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: wailing_caverns
map: 43
dungeon: "Wailing Caverns"
order: 20
reference_order: 2
level: 20
proof: "full run"
proof_date: "2026-12-23"
proof_note: "earlier route on core 0.1.44: 302 of 302 steps, 87 of 87 pulls, all seven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, 31 legs, 87 pulls, 7 boss steps, the run keys, the weak spots and the level-20 run."
guide_blurb: "the 31 legs, 87 pulls and 7 boss steps, run to the end at level 20"
---

# Wailing Caverns Guide

**PROOF:** passed once, on 23 December 2026, at level 20 on core 0.1.44: all 302 steps, all 87 pulls and all seven bosses,
with no deaths, no wipes, no pauses and no help, in 87 minutes. The full run used the earlier 302-step route.

The proof keeps the step and pull numbers of the runs it describes.

Wailing Caverns is the cave dungeon on map 43. The bot dungeon finder offers it to both factions at levels 17-24.
The `wailing_caverns` plan has been run end to end at level 20, including the Naralex escort event and Mutanus the Devourer.

- **Recommended level:** 20 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `wailing_caverns` (31 legs, 303 steps, 87 pulls, 7 boss steps).
- **Time:** about 87 min in the run on ForeverCore 0.1.44 (93.6 min in the earlier run).
Leg 20 step 1 now walks to 34.8 473.7 -66.3 before the long point at -151.1 414.4 -72.6, so the back route walks
round the cave on foot; the proof ran the earlier 302-step route.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Watch for **Lady Anacondra** in the opening packs. Interrupt Sleep or Healing Touch if you can. Look for **Kresh**
  on his loop, then fight **Lord Cobrahn**. Interrupt Cobrahn's Druid's Slumber if you can.
- Continue to **Lord Pythas**, then **Skum**. Interrupt Pythas's Sleep or Healing Touch and Skum's Chained Bolt if you can.
- Gather the bots after the drop on the way to **Lord Serpentis**. Interrupt his Sleep or Healing Touch and watch for
  Grasping Vines at **Verdan the Everliving**. The Fanglords also cast Lightning Bolt.
- Walk back to the Disciple of Naralex near the entrance after the four Fanglords are dead. Let the healer fill up,
  then talk to the Disciple yourself. The bots won't start the escort.
- Stay beside the Disciple for the whole escort and defend him at each stop and through the ritual waves.
  If he dies, the event stops.
  Fight **Mutanus the Devourer** when he appears at the end.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start wailing_caverns`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> wailing_caverns
```

The plan's first step stands at -117.200 159.600 -77.400. It needs no key and no player hand.

- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 8 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 8 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 93.6 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is 31 legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `anacondra_a` | 13 | 10 | 10 pulls. |
| 1 | `anacondra_b` | 11 | 10 | 10 pulls. |
| 2 | `cobrahn_a` | 6 | 3 | 3 pulls. |
| 3 | `kresh` | 2 | 0 | boss step Kresh (3653) at seq 1. |
| 4 | `cobrahn_b` | 16 | 12 | 12 pulls. |
| 5 | `cobrahn_c` | 10 | 7 | 7 pulls, boss step Lord Cobrahn (3669) at seq 9. |
| 6 | `pythas_a` | 12 | 8 | 8 pulls. |
| 7 | `pythas_b` | 10 | 8 | 8 pulls. |
| 8 | `pythas_c` | 8 | 5 | 5 pulls, boss step Lord Pythas (3670) at seq 7. |
| 9 | `skum` | 14 | 11 | 11 pulls, boss step Skum (3674) at seq 13. |
| 10 | `west_column` | 11 | 9 | 9 pulls. |
| 11 | `serpentis` | 11 | 4 | 4 pulls, boss step Lord Serpentis (3673) at seq 10. |
| 12 | `verdan` | 2 | 0 | boss step Verdan the Everliving (5775) at seq 1. |
| 13-25 | `back_*` | 139 | 0 | The walk back out through the caverns, one leg per area, moves only. |
| 26 | `disciple` | 3 | 0 | an event hold at seq 1, a gossip step at seq 2. |
| 27 | `escort_ravagers` | 8 | 0 | an event hold at seq 7. |
| 28 | `escort_vipers` | 9 | 0 | an event hold at seq 8. |
| 29 | `escort_ritual` | 17 | 0 | an event hold at seq 15, an event hold at seq 16. |
| 30 | `mutanus` | 1 | 0 | boss step Mutanus the Devourer (3654) at seq 0. |

## The bosses

The plan carries seven boss steps. Lady Anacondra can join the early pulls. She has no separate boss step. The
shipped boss-tactic SQL carries rows for her, Lord Cobrahn, Lord Pythas, Skum, Lord Serpentis and Verdan the Everliving.

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Kresh (3653) | 3 / 1 | Boss step with a 300 s timeout; Kresh is skipped if he is still alive elsewhere after the wait. |
| Lord Cobrahn (3669) | 5 / 9 | Boss step with entry 8886 as an add. |
| Lord Pythas (3670) | 8 / 7 | Boss step with adds 5761 and 3840. |
| Skum (3674) | 9 / 13 | Boss step. |
| Lord Serpentis (3673) | 11 / 10 | Boss step with adds 3840 and 5756, after a hop down with no mesh link. |
| Verdan the Everliving (5775) | 12 / 1 | Boss step. |
| Mutanus the Devourer (3654) | 30 / 0 | Last step. A script summons Mutanus at the end of the escort event; his death is the step's own read (timeout 300 s). |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **The route walks the cave twice.** After Verdan the plan walks back out through the caverns (legs 13 to 25: moves only, no pulls) to the escort start, which is why it has 31 legs.
- **The escort event is run by the plan.** Leg 26 waits (up to 60 s) until the four Fanglords are dead, then talks to the escort NPC (menu 202, option 1) to start the event. Legs 27 to 29 hold for each wave (up to 240 s) and for the ritual waves (up to 300 s); a dead Disciple stops the event at that stop.
- **Hold events resolve themselves.** The run of 8 December logged 12 hold events (steps 16, 18, 21, 69, 75 and 116 among them), none a pause.
- **The run ends when the escort NPC is gone.** The last note of the run of 8 December was that the escort NPC despawned, the event ended and the run was done.

## Proof

- **Proof run (2026-12-23, level 20, core 0.1.44, earlier 302-step route):** 302 of 302 steps in 87 minutes, 87 of 87 pulls, all seven bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-08, level 20):** 302 of 302 steps in 93.6 minutes, 87 of 87 pulls, all seven bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
