---
id: "play-dungeons-lower-blackrock-spire"
title: "Lower Blackrock Spire Guide"
category: "play"
summary: >-
  How a party of bots plays Lower Blackrock Spire at level 60: the eight parts, 535 steps, 123 pulls and eight bosses,
  the walked route, what is special, the two drops, the hard spots and the known limits.
tags: [guide, dungeon, lower-blackrock-spire, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: "lower_blackrock_spire"
map: 229
dungeon: "Lower Blackrock Spire"
order: 31
reference_order: 13
level: 60
proof: "full run"
proof_date: "2026-12-25"
proof_note: "passed once on core 0.1.44: 535 of 535 steps, 123 of 123 pulls, all eight bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps, in 9464 seconds; lowest party health 37 % at step 534"
players_blurb: >-
  Level 60, about two and a half hours, eight parts, 123 pulls and eight bosses, the walked route, the two drops and
  the hard spots.
guide_blurb: "level 60, eight parts, 123 pulls and eight bosses, the two drops"
---

# Lower Blackrock Spire Guide

**PROOF:** passed once, on 25 December 2026, at level 60 on core 0.1.44: all 535 steps, all 123 pulls and all eight
bosses, with no deaths, no wipes, no pauses and no help, in 2 hours 37 minutes 44 seconds (9464 s). The lowest health
in the run was 37 %, at step 534.

Lower Blackrock Spire is a tall orc, troll and spider fortress inside Blackrock Mountain, on map 229. The
`lower_blackrock_spire` plan has eight legs, 535 steps, 123 pull groups, eight boss steps and 348 unit rows.

- **Level:** 60.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The proof ran a
  protection warrior, a priest, a mage, a rogue and a hunter.
- **Time:** 2 hours 38 minutes in the proof. Expect between two and a half and three hours.
- **Plan:** `lower_blackrock_spire` (8 legs, 535 steps: 335 moves, 123 pulls, 59 rests, 8 boss steps, 6 exact hops,
  2 direct moves and 2 patrol waits; 348 unit rows).
- **Doors:** the route crosses no gate. No gate of map 229 lies within 36 yd of the way, so the plan needs no door row,
  no key and no player hand.

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Stay back from the edge when you fight on the first bridge. Pull the lane patrol before the two adds near Highlord Omokk.
  He can join the adds. Go back by the cleared lane, clear the Scarshield camp and take the two drops to the pit stairs.
- Wait for the two pit patrols and pull them separately. Fight Shadow Hunter Vosh'gajin with her add, then War Master
  Voone in the halls and Mother Smolderweb in the spider passages.
- Wait for the two patrols near the stairs before Quartermaster Zigris. Pull them away from the stairs if you can.
  A walking group can join Zigris.
- Let the healer drink before pulling the pups near Halycon. Pull the pups first. Her death summons Gizrul the
  Slavener, so stay together for his fight.
- Pull the three enemies at the far end of the plank bridge before crossing. Their summoner can pull you to him.
  Clear the last room packs separately and rest before Overlord Wyrmthalak. He can knock the tank down a floor,
  then cast Blast Wave. Lead the crossings yourself. The bots won't take the route on their own.
- When you drop down the two ledges, a bot sometimes stays at the top. Type `.bot summon <bot>` when you are down and out
  of combat.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start lower_blackrock_spire`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's tank bot, which leads the party. `<Commander>` is your
GameMaster character, which gives the orders.

1. Make a party of five bots and get them ready: repaired, fed, with ammunition for the hunter.
2. Check that every bot has 12 free slots for ordinary loot. The run clears spare junk first and refuses if that
   still leaves too few.
3. Stand your commander on the first step's point (leg 0 seq 0, 80 -230 50.82), bring the party there and start at once:
   a free party attacks on sight, and a party that waits in the hall can pull Omokk's guards before the run begins.
4. Let the bots finish their buffs, then type:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> lower_blackrock_spire
```

To see where the run is, type `.tb run status <LeadBot>`.

## What is special

- **The whole way is walked.** The plan has no portal, teleport, open or gossip row. It walks from the entrance ramp to
  Overlord Wyrmthalak and back down to the pit after Omokk on foot.
- **The bridge and the plank bridge use exact hops.** A `move_hop_exact` row crosses a break in the walk map, and the run
  sends it only after the exact move right before it. The bridge over the scorpid pit (leg 0 seq 61) is a 13.5 yd hop;
  the plank bridge to the east island (leg 6 seq 7) is a 15 yd hop; the corridor lane (leg 0 seq 76) and the way back
  (leg 0 seq 94 and 97) have their own exact hops.
- **Ledge holds.** Ten rows carry a ledge line: the six bridge-fight rows at leg 0 seq 53-58 and four rows at the plank
  bridge at leg 6 seq 2-5. `TortoiseBots.Run.LedgeHold` is on as shipped; keep it on.
- **Patrol waits.** At leg 1 seq 20 the party waits until both 9260 patrols are dead (up to 480 s; a round takes about
  215 s). At leg 4 seq 25 it waits until both 9583 patrols are dead (up to 300 s).
- **Mana rests.** Nine pulls and the last boss step are set to rest to 90 % mana before the fight. The pulls include two
  Worg Pup packs on the way to Halycon and two packs after Gizrul.
- **Gizrul is summoned.** Halycon's death summons Gizrul the Slavener; he has no spawn row. The boss step at leg 6 seq 0
  looks within 75 yd for 30 s before searching elsewhere. A complete search can waive a missing summon.

## The drops

After Highlord Omokk the party goes back over the cleared lane and down two decks to the Scarshield camp beside the pit
stairs. The route then takes **two marked drops with a slope between them** on foot:

| Leg / seq | Row | Drop |
| :---: | :--- | :--- |
| 0 / 103 | move at 54 -546.4 29.82 | Edge above the pit stairs, exact launch. |
| 0 / 104 | `move_hop_exact` | Marked drop 1 of 2: 8 yd down. |
| 0 / 105 | `move_direct` at 61.5 -533 9.56 | Down the slope, exact launch. |
| 0 / 106 | `move_direct` at 59.5 -530 -3.7 | Marked drop 2 of 2: 12 yd onto the pit stairs. |

There is no fall damage below 14.5 yd, so the two marked drops are below the damage threshold. The run does not summon,
teleport or portal the party at the drop. It uses the chained-drop run code that ships with this release. Do not walk
ahead or follow the party down yourself while it fights the Scarshield camp. The camp comes before the first drop.

## The route

The plan is eight legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `highlord_omokk` | 107 | 24 | Entrance ramp, bridge fights, Highlord Omokk at seq 91, then the two drops. |
| 1 | `shadow_hunter_vosh'gajin` | 153 | 35 | Seven pit camps and the Scarshield camp, the wait for both 9260 patrols, the wall and shelf pulls, and Shadow Hunter Vosh'gajin at seq 152. |
| 2 | `war_master_voone` | 103 | 23 | The halls and ramp, the west and east packs, the north room, and War Master Voone at seq 102. |
| 3 | `mother_smolderweb` | 40 | 5 | The spider passages and Mother Smolderweb at seq 39. |
| 4 | `quartermaster_zigris` | 47 | 7 | The stairs, the wait for both 9583 patrols, the stair-top and upper pulls, and Quartermaster Zigris at seq 46. |
| 5 | `halycon` | 63 | 23 | The west packs, the Halycon adds stand and pull at seq 59-60, and Halycon at seq 62. |
| 6 | `gizrul` | 12 | 3 | Summoned Gizrul at seq 0, back to the west platform, the three at the east end of the plank, the exact hop over the plank bridge at seq 7, two before the ramp, and the two beside the north doorway. |
| 7 | `overlord_wyrmthalak` | 10 | 3 | The north room pack at seq 2, the west pack at seq 3, the east six at seq 6, round the floor hole, and Overlord Wyrmthalak at seq 9. |

Leg 0 holds the party at the bridge's ledge, hops to the west deck, then clears the lane patrol 9219 and Omokk's two
adds before his fight. It returns along the lane before the drops to the pit stairs.

The long legs are leg 1 (the pit and the wall) and leg 2 (the halls up to Voone). Leg 0's bridge fight is the one that
uses the ledge line; leg 6's plank bridge is the other.

## The bosses, in order

| Boss | Leg / step | Good to know |
| :--- | :---: | :--- |
| Highlord Omokk (9196) | 0 / 91 | The two adds 9198 and 9201 are pulled from the stand at seq 89; Omokk joins the fight. |
| Shadow Hunter Vosh'gajin (9236) | 1 / 152 | Her add 9240 joins her. |
| War Master Voone (9237) | 2 / 102 | Last boss of the hall route. |
| Mother Smolderweb (10596) | 3 / 39 | The big spider at the end of the short spider leg. |
| Quartermaster Zigris (9736) | 4 / 46 | The crowded staircase before him is the hardest pull of the lower halls. |
| Halycon (10220) | 5 / 62 | The pups around her are pulled first from a stand at seq 59-60; up to a dozen enemies can fight at once. |
| Gizrul the Slavener (10268) | 6 / 0 | Halycon summons him on death. Waits 30 s before searching and can waive him. |
| Overlord Wyrmthalak (9568) | 7 / 9 | Last boss. He throws the tank into the air; the tank can land one floor below. |

The plan carries no `ai_boss_tactic` rows for map 229; the tank picks each boss up and the party fights it with its
ordinary class AI. Automatic crowd control stays off in a five-man run by default.

## Hard spots

### Right at the start

The bots attack on sight before the run has begun. Stand your GameMaster on the first spot, bring the party and start
the run at once.

### The bridge at leg 0 seq 53-58

The party fights on the sag and the east deck with a ledge line held. The pull groups 19 and 18 are fought from stands;
the exact hop at seq 61 crosses the walk-map break to the west deck. Stay back from the edges and do not run ahead over
the bridge.

### The way down after Omokk

The party walks back over the clear lane and takes the two decks, the Scarshield camp at the stairs, and the two drops
described above. No player can follow a portal row, and the plan uses none.

### Patrols and long waits

The 9260 patrols at leg 1 seq 20 and the 9583 patrols at leg 4 seq 25 can take a while to both come round. The run waits
where it is. Do not pull them for the bots.

### The stairs near Zigris

A walking group and Zigris can join the same fight. This is the place where a wipe happens most easily.

### Halycon and the pups

Up to a dozen enemies can fight at once. The bots rest first and pull the pups before Halycon. If the party is low on
mana after the fight, the rest rows wait for it.

### The way to the last boss

After Gizrul the party goes back to the west platform and over the plank bridge to the east island. It meets three
enemies at the east end of the plank (no one crosses while they are shot), two before the ramp, and two beside the north
doorway. Then the north room pack, the west pack and the east six. Stay off the east island while the party fights the
three there: the Bloodaxe Summoner there pulls a player to himself.

### Overlord Wyrmthalak

He knocks the tank into the air and follows with Blast Wave. The tank can land one floor below and lose a lot of health.
The bots rest before this fight and fight from the north room; keep out of the doorway during the pack fights so his
adds do not join early.

## What you should not do

- Do not pull or attack anything yourself. The bots decide when to pull.
- Do not give the bots other orders while the run goes on. It can break the plan.
- Do not join the party yourself with a normal character.
- Do not walk down the drops ahead of the party.

## Settings

You do not need to change any setting. The standard settings of version 1.0 are enough. `AiPlayerbot.DungeonSelfClear`
must stay on (it is on as shipped), `TortoiseBots.Run.LedgeHold` is on as shipped, and the run uses the default
120-second rest cap.

## Known limits

- **One full run.** This is one clean run; a different party, a slower machine or an unlucky patrol can go worse.
- **Gizrul can be missing.** He is summoned by Halycon and has no spawn row. If the run says he was not found, he may
  already be dead; check `.tb run status <LeadBot>`, then resume. A skipped boss is not a kill.
- **Falls from walkways and balconies can happen.** The last fight can be close, and the tank may drop low on health.
- **Only the lower part of the spire is covered.** Upper Blackrock Spire has no plan yet.

## If the run stops

The run pauses when it cannot go on safely. A pause is not a wipe. `.tb run status <LeadBot>` tells you the step and
the reason.

- `.tb run resume <LeadBot>` tries the same step again. This is the first thing to do.
- `.tb run skip <LeadBot>` leaves the step out.
- `.tb run stop <LeadBot>` ends the run.

The [run leader](../dungeon-run-leader.md) page lists all commands.
