---
id: play-dungeons-kroldok-stronghold
title: Krol'dok Stronghold Guide
category: play
summary: The proven Krol'dok Stronghold route for the run leader, with its six legs, 63 pulls, six bosses, the upper-floor walks and stand points its rows carry, the level-45 full-run proof, its keys and its limits.
tags: [guide, dungeon, kroldok-stronghold, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: kroldok_stronghold
map: 3039
dungeon: Krol'dok Stronghold
order: 8
reference_order: 11
level: 45
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 134 of 134 steps, 63 of 63 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The proven route, six legs, 63 pulls, six bosses and the level-45 proof's limits."
guide_blurb: "the six legs, 63 pulls and six bosses, proven at level 45"
reference_bosses: "Slavecrusher Grox (258966), Twilight Commander Zarmok (258972), Nar'gurk (258964), War Handler Ashka (259281, with Snarlfang 259283 and Terrorhowl 259285 as first adds), Bossman Toof (264773), Overlord Mugg (258968)"
---

# Krol'dok Stronghold Guide

**Core 0.1.45:** the route follows the new camps and patrols and passes both boss-controlled gates. Live verification is pending.

The route details and results below describe the earlier proof runs.

**PROOF:** passed once, on 23 December 2026, at level 45 on core 0.1.44: all 134 steps, all 63 pulls and all six bosses,
with no deaths, no wipes, no pauses and no help, in about 64 minutes.

Krol'dok Stronghold is a Forever custom five-man on map 3039. The `kroldok_stronghold` plan is proven end to end: a
full self-driven run at level 45 finished all 134 steps and all 63 pulls, killed Slavecrusher Grox, Twilight Commander
Zarmok, Nar'gurk, War Handler Ashka, Bossman Toof and Overlord Mugg, with 0 deaths, 0 wipes, 0 pauses and 0 helps,
in about 64 minutes.

- **Recommended level:** 45, the level of the proof run.
- **Party:** one tank, one healer and three damage dealers, all host bots. The run of 14 December had a protection warrior tank
  with a holy priest, a mage, a rogue and a hunter.
- **Plan:** `kroldok_stronghold` (6 legs, 134 steps, 63 pulls).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Clear the first floors to Slavecrusher Grox and Twilight Commander Zarmok. Take the upper walk to Nar'gurk.
- Fight War Handler Ashka and deal with Snarlfang and Terrorhowl first. Walk back up to Bossman Toof's floor.
- Stop for mana before the last two packs. Kill the Centurions first, then fight Overlord Mugg.
- Lead the climbs and pick where to fight. The bots won't take the route on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

Bring the party into the instance near the first step (-7554.730 -3772.080 132.580). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start kroldok_stronghold`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> kroldok_stronghold
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan carries only move, pull and boss rows: no door, no
object, no gossip and no event hold, so the run needs no key and no player hand anywhere in the stronghold.

## The route

The plan is six legs, one per boss, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `slavecrusher_grox` | 18 | 14 | The opening floor: 14 pulls on the way to Grox, two of them behind an authored floor point. |
| 1 | `twilight_commander_zarmok` | 10 | 8 | The next hall: eight pulls and Zarmok. |
| 2 | `nar'gurk` | 47 | 12 | The climb to the upper floor, the packs on it and Nar'gurk. |
| 3 | `war_handler_ashka` | 17 | 14 | The lower hall again: fourteen pulls and Ashka with her two first-kill adds. |
| 4 | `bossman_toof` | 36 | 11 | The walk back up to Bossman Toof's floor, its packs and Toof. |
| 5 | `overlord_mugg` | 6 | 4 | The last four pulls on that floor and Overlord Mugg. |

Leg 2 and leg 4 each carry a long authored walk instead of a straight line to the next floor: 31 move rows after
leg 2's first four pulls, and 19 move rows from leg 3's boss to Bossman Toof's floor. Every hop is a complete
path-check on map 3039's tiles. The route clears the packs that stand on it before walking past them: leg 2 pulls
groups 10 and 8 on the climb, leg 4 pulls its group 9 and leg 5's group 0 on the way up. Every route row stands at
least 25 yards from a pack the run has not cleared yet.

## Bosses

Six boss steps ship, one per leg. There are no per-boss tactic rows for map 3039: a boss step gives the party its
target, and the fight is the party's ordinary class AI. Only War Handler Ashka's row carries an order.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Slavecrusher Grox (258966) | 0 | Pulled as a boss step after the leg's 14 pulls. The tank holds him and the party fights with class AI. | Nothing in the rows; the step only sets the target. |
| Twilight Commander Zarmok (258972) | 1 | Pulled as a boss step after the leg's 8 pulls. | Nothing in the rows; the step only sets the target. |
| Nar'gurk (258964) | 2 | Pulled as a boss step on the upper floor, after the climb and the leg's 12 pulls. | Nothing in the rows; the step only sets the target. |
| War Handler Ashka (259281) | 3 | Her row lists Snarlfang (259283) and Terrorhowl (259285) as first-kill units, so the damage dealers switch to them while they are up. | The two adds are the only authored order on this map; expect them to die before Ashka. |
| Bossman Toof (264773) | 4 | Pulled as a boss step after the walk up and the leg's 11 pulls. | Nothing in the rows; the step only sets the target. |
| Overlord Mugg (258968) | 5 | The last boss step, after four pulls on the final floor. | Nothing in the rows; the step only sets the target. |

A waived boss gives no kill credit. `.tb run status <leader>` names it, so do not read the end note as
a kill. The proof run killed all six.

## The upper-floor walks

Two places in the stronghold cannot be walked to in a straight line, and both are authored as route rows rather than
left to the run's own stand search.

- **Leg 2, the climb.** After pull group 3 the plan walks 31 move rows to the approach before pull group 4. The old
  approach stood 16.8 yards from the pack's nearest unit, inside its reach; the plan's point is now 29.4 yards out, inside
  the tank's 30-yard shot. The route is 1045.9 yards and passes through the camps of groups 10 and 8, which is why
  those two pulls and their unit rows sit on the route before the row nearest each camp.
- **Leg 4, the walk back up.** After leg 3's boss the plan walks 19 move rows to Bossman Toof's floor. An older `to`
  point stood exactly on one of the floor's pack units, which held the step; the plan now approaches at a point 28.3
  yards from the pack's nearest unit and 33.1 yards from Toof's row. The route is 584.4 yards and clears leg 4's group
  9 and leg 5's group 0 on the way, again with their pulls, radii and unit rows moved onto the route.

A run that stops on one of these rows names the point it could not walk to; that is a plan row to fix, not a party
problem.

## Known spots

- **Authored floor points before a pull.** Ten pulls carry a move row before them because the stand the run's own
  search derived had no walk to it or stood inside a pack: leg 0 groups 4 and 12, leg 2 groups 4 and 11, leg 3 group 3,
  and leg 4 groups 0, 1, 3, 7 and 8. Some derived stands stood under the floor, some above it; two older points stood
  inside a pack's reach, one of them on the pack itself. The floor point the party can actually walk to is the one in
  the plan, and the party pulls from there.
- **Pulls named by group, not by spawn.** A pull row names its pack by creature entry and position; the unit rows under
  it are the bodies the run expects in that group. A patroller that joins a pull is ordinary class-AI business.
- **Nothing scripted.** The stronghold has no object row and no event hold, so there is no door wait and no gossip to
  fail. A pause here is a walk or a pack, never a scripted event.

## The Mugg floor on core 0.1.43

On ForeverCore 0.1.43 Overlord Mugg and his two Centurions hit 7 to 8 times harder than in the run of 14 December. The rows
now kill the Centurions first (`kill_first`) and rest the party to 90 % health and 95 % mana before the last two pulls
(steps 131 and 132). Steps 128 to 133 were played 3 times of 3 at level 45 with these rows: 0 deaths, 0 wipes, 0 pauses.
The margin is thin: the healer's mana fell to 0-15 % in the Mugg fight, and the party's lowest health was 7 % once.
A full run on core 0.1.44 with these rows then finished 134 of 134 steps at level 45 with all six bosses dead, 0 deaths,
0 wipes and 0 pauses in 64 minutes.

## Known limits

- **No boss scripts for this map.** Interrupts, add control, dispels and movement come from the general class AI.
  Ashka's row is the only one with an order; the other five boss steps only give the party its target.
- **One kill-first entry, no crowd-control lists.** `kill_first` is `257885`, the Twilight Centurion, and applies to
  every Centurion pack of the plan; `cc_priority`, `cc_always` and `cc_never` are empty. Ashka's two adds are the
  first-kill units on her own row.
- **The plan row still says `draft`.** The proof run is recorded on the [dungeon reference](../dungeon-reference.md)
  page; the plan's own `comment` column changes only when the plan is exported again.
- **Automatic crowd control was off in the live runs** (`AiPlayerbot.DungeonRunAutoCc = 0`, as a five-man run is without a line). The
  run placed no automatic mark.
- **The stand-before-pull search setting has no effect** (`AiPlayerbot.DungeonRunStandPullPreCc`). The approach row of a
  stand pull walks to the plan's point.
- **The stall guards and the sight pull were on in the live runs** (`AiPlayerbot.DungeonRunStallGuards = 1` and
  `AiPlayerbot.DungeonRunLosPull = 1`, both on by default since 1.0). With the guards on, a walk re-sent without motion is
  named and a partial route pauses as `stall:partial`; with the sight pull on, a pack's ranged units that stand and
  shoot are pulled by stepping the party out of their sight and holding.
- **The run stayed inside the default time cap.** The run of 14 December took about 67 minutes against
  `AiPlayerbot.DungeonRunMaxMinutes = 180`; the default is `720` since 1.0.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe: that run had none.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 45 | 134 of 134 steps in about 64 minutes, 63 of 63 pulls, all six bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. |
| Full run, 2026-12-14 | level 45 | Plan done end to end: 134 of 134 steps, 63 of 63 pulls, all six bosses dead (Slavecrusher Grox, Twilight Commander Zarmok, Nar'gurk, War Handler Ashka, Bossman Toof, Overlord Mugg), 0 deaths, 0 wipes, 0 pauses, 0 helps, no assertion, about 67 minutes. The tank never died. |

## The keys the live runs used

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | This setting has no effect. The approach row walks to the plan's point. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | On (the default since 1.0): a pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
