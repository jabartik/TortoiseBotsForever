---
id: "play-dungeons-dire-maul-west"
title: "Dire Maul West Guide"
category: "play"
summary: "How a party of bots plays Dire Maul West at level 60: how to start, how long it takes, the bosses in order, the hard spots, the level-60 full run and the known limits."
tags: [guide, dungeon, dire-maul-west, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "dire_maul_west"
map: 429
dungeon: "Dire Maul West"
reference_name: "Dire Maul (West)"
order: 13
reference_order: 27
level: 60
proof: "full run"
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 467 of 467 steps, 89 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "Level 60, about two hours 20 minutes, five bosses, the pylons, the hard spots and the hall the run goes around."
guide_blurb: "level 60, six parts, five bosses, run to the end at level 60"
---

# Dire Maul West Guide

**PROOF:** passed once, on 25 December 2026, at level 60 on core 0.1.44: all 467 steps, all 89 pulls and all five bosses,
with no deaths, no wipes, no pauses and no help, in 142 minutes. Every door the plan passes read open at the first
crossing. The lowest health in the party was 24 % (step 286).

Dire Maul West is one wing of Dire Maul. The run has six parts, 467 steps and 89 pulls. It goes around most of the big
ghost hall on purpose and leaves those creatures alive.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Bring the Crescent Key or Lockpicking 300 for the *door on the way to Tendris* and the *locked door beyond Immol'thar*.
  Open them yourself as you reach them. Pull the walking tree guards one at a time and drink between them.
- Kill each pylon's guards and wait for the pylon to go dark. Fight Tendris Warpwood, then pull Illyanna Ravenoak
  and her wolf at the end of her patrol.
- Rest before the west hall pack. Watch for invisible ghosts and pull the pack before Magister Kalendris away from him.
- Pull the two guards by the last pylon from back in the hall. Wait for it to go dark before fighting Immol'thar.
  Then open the *door that closes by itself* just before crossing to Prince Tortheldrin. The bots won't open it
  themselves. Bring them through together.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Level and party

- **Level:** 60.
- **Party:** a warrior tank, a priest, a mage, a rogue and a hunter. All five are bots.
- **You:** one Game Master character who starts the run and watches it.

## How to start the run

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start dire_maul_west`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has 12 free slots for ordinary loot. The run clears spare junk first and refuses if that
   still leaves too few.
3. Bring the party into the dungeon near the first step (-74.000 184.000 -3.430) and wait until everybody arrives.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> dire_maul_west
```

To see where the run is, type `.tb run status <LeadBot>`.

Doors 177221 and 179550 take the Crescent Key (18249) or Lockpicking 300. By default the run lends missing keys to
a bot-only party. If you join the party, bring the key or use your own Lockpicking.
On steps 207 and 217 a bot-led party waits at shut door 177221 while a member opens it, then walks through together.

## How long it takes

The full run took 2 hours and 22 minutes. Expect about two and a half hours.

## The bosses, in order

The party also has to clear the guards of the pylons (tall crystal pillars) before the fourth boss can be reached.

| # | Boss | Good to know |
| :---: | :--- | :--- |
| 1 | Tendris Warpwood | The tree boss at the end of the first part. |
| 2 | Illyanna Ravenoak | She walks with her wolf. |
| 3 | Magister Kalendris | At the west side of the ghost hall. |
| 4 | Immol'thar | Comes after the last pylon is dark. |
| 5 | Prince Tortheldrin | Last boss. |

## Hard spots

### The walking tree guards

Big tree guards walk in circles at the start. The bots wait for one, pull it alone and rest before the next.

### Ghosts that you cannot see

Some ghosts are invisible until they attack. Now and then one joins a fight. The priest can run very low on mana.

### Illyanna and her wolf

The bots wait for her to walk to one end of her path and pull her from there. If she walks into the party first, the fight is much harder and the party can wipe.

### The first fight before Magister Kalendris

If he or ghosts join this fight, the party can wipe.

### The two guards at the last pylon

Two guards stand at the door of the last pylon. The pylon does not switch off while they live. The bots pull them from a
safe spot before they go on.

### The pylons

The run waits for a pylon to switch off before it goes on. This can take a short while. Before the last pylon the
party opens door 177211 and waits for it to read open right before crossing it. The door closes by itself.

### The west hall pack

An Eldreth Spectre walks a long round past the place the tank pulls from. The bots rest to 95 % mana before this pull, and
the Spectre is part of it. It is invisible until it fights, so the run does not stand waiting for it.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not walk around in the ghost hall. You would wake the creatures the run leaves alone.

## Settings

Nothing needs setting: `TortoiseBots.Run.RestCapSec` ships at `120`, the value this run used. A `tortoisebots.conf`
written for 0.4.1 may still carry `TortoiseBots.Run.RestCapSec = 60`: delete that line or change it to `120`
(see [How configuration works](../../server/configuration.md#install-and-update)).

`AiPlayerbot.DungeonSelfClear` must stay on (it is on as shipped).

The full run had `TortoiseBots.Run.BlinkMindsLanding = 1`, which has been the default since then: the mage does not Blink
into a sleeping pack or over a drop.

## Known limits

- This is one run. Another run can go worse.
- The bots do not clear the whole wing. Most of the ghost hall stays alive, including a rare creature.
- A creature the run cannot reach may be left out. `.tb run status <LeadBot>` then says so. Do not count it as a kill.
- Bot fights against these bosses use normal class play. There are no special orders for them.

## The proof run

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-25, ForeverCore 0.1.44 | level 60 | Plan done end to end: 467 of 467 steps, 89 of 89 pulls, Tendris Warpwood (11489), Illyanna Ravenoak (11488), Magister Kalendris (11487), Immol'thar (11496) and Prince Tortheldrin (11486) dead, 0 deaths, 0 wipes, 0 pauses, 0 helps, 8510 seconds (about 142 minutes). Lowest health in the party 24 % (step 286). |

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands.
