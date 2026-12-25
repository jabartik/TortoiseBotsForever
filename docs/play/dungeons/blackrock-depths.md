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
proof_date: "2026-12-24"
proof_note: "passed once on core 0.1.44: 959 of 959 steps, 248 of 248 pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, with a 120 second rest limit"
status: "To be repeated (the run crossed a shut door): full run, level 60, 2026-12-24 (passed once on core 0.1.44: 959 of 959 steps, 248 of 248 pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, with a 120 second rest limit)"
players_blurb: "Level 60, about five hours, the bosses in order, the hard spots and the Princess Moira warning."
guide_blurb: "level 60, ten parts, eleven boss steps"
---

# Blackrock Depths Guide

**PROOF:** passed once, on 24 December 2026, at level 60 on core 0.1.44: all 959 steps, all 248 pulls and all eleven
bosses, with no deaths, no wipes, no pauses and no help, in 4 hours and 23 minutes. The lowest health in the run was 33 %.
The run used a resting limit of 120 seconds. Steps 41 to 44 were improved on the same day and played separately.

**To be repeated:** in this run the bots crossed a door that was shut, so it does not count as a clean run until
a new one has passed.

Blackrock Depths is a very long prison and city dungeon inside Blackrock Mountain. The run has ten parts, 965 steps
and 248 pulls. The 24 December proof ran the earlier 959-step rows.

## Level and party

- **Level:** 60.
- **Party:** a warrior tank, a priest, a mage, a rogue and a hunter. All five are bots.
- **You:** one Game Master character who starts the run and watches it.

## Read first: Horde quest "The Royal Rescue"

The party usually kills Princess Moira together with the Emperor. This quest needs her alive. If you need it, stop the
run before the last part:

- For a run that you start as a player, type `.bot run start blackrock_depths until leg emperor_dagran_thaurissan`.
- For a run that is already going, type `.bot run stop` before the last part starts. `.bot run status` shows the part.

After the stop the last room is yours to play. Your bots may still attack her there.

## How to start the run

The run leader is a Game Master tool. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has at least 12 free bag slots. The run will not start without them.
3. Bring the party into the dungeon and wait until everybody has arrived.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> blackrock_depths
```

To see where the run is, type `.tb run status <LeadBot>`.

## How long it takes

About five hours. Do it when you have the time to let it run. The run stops by itself after 12 hours.

## The bosses, in order

The last boss is the Emperor. Phalanx only comes after the party has opened the bar. The party walks the highway first,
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
| 8 | Phalanx | Appears when the bar door has been opened. |
| 9 | Ambassador Flamelash | - |
| 10 | Magmus | Comes after both braziers are lit. |
| 11 | Emperor Dagran Thaurissan | Read the Princess Moira warning above. |

## Hard spots

### Patrols in the first halls

Guards walk around in the first halls. Sometimes two groups join one fight. The bots rest before the big groups.

### The Shadowforge Lock and the stone bridge

After Fineous Darkvire the party returns to the highway and uses the Shadowforge Lock. The gate opens 20 to 30 seconds
after the lock is used. Then the party crosses the stone bridge to General Angerforge and Golem Lord Argelmach. There
is no jump any more.

A bot or a player with the Shadowforge Key can open the lock, or a rogue with Lockpicking 250. Without either, the run
stops at the lock and says so.

The East Garrison Door, both Shadowforge Gates and The Lyceum are key doors: the Shadowforge Key 11000 or Lockpicking
250 opens each. The Supply Room Door early in the hall is a plain click. Before the Ring of Law the party takes a full
rest outside the arena (full mana and buffs), steps on the arena trigger, holds in the arena until the event is won and
waits for the arena gate (161524) before walking on. The packs behind the Seven's door (170577) are cleared after the
Seven are dead.

### The arena and the bar

The bots buy a drink for a dwarf in the bar to get on. Every bot needs some money (one gold piece each is plenty). The bar fight is big and can wipe the party.

### The torches and braziers

The party takes a torch from an enemy and lights two braziers with it. A torch only lasts a few minutes, so the bots may fetch a new one. That is normal. Enemies attack while they do it.

### The last room

Five dwarves stand close to the Emperor. About one time in four this fight goes badly, and the tank can walk into the next group. Members can die here.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not stop the run and start it again in the middle. Enemies come back after two hours.
- Do not light the braziers or open other doors for the bots.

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
