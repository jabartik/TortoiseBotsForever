---
id: play-dungeons-blackfathom-deeps
title: Blackfathom Deeps Guide
category: play
summary: "The Blackfathom Deeps route for the run leader, with its seven legs, 141 pulls, five bosses, the shrine event, the level-26 full run, its keys, its known gaps and its limits."
tags: [guide, dungeon, blackfathom-deeps, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: blackfathom_deeps
map: 48
dungeon: Blackfathom Deeps
order: 12
reference_order: 4
level: 26
proof: "full run"
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 394 of 394 steps, 142 of 142 pulls, all five bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps; Old Serra'kis left alone"
players_blurb: "The route, its seven legs, 141 pulls, five bosses, the shrine event and the level-26 run's known gaps and limits."
guide_blurb: "the seven legs, 141 pulls, five bosses and the shrine event, with a full run of the earlier route at level 26"
---

# Blackfathom Deeps Guide

**PROOF:** passed once, on 25 December 2026, at level 26 on core 0.1.44: all 394 steps, all 142 pulls and all five bosses,
with no deaths, no wipes, no pauses and no help, in 106 minutes. Old Serra'kis was left alone. The Portal of Aku'mai was
open before the party first crossed it.

Blackfathom Deeps is map 48. The `blackfathom_deeps` plan reached its end in a full self-driven run on core 0.1.44: it
finished all 394 steps and all 142 pulls, killed Ghamoo-ra, Lady Sarevess, Gelihast, Twilight Lord Kelris and Aku'mai,
with 0 deaths, 0 wipes, 0 pauses and 0 helps. Old Serra'kis is left alone, not killed.

- **Recommended level:** 26 (the proof ran a level-26 party).
- **Party:** one tank, one healer and three damage dealers, all host bots. The proof ran a protection warrior tank with
  a holy priest, a frost mage, an assassination rogue and a marksmanship hunter.
- **Plan:** `blackfathom_deeps` (7 legs, 394 steps, 141 pulls).

## If you lead yourself

- Before you walk through the portal, gather your four bots within 40 yards of it and make sure the party is out of combat.
  A bot farther away, in a fight or told to stay waits outside. Use `.bot summon <name>` to bring it once combat ends.
- Lead the swim through the entrance pool. Bots swim after you and can surface for breath. Don't swim ahead of them.
- If a bot waits at a ledge after you cross, show it a walkable route or use `.bot summon <name>` once combat ends.
- At Ghamoo-ra, keep out of Trample range if you fight at range. Fight Lady Sarevess from the dry ledge and stay out
  of her front if you aren't tanking. Cross back through the pool and clear the cave packs on the way to Gelihast.
- At Gelihast, watch for his net and keep enemies off the healer if it roots the tank. Stay on the dry ledge to pass
  Old Serra'kis, who can be left alone.
- At Twilight Lord Kelris, interrupt Sleep or dispel it if you can. His death unlocks the four shrine fires.
- Light one shrine fire yourself, fight its wave, then repeat for the other three. Wait for the Portal of Aku'mai to open.
  The bots won't light the fires for you. Clear the packs beyond the portal and stay out of Aku'mai's Poison Cloud if you can.

Stop on dry ground between pulls to let the healer drink, especially before the fires. If party chat callouts are enabled,
the healer can say “I am almost out of mana” or “Drinking, … mana, wait for me please.” Wait for “Ready.” or check the mana bar.

After a death, clear the fight. A bot that can resurrect tries to reach the body, with yours first. It waits if enemies
block the way and can tell you it needs mana or cannot reach the body.
After a wipe, the bots wait up to 60 seconds for you to release. They revive at the dungeon entrance.
When you release, any surviving bots stay in your copy and defend themselves. They wait while you're a ghost and for up to
ten minutes after you revive outside. Return to the same copy and they follow again. Bots at the entrance wait until you're
alive inside and the way to you is clear.

## Before you start

Bring the party into the instance near the first step (-150.234 106.594 -39.779). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start blackfathom_deeps`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> blackfathom_deeps
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key or player hand: it walks, pulls,
rests, opens the four shrine fires, waits for their waves and the portal, and runs every boss step itself. It carries
only move, pull, rest, open, wait_clear, wait_object and boss rows.

The plan marks 39 rows as deep water (28 in leg 0, 6 in leg 1 and 5 in leg 2) with the swim flag, so the swim mode is
on for this map whatever `AiPlayerbot.DungeonRunSwim` says; the breath watch runs.

## The route

The plan is seven legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `ghamoo-ra` | 91 | 51 | The instance entrance, the entry walk and the packs it pulls on the way in, the entrance pool and Ghamoo-ra basin, and Ghamoo-ra. |
| 1 | `lady_sarevess` | 18 | 8 | The west-pool pack, the dry south-ledge stand, the seven ledge packs and Lady Sarevess, then the way back across the water. |
| 2 | `gelihast` | 163 | 46 | The long cave and pool route, the two patrols pulled on the way in, two authored stand pulls, the water crossings and Gelihast. |
| 3 | `velthelaxx_the_defiler` | 11 | 3 | The path past Velthelaxx's area with its three packs; no boss step. |
| 4 | `old_serra'kis` | 49 | 11 | The north ledge and corridor packs from dry stands; the spur and pool packs are left alone; no boss step. |
| 5 | `twilight_lord_kelris` | 51 | 19 | The dry corridor packs with authored stand pulls and full rests, Twilight Lord Kelris, the four shrine fires and their waves, the Portal of Aku'mai, and the four packs behind the portal. |
| 6 | `aku'mai` | 11 | 3 | Three packs and Aku'mai. |

Leg 0 opens at the instance entrance and pulls the seven packs its entry walk passes, then 44 more on the cave route,
the entrance pool and the Ghamoo-ra basin; the boss step is step 90. Leg 1 pulls group 0 in the west pool, stands on
the dry south ledge, clears seven packs and Lady Sarevess, then takes the way-back rows across the entrance pool. Leg
2 is the longest: the long cave and pool route, the two patrolling 4798s pulled at their spawns on the way in, two
authored stand pulls (groups 20 and 14) and the water crossings to Gelihast. Before the pull at -342,10, ten move rows
(leg 2 seq 83-92) walk the party north round the pools on the navmesh.
At step 212, the party walks along the shore and leaves the enemy on the lake floor alone.
Leg 3 walks past the Velthelaxx area,
pulling three packs. Leg 4 stays on the dry north ledge and corridor: it pulls groups 0 and 4 from the probed corridor
stand (the patrolling Twilight Reaver 4810 is pulled from there), pulls groups 14 and 15 on the way in, and takes its
remaining ledge packs; the spur packs, the Deep Pool Threshfin packs and Old Serra'kis's pool are left alone, so the
leg has no boss step. Leg 5 keeps its fights in the dry corridor with its authored stand pulls and three full rests,
then kills Twilight Lord Kelris, opens the four shrine fires (21118, 21119, 21120 and 21121), waits up to
180 seconds for the waves to die and up to 60 seconds for Portal of Aku'mai (21117) to open. Leg 6 pulls three
4825 packs and then Aku'mai.

## Bosses and the events

The plan carries five boss steps; all five were killed. The plan's `kill_first` list does act: damage dealers switch
to the listed unit when it joins a pull, in this order: 4809 (Twilight Acolyte), then 4813 (Twilight Shadowmage).
Two boss-tactic rows for map 48 interrupt and dispel Twilight Lord Kelris's Sleep (8399). They need
`AiPlayerbot.DungeonRunInterruptOrder` and `AiPlayerbot.DungeonRunAuraTactics`, respectively.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Ghamoo-ra (4887) | 0 | Pulled as a boss step at the end of leg 0, after 51 pulls. The tank holds him and the party fights with class AI. | Trample (5568) is an instant stomp on everyone within 10 yd, first at 5-8 s then every 9-13 s. |
| Lady Sarevess (4831) | 1 | After 8 pulls, before the way back. First add is 4807. | See her spells below. |
| Gelihast (6243) | 2 | Pulled as a boss step at the end of leg 2 after 46 pulls; his boss row carries 4819 and 4820 as its first adds. | Net (12024) roots a victim 0-20 yd away and cuts its threat by 30%, every 15.5-25.3 s. |
| Old Serra'kis (4830) | 4 | Not fought. He stands on the pool floor, out of reach from the surface; no gate or key needs him, so leg 4 stays on the dry ledge and has no boss step. | Nothing: the boss is left alone, not killed. |
| Twilight Lord Kelris (4832) | 5 | Pulled as a boss step after 19 pulls. The boss-tactics row interrupts Sleep and cleanses it from a party member. | Mind Blast (15587, kickable) and Sleep (8399, a 5 yd area centred on him, every 15-20 s, magic). On death he unlocks the four shrine fires. |
| Aku'mai (4829) | 6 | Pulled as a boss step at the end of leg 6 after 3 pulls. | Poison Cloud (3815) on everyone within 8 yd (not kickable) and Frenzied Rage (3490), a self-buff first at 15 s then every 20 s. On death he summons the quest NPC Morridune (6729), who is not fought. |

Lady Sarevess casts Slow (246) on a random non-tank, Frost Nova (865) on herself (10 yd root), Forked Lightning
(8435, a 120-degree cone that cannot be kicked) and Shoot (6660) at the tank.

The plan's leg 3 is named `velthelaxx_the_defiler` but carries no boss step for Velthelaxx the Defiler (62530): it
clears three packs on its path and walks on. After Twilight Lord Kelris dies, the plan opens the four Fires of
Aku'mai (objects 21118, 21119, 21120 and 21121) with a stand move before each, waits up to 180 seconds until no hostile
remains (the fires spawn
waves of 4825 Snapjaws and 4978 Servants, 3 seconds after each), and waits up to 60 seconds for Portal of Aku'mai
(21117) to become active. Only then does the party clear the four 4825 packs behind the portal (leg 5 seq 45-50) and
leg 6 start. The two approach rows before the shut portal (leg 5 seq 32 and 33) stop 8-9 yd earlier than before, so no
member's place in the formation lies past it.

A waived boss gives no kill credit. `.tb run status <leader>` names a waived boss, so do not read the
end note as a kill. This proof killed all five boss steps.

## Known gaps

- **Old Serra'kis is left alone.** He stands on the pool floor 6-18 yd below the surface, out of reach from the
  surface, and no gate or key needs him. Leg 4 stays on the dry ledge and has no boss step for him; he is left alive,
  not killed.

## Known limits

- **Two boss tactic rows for this map.** Both are for Twilight Lord Kelris (4832). Interrupting Sleep (8399) needs
  `AiPlayerbot.DungeonRunInterruptOrder`. Dispelling Sleep needs `AiPlayerbot.DungeonRunAuraTactics`. The other
  boss fights are the party's ordinary class AI.
- **The kill-first list is the plan's own.** It runs in this order: 4809 (Twilight Acolyte), then 4813 (Twilight
  Shadowmage). It orders the focus inside a fight; it does not make a pack hit the party at once.
