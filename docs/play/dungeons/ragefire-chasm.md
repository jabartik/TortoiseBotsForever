---
id: play-dungeons-ragefire-chasm
title: "Ragefire Chasm Guide"
category: play
summary: "The Ragefire Chasm route for the run leader on map 389, with its level-16 party, nine legs, 78 steps, 50 pulls, four boss steps, the run keys, the weak spots and the run."
tags: [guide, dungeon, ragefire-chasm, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: ragefire_chasm
map: 389
dungeon: "Ragefire Chasm"
order: 19
reference_order: 1
level: 16
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 78 of 78 steps, 50 of 50 pulls, all four bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, nine legs, 50 pulls, 4 boss steps, the run keys, the weak spots and the level-16 run."
guide_blurb: "the nine legs, 50 pulls and 4 boss steps, run to the end at level 16"
---

# Ragefire Chasm Guide

**PROOF:** passed once, on 23 December 2026, at level 16 on core 0.1.44: all 78 steps, all 50 pulls and all four bosses,
with no deaths, no wipes, no pauses and no help, in 31 minutes.

Ragefire Chasm is the Orgrimmar starter dungeon on map 389. The bot dungeon finder offers it to Horde players at
levels 13-18. The `ragefire_chasm` plan has been run end to end at levels 16 and 17.

- **Recommended level:** 16 (the level of the run on ForeverCore 0.1.44; the earlier run was at 17).
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GameMaster commander. The run used a protection warrior, a priest, a mage, a rogue and a hunter.
- **Plan:** `ragefire_chasm` (9 legs, 78 steps, 50 pulls, 4 boss steps).
- **Time:** about 31 min in the run on ForeverCore 0.1.44 (33.8 min in the earlier run).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Follow the tunnels to **Oggleflint** in the trogg cave. Stay out of his front if you aren't tanking. Take any Ragefire
  Shamans already in the fight first, then the Ragefire Troggs.
- Clear the packs through the molten cave. Let the healer drink before you pull **Taragaman the Hungerer**.
- Fight **Jergosh the Invoker**, then **Bazzalan**. Interrupt Jergosh's Immolate if you can. Kill any Cultists already
  in either fight first.
- Lead the party from pack to pack. The bots won't follow this route on their own.

See [Dead bots](../dungeons-and-raids.md#dead-bots) after a death or wipe.

## Before you start

A player who leads the party can start the run too: bring the party into the instance and type `.bot run start ragefire_chasm`. The party needs a bot that can tank. GameMasters can also start the plan. `<LeadBot>` is the party's leader bot (the tank); `<Commander>` is your
GameMaster character, which gives the run its orders. Bring the party into the instance, wait for it to land, bind
it, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> ragefire_chasm
```

The plan's first step stands at 0.800 -8.230 -15.530. It needs no key and no player hand.

- Keep 12 free slots for ordinary loot per bot. The run clears spare junk first and refuses if that still leaves too few.

**Run keys.** The run of 9 December set these in `aiplayerbot.conf`. Keys not listed stay at their shipped values.

| Key | Value on 9 December | Shipped default | Note |
| :--- | :---: | :---: | :--- |
| `AiPlayerbot.DungeonSelfClear` | `1` | `1` | Must stay on. |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | unset (off in a five-man run) | Every recorded run used `0`; nothing to set. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | `1` | Shipped at this value since 1.0. It only acts once a walk has stalled and names the reason. |
| `AiPlayerbot.DungeonRunMaxMinutes` | not changed | `720` | The run took 33.8 min, inside the shipped cap. |

`AiPlayerbot.DungeonRunAutoCc` needs no line: a five-man run goes without automatic crowd control, as every recorded run did. Keep `AiPlayerbot.DungeonSelfClear` on.

## The route

The plan is nine legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `tunnel` | 6 | 5 | 5 pulls. |
| 1 | `tunnel_end` | 4 | 2 | 2 pulls. |
| 2 | `trogg_cave` | 10 | 7 | 7 pulls. |
| 3 | `oggleflint` | 4 | 1 | 1 pull, boss step Oggleflint (11517) at seq 3. |
| 4 | `trogg_west` | 17 | 6 | 6 pulls. |
| 5 | `molten_cave` | 9 | 8 | 8 pulls. |
| 6 | `taragaman` | 7 | 5 | 5 pulls, boss step Taragaman the Hungerer (11520) at seq 6. |
| 7 | `jergosh` | 10 | 8 | 8 pulls, boss step Jergosh the Invoker (11518) at seq 9. |
| 8 | `bazzalan` | 11 | 8 | 8 pulls, boss step Bazzalan (11519) at seq 10. |

## The bosses

The plan carries four boss steps. The shipped boss-tactic SQL carries rows for Oggleflint, Jergosh the Invoker and Bazzalan (not for Taragaman the Hungerer). 

| Boss | Leg / step | What the group does |
| :--- | :---: | :--- |
| Oggleflint (11517) | 3 / 3 | Boss step in the trogg cave after one pull. |
| Taragaman the Hungerer (11520) | 6 / 6 | Boss step after the molten cave pulls. |
| Jergosh the Invoker (11518) | 7 / 9 | Boss step after eight pulls. |
| Bazzalan (11519) | 8 / 10 | Last boss step; the plan ends here. |

The plan's own target lists are in its data rows; automatic crowd control stays off with the recommended setting.

## Known weak spots

- **Hold events are normal.** The run of 9 December logged 12 hold events (a pack beside the route in which one unit never joined the fight, so the run waited 60 s). They resolved by themselves and are not pauses.
- **The mage's own crowd control runs.** The run of 9 December logged 10 crowd-control events (Polymorph and Moon) from the mage bot; automatic run crowd control stayed off.
- **An earlier run lost the healer once.** The previous run on the same build had one death at the Trogg pack (11318) at step 14; the run of 9 December had none.

## Proof

- **Proof run (2026-12-23, level 16, core 0.1.44):** 78 of 78 steps in 31 minutes, 50 of 50 pulls, all four bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.
- **Earlier run (2026-12-09, level 17):** the plan ended at step 78 of 78 in 33.8 minutes with all four bosses dead, 0 deaths, 0 wipes, 0 pauses and 0 helps.

## Known limits

- **Few runs.** Each full run is one party on one build; a different party or a slower machine can meet the weak spots above.
- **Automatic crowd control was off in the run.** Leave `AiPlayerbot.DungeonRunAutoCc` unset; the run then places no automatic mark.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends the run. A pause is not a wipe.

See the [run leader](../dungeon-run-leader.md) for the whole command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
