---
id: play-dungeons-uldaman
title: Uldaman Guide
category: play
summary: The proven Uldaman route for the run leader, with its fourteen legs, 63 pulls and the bosses' tactic rows, the level-47 full-run proof, its keys and its limits.
tags: [guide, dungeon, uldaman, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: uldaman
map: 70
dungeon: Uldaman
order: 2
reference_order: 25
level: 47
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 141 of 141 steps, 63 of 63 pulls, all nine bosses and the Archaedas hold, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The proven route, its fourteen legs, the bosses' rows and the level-47 proof's limits."
guide_blurb: "the fourteen legs, the 63 pulls and the bosses' tactic rows, proven at level 47"
reference_bosses: "Baelog (6906), Eric (6907), Olaf (6908), Revelosh (6910), Ironaya (7228), Obsidian Sentinel (7023), Ancient Stone Keeper (7206), Galgann Firehammer (7291), Grimlok (4854), Archaedas (2748, event hold)"
---

# Uldaman Guide

**PROOF:** passed once, on 23 December 2026, at level 47 on core 0.1.44: all 141 steps, all 63 pulls, every plan boss and
the Archaedas hold, with no deaths, no wipes, no pauses and no help, in 67 minutes.

Uldaman is a five-man instance on map 70. The `uldaman` plan is proven end to end: a full self-driven run on core
0.1.44 finished all 141 steps and all 63 pulls, killed every plan boss and finished the Archaedas hold, with 0 deaths,
0 wipes, 0 pauses and 0 helps, in 67 minutes.

- **Recommended level:** 47 for bot groups, with healing and mana potions. 44 is possible but risky at the Stone
  Keepers. The run on ForeverCore 0.1.44 was at 47; an earlier full run had a level-44 party on the older core.
- **Party:** one tank, one healer and three damage dealers, all host bots.
- **Plan:** `uldaman` (14 legs, 141 steps, 63 pulls).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- In the entrance side rooms, fight **Baelog**, **Eric** and **Olaf** if you're Horde. Loot the Gni'kiv Medallion there.
  Kill **Revelosh** and loot the Shaft of Tsol. Use the medallion to make the Staff of Prehistoria.
- Use the Staff on the keystone at the **door to the inner hall**. Wait for the seal to open and clear the packs.
  Fight **Ironaya** and stay out of her front if you aren't tanking.
- Cross the scorpion cave to **Obsidian Sentinel** and kill its Obsidian Shards first. Continue to **Ancient Stone Keeper**.
- Pull the forge packs back before **Galgann Firehammer**. Interrupt Flame Shock or Flame Lash and keep ranged fighters
  back for Fire Nova. Then take the tunnel to **Grimlok** and interrupt Chain Bolt or Lightning Bolt if you can.
- Split the last pack before the **door to the Keepers' altar** into two pulls. Open that door yourself and clear to the
  altar. Let the healer fill up before starting the ritual there. Kill all four Stone Keepers to open the
  **door to the descent**.
- Clear the Stone Steward in the lane, then the other packs down the ramp. Open the **door to Archaedas's altar** and
  start the ritual there. Your bots join each altar ritual after you start it, with ritual help on by default.
- Fight **Archaedas**. Kill Earthen Custodians before Earthen Guardians, then switch to the boss when the Vault Warders wake.
  Wait for the **door beyond Archaedas** to open.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

Bring the party into the instance near the first step (-236.500 54.900 -46.000). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start uldaman`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> uldaman
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan walks, pulls and fights, and it carries its
own object work: object 123329 yields the Gni'kiv Medallion (7740), the medallion is used into the Staff of
Prehistoria (7733), and the staff opens the door (124371) to the inner hall. Nothing there needs a player hand.

## The route

The plan is fourteen legs, and the run plays them in order. The run gathers the party, pulls the listed packs and
moves on when they are clear. It also uses items, opens doors and runs the altar events. The three Lost Dwarves
are Horde-only boss steps.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `baelog` | 16 | 10 | The entrance hall and its side rooms to the Lost Dwarves; the Gni'kiv Medallion (7740) is looted here. |
| 1 | `revelosh` | 7 | 2 | The side hall to Revelosh, the Shaft of Tsol (7741), and the medallion used into the Staff. |
| 2 | `keystone` | 9 | 5 | The Staff opens door 124371; the run waits for object 124372, then clears the hall beyond. |
| 3 | `ironaya` | 3 | 1 | One stealth pack, then Ironaya. |
| 4 | `scorpid_cave` | 5 | 3 | The scorpion cave. |
| 5 | `sentinel` | 14 | 6 | The long hall to the Obsidian Sentinel, with one straight-line hop over a navmesh gap. |
| 6 | `ancient_stone_keeper` | 20 | 10 | Ten packs across the cave to the Ancient Stone Keeper. |
| 7 | `galgann` | 14 | 6 | The forge hall to Galgann Firehammer. The scorpid pull starts farther back on the ramp, and group 4 is pulled from a stand. |
| 8 | `grimlok` | 15 | 7 | The tunnel to Grimlok. |
| 9 | `keepers_door` | 15 | 6 | Two separate pulls use the closer stand before door 124368 opens. |
| 10 | `keepers_altar` | 7 | 3 | Three packs to the altar, a full rest, then its ritual (object 130511). |
| 11 | `keepers` | 2 | — | The hold that fights the summoned Stone Keepers (4857) on the spot until instance data 1 reads three, then door 124367. |
| 12 | `descent` | 8 | 4 | Down the ramp: the lane Stone Steward, then three packs. |
| 13 | `archaedas` | 6 | — | Door 141869, the altar ritual (object 133234), the Archaedas hold (instance data 2) and door 124369. |

After a wipe, the final altar ritual waits for every living party member to get inside door 141869. After 30 seconds it pauses and lists who is missing.

Some packs are authored stand pulls: the party waits at a stand and the tank pulls the pack back to it, and
the tank is walked back to the stand once the pack is engaged. Four of the plan's pulls are marked as
stealthed packs.

## Bosses

Uldaman ships per-boss rows (18 tactic rows and 22 stand rows), so the boss steps do more than give the party
a target: they order interrupts, kill-first picks, a step behind and seats, and the party fights with its
ordinary class AI in between.

| Boss | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Lost Dwarves | 0 | Horde only. The run fights Baelog (6906), Eric (6907) and Olaf (6908) in order. | See below. |
| Revelosh (6910) | 1 | Healer and ranged seats at the spawn; no interrupt or avoid row. | Any cast is answered by the class AI alone. |
| Ironaya (7228) | 3 | A step-behind row answers her Arcing Smash (8374) front cone within 10 yd. | Keep the tank facing her; the melee step behind is what keeps them out of the cone. |
| Obsidian Sentinel (7023) | 5 | A kill-first row puts the Obsidian Shards (7209) it summons first; healer and ranged seats. | The level-44 run lost its tank and healer here (step 50) and carried on; a lower party dies. |
| Ancient Stone Keeper (7206) | 6 | Healer and ranged seats at the spawn; no interrupt or avoid row. | Its own casts are class-AI work only. |
| Galgann Firehammer (7291) | 7 | Interrupt rows on Flame Shock and Flame Lash. Healer and ranged seats. | See below. |
| Grimlok (4854) | 8 | Interrupt rows on Chain Bolt (8292) and Lightning Bolt (9532); healer, ranged and two melee seats. | Chain Bolt hits more than one member, so the interrupt is worth a manual order too. |
| Archaedas (2748) | 13 | The event hold fights on the spot until instance data 2 reads three. | See below. |

Keep healers and ranged players back for the instant Fire Nova. Heal melee players after it hits.

The Lost Dwarves' healer and ranged seats are at Baelog's and Olaf's spawns. Baelog is ranged and flees at 15 percent.
The plan gives no chase order for a fleeing dwarf.

At Archaedas the damage dealers focus Earthen Custodians (7309), then Earthen Guardians (7076). When the Vault Warders
wake, they switch to Archaedas. The healer and ranged bots have places east of the boss. The level-44 run ended the
event at 18 percent party health with all 16 event spawns down.

A waived boss gives no kill credit. `.tb run status <leader>` names it, so do not read the end
note as a kill.

## Proof

- **Proof run (2026-12-23, level 47, core 0.1.44):** 141 of 141 steps in 67 minutes, 63 of 63 pulls, every plan boss dead and the Archaedas hold done, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **The Stone Keepers empty the healer on the newer core.** The plan now rests the party to full before the ritual. With
  that, one level-47 run from step 121 to the end had no death; a level-44 run from step 98 had four deaths, and in two
  earlier tries at 44 the event cost the tank once and failed once. The run on ForeverCore 0.1.44 is the first full run with this change.
- **The level-44 run lost two members at step 50** (the Obsidian Sentinel): the tank and then the healer, with no wipe.
  The run carried on; a party below level 44 should expect more.
- **The lane Stone Steward alone was not exercised.** Leg 12's step 131 pulls the Stone Steward at its lane node
  before the next pack, but in the level-44 run it stayed 51 yd away and 13 yd below the lane, outside the pull's 20-yd
  band, and joined the next pack instead. The step is in the plan and was not what the fight proved.
- **One pause in the level-44 run:** before a direct step (step 42) the party did not gather within 30 s and the run paused; one
  `.tb run resume` regrouped it and the run finished. A pause is not a wipe.
- **Automatic crowd control was off in the level-44 run** (`AiPlayerbot.DungeonRunAutoCc = 0`). The run placed no
  automatic mark; the plan's crowd-control lists were not used.
- **The stand search before a pull is not in this build.** `AiPlayerbot.DungeonRunStandPullPreCc` has no effect here, so
  its value in that run (`0`) changes nothing; the plan's own authored stand pulls are the only ones that happen.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk that
  is re-sent without motion and pauses a partial route as `stall:partial`.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, or move
  past the step with `.tb run skip <leader>`. `.tb run resume` retries the step.

## The keys of the level-44 run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | The setting has no effect in this build. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On: names a walk re-sent without motion and pauses a partial route as `stall:partial`. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the
whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
