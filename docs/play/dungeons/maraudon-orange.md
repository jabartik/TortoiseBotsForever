---
id: play-dungeons-maraudon-orange
title: Maraudon Orange Guide
category: play
summary: The proven Maraudon orange-side route for the run leader, with its seven legs, 139 pulls, six bosses, the level-52 full-run proof, its keys, its known gaps and its limits.
tags: [guide, dungeon, maraudon-orange, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: maraudon_orange
map: 349
dungeon: Maraudon (orange side)
order: 9
reference_order: 14
level: 52
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 869 of 869 steps, 139 of 139 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps; Rotgrip and the lake-floor hydras left alone"
players_blurb: "The proven route, its seven legs, 139 pulls, six bosses, the sludge pull's known gap and the level-52 proof's limits."
guide_blurb: "the seven legs, 139 pulls and six bosses, proven at level 52"
---

# Maraudon Orange Guide

**PROOF:** passed once, on 23 December 2026, at level 52 on core 0.1.44: all 869 steps, all 139 pulls and all six bosses,
with no deaths, no wipes, no pauses and no help, in 174 minutes. Rotgrip and the two lake-floor Thessala Hydras were left alone.

Maraudon orange is the orange-side wing of map 349. The `maraudon_orange` plan is proven end to end: a full
self-driven run on core 0.1.44 finished all 869 steps and all 139 pulls, killed Noxxion, Razorlash, Celebras the Cursed,
Landslide, Tinkerer Gizlock and Princess Theradras, with 0 deaths, 0 wipes, 0 pauses and 0 helps, in 174 minutes. The
tank never died. Rotgrip and the two lake-floor Thessala Hydras are left alone, not killed.

- **Recommended level:** 52 (bot dungeon finder range 42-52). The proof ran a level-52 party.
- **Party:** one tank, one healer and three damage dealers, all host bots. The run of 14 December had a protection warrior tank
  with a holy priest, a frost mage, an assassination rogue and a beast-mastery hunter.
- **Plan:** `maraudon_orange` (7 legs, 869 steps, 139 pulls).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- At the entrance, pull the Creeping Sludge pairs separately and take the dry path west of the pool. Fight Noxxion
  from the dry ground south of the pool. Watch for Toxic Volley and kill his spawns when he disappears.
- Pull the vine room one pack at a time from the edge. Let the healer drink before Razorlash and watch the tank's health.
- Let patrols pass before pulling the next pack in the vine and slime caves. At the ramp, pull the sludges together
  and keep the tank in the healer's sight. Fight Celebras the Cursed and deal with the creatures that join him.
- Go back the way you came and take the path down to Landslide. Watch for his knockback and the shardling he summons.
  Follow the shore to Tinkerer Gizlock. Stay out of his gun's cone if you aren't tanking.
- Stay on dry ground and climb to Princess Theradras. Clear the upper chamber and give her room when Dust Field
  starts. Lead the way yourself. The bots won't take the route on their own.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

Bring the party into the instance near the first step (1062.710 -424.148 -31.573). A player who leads the party can start the run too: bring the party into the instance and type `.bot run start maraudon_orange`. The party needs a bot that can tank. GameMasters can bind the party to its tank first, then start the plan:

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> maraudon_orange
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). The plan needs no key, door or player hand: it walks, pulls,
loots nothing, rests, waits for patrolling packs and runs every boss step itself.

## The route

The plan is seven legs, and the run plays them in order. Steps and pulls are the plan's own rows.

| Leg | Name | Steps | Pulls | What it covers |
| :---: | :--- | ---: | ---: | :--- |
| 0 | `noxxion` | 60 | 26 | The orange-side entrance, the pool and vine packs, the Creeping Sludge pairs, the dryad-pair and Spewed Larva waits, the dry stand south of the pool and Noxxion. |
| 1 | `razorlash` | 26 | 8 | The room before Razorlash cleared from its edge one pack at a time, the sisters wait, the north packs and Razorlash. |
| 2 | `celebras_the_cursed` | 362 | 56 | The corridor, junction, ledge and south and north vine and slime caves with their patrol waits, the Creeping Sludge pull at step 286, the approach packs and Celebras the Cursed. |
| 3 | `landslide` | 157 | 18 | The retrace of the cleared route and the packs along the way down to Landslide. |
| 4 | `tinkerer_gizlock` | 184 | 18 | The packs through the cavern and along the lake shore (the two lake-floor Thessala Hydras are left alone), then Tinkerer Gizlock. |
| 5 | `rotgrip` | 69 | 5 | Five packs and the walk to the dry upper floor on the way to Princess Theradras' chamber; Rotgrip and the lake-floor hydras are left alone, so the leg has no boss step. |
| 6 | `princess_theradras` | 11 | 8 | The eight packs around the upper chamber and Princess Theradras. |

