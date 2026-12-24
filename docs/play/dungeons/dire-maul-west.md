---
id: play-dungeons-dire-maul-west
title: Dire Maul West Guide
category: play
summary: The Dire Maul West route for the run leader, with its six legs, 89 pulls, five bosses, the pylon and crystal event holds, the level-60 full-run proof of the earlier route, its keys, what the route leaves out and its limits.
tags: [guide, dungeon, dire-maul-west, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: dire_maul_west
map: 429
dungeon: Dire Maul West
reference_name: Dire Maul (West)
order: 13
reference_order: 27
level: 60
proof: full run
proof_date: 2026-12-15
proof_note: "on the earlier route, before the ghost hall was left out"
players_blurb: "The route, its six legs, 90 pulls, five bosses, the pylon and crystal holds, the ghost hall it leaves out and the level-60 proof of the earlier route."
guide_blurb: "the six legs, 90 pulls and five bosses; the level-60 full run was on the earlier route, before the ghost hall was left out"
---

# Dire Maul West Guide

Status: the route changed and has not had a full run since. The earlier route was cleared at level 60.

Dire Maul West is a five-man wing of map 429. The route leaves out the ghost hall: the four packs on its east side
(twelve creatures, one of them a rare), its two single ghosts and the six invisible Eldreth Spectres that walk it stay
alive. No row pulls them; a Spectre that joins a fight dies in it. The hall is entered once, from the west, for Magister
Kalendris. All five bosses are still fought.

At step 234 Illyanna Ravenoak and her wolf Ferra are pulled first, before the five-mob pack beside her (step 238): the
party shoots them when her walk brings her to its east end, fights them 55 yd from the pack and rests to full. A live
test at level 60 on core 0.1.43 played steps 229-246 with these rows twice as a segment, with no death, wipe or pause.
In one full run with these rows the party wiped at step 234: Illyanna and Ferra walked into it before the shot, which
depends on where they are on their lap. These rows are not proven for a full run.

Of the new part, a live test at level 60 on core 0.1.43 played the two west packs, group 12, Magister Kalendris and most
of the way out three times, with no death. The walk from Tendris past the hall to the east stairs, the gallery walk
after it, the way in from the west and the last leg have not been played on this route.

- **Recommended level:** 60 (the proof ran a level-60 party).
- **Party:** one tank, one healer and three damage dealers, all host bots. The proof ran a warrior tank with a priest,
  a mage, a rogue and a hunter.
- **Plan:** `dire_maul_west` (6 legs, 464 steps, 89 pulls).

## Before you start

The run leader is a GameMaster tool. Bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> dire_maul_west
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key, door or player hand: it walks, pulls,
rests, waits at the pylon and crystal event holds and runs every boss step itself. It carries only move, pull, rest,
hold and boss rows.

The full run needs the held-lead lift run fix, which ships with this release: when a mob is on a party member the run
lifts its hold so the tank can move and taunt, and puts the hold back once the fight is over.

## The route

The plan is six legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `tendris_warpwood` | 200 | 52 | The south-corridor arrival stand, the eight Ironbark Protectors one at a time, the treant and guardian packs and the upper hall's Spectre camp, two pylon holds, then Tendris Warpwood. |
| 1 | `revanchion` | 1 | 0 | One walk from Tendris towards the lower hall; no pull and no boss step. |
| 2 | `illyanna_ravenoak` | 81 | 17 | The ramp and lower hall, the east stairs, Illyanna Ravenoak, the pylon ring's guardians and the gallery packs. |
| 3 | `magister_kalendris` | 57 | 7 | Two gallery packs, the walk round to the west end of the ghost hall, its west packs and group 12, then Magister Kalendris. |
| 4 | `immol'thar` | 95 | 14 | Out of the hall by the west way, the west pylon ring's guardian pulls, the crystal event hold and Immol'thar. |
| 5 | `prince_tortheldrin` | 30 | 0 | The walk to Prince Tortheldrin and his boss step. |

Leg 0 opens on the arrival stand at -74.0 184.0 in the south corridor, 24.2 yd off the outer Protector lane. The
eight Ironbark Protectors (11459) walk two rings round the courtyard; the run pulls the four outer Protectors one at
a time from that stand, with a full rest before each, then the four inner ones from the stand at -60.0 196.0 once
the outer ring is dead. The treants, the pylon guardians and the upper hall follow; the upper hall's eight Eldreth
Spectres are killed first from one camp, before the gallery packs. A full rest follows pull group 13 (step 75). Leg 2
walks the ramp and lower hall, goes to the east stairs without crossing the ghost hall, takes Illyanna Ravenoak and
Ferra before the pack beside her, then the pack,
rebuilds the pylon ring's guardians as stand pulls and clears the gallery packs. Leg 3 takes two more gallery packs,
walks round to the west end of the ghost hall, clears its west packs and group 12 and then fights Magister Kalendris.
Leg 4 leaves the hall by the same west way, takes the west pylon ring's guardians, waits for the crystal event and then
pulls Immol'thar. Leg 5 walks to Prince Tortheldrin.

## Bosses and the events

The plan carries five boss steps; all five were killed. There are no per-boss tactic rows for map 429: a boss step
gives the party its target, and the fight is the party's ordinary class AI. The plan's `kill_first` list does act:
damage dealers switch to the listed unit when it joins a pull, in this order: entry 14303, then the Eldreth Spectre
(11473), then the Eldreth Sorcerer (11470), then entry 11484.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Tendris Warpwood (11489) | 0 | Pulled as a boss step at the end of leg 0, after 52 pulls. The tank holds him and the party fights with class AI. | No per-boss tactic row; the fight is ordinary class AI. |
| Illyanna Ravenoak (11488) | 2 | Stand-pulled with Ferra (14308) at step 234, before the pack beside her, and fought at the point 55 yd from it. Her boss step follows the pack and is done at once. | No per-boss tactic row; the plan's kill-first list names 14308 first. |
| Magister Kalendris (11487) | 3 | Pulled as a boss step at the end of leg 3, after 7 pulls. | No per-boss tactic row; the fight is ordinary class AI. |
| Immol'thar (11496) | 4 | Pulled as a boss step at the end of leg 4, after 14 pulls and the crystal event hold. | The crystal event hold reads instance data 1 = 3 (flags 8); the crystal object's own state is not a gate. |
| Prince Tortheldrin (11486) | 5 | Pulled as a boss step at the end of leg 5, which has no pull. | No per-boss tactic row; the fight is ordinary class AI. |

The plan carries five event holds. Four require the pylon object to be active after both guardian types are cleared:
object 177259 (leg 0), object 177258 (leg 0), object 177257 (leg 2) and object 179504 (leg 4). The fifth is
Immol'thar's crystal event: the row requires instance data 1 to read 3, because the script switches crystal 179505
only by the guardians it bound at the instance's first guardian death.

A boss the run cannot reach is waived, not killed: `.tb run status <leader>` names it, so do not read the end note as
a kill. The full run on the earlier route killed all five; the live test of the new part killed Magister Kalendris.

## Known gaps

- **No full run on this route yet.** The level-60 full run below was on the earlier route. The new part was tested in
  pieces; the walk past the ghost hall (steps 200-225), the gallery walk (steps 283-284), the west way in (steps
  316-320), the end of the way out (steps 347-351) and the last leg (steps 446-447) have not been played. The steps
  after 246 have not been played since Illyanna is pulled first.
- **Two rests are new and untested**, the one after pull group 13 (step 75) and the one before group 12 (step 334).
- **Step 234 is not proven for a full run.** It passed two segment tries and failed once in a full run: Illyanna and
  Ferra walked into the party before the shot and the party wiped.
- **Pull group 12 is a known weak place** (step 336): Magister Kalendris joined it once and the party wiped.
- **Spectres can join the fights in the ghost hall.** They are invisible until they engage. In two of the three live
  tries some joined and died; nobody died. Once a four-creature ghost fight broke out on the way out.
- **The run needs the held-lead lift fix.** When a mob is on a party member the run lifts its hold so the tank can
  move and taunt, and puts the hold back after the fight. The fix ships with this release; without it a held lead can
  stay held while the pack hits the party.

## Rows for core 0.1.44

Dire Maul West: the rows of the full run of 12-24. These rows are not proven yet. The new stand and rests of steps 369 to 373 were tried 3 of 3, the pull of step 435 once; the full run is still open.

## Known limits

- **Five member deaths on the earlier route.** The full run lost five members, one of them the tank; 0 wipes, 0 pauses,
  0 helps and 0 assertions.
- **No boss tactic rows for this map.** Interrupts, add control, dispels and movement come from the general class AI.
  No boss step carries a per-boss order from the boss-tactics tables.
- **The kill-first list is the plan's own.** It runs in this order: entry 14303, then the Eldreth Spectre (11473),
  then the Eldreth Sorcerer (11470), then entry 11484. It orders the focus inside a fight; it does not make a pack
  hit the party at once.
- **Automatic crowd control was off in the proof** (`AiPlayerbot.DungeonRunAutoCc = 0`, as a five-man run is without a line). The run
  placed no automatic mark.
- **The stand-before-pull search is not wired.** `AiPlayerbot.DungeonRunStandPullPreCc` is not read by this build, so
  its proof value (`0`) changes nothing. The plan's own authored stand pulls are the only ones that happen.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk re-sent
  without motion and pauses a partial route as `stall:partial`. The proof had none.
- **The sight pull was on in the proof** (`AiPlayerbot.DungeonRunLosPull = 1`, the default since 1.0): when a pack's
  ranged units stand and shoot, the party steps out of their sight and holds until they come in.
- **The proof set its own time cap** (`AiPlayerbot.DungeonRunMaxMinutes = 290`); the default is `720` since 1.0,
  so there is nothing to raise.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe: the proof had none.

## The proof run

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-15, earlier route (594 steps) | level 60 | CLEARED: plan done end to end: 594 of 594 steps, 112 of 112 pulls, Tendris Warpwood (11489), Illyanna Ravenoak (11488), Magister Kalendris (11487), Immol'thar (11496) and Prince Tortheldrin (11486) dead, 0 wipes, 0 pauses, 0 helps, 0 assertions, 5 member deaths (the tank at step 230 of that route). |
| Parts of this route, core 0.1.43 | level 60 | West packs, group 12, Magister Kalendris and most of the way out: three tries, 0 deaths, 0 wipes, 0 pauses. |
| Illyanna first, steps 229-246, core 0.1.43 | level 60 | Two segment tries, 0 deaths, 0 wipes, 0 pauses. One full run wiped at step 234. |

## The keys the proof used

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | Not read by this build; the plan's authored stand pulls are rows, not this search. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | On (the default since 1.0): a pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `290` | The proof's time cap. The default is `720` since 1.0, so there is nothing to set. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
