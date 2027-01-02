---
id: "play-dungeons-stratholme-undead"
title: "Stratholme Undead Guide"
category: "play"
summary: "The undead-side route through Stratholme, with its gates, courtyard waves and six boss steps at level 60."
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
proof: "full run"
proof_date: "2026-12-26"
proof_note: >-
  core 0.1.44, 446 of 446 steps in 2 hours 30 minutes, six boss steps, 2 deaths, 0 wipes, 0 pauses, 0 helps,
  nobody through a shut door
players_blurb: "Six legs, 91 pulls and six boss steps at level 60, with one full run."
guide_blurb: "six legs, 91 pulls and six boss steps at level 60, proven once"
---

# Stratholme Undead Guide

**PROOF.** On core 0.1.44 a full run of the shipped route passed: 446 of 446 steps and 6 of 6 bosses in 2 hours 30
minutes, with 2 deaths, no wipe, no pause, no outside help and nobody through a shut door.

This guide covers the undead side of Stratholme (map 329). The `stratholme_undead` plan has six legs, 446 steps,
91 pulls and 315 unit rows.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Bring the Key to the City or Lockpicking 300 and open the *Service Entrance Gate* and the King's Square Gates
  yourself. Clear street packs separately from their patrols. Pass Magistrate Barthilas and leave him for later.
- King's Square Gate and the gate behind it close 3 seconds after you click them.
  Click again and wait until all bots are through.
- A healer who died and released waits outside the locked Service Entrance Gate. Type `.bot summon <bot>` or open the
  gate for him.
- Open the *Gauntlet Gate* yourself. Let the healer drink after the road and hall pulls. Fight Nerub'enkan,
  Magistrate Barthilas, Maleki the Pallid and Baroness Anastari in that order. Watch for Encasing Webs, Crowd Pummel,
  Ice Tomb and Banshee Wail.
- Wait for each boss to open one of the *ziggurat doors*. Go in and kill the acolytes to destroy its crystal. In the
  trap passage, be ready to fight plagued creatures when the gates close. They reopen by themselves.
- Slaughter Square is the hardest fight here with a player in the lead: see
  [Known limitations](../known-limitations.md#hard-places-when-you-lead-the-party). The Baron fight has its own
  steps for a leading player below.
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
2. Use group loot or need before greed. Bring the whole party near the first point, on the entrance side of the
   Service Entrance Gate (`3612.000 -3644.500 138.500`), and let the bots finish buffing.
3. Check how the locked gates will open. The Service Entrance Gate (175368), the King's Square Gates (175352 and
   175353) and the Gauntlet Gates (175357 and 175356) take the Key to the City (12382) or Lockpicking 300. The key
   drops from Magistrate Barthilas, whom the route fights after these gates. With a bot-only party and
   `AiPlayerbot.DungeonRunGiveItems = 1` (the default) the run gives a bot the key and opens them. With a player in
   the party, bring the key or use your own Lockpicking. See
   [keys and doors](../dungeon-run-leader.md#keys-and-doors) for the bot key switch.
   Gauntlet Gate 175357 closes again after use. It uses the keyed reopen rules.

## How to start the run

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start stratholme_undead`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the tank that leads the party. `<Commander>` is your Game Master character.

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
| 0 | 115 | 22 | The Service Entrance Gate, street packs and patrols and the King's Square Gates, past Magistrate Barthilas. |
| 1 | 163 | 32 | The King's Square Gates again, the Gauntlet Gates, patrols, the Scarlet-side trap, Nerub'enkan and his acolytes. |
| 2 | 87 | 21 | The undead trap passage, patrols, Magistrate Barthilas, Maleki and the acolytes in his ziggurat. |
| 3 | 38 | 10 | Back along the streets to Anastari and the acolytes in her ziggurat. |
| 4 | 35 | 6 | Three-crystal check, Slaughter Square abominations, Ramstein and the waves that follow. |
| 5 | 8 | 0 | The approach to the inner gate, the walk into the room and the Baron fight. |

## Bosses and events

The interrupt spells below are the ones named in the shipped tactics rows.

| Boss | What the route and tactics cover |
| :--- | :--- |
| Nerub'enkan | Encasing Webs (4962). His death opens door 175379. The run waits for the door and then pulls the acolytes inside. |
| Magistrate Barthilas | Crowd Pummel (10887). The Service Entrance Gate opens him onto his walk to the far square; the route passes his spawn on leg 0, clears the packs on the way and walks within 8 yd of the end of his walk before his boss row on leg 2, so his script clears the not-attackable flag. The tactics set positions for the healer and ranged bots. |
| Maleki the Pallid | Ice Tomb (16869). The plan prioritizes the adds and the tactics set positions for the healer, ranged and melee bots. His death opens door 175381, then the run pulls the acolytes inside. |
| Baroness Anastari | Banshee Wail (16565). Her death opens door 175380. The run waits for the door before pulling the acolytes inside. |
| Ramstein the Gorger | The last abomination's death opens door 175405 and summons him. The run allows up to 180 seconds for him to appear. |
| Baron Rivendare | Raise Dead (17473) brings six skeletons about every 15 seconds. Starting the fight shuts the inner gate (175796). See [Baron Rivendare when you lead](#baron-rivendare-when-you-lead). |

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

### Baron Rivendare when you lead

This needs a mage in the party. With another damage dealer it is not tested.

1. Leave the tank on the Baron.
2. He raises six skeletons about every 15 seconds. Each time, target a skeleton and type
   `.bot command <mage> attack`, then shoot the skeletons yourself. Give the order again for every new wave.
3. A wave must be dead within about 10 seconds. A skeleton that still stands after about 13 seconds is sacrificed and
   heals him.
4. Do not order the whole party onto the Baron during a wave, and do not mark him with a skull then.
5. Start with full mana: the healer runs low on mana after about 100 seconds.

## Known limits

- Some street and hall pulls wait for a patrol to come into range. Leave those pulls to the run leader.
- A party member still outside the final gate when combat starts can be shut out until the boss dies or the fight resets.
- The lead bot gathers within 1.5 yd of the point inside the gate and the other bots within 3.5 yd.
  If the boss is already down, the run ends the door gather even on the approach step.
- The route has passed one full run. Other runs can go differently.

If the run pauses, use `.tb run status <LeadBot>` to see why. `.tb run resume <LeadBot>` retries the step, and
`.tb run stop <LeadBot>` ends the run. See the [run leader guide](../dungeon-run-leader.md) for the full commands.