Leg 0 carries the entrance and the first sludge pulls: the two Creeping Sludge pairs are stand pulls, and the walk
goes round the seven-elite sludge groups on a dry western path. Leg 1 clears the constrictor-vine room from its edge
one pack at a time. Leg 2 is the longest leg by far: it crosses the vine and slime caverns, waits out the slime-pair,
sisters and group-patrol laps, and pulls the four Creeping Sludges at step 286 before the approach to Celebras. Leg 3
walks back over the cleared route to Landslide. Leg 4 fights across the central cavern and along the lake shore to
Tinkerer Gizlock; it never walks onto the lake floor. Leg 5 takes the dry upper floor to the last leg, and leg 6 is
the upper chamber and Princess Theradras.

## Bosses and the events

Six boss steps ship; all six were killed. There are no per-boss tactic rows for map 349: a boss step gives the party
its target, and the fight is the party's ordinary class AI. The plan's `kill_first` list does act: damage dealers
switch to the listed unit when it joins a pull.

| Encounter | Leg | What the bots do | What to watch |
| :--- | :---: | :--- | :--- |
| Noxxion (13282) | 0 | Pulled as a boss step after 26 pulls. The tank holds him and the party fights with class AI. | Toxic Volley (21687) is a poison damage over time, and Uppercut (22916) hits the tank. Every cycle he turns friendly and invisible, spawns five Noxxion Spawns (13456) and returns after 15 seconds; the spawns are ordinary class-AI targets. |
| Razorlash (12258) | 1 | Pulled as a boss step at the end of the vine room. | Thrash (3391), Puncture (15976) and Cleave (15584) all land on the tank; watch the healer's mana and the tank's health. |
| Celebras the Cursed (12225) | 2 | Pulled as a boss step after the long approach. Three Corrupt Forces of Nature (13743) are linked to him and join the fight, and he summons more. | Wrath (21807) and Entangling Roots (12747) are kickable class AI casts; the adds are what make the fight long. |
| Landslide (12203) | 3 | Pulled as a boss step after the retrace and its packs. | Knock Away (18670) knocks the tank back and Trample (5568) hits the party. Below 50 percent health he roots and stuns himself every 60 seconds and summons a Theradrim Shardling (11783), which cannot be kicked. |
| Tinkerer Gizlock (13601) | 4 | Pulled as a boss step at the end of the cavern route. | Flash Bomb (29419) fears around its impact, Goblin Dragon Gun (21833) is a cone and Bomb (9143) hits a random member; keep the party from bunching in front of him. |
| Rotgrip (13596) | 5 | Not fought. He never leaves the water: his spawn and waypoint path lie 3-10 yd under the lake surface (z -196.5), and no walkable path avoids the liquid. The plan has no boss step for him. | Nothing: the boss is left alone, not killed. |
| Princess Theradras (12201) | 6 | Pulled as a boss step after the eight upper-chamber packs. | Dust Field (21909) roots her and pulses damage and a knockback within 20 yards, Boulder (21832) knocks down a random member, Repulsive Gaze (21869) fears the area and Thrash (3391) adds attacks on the tank. On death she summons 12238, who is not fought. |

A waived boss gives no kill credit. `.tb run status <leader>` names a waived boss, so do not read the
end note as a kill. The proof run killed all six boss steps.

## Known gaps

