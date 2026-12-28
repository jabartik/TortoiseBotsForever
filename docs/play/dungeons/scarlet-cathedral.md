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
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 99 of 99 steps, 53 of 53 pulls, the Mograine and Whitemane event done, 0 deaths, 0 wipes, 0 pauses, 0 helps, the locked Chapel Door open at each crossing; High Inquisitor Fairbanks waived"
reference_bosses: >-
  High Inquisitor Fairbanks has no boss step. Mograine and Whitemane are the plan's event hold. The nave's packs
  that leg 0 passes are pulled on the way in, one pack at a time.
players_blurb: "The route, two legs, 53 pulls, the event hold, the run keys, the weak spots and the level-40 run."
guide_blurb: "the two legs, 53 pulls and the event hold, run to the end at level 40"
---

# Scarlet Monastery: Cathedral Guide

**PROOF:** passed once, on 25 December 2026, at level 40 on core 0.1.44: all 99 steps, all 53 pulls and the Mograine and
Whitemane event, with no deaths, no wipes, no pauses and no help, in 38 minutes. The Chapel Door was open each time a bot
crossed it. High Inquisitor Fairbanks was waived.

The Cathedral is the last Scarlet Monastery wing, on map 189. The `scarlet_cathedral` plan has no boss step. It
walks past High Inquisitor Fairbanks and ends with a hold on the Mograine and Whitemane event. It has been run end
to end at level 40.

- **Recommended level:** 40 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `scarlet_cathedral` (2 legs, 99 steps, 53 pulls, an event hold).
- **Time:** about 38 min in the run on ForeverCore 0.1.44.

## If you lead yourself

- Gather your four bots within 40 yards of the Cathedral portal. Wait until everyone is out of combat before you go in.
- Bring the Scarlet Key from the chest by Arcanist Doan in the Library, or bring Lockpicking skill of 175.
- Unlock the **Chapel Door** yourself. Pull the nave packs back into the hall one at a time so they don't join.
  Watch for enemies that flee.
- Let the healer fill up between the nave pulls and again out of sight of Mograine before the final fight.
- Fight **Scarlet Commander Mograine** and **High Priestess Whitemane**. Lead the way and work the lock yourself.
  The bots won't do those jobs on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start scarlet_cathedral`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scarlet_cathedral
```

The plan's first step stands at 876.701 1322.550 18.089. The Chapel Door (104591) takes The Scarlet Key
(7146) or Lockpicking 175. With `AiPlayerbot.DungeonRunGiveItems = 1` (the default), the run lends missing keys to
a bot-only party. In the proof run the tank carried it. If you join the party, bring the key or use your own
Lockpicking. The Scarlet Key is in a chest by Arcanist Doan in the Library. The start needs no other player hand.

- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run set these in `aiplayerbot.conf` and `tortoisebots.conf`. The other version 1.0 settings stayed at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 38 min, inside the shipped cap. |
| `TortoiseBots.Run.HoldClearOfIdle` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.IdlePackFloor` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.StandPullLeaveLaterRow` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.SideRoomGates` | `1` | `1` | In `tortoisebots.conf`. |
| `TortoiseBots.Run.OwnStepsShutDoors` | `1` | `1` | Holds certain bot moves at shut doors, up to a time limit. |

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
| Scarlet Commander Mograine and High Priestess Whitemane (3976, 3977) | 1 / 32 | A hold with a 600 s timeout: the party fights the event's mobs on the spot until the instance data reads the event as done. The hold ends by itself. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Nave packs first.** Leg 0 pulls the nave packs one at a time on the way in, from stands with full rests, so that one pack comes at a time.
- **Fleeing units.** In older runs Centurion 4301, Wizard 4300, Monk 4540 and Champion 4302 fled often, but none dragged a pack into a wipe.
- **Low health.** In the proof run of 25 December the lowest party health was 53%, at step 98.

## Proof

- **Proof run (2026-12-25, level 40):** 99 of 99 steps in about 38 minutes, all 53 pulls, the Mograine and Whitemane event done, 0 deaths, 0 wipes, 0 pauses and 0 helps. The run opened the Chapel Door (104591) and it read open at every crossing. An earlier run of 23 December does not count, because the bots went through the locked door.
- **One pull.** One of the pulls (leg 0 seq 38/39) did not fire in the run of 23 December, because its pack came with an earlier pull.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
