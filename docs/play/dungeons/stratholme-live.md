---
id: "play-dungeons-stratholme-live"
title: "Stratholme Live Guide"
category: "play"
summary: "The living-side route through Stratholme, with its doors, four boss steps and one full run at level 60."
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
proof_date: "2026-12-25"
proof_note: >-
  core 0.1.44, 260 of 260 steps in 1 hour 40 minutes, bots only, four boss steps,
  0 deaths, 0 wipes, 0 pauses, 0 helps
players_blurb: "Three legs, 59 pulls and four boss steps, with one full run at level 60."
guide_blurb: "three legs, 59 pulls and four boss steps, proven once at level 60"
---

# Stratholme Live Guide

**PROOF.** On 25 December 2026, five level-60 bots completed all 260 steps on core 0.1.44 in about 1 hour 40 minutes.
They finished all four boss steps with no deaths, wipes, pauses or outside help. The party opened the Bastion Door,
the Hall of the High Command door and the Hoard Door before crossing them.

This guide covers the living side of Stratholme (map 329). The `stratholme_live` plan has three legs, 260 steps,
59 pulls and 212 unit rows.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Bring the Scarlet Key or Lockpicking 175. In the streets, pull the walking ghoul on its own and take the nearby
  pack before the Patchwork Horror. Watch for Timmy the Cruel after the Crimson Guardsman dies.
- In the first yard on the living side, 8 to 10 enemies come in one pull, including two casters who stand still.
  Start with full mana, shoot from far away and step back out of the casters' sight.
- Open the *Bastion Door*. Let the healer drink before each pull of guards in the middle hall. Be ready for both
  pairs to come together. Farther down the hall, let a patrol walk past or fight it on its own. Only a run led by a bot
  drinks Invisibility Potions there; the bots you lead don't.
- Pull the four guards outside the *Hall of the High Command door*. Open it and pull the two inside. Give the
  healer time to drink before Archivist Galford and interrupt Burning Winds if you can.
- Rest after Galford. Fight Grand Crusader Dathrohan, who turns into Balnazzar. Balnazzar stuns everyone within 10 yards.
- Go back through the hall toward the courtyard and open the *Hoard Door*. Pull the courtyard packs separately.
  Focus on Cannon Master Willey and watch for Knock Away. Pull his remaining riflemen after he dies. The bots won't
  open those doors for you.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Level and party

- **Level:** 60.
- **Party:** a warrior tank, a priest, a mage, a rogue and a hunter. All five are bots.
- **You:** one Game Master character who starts the run and watches it.

## How to start the run

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start stratholme_live`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is your tank bot, which leads the party. `<Commander>` is your Game
Master character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has 12 free slots for ordinary loot. The run clears spare junk first and refuses if that
   still leaves too few.
3. Bring the party into the dungeon near the first step (3392.84 -3366.78 143.00) and wait until everybody arrives.
   When you enter, do not step back into the portal behind you.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> stratholme_live
```

To see where the run is, type `.tb run status <LeadBot>`.

The Bastion Door (175967), Hall of the High Command (176194) and Hoard Door (175968) take The Scarlet Key (7146)
or Lockpicking 175. By default the run lends missing keys to a bot-only party. If you join the party, bring the
key or use your own Lockpicking.

## The route

| Leg | Steps | Pulls | What it covers |
| :--- | ---: | ---: | :--- |
| 0 | 215 | 52 | Streets, Timmy the Cruel, the Scarlet Bastion halls and Archivist Galford. |
| 1 | 2 | 0 | Grand Crusader Dathrohan and his Balnazzar form in one fight. |
| 2 | 43 | 7 | The return through the Hall of the High Command, the courtyard, Willey and the remaining riflemen. |

## The bosses, in order

There are four boss steps.

| # | Boss | Good to know |
| :---: | :--- | :--- |
| 1 | Timmy the Cruel | He appears when a Crimson Guardsman dies. The run gives him up to 30 seconds to appear. |
| 2 | Archivist Galford | The party rests after him. |
| 3 | Grand Crusader Dathrohan / Balnazzar | The fight starts with Dathrohan and the plan records Balnazzar's defeat. |
| 4 | Cannon Master Willey | The party focuses Willey first and pulls the riflemen he leaves behind as the last step. |

The route leaves out The Unforgiven, Hearthsinger Forresten, Stonespine, Malor the Zealous, Ezra Grimm, Crimson
Hammersmith, Postmaster Malown, Balzaphon, and the Jarien and Sothos encounter. Skul is listed in a street pull, and
the run report records kills for the four boss steps above. The undead-side bosses are outside this route.

## Hard spots

- **The street patrols.** The party pulls the walking ghoul before group 2 and takes group 4 before the Patchwork Horror.
  Skeletal Guardians come first in the kill order when they join a fight.
- **The four in the middle hall.** The plan has two pairs with a full rest and stand before each pull. In the proof,
  all four came on the first pull. The second pull had nothing left to fight.
- **Sneaking through the hall.** Each bot uses an Invisibility Potion to pass the hall patrols. If a potion is still
  on cooldown, the party waits.
- **Hall of the High Command.** The party pulls the four outside, opens the door (176194) with the Scarlet Key, then
  pulls the two behind it.
- **Willey's riflemen.** The party keeps its focus on Willey while he summons riflemen. After he dies, the party
  pulls the riflemen from the same stand.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Leave the doors and the riflemen to the run leader.

## Settings

Keep `AiPlayerbot.DungeonSelfClear` on (the shipped default). In the proof, own steps respected shut doors,
followers waited up to 30 seconds at them and Blink checked its landing spot.

## Known limits

- The clear took 6,028 seconds. Party makeup, patrol timing and potion cooldowns can change how long a run takes.
- The proof covers one full run. It leaves open how the middle hall plays when the second pair stays back.

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands.