- **The Creeping Sludge pull at step 286 is CLEARED but not CLEAN.** Step 286 (leg 2) is the four Creeping Sludges
  (12222) of formation 20054587. They are pulled plain from the waiting point at the ramp crest, which keeps the fight
  on the cave floor where the party keeps sight of the tank; the earlier stand pull held on the crest, let the stand
  go at about 49 percent tank health and sent the tank down the ramp out of the healer's sight, which wiped earlier
  level-50 runs. The level-52 run of 14 December cleared the pull, but the healer and the hunter died there, and the run revived
  them and went on by itself with no pause and no wipe. A step that had deaths in earlier runs is why that run is
  CLEARED and not CLEAN. **The run of 14 December had no crowd control on the dryad pair** (see Known limits).
- **Rotgrip and the two lake-floor Thessala Hydras are left alone.** Rotgrip's spawn and path are under the surface,
  and the two hydras (12207) stand 10-12 yd below it; the walk onto the lake floor is refused as unreachable liquid.
  No gate, door or key needs them, so the plan stays on the shore and climbs to Princess Theradras on the dry upper
  floor instead.

## Rows for core 0.1.44

Run steps 504 to 508 no longer wait for a patrol that stands still. The full run of 23 December played these rows.

## Known limits

- **Two deaths, no wipe, on 14 December.** The run lost the healer and the hunter at step 286; the run revived them and carried on.
  The tank stayed alive for the whole run. 0 wipes, 0 pauses, 0 helps, 0 ASSERT.
- **No boss tactic rows for this map.** Interrupts, add control, dispels and movement come from the general class AI.
  No boss step carries a per-boss order from the boss-tactics tables.
- **The kill-first list is the plan's own.** It runs in this order: entry 12217, then the Barbed Lasher (12219),
  then the Creeping Sludge (12222). It orders the focus inside a fight; it does not make a pack hit the party at once.
- **No crowd control on the dryad pair.** The plan's `cc_priority` names the Celebrian Dryad (11793) and the Sister of
  Celebrian (11794), but automatic crowd control was off in the run of 14 December (`AiPlayerbot.DungeonRunAutoCc = 0`, as a five-man run is without a line) and the plan has no crowd-control role row for either of them. The run code does not add one yet, so until
  that run-code fix lands the pair is fought with no crowd control.
- **The stand-before-pull search setting has no effect** (`AiPlayerbot.DungeonRunStandPullPreCc`). The approach row of a
  stand pull walks to the plan's point. The recorded run left it at `0`.
- **A stalled walk is named, not hidden.** With `AiPlayerbot.DungeonRunStallGuards = 1` the run names a walk re-sent
  without motion and pauses a partial route as `stall:partial`. That run had none.
- **The sight pull was on in the run of 14 December** (`AiPlayerbot.DungeonRunLosPull = 1`, the default since 1.0): when a pack's
  ranged units stand and shoot, the party steps out of their sight and holds until they come in.
- **The run of 14 December set its own time cap** (`AiPlayerbot.DungeonRunMaxMinutes = 280`); the default is `720` since 1.0,
  so there is nothing to raise.
  The run took about 187 minutes, so the default would also have fit.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out and `.tb run stop <leader>` ends
  the run. A pause is not a wipe: that run had none.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 52 | 869 of 869 steps in 174 minutes, 139 of 139 pulls, all six bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. Rotgrip and the two lake-floor hydras left alone. |
| Full run, 2026-12-14 | level 52 | CLEARED: plan done end to end: 869 of 869 steps, 139 of 139 pulls, Noxxion (13282), Razorlash (12258), Celebras the Cursed (12225), Landslide (12203), Tinkerer Gizlock (13601) and Princess Theradras (12201) dead, 0 wipes, 0 pauses, 0 helps, 0 ASSERT, 2 member deaths (the healer and the hunter at the Creeping Sludge pull, step 286), the tank alive throughout, 11205 seconds (about 3 hours 7 minutes). Not CLEAN: the two deaths at step 286. |

## The keys of the 14 December run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: the run places no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | This setting has no effect. The approach row walks to the plan's point. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunLosPull` | `1` | On (the default since 1.0): a pack's ranged units that stand and shoot are pulled by stepping the party out of their sight. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `280` | That run's time cap; it took about 187 minutes. The default is `720` since 1.0, so there is nothing to set. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
