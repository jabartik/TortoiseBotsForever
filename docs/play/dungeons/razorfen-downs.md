---
id: play-dungeons-razorfen-downs
title: Razorfen Downs Guide
category: play
summary: The proven Razorfen Downs route for the run leader, with its three legs, pulls and bosses, the level-40 full-run proof, its keys and its limits.
tags: [guide, dungeon, razorfen-downs, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: razorfen_downs
map: 129
dungeon: Razorfen Downs
order: 4
reference_order: 16
level: 40
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 489 of 489 steps, 59 of 59 pulls, all three bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The proven route, the three bosses and the level-40 proof's limits."
guide_blurb: "the three legs, the 59 pulls and the three bosses, proven at level 40"
---

# Razorfen Downs Guide

**PROOF:** passed once, on 23 December 2026, at level 40 on core 0.1.44: all 489 steps, all 59 pulls and all three bosses,
with no deaths, no wipes, no pauses and no help, in 77.6 minutes.

Razorfen Downs is a five-man instance on map 129. The `razorfen_downs` plan is proven end to end: a full
self-driven run of the 489-step plan on core 0.1.44 finished all 489 steps, cleared 59 of 59 pulls and killed the three
bosses, with 0 deaths, 0 wipes, 0 pauses and 0 helps, in 77.6 minutes.

- **Recommended level:** 40 or higher. The proof ran a level-40 party.
- **Party:** one tank, one healer and three damage dealers, all host bots.
- **Plan:** `razorfen_downs` (3 legs, 489 steps, 59 pulls).

## If you lead yourself

- Before you walk through the portal, gather your four bots within 40 yards of it and make sure the party is out of combat.
  A bot farther away, in a fight or told to stay waits outside. Use `.bot summon <name>` to bring it once combat ends.
- Follow the outer ring to Mordresh Fire Eye. Interrupt Fireball if you can and keep clear of Fire Nova.
- For the optional Tuten'kash fight, ring the gong yourself and clear the waves that come before the boss.
  Start with full mana and stay out of Tuten'kash's front if you aren't tanking so his Web Spray misses you.
- Go back through the central ring and down to Glutton. Pull the nearby packs separately when you can.
  Give the healer time to drink before Glutton, who can enrage.
- Cross the lower level and climb to Amnennar the Coldbringer. Watch for Frost Nova and call out any Frost Spectres
  you want the party to kill first.
- Lead the way and handle any doors or event objects yourself. The bots won't work the gong or follow the route on their own.

Stop between pulls when the healer needs mana, especially before the gong or a boss. If party chat callouts are enabled,
the healer can say “I am almost out of mana” or “Drinking, … mana, wait for me please.” Wait for “Ready.” or check the mana bar.

After a death, clear the fight. A bot that can resurrect tries to reach the body, with yours first. It waits if enemies
block the way and can tell you it needs mana or cannot reach the body.
After a wipe, the bots wait up to 60 seconds for you to release. They revive at the dungeon entrance.
When you release, any surviving bots stay in your copy and defend themselves. They wait while you're a ghost and for up to
ten minutes after you revive outside. Return to the same copy and they follow again. Bots at the entrance wait until you're
alive inside and the way to you is clear.

## Before you start

Bring the party into the instance near the first step (2591.581 1061.336 53.776). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start razorfen_downs`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> razorfen_downs
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan walks, pulls and fights; it has no door, object,
loot or event steps.

## The route

The plan is three legs, one per boss, and the run plays them in order.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `mordresh_fire_eye` | 62 | 10 | The outer ring from the instance entrance to Mordresh Fire Eye. |
| 1 | `glutton` | 151 | 30 | The loop back through the central ring and down into the lower level, to Glutton. |
| 2 | `amnennar_the_coldbringer` | 276 | 19 | The lower level, then back up to the top ring and Amnennar the Coldbringer. |

Every leg is walk, pull, boss: the run gathers the party, pulls each listed pack, and moves on when the pack is
clear. There is no special step to watch for. The route clears the trash between the entrance and each boss, so a
straight run spends most of its time in leg 1 and leg 2.

## Bosses

The plan leaves out the Tuten'kash event. No per-boss tactic rows ship for Razorfen Downs. The run pulls each boss as a
boss step. The tank picks the boss up and the party fights it with its ordinary class AI. A movement or add order a
script would give is not there, so the party leader watches the fight.

| Boss | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Mordresh Fire Eye (7357) | 0 | The run clears the ring's pulls, then pulls him as a boss step; the tank holds him and the party assists. | Fireball and Fire Nova. Nothing scripts an interrupt, so a kick is only what a class AI casts on its own. |
| Glutton (8567) | 1 | The run clears 30 pulls on the way down, then pulls him as a boss step. | He casts Enrage; keep the healer's mana for it. |
| Amnennar the Coldbringer (7358) | 2 | The run clears 19 pulls across the lower level, then pulls him as a boss step. | He summons Frost Spectres and casts Amnennar's Wrath and Frost Nova. There is no kill-first row for the spectres, so they are ordinary class-AI targets. |

A named caster, Ragglesnout (7354), is on the plan's kill-first list. If he joins a pull, damage dealers switch to
him until he is down.

## The Glutton floor on core 0.1.43

An earlier full run was older than ForeverCore 0.1.43. On that core a move row before pull group 20 ended inside the
pack while Glutton was on his lap, and the party wiped. The rows now pull group 19 and Glutton together on their lane
first (run step 122), then walk to a stand and pull group 20 (step 124), resting before both. Run steps 113 to 131
were played 3 times of 3 at level 40 with these rows: 0 deaths, 0 wipes, 0 pauses. In two of the three tries Glutton
walked into the party before step 122 and died there; the lowest health was 41 %. That was a segment proof; the run on
ForeverCore 0.1.44 on 23 December is the first full run with these rows.

## Known limits

- **No boss scripts for this map.** The boss steps give the party a target and nothing else: interrupts, add control,
  stand seats and movement rules come from the general class AI, not from a Razorfen Downs row.
- **Automatic crowd control was off in the earlier run** (`AiPlayerbot.DungeonRunAutoCc = 0`). The run placed no automatic
  mark; the plan's crowd-control lists were not used.
- **The stand-before-pull search is not in this build.** `AiPlayerbot.DungeonRunStandPullPreCc` has no effect
  in this build, so its value in that run (`0`) changes nothing.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk that is
  re-sent without motion and pauses a partial route as `stall:partial`.
- **A waived boss gives no kill credit.** `.tb run status <leader>` names a waived boss; do not read
  the end note as a kill.
- **If the run pauses,** read `.tb run status <leader>` for the step, fix the situation, or move past the step with
  `.tb run skip <leader>`. A pause is not a wipe: the proof run of 23 December had none.

## The keys of the earlier run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | The setting has no effect in this build. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On: names a walk re-sent without motion and pauses a partial route as `stall:partial`. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the
whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
