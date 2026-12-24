---
id: play-dungeons-scarlet-cathedral
title: "Scarlet Monastery: Cathedral Guide"
category: play
summary: "The Scarlet Monastery: Cathedral route for the run leader on map 189, with its level-40 party, two legs, 99 steps, 53 pulls, its event hold, the run keys, the weak spots and the run."
tags: [guide, dungeon, scarlet-cathedral, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: scarlet_cathedral
map: 189
dungeon: "Scarlet Monastery: Cathedral"
order: 26
reference_order: 29
level: 40
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 99 of 99 steps, 53 of 53 pulls, the Mograine and Whitemane event done, 0 deaths, 0 wipes, 0 pauses, 0 helps; High Inquisitor Fairbanks waived"
reference_bosses: "High Inquisitor Fairbanks (4542) cannot be attacked in this world (his spawn flags hold him) and is waived; Mograine and Whitemane are the plan's event hold; the nave's packs that leg 0's route passes are pulled on the way in, one pack at a time"
players_blurb: "The route, two legs, 53 pulls, the event hold, the run keys, the weak spots and the level-40 run."
guide_blurb: "the two legs, 53 pulls and the event hold, run to the end at level 40"
---

# Scarlet Monastery: Cathedral Guide

**PROOF:** passed once, on 23 December 2026, at level 40 on core 0.1.44: all 99 steps, all 53 pulls and the Mograine and
Whitemane event, with no deaths, no wipes, no pauses and no help, in 42 minutes. High Inquisitor Fairbanks was waived.

The Cathedral is the last Scarlet Monastery wing, on map 189. The `scarlet_cathedral` plan has no boss step: High Inquisitor Fairbanks cannot be attacked in this world and is waived, and the plan ends with a hold on the Mograine and Whitemane event. It has been run end to end at level 40.

- **Recommended level:** 40 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_cathedral` (2 legs, 99 steps, 53 pulls, an event hold).
- **Time:** about 42 min in the run on ForeverCore 0.1.44.

## Before you start

The run leader is a GameMaster tool. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_cathedral
```

The plan's first step stands at 876.701 1322.550 18.089. It needs no key and no player hand.

- Keep 12 free bag slots per member: a run refuses to start with fewer.

**Run keys.** The run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 43 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is two legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `high_inquisitor_fairbanks` | 66 | 27 | 27 pulls. |
| 1 | `scarlet_commander_mograine` | 33 | 26 | 26 pulls, an event hold at seq 32. |

## The bosses

The plan has no boss step. Its two legs are `high_inquisitor_fairbanks` (66 steps, 27 pulls) and `scarlet_commander_mograine` (33 steps, 26 pulls, one hold).

| Encounter | Leg / seq | What the plan does |
| :--- | :---: | :--- |
| High Inquisitor Fairbanks (4542) | none | Not attacked: his spawn flags hold him, so the plan walks past him. |
| Scarlet Commander Mograine and High Priestess Whitemane (3976, 3977) | 1 / 32 | A hold with a 600 s timeout: the party fights the event's mobs on the spot until the instance data reads the event as done. The proof's hold lasted from about 2,384 s to 2,598 s and ended by itself. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Nave packs first.** Leg 0 pulls the nave packs one at a time on the way in (steps 2 to 6 and 12 to 33). The Myrmidon pull at step 4 and the nave stands at steps 5 and 6 passed at level 40 without a back-off.
- **Fleeing units.** The proof logged 16 'victim fled' fight ends (Centurion 4301, Wizard 4300, Monk 4540 and Champion 4302 fled repeatedly) but none dragged a pack into a wipe; the lowest party health was 53%.
- **One death.** The mage died at step 34 to a Scarlet Centurion (4301); there was no wipe.
- **A newer plan failed once.** The progress notes record a later run on a 76-step version of this plan that failed at step 22 on 2026-12-08. The plan on dev has 73 steps, the one run here; re-check before relying on it.

## Proof

- **Proof run (2026-12-07, level 40):** 73 of 73 steps in about 43 minutes, the Mograine and Whitemane event finished by itself, 1 death, 0 wipes, 0 pauses and 0 helps.

## Rows for core 0.1.44

The nave, the door and the last packs are now pulled from stands and fought back, with rests, so one pack comes at a time. The plan has 99 steps with them; step numbers in the runs described on this page are those of the earlier
rows. Proof: one full run on core 0.1.44 at level 40: 99 of 99 steps, 0 deaths, 0 wipes, 0 pauses, in 41.7 minutes. One of the new pulls (leg 0 seq 38/39) did not fire, because its pack came with an earlier pull.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
