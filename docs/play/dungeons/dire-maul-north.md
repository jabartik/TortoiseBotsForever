---
id: play-dungeons-dire-maul-north
title: Dire Maul North Guide
category: play
summary: "The Dire Maul North route for the run leader, with its two locked doors, four boss steps, hard spots and one passing full run at level 60."
tags: [guide, dungeon, dire-maul-north, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: dire_maul_north
map: 429
dungeon: Dire Maul North
reference_name: Dire Maul (North)
order: 14
reference_order: 9
level: 60
proof: "full run"
proof_date: "2026-12-25"
proof_note: >-
  earlier route on core 0.1.44: 195 of 195 steps in 1 hour 38 minutes, bots only,
  four boss steps including Cho'Rush with King Gordok, 0 deaths, 0 wipes, 0 pauses, 0 outside help.
  Guard Slip'kik left alone. One pull corrected live
reference_bosses: "Guard Mol'dar (14326), Guard Fengus (14321), Captain Kromcrush (14325), King Gordok (11501, with Cho'Rush the Observer 14324)"
players_blurb: "Level 60, one passing run in 1 hour 38 minutes, four boss steps, the two locked doors and the hard pulls."
guide_blurb: "five legs and four boss steps, proven once at level 60"
---

# Dire Maul North Guide

**PROOF.** On 25 December 2026, five level-60 bots finished Dire Maul North on ForeverCore 0.1.44 in 1 hour 38 minutes.
The run report records 195 of 195 steps, with no deaths, wipes, pauses or outside help. One pull was corrected live,
and the run continued from that step. The full run used the earlier 195-step route.

Dire Maul North is a five-man wing of map 429. The shipped `dire_maul_north` plan contains five legs, 196 step rows,
75 pull rows and four boss steps.

- **Level** is 60.
- **Party** is one tank, one healer and three damage dealers, all host bots.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Pull both Mastiff patrols separately before clearing the opening hall. Clear the ogres before Guard Mol'dar. His
  Enrage calls nearby ogres. Take the Gordok Inner Door Key from him for later.
- Pull Guard Fengus away from the camps where his patrol passes. His Enrage can call those ogres too. Take the
  Gordok Courtyard Door Key from Fengus's Chest and use it at the *Gordok Courtyard Door*.
- Walk past Guard Slip'kik. Let the healer drink before the two Warlocks and wait for the Wandering Eyes to pass.
  Rest before the large pulls on the way up. Open the *Gordok Inner Door* with your key or Lockpicking 200.
- Rest before Captain Kromcrush. Stay out of his Mortal Cleave if you aren't tanking and watch for his fear. Focus
  on him when the Reavers join. King Gordok can join his fight.
- Pull the wanderers in the inner court separately. Fight King Gordok with Cho'Rush the Observer and watch for
  Cho'Rush's heals on the King. The bots won't fetch the keys or open the doors on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## How to start the run

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start dire_maul_north`. The party needs a bot that can tank. GameMasters bind the party to its tank (`<LeadBot>`) with `<Commander>` and start the plan.
Keep `AiPlayerbot.DungeonSelfClear` on (the default).

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> dire_maul_north
```

The plan starts at the instance entrance. The route uses the Gordok Courtyard Door Key in leg 2 and the Gordok Inner
Door Key in leg 3. With `AiPlayerbot.DungeonRunGiveItems` on (the default), the run provides the keys to a bot-only party.
Use `.tb run status <LeadBot>` to see where the run is.

## The route

The plan is five legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `guard_mol_dar` | 68 | 19 | The instance entrance, the opening hall with the entrance-corridor Brute and both patrolling Mastiff packs shot from stands first, the courtyard packs and Guard Mol'dar. |
| 1 | `guard_fengus` | 72 | 33 | The north ramp and ledge, Guard Fengus pulled before groups 6 and 7, the ramp Mage-Lord, the four ledge-edge Brutes (both mirrored Brutes and the 20134821 formation), the ring Brutes and the courtyard packs; the leg closes on Fengus's boss step. |
| 2 | `guard_slip_kik` | 21 | 9 | The hall past the Courtyard Door, with Warlocks, Reavers and Carrion Swarmers. The party walks past Guard Slip'kik. |
| 3 | `captain_kromcrush` | 25 | 9 | The ramp to Captain Kromcrush's floor: the Reaver and Warlock packs, full rests before the two three-elite pulls, group 9's formation and a full rest before Captain Kromcrush. |
| 4 | `king_gordok` | 10 | 5 | The inner court, with a separate pull for three wanderers, then King Gordok with Cho'Rush the Observer. |

Leg 0 carries the opening: both Mastiff patrol pulls and the corridor Brute 20197229 come from stands before the
rest of the hall is walked, and the Mastiff patrols are shot before pull group 16. Leg 1 is the ledge and courtyard
work: Guard Fengus is pulled first on his lane at seq 15 from stand F (seq 14), before groups 6 and 7; the four
ledge-edge Brutes follow, the 20134821 formation fights at the ramp foot, and the ring Brutes are shot from stand Q.
Leg 2 crosses the hall where Slip'kik walks; leg 3 climbs to Kromcrush's floor; leg 4 is the inner court and the King.

## Bosses and the events

Four boss steps ship. Map 429 also carries tactic rows for Captain Kromcrush (14325), the Gordok Mage-Lord (11444)
and the Gordok Warlock (11448); the other bosses are fought by the party's class AI.

| Encounter | Leg / step | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Guard Mol'dar (14326) | 0 / seq 67 | Pulled as a boss step after the hall's 19 pulls. Class AI fights him. | All three Gordok guards share one script: Shield Charge hits the farthest party member in line of sight (first at 0.5 s, then every 12-16 s), Shield Bash only while its victim casts, Strike, and Knock Away (which also cuts his threat by 50%). Below 50% he casts Enrage (8269), calling every ogre within 50 yd; clear the hall packs before the pull. |
| Guard Fengus (14321) | 1 / seq 15 pull, seq 71 boss step | His lane 800843790 runs through pull groups 6 and 7, so he is pulled first on his lane at seq 15 from stand F (seq 14, 480.0 322.0 2.97), 20.7 yd from the lane's east turn 470.6 340.4 and 41.7+ yd from group 6. Same guard script as Mol'dar. | Enrage (8269) below 50% calls every ogre within 50 yd; groups 6 and 7 are pulled after him, not before. |
| Captain Kromcrush (14325) | 3 / seq 24 | A full rest on stand B (537.61 483.58 29.73) precedes him at seq 23, 90.0 yd from his spawn. Tactic rows: kill_first 14325 (Kromcrush himself dies before the two Gordok Reavers he calls below 50%) and behind 22859 (Mortal Cleave front cone, so non-tanks leave its front). | Intimidating Shout (19134) is a 10 yd fear and is not interruptible, so no interrupt row exists. He cannot be pulled away from King Gordok: a 2.5 s link check sends the King at Kromcrush's victim. |
| King Gordok (11501) with Cho'Rush the Observer (14324) | 4 / seq 9 | The boss row lists Cho'Rush as its first unit; the two are pulled together by a 2.5 s link check in both directions. Cho'Rush keeps one random kit per run (mage, shaman or priest) with that kit's spells; King Gordok casts Sunder Armor (15572), Mortal Strike (15708), War Stomp (16727, AoE) and Berserker Charge (22886, random target that skips the top threat). No map 429 tactic rows for either: class AI fights them. | Cho'Rush's kit is random per run; his healing and Bloodlust go to the King within 30 yd. |

Guard Slip'kik (14323) has no boss step: he cannot be attacked on this core (his spawn flags hold him) and the plan
leaves him alone. The plan's crowd-control priority list is `11450,11448,11444,11445`; its `kill_first` list names the Wandering Eye (14386),
and
the map 429 tactic rows add the Gordok Warlock (11448) as kill-first for the Warlock's ranged casts, the Gordok
Mage-Lord's interrupt rows for Polymorph (13323) and Flamestrike (16102), and a dispel-priority row for Polymorph.

## Hard spots

- **The opening hall.** The party rests to 95%, shoots the first pack from around the corner and fights it at the
  entrance. Both Mastiff patrols are shot before pull group 16. The route leaves the dead-end side room alone.
- **The ledge-edge Brutes (leg 1).** The tank draws the two mirrored Brutes and the last formation from stand T.
  The party rests before those pulls and fights back at S2b or the foot of the ramp, away from the other patrols.
- **The Carrion Swarmers (leg 2 seq 9).** The tank pulls the ten Swarmers from a stand near the party.
- **The Warlocks (leg 2 seq 17).** The shipped pull lists only the two Warlocks and has a 95% health and mana rest
  and a wait for the Wandering Eyes to clear. During the proof run, two units were removed from this pull and the
  run continued from the same step.
- **Captain Kromcrush's floor (leg 3).** The plan calls for full rests before the two three-elite pulls and before
  the Captain.
- **The Reaver room (leg 3 seq 22, step 183).** The plan asks for full health and mana, Sap and Polymorph on separate
  Reavers, and a fight back at the earlier rest point. The party focuses active Reavers before the Warlock.
- **The inner court (leg 4).** The route pulls the first ogres before giving the three nearby wanderers their own pull.

## Known limits

- This is one passing run. The 23 December run crossed a shut door and did not count.
- Guard Slip'kik (14323) cannot be attacked on this core. The route leaves him alone.
- **Tactic rows cover three encounters on the map.** Only Captain Kromcrush (14325), the Gordok Mage-Lord (11444) and
  the Gordok Warlock (11448) have map 429 `ai_boss_tactic` rows. Guard Mol'dar, Guard Fengus, Cho'Rush and King
  Gordok use the general class AI.

## The proof run

| Run | Party | Result |
| :--- | :--- | :--- |
| 2026-12-25, ForeverCore 0.1.44, earlier 195-step route | Five level-60 bots | 195 of 195 steps reported in 1 hour 38 minutes. Guard Mol'dar, Guard Fengus, Captain Kromcrush, Cho'Rush the Observer and King Gordok killed. No deaths, wipes, pauses or outside help. Two units were removed from leg 2 seq 17 live, and the run continued from that step. |

## If the run stops

Use `.tb run status <LeadBot>` for the step and the reason. `.tb run resume <LeadBot>` retries the step,
`.tb run skip <LeadBot>` leaves it out, and `.tb run stop <LeadBot>` ends the run.

See the [run leader](../dungeon-run-leader.md) for the command set and the [dungeon reference](../dungeon-reference.md)
for the plan tables.
