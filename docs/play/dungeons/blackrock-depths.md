---
id: "play-dungeons-blackrock-depths"
title: "Blackrock Depths Guide"
category: "play"
summary: "How a party of bots plays Blackrock Depths at level 60: how to start, how long it takes, the bosses in order, the hard spots and the known limits."
tags: [guide, dungeon, blackrock-depths, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "blackrock_depths"
map: 230
dungeon: "Blackrock Depths"
order: 30
reference_order: 5
level: 60
proof: "full run"
proof_date: "2026-12-26"
proof_note: "passed once on core 0.1.44: 965 of 965 steps in 4 hours 3 minutes, 247 planned pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, no shut-door crossings; one pack at step 27 skipped as out of reach"
players_blurb: "Level 60, about five hours, the bosses in order, the hard spots and the Princess Moira warning."
guide_blurb: "level 60, ten parts, eleven boss steps"
---

# Blackrock Depths Guide

**Proven.** On 26 December 2026, level-60 bots completed 965 of 965 steps and killed all 11 bosses on core 0.1.44
in 4 hours 3 minutes. They had no deaths, wipes, pauses or crossings through a shut door. They skipped one pack
at step 27 because it was out of reach.

Blackrock Depths is a very long prison and city dungeon inside Blackrock Mountain. The shipped route is the one from
that run, with ten parts, 965 steps and 247 pulls.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Bring the Shadowforge Key or Lockpicking 250. Open the *Supply Room Door* in the first hall and fight High
  Interrogator Gerstahn. Pull the walking guards separately where you can and rest before the larger groups.
- Rest outside the Ring of Law. Walk in to start it, finish the waves and wait for the *arena gate* to open. Use your
  key or Lockpicking at the *East Garrison Door* and the *first Shadowforge Gate* in the halls on this part of the route.
  Fight Houndmaster Grebmar, then go back through the gate where needed and fight Bael'Gar.
- Take the highway to Lord Incendius and Fineous Darkvire. Along the way, open the *second Shadowforge Gate* and
  reopen the garrison door if needed. After Fineous, go back to the highway and use the Shadowforge Lock. Wait for
  the *bridge gate* to open before crossing to General Angerforge and Golem Lord Argelmach.
- In the bar, buy six mugs of Dark Iron Ale from Plugger and turn in Rocknot's Ale three times. Rest before the event.
  Wait by Phalanx, away from the guests, and fight him when he turns hostile. Go on to Ambassador Flamelash.
- In the Tomb of the Seven, talk to Doomrel and choose his first reply. Defeat the Seven and wait for the *Seven's exit*
  to open. Use your key or Lockpicking at the *Lyceum door*.
- Loot a torch from a Flame Keeper and light both braziers in the Lyceum. Get a fresh torch if it expires. Wait for
  the *east and west golem doors* to open. Fight Magmus, then wait for the *throne door* to open.
- Fight Emperor Dagran Thaurissan. Watch the nearby dwarves and keep the fight away from the next group. If you need
  Princess Moira alive for The Royal Rescue, keep an eye on your bots. They may attack her.
- Open the doors and start the bar and tomb events yourself. The bots won't do those jobs or light the braziers on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Level and party

- **Level:** 60.
- **Party:** a warrior tank, a priest, a mage, a rogue and a hunter. All five are bots.
- **You:** one Game Master character who starts the run and watches it.

## Read first: Horde quest "The Royal Rescue"

The party usually kills Princess Moira together with the Emperor. This quest needs her alive. If you need it, stop the
run before the last part:

- For a bot-led run that you start as a player, type `.bot run start blackrock_depths until leg emperor_dagran_thaurissan`.
- For a run that is already going, type `.bot run stop` before the last part starts. `.bot run status` shows the part.

After the stop the last room is yours to play. Your bots may still attack her there.

## How to start the run

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start blackrock_depths`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has 12 free slots for ordinary loot. The run clears spare junk first and refuses if that
   still leaves too few.
3. Bring the party into the dungeon near the first step (467.846 -14.689 -68.216) and wait until everybody arrives.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> blackrock_depths
```

To see where the run is, type `.tb run status <LeadBot>`.

## How long it takes

About five hours. Do it when you have the time to let it run. The run stops by itself after 12 hours.

## The bosses, in order

The last boss is the Emperor. Phalanx turns hostile after the party starts the bar event. The party walks the highway first,
then Lord Incendius and Fineous Darkvire, then uses the Shadowforge Lock and crosses the stone bridge to General
Angerforge and Golem Lord Argelmach.

| # | Boss | Good to know |
| :---: | :--- | :--- |
| 1 | High Interrogator Gerstahn | Near the start. |
| 2 | Houndmaster Grebmar | At the end of the longest part. |
| 3 | Bael'Gar | - |
| 4 | Lord Incendius | - |
| 5 | Fineous Darkvire | - |
| 6 | General Angerforge | - |
| 7 | Golem Lord Argelmach | - |
| 8 | Phalanx | Turns hostile in the bar event. |
| 9 | Ambassador Flamelash | - |
| 10 | Magmus | Comes after both braziers are lit. |
| 11 | Emperor Dagran Thaurissan | Read the Princess Moira warning above. |

## Hard spots

### Patrols in the first halls

Guards walk around in the first halls. Sometimes two groups join one fight. The bots rest before the big groups.

The optional [hub trial](../../../forever/data/plans/tries/brd-hub.sql) adds a full rest between groups 23 and 22.

### The Shadowforge Lock and the stone bridge

After Fineous Darkvire the party returns to the highway and uses the Shadowforge Lock. The plan waits for the gate,
which the route notes say opens 20 to 32 seconds after the lock is used.
Then the party crosses the stone bridge to General Angerforge and Golem Lord Argelmach. Two short hops cross breaks
in the walking route at either end of the bridge.

The Shadowforge Key (11000) or Lockpicking 250 opens the lock. By default the run lends missing keys to a bot-only
party. If you join the party, bring the key or use your own Lockpicking.

The East Garrison Door, both Shadowforge Gates and The Lyceum are key doors: the Shadowforge Key 11000 or Lockpicking
250 opens each. The Supply Room Door early in the hall is a plain click. Before the Ring of Law the party takes a full
rest outside the arena (full mana and buffs), steps on the arena trigger, holds in the arena until the event is won and
waits for the arena gate (161524) before walking on. The packs behind the Seven's door (170577) are cleared after the
Seven are dead.

### The arena and the bar

The bots buy ale and turn in Rocknot's quest three times to start the bar event. Every bot needs some money (one gold
piece each is plenty). The bar fight is big and can wipe the party.

### The torches and braziers

The party takes a torch from an enemy and lights two braziers with it. A torch only lasts a few minutes, so the bots may fetch a new one. That is normal. Enemies attack while they do it.

### The last room

Five dwarves stand close to the Emperor. About one time in four this fight goes badly, and the tank can walk into the next group. Members can die here.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not stop the run and start it again in the middle. Enemies come back after two hours.
- Let the bots light the braziers and open the doors in a bot-only run.

## Settings

You do not need to change any setting. The standard settings of version 1.0 are enough. `AiPlayerbot.DungeonSelfClear` must stay on (it is on as shipped).

## Known limits

- One small group early in the dungeon stays alive. The bots cannot reach it.
- The priest, mage and hunter drink very many mana potions. The run gives them out itself.
- The throne room fight usually kills Princess Moira. No setting stops that. See the warning above.
- Enemies come back after two hours. A slow run can meet the same patrols twice.
- A party can wipe on the way. The bots then come back to life, rest and try again.

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands.
