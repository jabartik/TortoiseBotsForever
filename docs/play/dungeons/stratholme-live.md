---
id: "play-dungeons-stratholme-live"
title: "Stratholme Live Guide"
category: "play"
summary: "How a party of bots plays the living side of Stratholme at level 60: how to start, how long it takes, the bosses in order, the hard spots and the known limits."
tags: [guide, dungeon, stratholme-live, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "stratholme_live"
map: 329
dungeon: "Stratholme (live side)"
reference_name: "Stratholme (live side)"
order: 18
reference_order: 23
level: 60
proof: "full run"
proof_date: "2026-12-24"
proof_note: "passed once on core 0.1.44: 254 of 254 steps, 0 wipes, 0 pauses, 0 helps, 1 death; 2 more from Willey's riflemen after the plan ended"
status: "To be repeated (the run crossed a shut door): full run, level 60, 2026-12-24 (passed once on core 0.1.44: 254 of 254 steps, 0 wipes, 0 pauses, 0 helps, 1 death; 2 more from Willey's riflemen after the plan ended)"
players_blurb: "Level 60, about two hours, four bosses, the hard spots and what can happen after the last boss."
guide_blurb: "level 60, three parts, four bosses"
---

# Stratholme Live Guide

**PROOF:** passed once, on 24 December 2026, at level 60 on core 0.1.44: all 254 steps and all four boss steps, with no
wipes, no pauses and no help. One bot died during the run. Tight places: step 76, and Willey's riflemen keep coming
after the plan ends. Two more bots, the tank and the mage, died to them. The stand at step 36 was improved after the
run and passed 5 of 5 tries.

**To be repeated:** in this run the bots crossed a door that was shut, so it does not count as a clean run until
a new one has passed.

This guide covers the living side of Stratholme, the half held by the Scarlet Crusade. The run has three parts,
254 steps and 56 pulls.

## Level and party

- **Level:** 60.
- **Party:** a warrior tank, a priest, a mage, a rogue and a hunter. All five are bots.
- **You:** one Game Master character who starts the run and watches it.

## How to start the run

The run leader is a Game Master tool. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has at least 12 free bag slots. The run will not start without them.
3. Bring the party into the dungeon and wait until everybody has arrived.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stratholme_live
```

To see where the run is, type `.tb run status <LeadBot>`.

## How long it takes

The full run took 1 hour and 53 minutes. Expect about two hours. Some of that is waiting: for walking guards, for
rests and for potions.

## The bosses, in order

There are four boss steps.

| # | Boss | Good to know |
| :---: | :--- | :--- |
| 1 | Timmy the Cruel | He appears when a certain guard dies. If he does not appear, the run goes on without him. |
| 2 | Archivist Galford | The party rests after him. |
| 3 | Balnazzar | - |
| 4 | Cannon Master Willey | Last boss. He keeps calling riflemen. |

## Hard spots

### A big fight in the streets (step 76)

This was the closest moment of the full run. The priest ran out of mana and died, and the party was very low on health.

### The hall after Timmy

Many groups stand close. The bots take them one by one, in a set order, and rest between.

### Walking guards

Some pulls wait for a walking guard to pass. It can look as if nothing happens for a few minutes.

### The last pull before Galford

A walking guard passes close to a second group. If both come, the party gets very low.

### Sneaking past

At one place every bot drinks a free potion that makes it invisible. The potion can only be drunk every ten minutes. The run waits for it.

### Cannon Master Willey

He calls three more riflemen every ten seconds. The bots must all attack him and not the riflemen. When he is dead, riflemen are still there for a few minutes. Members can die then.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not tell the bots to fight the riflemen at the last boss. New ones keep coming until the boss is dead.

## Settings

You do not need to change any setting. The standard settings of version 1.0 are enough. `AiPlayerbot.DungeonSelfClear` must stay on (it is on as shipped).

## Rows for core 0.1.44

At step 36 (the Patchwork Horror pull) the party waits from a new spot, so a knockback no longer throws it into the next group. Steps 33 to 40 passed 5 of 5 tries without a wipe or a death.

## Known limits

- This is one run. Another run can go worse.
- The priest, mage and hunter drink many mana potions, about 100 in the full run. The run gives them out itself.
- The run counts as done when Willey dies, even if riflemen are still shooting. Bring dead members back to life yourself.
- Walking guards do not always pass in time. The run may pause. Resume it.
- If one bot cannot drink the invisibility potion, the run pauses. After a resume it can take about ten minutes before it goes on.
- This guide only covers the living side.

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands.