- **Automatic crowd control was off in the proof** (`AiPlayerbot.DungeonRunAutoCc = 0`, as a five-man run is without a line). The
  plan's `cc_priority` names 4820, 4809 (Twilight Acolyte), 4811 (Twilight Aquamancer), 4799 and 4814 (Twilight
  Elementalist), and `cc_always` names 4820 and 4809; the run placed no automatic mark.
- **The stand-before-pull search setting has no effect** (`AiPlayerbot.DungeonRunStandPullPreCc`).
  The proof left it unset. The approach row walks to the point named in the plan, which has 15 authored stand pulls.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk re-sent
  without motion and pauses a partial route as `stall:partial`. The proof had none.
- **The sight pull was on in the proof** (`AiPlayerbot.DungeonRunLosPull = 1`, the default since 1.0): when a pack's
  ranged units stand and shoot, the party steps out of their sight and holds until they come in. Leg 5's group 8 is a
  plain pull that relies on it: its waiting point has no line of sight to the Shadowmage (4813), so the tank opens
  from where it has sight.
- **Time.** The run took 106 minutes, inside the shipped cap (`AiPlayerbot.DungeonRunMaxMinutes = 720`).
- **The swim mode is on for this map whatever the key says.** The plan's 39 deep-water rows (flag `524288`) switch
  the swim mode on for map 48 even with `AiPlayerbot.DungeonRunSwim` at its shipped default `0`.
- After the underwater fight at step 205, a stalled swimmer can follow the lead bot's recent ascent to the bank.
- The lead bot swims straight to a move point less than 15 yards away in the same pool if it can see the point and the way
  is clear of shut doors.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe: the proof had none.

## The proof run

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-25 | level 26 | Plan done end to end: 394 of 394 steps, 142 of 142 pulls, Ghamoo-ra (4887), Lady Sarevess (4831), Gelihast (6243), Twilight Lord Kelris (4832) and Aku'mai (4829) done, 0 deaths, 0 wipes, 0 pauses, 0 helps, 6336 seconds (about 106 minutes). Lowest health in the party 30% (step 359). Old Serra'kis (4830) left alone. |

## The keys the proof used

| Key | Value | Default | What it does in the run |
| :--- | :---: | :---: | :--- |
| `TortoiseBots.Run.OwnStepsShutDoors` | `1` | `1` | Holds certain bot moves at shut doors, up to a time limit. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | `1` | A pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `720` | `720` | The time cap. |

The other run settings stayed at the shipped values. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
