---
id: play-dungeons-the-shapers-terrace
title: The Shaper's Terrace Guide
category: play
summary: "The Shaper's Terrace route for the run leader on map 3001, with its level-60 party, six legs, 172 pulls, six boss steps (seven boss rows), the tar-pit dry points, the run's config keys, the full run and its three stops."
tags: [guide, dungeon, shapers-terrace, run-leader, route, bosses]
relates_to:
  - play-dungeon-reference
  - play-dungeons-and-raids
  - play-dungeon-run-leader
  - play-known-limitations
plan: the_shapers_terrace
map: 3001
dungeon: The Shaper's Terrace
reference_name: The Shaper's Terrace
order: 16
reference_order: 13
level: 60
proof: "full run"
proof_date: "2026-12-23"
proof_note: "passed once on core 0.1.44: 197 of 197 steps, 172 of 172 pulls, all six bosses, 0 deaths, 0 wipes, 0 pauses, 0 helps"
players_blurb: "The route, six legs, 172 pulls and six boss steps at level 60, the tar-pit dry points, the run keys and the run's three stops."
guide_blurb: "the six legs, 172 pulls and six boss steps, run to the end at level 60"
---

# The Shaper's Terrace Guide

**PROOF:** the earlier route passed on 23 December 2026 at level 60 on core 0.1.44 across 197 steps, 172 pulls and six bosses,
with no deaths, no wipes, no pauses and no help, in 155 minutes.

The Shaper's Terrace is a Forever-only five-man on map 3001, run at the level-60 cap (its bosses are level 61-62).
The `the_shapers_terrace` plan has been run end to end: a full self-driven run on core 0.1.44 finished all 197 steps
and all 172 pulls, killed all six plan bosses, and ended with 0 deaths, 0 wipes, 0 pauses and 0 helps, in 155 minutes.

- **Recommended level:** 60. The full run and the segment both ran a level-60 party, trained, specced and geared for 60.
- **Party:** one tank, one healer and three damage dealers, all host bots, plus a GM commander. The run of 19 December had a
  protection warrior tank, a holy priest, a frost mage, an assassination rogue and a beast-mastery hunter.
- **Plan:** `the_shapers_terrace` (6 legs, 204 steps, 172 pulls, 6 boss steps, 341 unit rows).

## If you lead yourself

- Gather your four bots within 40 yards of the entrance portal. Wait until everyone is out of combat before you go in.
- Lead the drop into the landing pool and wait for the bots to swim out with you. Clear the packs to Tor'Rel and
  Izha'Rel. They fight together. Watch for Berserk and Frost Shock.
- Take the dry ground around the tar pools. Clear the packs at the end of the dry path before pulling farther in.
  Let the healer drink on dry ground before Venomridge and watch for Poison Bolt Volley.
- Fight Thunderhoof and step out of Lightning Cloud. Be ready for the gorillas that join King Op. At Direhorn
  Matriarch, give Tail Lash room and watch for her charge.
- Fight Nanaya. Watch for Blizzard and Blast Wave as she draws power from the crystals. Lead the party yourself
  through the pools and along the dry paths. The bots won't pick the route for you.

