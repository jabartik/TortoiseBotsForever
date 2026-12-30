---
id: "play-dungeons-scholomance"
title: "Scholomance Guide"
category: "play"
summary: "How a party of bots plays Scholomance at level 60: the eleven parts, 542 steps, 129 pulls and eleven bosses, the doors and gates, the hatchery sneak, the Gandling side rooms, the hard spots and the known limits."
tags: [guide, dungeon, scholomance, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "scholomance"
map: 289
dungeon: "Scholomance"
order: 32
reference_order: 21
level: 60
proof: "full run"
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 542 of 542 steps, 129 of 129 pulls, all eleven bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, every listed gate open at each crossing"
players_blurb: "Level 60, about two hours 40 minutes, eleven parts, 129 pulls and eleven bosses, the doors, the hatchery sneak and the side rooms."
guide_blurb: "level 60, eleven parts, 129 pulls and eleven bosses, the side rooms"
---

# Scholomance Guide

**PROOF:** passed once, on 25 December 2026, at level 60 on core 0.1.44: all 542 steps, all 129 pulls and all eleven
bosses, with 0 deaths, no wipes, no pauses and no help. Every listed gate was open at each crossing.

Scholomance is the level-60 dungeon on map 289. The `scholomance` plan has eleven parts, 542 steps, 129 pull groups,
281 unit rows and eleven boss steps. The legs run in a geographic order: each hall is cleared once and the party does
not walk back through a cleared room.

- **Level:** 60.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander.
- **Time:** about 2 hours 40 minutes.
- **Plan:** `scholomance` (11 legs, 542 steps, 129 pulls, 11 boss steps, 281 unit rows).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Open the *entrance hall gates* and the *Iron Gate* yourself. Use the alcove for mana breaks. Pull the lane walkers
  and crossing room separately, then pull the east and west ghoul packs one at a time before Jandice Barov.
- From the south doorway of the alchemy room, shoot the Dark Summoner and step back around the corner.
  Walking into the room draws the next group and a patrol.
- Take the party past the hatchery to the stair landing. Clear what stands close to your way. Only a run led by a bot
  drinks Invisibility Potions there; the bots you lead don't. Let the healer drink before Rattlegore. Watch for Knock Away and make sure you get his Viewing Room Key.
- Open the *Viewing Room Door* with the key and click the *gates on the way to Vectus, Ras and Malicia* as you reach
  them. Clear the students' room, then fight Vectus. Kill Marduk Blackpool first to remove his Defiling Aura.
- Fight Ras Frostwhisper, Instructor Malicia, The Ravenian and Lorekeeper Polkelt in that order. Interrupt
  Frostbolt Volley, Healing Touch and Corrosive Acid if you can. Stay out of The Ravenian's front if you aren't tanking.
- In the corpse hall before Polkelt, expect seven or more enemies at once. Let everybody drink to full, shoot one enemy
  from the edge and run straight back about 25 yards the way you came, so the fight happens outside the hall. Bring mana
  and healing potions.
- Fight Lady Illucia Barov, Doctor Theolen Krastinov and Lord Alexei Barov. Watch for Fear from Illucia and Veil of
  Shadow from Alexei.
- Rest before Darkmaster Gandling. The side rooms open during the fight. Kill the Risen Guardians his portals raise,
  especially if one is on the healer. The bots won't open the route gates or organise the hatchery crossing for you.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start scholomance`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has 12 free slots for ordinary loot. The run clears spare junk first and refuses if that
   still leaves too few.
3. Bring the party into the dungeon near the first step (190.819 126.329 137.227) and wait until everybody arrives.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> scholomance
```

To see where the run is, type `.tb run status <LeadBot>`.

## What is special

- **The side rooms open with the final fight.** The gates to Gandling's side rooms (177371 to 177377) are opened by the
  boss fight itself; the plan has no open row for them. His portals raise Risen Guardians 11598 in those rooms. The
  tank stays on Gandling, the damage dealers kill the guardians, and a guardian on the healer is killed first.
- **The Viewing Room Door needs a key.** The party loots the Viewing Room Key 13873 from Rattlegore (leg 1, seq 52)
  and opens the Viewing Room Door 175167 with it later in leg 2 (seq 49).
- **The plan opens the shut gates itself.** Gates 175611, 175612, 175614, 175615, 175617 and 175618 (and the Iron Gate
  175613) have an open row in the plan before the party crosses them. They need no key.
- **The hatchery is passed without fighting.** Two sneak rows carry the party past the hatchery to the stair landing
  and back, using Invisibility Potion (9172; the hatchlings are entries 10678 and 11257).
- **Geographic order.** Jandice Barov, Rattlegore, Vectus, Ras Frostwhisper, Instructor Malicia, The Ravenian,
  Lorekeeper Polkelt, Lady Illucia Barov, Doctor Theolen Krastinov, Lord Alexei Barov, then Darkmaster Gandling.
  The hall Necrofiend is pulled a second time before the ghoul room, which needs `TortoiseBots.Run.RepullSharedSpawns`
  (on by default; with `0` that row is skipped as already cleared).

## The legs in order

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `jandice_barov` | 164 | 50 | The entrance halls, the alchemy and ghoul rooms, Jandice Barov (10503) at seq 160. |
| 1 | `rattlegore` | 55 | 13 | The hatchery sneak, Rattlegore (11622) at seq 51, his key and the sneak back. |
| 2 | `vectus` | 100 | 23 | The students' room, the Viewing Room Door and Vectus (10432) at seq 99. |
| 3 | `ras_frostwhisper` | 21 | 3 | Ras Frostwhisper (10508) at seq 20. |
| 4 | `instructor_malicia` | 21 | 3 | Instructor Malicia (10505) at seq 20. |
| 5 | `the_ravenian` | 16 | 2 | The Ravenian (10507) at seq 15. |
| 6 | `lorekeeper_polkelt` | 99 | 27 | The corpse hall and Lorekeeper Polkelt (10901) at seq 98. |
| 7 | `lady_illucia_barov` | 20 | 2 | Lady Illucia Barov (10502) at seq 19. |
| 8 | `doctor_theolen_krastinov` | 40 | 5 | Doctor Theolen Krastinov (11261) at seq 39. |
| 9 | `lord_alexei_barov` | 4 | 1 | Lord Alexei Barov (10504) at seq 3. |
| 10 | `darkmaster_gandling` | 2 | 0 | A full rest before Darkmaster Gandling (1853) at seq 1. |

## The bosses

| Boss | Leg / seq | What the group does |
| :--- | :---: | :--- |
| Jandice Barov (10503) | 0 / 160 | Boss step. |
| Rattlegore (11622) | 1 / 51 | Boss step; loot the Viewing Room Key 13873 after him. |
| Vectus (10432) | 2 / 99 | Boss step; the students' room is cleared first. |
| Ras Frostwhisper (10508) | 3 / 20 | Boss step. |
| Instructor Malicia (10505) | 4 / 20 | Boss step. |
| The Ravenian (10507) | 5 / 15 | Boss step. |
| Lorekeeper Polkelt (10901) | 6 / 98 | Boss step. |
| Lady Illucia Barov (10502) | 7 / 19 | Boss step. |
| Doctor Theolen Krastinov (11261) | 8 / 39 | Boss step. |
| Lord Alexei Barov (10504) | 9 / 3 | Boss step. |
| Darkmaster Gandling (1853) | 10 / 1 | Last boss step (timeout 180 s); the plan ends with him. |

## The side rooms

Darkmaster Gandling stands in his chamber at the end of the eleventh leg. During his fight his portals raise Risen
Guardians 11598 in the six side rooms around the chamber. The gates to those rooms (177371 to 177377) open with the
boss fight, not by a plan row. The plan's tactic rows keep the tank on Gandling, send the damage dealers at a Risen
Guardian, and put a guardian on the healer first; if nobody is on the healer, the nearest guardian is killed first.

A party member cut off by a side-room gate fights only what it can see and walks back when the gate opens.
When you lead the fight, a trapped bot of any role uses its usual attacks on idle guardians it can see, even if you are trapped with it. It uses available self-heals first below half health.
With the player-tank guide on, trapped bots can attack visible guardians before your first hit, wherever you are.
If you release outside, the bot keeps fighting while the dungeon waits for your return.
Bot-led runs use the bot-led side-room rules even if you are the party leader.
A healer who runs out of mana can use a wand on an idle guardian it can see while the gate is shut. The usual wand rules apply once it opens.

## Hard spots

- **The entrance halls (leg 0).** The lane walkers, the lap guard and the crossing room are pulled one at a time from
  exact stands, with full rests in the alcove. Do not pull ahead of the plan.
- **The ghoul room before Jandice (leg 0).** The east pack is killed before the west pack, with full rests between the
  packs.
- **The hatchery (leg 1).** Do not fight the hatchlings: the two sneak rows carry the party past them with an
  Invisibility Potion 9172.
- **The students' room (leg 2).** The walking Student is pulled alone first; the rest of the room waits for its own
  stand pulls.
- **The corpse hall (leg 6).** The packs are pulled around the hall at their own fight points; a `wait_clear` row
  holds the party before Polkelt until the outer pulls are dead.
- **Gandling's side rooms (leg 10).** See above. A guardian on the healer is the first one killed.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not stop the run and start it again in the middle. Enemies come back after two hours.
- Do not open doors or gates for the bots.

## Settings

You do not need to change any setting. The standard settings of version 1.0 are enough. `AiPlayerbot.DungeonSelfClear`
must stay on (it is on as shipped).

## Known limits

- This is one full proof run. A party can still wipe on the way; the bots then come back, rest and try again.
- Enemies come back after two hours. A slow run can meet the same patrols twice.
- The side-room gates open only during the Gandling fight; a party that reaches the side rooms early finds them shut.

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands. The [dungeon reference](../dungeon-reference.md)
lists every plan.
