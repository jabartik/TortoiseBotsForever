---
id: play-dungeons-kroldok-stronghold
title: Krol'dok Stronghold Guide
category: play
summary: The Krol'dok Stronghold route for the run leader, with six legs, 67 pulls, six bosses and a detour around the locked gate.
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
proof_note: "core 0.1.44 full run: 134 of 134 steps, 63 of 63 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps. Core 0.1.45: every part of the route three times, 1 death, 0 wipes, 0 pauses"
players_blurb: "Six legs, 67 pulls, six bosses and a detour around the locked gate."
guide_blurb: "six legs, 67 pulls, six bosses and a detour around the locked gate"
reference_bosses: "Slavecrusher Grox (258966), Twilight Commander Zarmok (258972), Nar'gurk (258964), War Handler Ashka (259281, with Snarlfang 259283 and Terrorhowl 259285 as first adds), Bossman Toof (264773), Overlord Mugg (258968)"
---

# Krol'dok Stronghold Guide

Krol'dok Stronghold is a Forever custom five-man on map 3039.

**Core 0.1.45:** a bot party played every part of the route three times, with one death, no wipes and no pauses.
The full-run record below is for the earlier core 0.1.44 route.

- **Recommended level:** 45, the level of the proof run.
- **Party:** one tank, one healer and three damage dealers, all host bots. The run of 14 December had a protection warrior tank
  with a holy priest, a mage, a rogue and a hunter.
- **Plan:** `kroldok_stronghold` (6 legs, 137 steps, 67 pulls).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Clear the first floors to Slavecrusher Grox and Twilight Commander Zarmok. Take the upper walk to Nar'gurk.
- Fight War Handler Ashka and deal with Snarlfang and Terrorhowl first. Clear the lower floor and take the lower road
  back to the earlier climb, then cross the upper bridge to Bossman Toof.
- Clear the three east ramp packs after Toof. Rest, then kill the two Centurions of Overlord Mugg before you kill him.
- Lead the climbs and pick where to fight. The bots won't take the route on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

Bring the party into the instance near the first step (-7554.730 -3772.080 132.580). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start kroldok_stronghold`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> kroldok_stronghold
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan uses moves, pulls and boss fights. The party can
follow it without a gate key or help from a player.

## The route

The plan is six legs, one per boss, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `slavecrusher_grox` | 18 | 13 | The entry pull covers the walking guard's lap. |
| 1 | `twilight_commander_zarmok` | 11 | 8 | The party uses 12 yards of clearance for the pull beside the boss patrol. |
| 2 | `nar'gurk` | 54 | 19 | The climb, the upper-floor packs and Nar'gurk. |
| 3 | `war_handler_ashka` | 16 | 12 | The lower hall and Ashka with her two first-kill adds. |
| 4 | `bossman_toof` | 31 | 12 | Lower floor, lower road, the leg 2 climb, upper bridge, Toof, then the three east ramp packs. |
| 5 | `overlord_mugg` | 7 | 3 | The final three pulls and a rest before Mugg and his guards. |

## Bosses

Six boss steps ship, one per leg. There are no per-boss tactic rows for map 3039: a boss step gives the party its
target, and the fight is the party's ordinary class AI. Only War Handler Ashka's row carries an order.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Slavecrusher Grox (258966) | 0 | Pulled as a boss step after the leg's 13 pulls. The tank holds him and the party fights with class AI. | Nothing in the rows; the step only sets the target. |
| Twilight Commander Zarmok (258972) | 1 | Pulled as a boss step after the leg's 8 pulls. | Nothing in the rows; the step only sets the target. |
| Nar'gurk (258964) | 2 | Pulled as a boss step on the upper floor, after the climb and the leg's 19 pulls. | Nothing in the rows; the step only sets the target. |
| War Handler Ashka (259281) | 3 | Her row lists Snarlfang (259283) and Terrorhowl (259285) as first-kill units, so the damage dealers switch to them while they are up. | The two adds are the only authored order on this map; expect them to die before Ashka. |
| Bossman Toof (264773) | 4 | Pulled after the upper bridge, before the three east ramp packs. | The route uses the earlier climb while Krol'dok Gate is shut. |
| Overlord Mugg (258968) | 5 | The party rests after the last three pulls, then tackles Mugg and his two Centurions together. | The two Centurions have kill priority. Mugg's death opens Krol'dok Gate. |

A waived boss gives no kill credit. `.tb run status <leader>` names it, so do not read the end note as
a kill. The proof run killed all six.

## Known spots

- **Krol'dok Gate.** The gate stays shut until Mugg dies. The detour leaves one brute and two Centurions on the old
  bridge approach alive.
- **Pulls named by group, not by spawn.** A pull row names its pack by creature entry and position; the unit rows under
  it are the bodies the run expects in that group. A patroller that joins a pull is ordinary class-AI business.
- **Floor points before pulls.** Some fights start after a move to a reachable point on the right floor. If a walk
  pauses, the run status names the step and gives the reason.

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
| Leg checks, ForeverCore 0.1.45 | Bots only | RESULT: PASS, 6 of 6 legs, 0 deaths, 0 pauses. |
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
