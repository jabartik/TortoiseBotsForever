---
id: "play-dungeons-stratholme-undead"
title: "Stratholme Undead Guide"
category: "play"
summary: "The undead-side route through Stratholme, with its gates, courtyard waves and six boss steps at level 60. Full run pending."
tags: [guide, dungeon, stratholme-undead, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "stratholme_undead"
map: 329
dungeon: "Stratholme (undead side)"
order: 18
reference_order: 28
level: 60
status: "Draft (not live-checked)"
players_blurb: "Six legs, 97 pulls and six boss steps at level 60. Full run pending."
guide_blurb: "six legs, 97 pulls and six boss steps at level 60, with a full run still pending"
---

# Stratholme Undead Guide

**Draft.** A full run of the shipped route has yet to be verified.

This guide covers the undead side of Stratholme (map 329). The `stratholme_undead` plan has six legs, 361 steps,
97 pulls and 313 unit rows.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Bring the Key to the City or Lockpicking 300 and open the *Service Entrance Gate* yourself. Clear street packs
  separately from their patrols. Circle back to Magistrate Barthilas. Watch for Crowd Pummel and loot his key if needed.
- Open the *Gauntlet Gate* yourself. Let the healer drink after the road and hall pulls. Fight Nerub'enkan, Maleki
  the Pallid and Baroness Anastari in that order. Watch for Encasing Webs, Ice Tomb and Banshee Wail.
- Wait for each boss to open one of the *ziggurat doors*. Go in and kill the acolytes to destroy its crystal. In the
  trap passage, be ready to fight plagued creatures when the gates close. They reopen by themselves.
- Rest before entering Slaughter Square. Make sure all three crystals are gone. Kill the abominations to summon
  Ramstein the Gorger. Clear the Mindless Undead, then wait for the Black Guards and the *inner gate* to open.
- Finish the waves and bring everyone inside before pulling Baron Rivendare. The gate shuts when the fight starts.
  Watch for Raise Dead. The bots won't open the locked gates or gather inside the last gate for you.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Level and party

- **Level** 60.
- **Party** Five bots with a tank, a healer and damage dealers. Use a warrior, bear druid or protection paladin as the tank.
- **You** A Game Master outside the party to start and watch the run.

## Before you start

1. Repair, stock food and water, and check ammunition if needed. Leave 12 ordinary loot slots free per bot.
2. Use group loot or need before greed. Bring the whole party inside the Service Entrance near the first point
   (`3636.060 -3636.820 138.697`) and let the bots finish buffing.
3. Make sure you can open the locked gates. The Service Entrance Gate (175368) and Gauntlet Gate (175357) take
   the Key to the City (12382) or Lockpicking 300. The key drops from Magistrate Barthilas, whom the route fights
   before crossing the Gauntlet Gate. Bring a key or a lockpicker to get through the Service Entrance. The shipped
   undead route has no key or door-opening row for the Gauntlet Gate, so be ready to open it before the party crosses.

## How to start the run

`<LeadBot>` is the tank that leads the party. `<Commander>` is your Game Master character.

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stratholme_undead
```

Use `.tb run status <LeadBot>` to check the current step. The shipped settings are enough to start the route.
Keep `AiPlayerbot.DungeonSelfClear = 1`, `TortoiseBots.Run.OwnStepsShutDoors = 1` and
`TortoiseBots.Run.FollowShutDoorWaitSec = 30` so the run is enabled and bots account for closed gates.

## The route

| Leg | Steps | Pulls | What it covers |
| :--- | ---: | ---: | :--- |
| 0 | 110 | 24 | Service Entrance streets. The party circles past Barthilas, clears street packs and patrols, then returns to fight him. |
| 1 | 148 | 27 | Road and hall patrols, the Gauntlet Gate, Nerub'enkan and the acolytes in his ziggurat. |
| 2 | 35 | 20 | The undead trap passage, street packs, Maleki and the acolytes in his ziggurat. |
| 3 | 26 | 12 | Back along the streets to Anastari and the acolytes in her ziggurat. |
| 4 | 34 | 14 | Three-crystal check, Slaughter Square abominations, Ramstein and the waves that follow. |
| 5 | 8 | 0 | The approach to the inner gate, the walk into the room and the Baron fight. |

## Bosses and events

The interrupt spells below are the ones named in the shipped tactics rows.

| Boss | What the route and tactics cover |
| :--- | :--- |
| Magistrate Barthilas | Crowd Pummel (10887). The route stays back on the first pass, then comes close enough to make him attackable. The tactics set positions for the healer and ranged bots. |
| Nerub'enkan | Encasing Webs (4962). His death opens door 175379. The run waits for the door and then pulls the acolytes inside. |
| Maleki the Pallid | Ice Tomb (16869). The plan prioritizes the adds and the tactics set positions for the healer, ranged and melee bots. His death opens door 175381, then the run pulls the acolytes inside. |
| Baroness Anastari | Banshee Wail (16565). Her death opens door 175380. The run waits for the door before pulling the acolytes inside. |
| Ramstein the Gorger | The last abomination's death opens door 175405 and summons him. The run allows up to 180 seconds for him to appear. |
| Baron Rivendare | Raise Dead (17473). Starting the fight shuts the inner gate (175796). |

- **Trap gates.** A nearby non-Game Master player or their pet triggers the pairs at the Scarlet-side passage
  (175351 and 175350) and undead-side passage (175355 and 175354). The script closes both gates of the pair,
  spawns plagued creatures after 2 seconds and reopens the gates after 20 seconds.
- **Ziggurats.** Killing the acolytes destroys each crystal. When all three crystals are gone, the way into
  Slaughter Square opens through portcullises 175374 and 175373. The run checks the crystals before moving on.
- **Slaughter Square.** The first abomination to engage closes portcullis 175374. Ramstein's death opens the
  Slaughter Square Gate (175358) on a timer and starts a wave of 34 Mindless Undead. After 60 seconds the script
  releases five Black Guards and opens 175405 and 175796. The run waits for 175796 to open, then pulls and checks
  the courtyard for surviving waves before proceeding.
- The last approach stops about 38 yards from the boss so bots can set their pets passive before moving inside.

## Known limits

- Some street and hall pulls wait for a patrol to come into range. Leave those pulls to the run leader.
- A party member still outside the final gate when combat starts can be shut out until the boss dies or the fight resets.
- The lead bot gathers within 1.5 yd of the point inside the gate and the other bots within 3.5 yd.
  If the boss is already down, the run ends the door gather even on the approach step.
- The full route still needs a completed run with all six boss kills and the party together through the last gate.

If the run pauses, use `.tb run status <LeadBot>` to see why. `.tb run resume <LeadBot>` retries the step, and
`.tb run stop <LeadBot>` ends the run. See the [run leader guide](../dungeon-run-leader.md) for the full commands.
