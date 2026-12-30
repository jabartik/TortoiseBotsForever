---
id: play-dungeons-the-deadmines
title: "The Deadmines Guide"
category: play
summary: "The Deadmines route for the run leader on map 36, with its level-22 party, 15 legs, 184 steps, 122 pulls, six boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, the-deadmines, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: deadmines
map: 36
dungeon: "The Deadmines"
order: 21
reference_order: 3
level: 22
proof: "full run"
proof_date: "2026-12-24"
proof_note: "passed once on core 0.1.44: 184 of 184 steps, 122 of 122 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, 15 legs, 122 pulls, 6 boss steps, the run keys, the weak spots and the level-22 run."
guide_blurb: "the 15 legs, 122 pulls and 6 boss steps, run to the end at level 22"
---

# The Deadmines Guide

**PROOF:** passed once, on 24 December 2026, at level 22 on core 0.1.44: all 184 steps, all 122 pulls and all six bosses,
with no deaths, no wipes, no pauses and no help, in 46.9 minutes.

The Deadmines is the Westfall dungeon on map 36. The bot dungeon finder offers it to both factions at levels 17-26.
The `deadmines` plan has been run end to end at level 22 with its doors, the gunpowder and the cannon.

- **Recommended level:** 22 (the level of the run).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `deadmines` (15 legs, 184 steps, 122 pulls, 6 boss steps).
- **Time:** about 47 min in the run on ForeverCore 0.1.44 (57.9 min in the older run).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Kill **Rhahk'Zor** and wait for the **Factory Door** to open. Click the **Heavy Door in the factory** on the way to
  **Sneed's Shredder**.
- Interrupt the Shredder's Terrify and Sneed's Disarm if you can. Kill Sneed when he jumps out. Click the **Mast Room Door**
  if it is still shut, then click the **Heavy Door beyond the mast room** on the way to the foundry.
- Fight **Gilnid** and interrupt Molten Metal if you can. Use the **Foundry Door** after he dies. If either the Mast Room
  Door or Foundry Door shuts behind you, its lever is just past it on the far side.
- Loot the Defias Gunpowder near the cannon yourself. Kill the Defias Overseer that comes when you take it. Let the healer
  drink, then fire the Defias Cannon with the powder to open the **Iron Clad Door**. The bots won't fire it on their own.
  When you lead the party, bots leave the gunpowder in the crate unless you order them to loot it.
- At the dock, fight **Mr. Smite**. Keep the healer and ranged fighters back before his Stomp at 66% and 33% health.
- Climb the ship to **Captain Greenskin**, then **Edwin VanCleef**. Interrupt Greenskin's Poisoned Harpoon if you can.
  Kill the Defias Blackguards first when VanCleef calls them at half health.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start deadmines`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> deadmines
```

The plan's first step stands at -17.300 -383.700 62.400. It needs no key and no player hand.

- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Proof value | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 46.9 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is 15 legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `mine_a` | 15 | 14 | 14 pulls. |
| 1 | `rhahk_zor` | 13 | 10 | 10 pulls, boss step Rhahk'Zor (644) at seq 11. |
| 2 | `factory` | 24 | 15 | 15 pulls. |
| 3 | `sneed` | 12 | 7 | 7 pulls, boss step Sneed's Shredder (642) at seq 8. |
| 4 | `west_area` | 18 | 14 | 14 pulls. |
| 5 | `hall` | 2 | 1 | 1 pull. |
| 6 | `gilnid` | 23 | 11 | 11 pulls, boss step Gilnid (1763) at seq 20. |
| 7 | `cannon_a` | 8 | 7 | 7 pulls. |
| 8 | `cannon` | 15 | 9 | 9 pulls. |
| 9 | `dock` | 11 | 10 | 10 pulls. |
| 10 | `mr_smite` | 14 | 7 | 7 pulls, boss step Mr. Smite (646) at seq 13. |
| 11 | `deck_a` | 3 | 2 | 2 pulls. |
| 12 | `deck_b` | 15 | 8 | 8 pulls. |
| 13 | `captain_greenskin` | 8 | 6 | 6 pulls, boss step Captain Greenskin (647) at seq 7. |
| 14 | `edwin_vancleef` | 3 | 1 | 1 pull, boss step Edwin VanCleef (639) at seq 2. |

## The bosses

The plan carries six boss steps. Cookie has no boss step. The dungeon has tactics or standing positions for Rhahk'Zor (standing positions),
Sneed's Shredder (interrupt Terrify), Sneed (interrupt Disarm), Gilnid (interrupt Molten Metal), Mr. Smite (standing
positions), Captain Greenskin (interrupt Poisoned Harpoon), Edwin VanCleef (kill Defias Blackguards first) and
Cookie (interrupt Cookie's Cooking).

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Rhahk'Zor (644) | 1 / 11 | Boss step with add 1725; his death opens the Factory Door (the plan waits up to 60 s for the object). |
| Sneed's Shredder (642) | 3 / 8 | Ejects Sneed. The run waits up to 90 s for the fight, then opens the Mast Room Door. |
| Gilnid (1763) | 6 / 20 | Boss step with add 1731; his death opens the Foundry Door. |
| Mr. Smite (646) | 10 / 13 | Keep healers and ranged players back before the instant Stomp at 66% and 33% health. |
| Captain Greenskin (647) | 13 / 7 | Boss step with add 657. |
| Edwin VanCleef (639) | 14 / 2 | Last boss step; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **The plan handles its own doors.** It waits for the Factory Door (13965) and clicks and waits for the
  Heavy Doors (17153 and 17154), Mast Room Door (16400) and Foundry Door (16399). A door that does not open pauses
  the run at its step.
- **Gunpowder and cannon.** Leg 8 loots the Defias Gunpowder (item 5397), waits up to 90 s until no hostile is left (the loot summons a pirate group), then uses the cannon (object 16398) and waits for the iron door (16397).
- **Deaths in an older run.** In the run of 8 December the tank died at step 29 (a Defias Miner), the tank and the healer at step 91 on the way to Gilnid (goblin craftsman and engineer), and the mage, tank and healer at step 173 before Captain Greenskin (a Squallshaper and Defias Pirates). The run revived the party and went on. The proof run of 24 December had no deaths; its lowest party health at the end of a fight was 67%, at step 145.

## Proof

- **Proof run (2026-12-24, level 22):** 184 of 184 steps in 46.9 minutes, 122 of 122 pulls, all six bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps. The healer and the damage dealers with mana drank mana potions during the run.
- **The stand before step 167** moved off the lip of the ship's stair for this run. An earlier try with the old stand stopped at step 168.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