See [what happens after a death or wipe](../dungeons-and-raids.md#dead-bots).

## Before you start

A player who leads the party can start the run too: once the party is inside, type `.bot run start the_shapers_terrace`. The party needs a bot that can tank. GameMasters can also start the plan. The plan has 172 pulls, 6 boss steps and 26 moves, with no door, key or item
rows. Bring the party into the instance before starting the run.

1. **Enter the instance.** The instance table lists a server-side entrance for map 3001 and no client one, so a GM
   teleports the party to the ledge above the landing pool (-5914.0 -977.2 z 64.9), just above the first step at z 63.38:
   `.tb tele party <LeadBot> 3001 -5914.0 -977.2 64.9`. Teleport the commander too, and check it is in the same instance
   as the party (`.tb instance <LeadBot> info` should show one instance, map 3001, difficulty 1).
2. **Ready the party.** Level 60, trained, specced, geared (`gearup 60`), full health and mana, out of combat. Give a
   hunter a bow and ammunition (the run of 19 December used 3200 arrows in a quiver), and give mana users water.
3. **Free bag slots.** The run clears spare junk first. If a bot still has fewer than 12 slots for ordinary loot,
   it refuses and names the bot.
4. **Bind and start:**

```text
.tb master party <LeadBot> <Commander>
.tb run start <LeadBot> the_shapers_terrace
```

`AiPlayerbot.DungeonSelfClear` must be on (default `1`). Step 0 leads to the entrance ledge, step 1 goes to the landing
pool and step 2 leaves the pool with swimming enabled.
Keep the commander's own engine off during the run: in both proof runs it wandered away from the party onto the high
ground, and in the segment it pulled packs of its own.

## The route

The plan is six legs, one per boss, and the run plays them in order. Steps, pulls and unit rows are the plan's own.

| Leg | Name | Steps | Pulls | Unit rows | What it covers |
| :---: | :--- | ---: | ---: | ---: | :--- |
| 0 | `torrel_and_izharel` | 78 | 74 | 157 | The ledge drop, the landing pool, 74 pulls, then Tor'Rel with Izha'Rel (boss step at seq 77, -5628.3 -1223.8 33.8). |
| 1 | `venomridge` | 37 | 21 | 48 | Dry walks between Tar Crawlers, then Venomridge (seq 36, -5908.8 -1192.2 6.8). |
| 2 | `thunderhoof` | 30 | 24 | 38 | Two dry approaches to Tar Crawlers, then Thunderhoof (seq 29, -5952.4 -1463.5 8.6). |
| 3 | `king_op` | 31 | 29 | 62 | 29 pulls, then King Op with his gorillas (seq 30, -6107.1 -1971.4 43.6). |
| 4 | `direhorn_matriarch` | 5 | 3 | 5 | A short leg: three pulls, then the Direhorn Matriarch (seq 4, -5862.1 -1739.6 13.2). |
| 5 | `nanaya` | 23 | 21 | 31 | 21 pulls, then Nanaya (seq 22, -5854.2 -1587.5 37.3). |

The plan uses only `move`, `pull` and `boss` rows. The row that leaves the landing pool carries the swim flag.

### Entrance descent

A stalled follower within six yards of the lead's recent descent can retrace it in a party of bots alone.
- The recorded way continues through wading and swimming at the surface in harmless water up to three yards deep.
- A follower can reach a shallow-water point where the lead rested or moved on, then resumes ordinary follow or swim follow.
- Deep water, dives and harmful liquids break the walking route.

Two added walking points were withdrawn after the second point stalled the entire party above the pool.
The 28 December trace of the original route sampled positions every half second.

- The tank descended through `(-5903.8, -992.5, 35.8)` at 7 s to the pool at `(-5894.6, -1006.3, 10.8)` at 11.5 s.
- The rogue followed a parallel line through `(-5903.2, -986.6, 45.9)` at 19 s to `(-5892.5, -1006.1, 10.8)` at 25 s.
- The priest stopped at `(-5905.2, -989.9, 34.1)` from 20.5 to 37 s, then reached `(-5898.8, -998.8, 12.0)` at 41 s
  and followed the party out of the pool.
- The mage and hunter tried to follow, then stopped at `(-5905.4, -985.4, 49.3)` at 14 s and
  `(-5904.5, -987.0, 46.3)` at 16 s.
  Follow attempts failed, including attempts to catch up to the tank near the pool. The run paused at the first pull
  and later brought the two bots from 93 and 91 yards away.

The tank and rogue kept descending after the trace stopped marking them as moving at 7.5 s and 19.5 s. The trace
records no fall flag, fall refusal, movement hold or water depth. Both stopped bots were more than 35 yards above the
tank's pool landing. Direct run drops allow 14 yards, and automatic ledge recovery allows 8.
Live verification needs ten bot-led runs through steps 0 to 4, with every stalled follower starting recovery within eight seconds
and reaching the pool within twenty seconds without being brought.

## The bosses

The instance script lists 12 boss entries. The plan fights seven in six boss steps because it pulls Izha'Rel with Tor'Rel.
The other five (Titanosaur, which has a spawn but no boss step, and
the event-spawned Cinder, Snowtalon, Bolt and Vitrix) are not fought. Map 3001 has no `ai_boss_tactic` rows: the tank
picks each boss up and the party fights with its ordinary class AI.

| Encounter | Leg / step | What to watch |
| :--- | :---: | :--- |
| Tor'Rel (261811) with Izha'Rel (253218) | 0 / seq 77 | Pulled together. Tor'Rel claws the tank with Fiery Talons and goes Berserk 19.4 s in; Izha'Rel casts Chilled at a non-tank and Frost Shock at the party (Chilled's timing is inferred). |
| Venomridge (261813) | 1 / seq 36 | Poison Bolt Volley around him and Tendon Rip on the tank; timers from the 1 Dec 2026 live capture. |
| Thunderhoof (261812) | 2 / seq 29 | Thunderclap, Shock and Chain Lightning at the party. Lightning Cloud at a player. |
| King Op (261993) | 3 / seq 30 | Shock at the party; the gorillas around him (262299, 262300, 262301) join the fight. Timers are inferred. |
| Direhorn Matriarch (262127) | 4 / seq 4 | Puncture on the tank, Tail Lash (stun around her) and Trihorn Charge at someone else; timers from the 1 Dec 2026 live capture. |
| Nanaya (261809) | 5 / seq 22 | Roots herself every 17 s from 18 s and energizes from the next crystal (blue, red, green, yellow), then casts that crystal's ability (Blizzard, Blast Wave, an aura, Chain Lightning) 6 s later, plus Powerful Slam and Sonic Screech. Green and yellow timers are inferred. |

A waived boss gives no kill credit. `.tb run status <leader>` names it. The run of 19 December killed Tor'Rel
(dead by step 82) and, in its last segment, Nanaya, Thunderhoof, Venomridge, King Op and the Direhorn Matriarch, with 0
deaths.

## The tar-pit dry points

Leg 1 crosses a tar pool whose computed approach points lie in liquid; a move there is refused (`unreachable: the lead
bot's way to that point crosses or ends in liquid`). Live runs on 2026-12-19 and 2026-12-20 paused at leg 1 seq 5, 9, 11,
95 and 96 for this, and the plan now carries the dry points the party walked instead:

- `2026_12_19_00_..._tarpit_dry_points.sql`: seq 5 (the pull of 261779), seq 9 and seq 11-12 (the stand pull of
  262684) become moves through the dry points -5709.2 -1255.6 -6.4 and -5729.3 -1262.9 -6.4.
- `2026_12_20_04_..._step96_dry_approach.sql`: the pull of 262027 (pull group 14) takes a dry point west of the pack and
  two new moves (-5783.0 -1245.0 -6.0 and -5788.0 -1196.0 -6.0) that approach it from the east; leg 1 from seq 18 shifts
  by two rows (193 to 195 steps).

Do not move these points back toward the pool: the clearance check and the navmesh path check both rely on them.

### Tar Crawler approaches

- Leg 1 uses five dry moves. The tank returns to the exact second stand before walking around the pool to the third.
- Leg 2 uses two dry firing positions for its two Tar Crawler pulls.
- Leg 1 killed all three crawlers in all three live tries, with no pauses, skips or deaths. One try needed help
  bringing a follower to the group. Leg 2 passed all three tries. The 204-step route still needs a full run.

## Known stops and their fixes

The run of 19 December paused three times. Each is quoted from the run notes.

| Step | Pause | Fix |
| :---: | :--- | :--- |
| 3 | "the party did not gather within 30 s": one member was stuck on the high ground near the start, about 34 yd above the rest and 95.6 yd from the lead. | Live fix 1, a SELECT-only file (no rows): `.tb strategy <member> co +no blink instance`, a plan reload, then a teleport of the party to the tank's spot. |
| 95 | `cmd move -5770.8 -1225.4 -6.6 refused: unreachable ... crosses or ends in liquid`. | Live fix 2, a standing SELECT-only fix (no rows), then `.tb run replan <leader> from step 96`. |
| 96 | The same refusal for the move to the pull of 262027, at the same pool. | Live fix 3, a guarded UPDATE of leg 1 seq 18's point to the dry ground west of the pack, then `replan from step 96`. This is the row change now committed as the step-96 migration (with its two approach moves). |

Fixes 1 and 2 changed no plan row; only fix 3 did.

## The dry way before pull group 13

Leg 1 now walks the two dry-way points and clears the packs at their end before pull group 13, and leg 5 takes pull
group 11 before group 8. No count changes; the steps in between have new numbers. Run steps 90 to 101 and 178 to 190
were played 2 times of 2 each at level 60 on core 0.1.43: 0 deaths, 0 wipes, 0 pauses. These were segment proofs. A later
full run on core 0.1.44 passed all 197 steps with the default settings.

## Known limits

- **Skipped packs join fights.** Pack 262684 joined the step-93 fight and pack 261779 joined the step-100 and step-118
  fights; the run took them as ordinary class-AI business and nobody died.
- **Boss timers are partly inferred.** Chilled, King Op's abilities, Lightning Cloud's gap and Nanaya's green and
  yellow phases come from the instance script, not a capture.
- **Only the 6 boss steps are fought.** Titanosaur and the four event bosses have no plan row.
- **The plan row still reads draft.** The generated `ai_dungeon_plan` comment says `plan v1, draft (not live-checked)`;
  the proof run above supersedes it, but the text is exporter output and is not hand-edited.
- **The segment proof is partial.** It covered steps 94-100 on the committed plan; the 262027 packs were engaged during
  the step-96 approach, so the step-98 pull found them dead instead of walking a pull.
- **The run is long.** The last segment of the run of 19 December alone took 5487 s; `AiPlayerbot.DungeonRunMaxMinutes` was raised to
  290 for the run of 19 December; the default is 720 since 1.0, so there is nothing to raise.
- **If the run pauses,** read `.tb run status <leader>` for the step and the reason, fix the situation, and retry the
  step with `.tb run resume <leader>`. `.tb run skip <leader>` leaves the step out, `.tb run replan <leader> from step <n>`
  restarts the walk at a step after a plan change, and `.tb run stop <leader>` ends the run.

## The proof runs

| Run | Party | Result |
| :--- | :--- | :--- |
| Full run, 2026-12-23, ForeverCore 0.1.44 | level 60 | 197 of 197 steps in 155 minutes, 172 of 172 pulls, all six bosses dead, 0 deaths, 0 wipes, 0 pauses, 0 helps. |
| Full run, 2026-12-19 | level 60 | Steps 0-192 done (plan done at step 193): 0 deaths, 0 wipes, 3 live fixes, 0 helps. Steps 83-92 (the dry points) passed with no pause. |
| Segment, 2026-12-20, steps 94-100 on the committed plan | level 60 | 0 pauses, 0 deaths, 0 wipes, no fix file, no help. The step-95 and step-96 moves ended without a liquid refusal; the run stopped at step 100 by design after 127 s. |

## The keys of the 19 December run

| Key | Value | What it does in the run |
| :--- | :---: | :--- |
| `AiPlayerbot.DungeonRunAutoCc` | `0` | Off, as a five-man run is without a line: no automatic crowd-control mark. |
| `AiPlayerbot.DungeonRunStandPullPreCc` | `0` | The setting has no effect in this build. |
| `AiPlayerbot.DungeonRunStallGuards` | `1` | On (the default since 1.0): names a walk re-sent without motion and pauses a partial route as `stall:partial`. |
| `AiPlayerbot.DungeonRunMaxMinutes` | `290` | That run's time cap. The default is `720` since 1.0, so there is nothing to set. |
| `TortoiseBots.Run.StandPullShotLosAhead` | `0` | The shipped default; the run of 19 December ran with `1`, but the full run on core 0.1.44 passed with `0`, so there is nothing to set. |

The other run settings stayed at the defaults of that time. See the [run leader](../dungeon-run-leader.md) for the whole
command set and the [dungeon reference](../dungeon-reference.md) for the plan tables.
