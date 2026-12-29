# Dungeon plan findings review

Distances and floor comparisons use the committed spawn and waypoint data. “Alive” means alive at the start of
the row in the offline route simulation. C6 can predict an extra enemy joining that row, which the simulation
then counts as killed for later rows. The death-free Blackrock Depths run and the five successful Gnomeregan
tries are reasons to keep the current routes while reviewing the risks below.

## Blackrock Depths

| Row and check | Creature and spawn | Distance and floor | Route order and reason to record |
| --- | --- | --- | --- |
| 1/96 C6 NEW | Shadowforge Citizen (8902), 20047659 | 4.23 yd from pull target 20047658. Same upper floor near Z −35.52, with a 0.01 yd height gap. | Alive, with its own unit row at 1/98. The simulation expects it to join 1/96. Real extra-enemy risk from splitting off the survivor. |
| 1/96 runner NEW | Shadowforge Citizen (8902), 20047659 | 4.23 yd from a fleeing enemy's home, about 37.1 yd from the stand. Same floor. | Alive and assigned to 1/98. This is the same split. The runner tool reports it as information because the short distance is measured from home. |
| 5/6 C10 NEW | Anvilrage Officer (8895), 20045857 | Waypoints reach 65.91 yd from the pull point and 65.8 yd from the standing pack. Same lower floor, home near Z −71.87. | Alive and listed in 5/6. The former pull at 1/283 is now a move, so the patrol risk moved to 5/6. The committed data does not establish the patrol wait. |
| 5/6 C3 NEW | Anvilrage Officer (8895), 20045857 | 23.22 yd from the stand, 0.44 yd above it on the same lower floor. | Alive and in the intended pull. Accept the possible early aggro from staging close enough to pull group 47. |
| 5/6 C3 NEW | Anvilrage Medic (8894), 20045859 | 21.04 yd from the stand, 0.38 yd above it on the same lower floor. | Alive and in the intended pull. Accept the same close stand for group 47. |
| 5/6 C3 NEW | Anvilrage Footman (8892), 20045861 | 20.88 yd from the stand, 0.37 yd above it on the same lower floor. | Alive and in the intended pull. Accept the same close stand for group 47. |
| 5/6 C3 NEW | Anvilrage Soldier (8893), 20090640 | 20.96 yd from the stand, 0.36 yd above it on the same lower floor. | Alive and in the intended pull. Accept the same close stand for group 47. |
| 3/73 runner NEW | Shadowforge Peasant (8896), 20047745 | 24.66 yd from the estimated group 20 fight. Same floor near Z −43.21. | Alive and assigned to the next pull, 3/74. Real risk from fighting group 20 before group 15. The old order exposed the party to the reverse pair at the same distance. |
| 3/74 runner WORSE | Shadowforge Peasant (8896), group 20047749 | 15.21 yd from the estimated group 15 fight to its nearest member, 20047750. The named peasant is 18.53 yd away. Same floor near Z −43.21. | Alive and assigned to 3/75. Group 15 was already 15.21 yd away at old 3/73. The 32.05 yd reading belonged to group 20, which moved in the opposite direction. Record the changed row order and retain the existing runner risk. |

The runner comparison uses the route row and fetched group as its key. It sees a shorter distance at 3/74 after
the swap. The migration replay identifies which fight moved. The stored distances alone cannot distinguish a
swap from two changed fights. The two checks already exclude previously cleared fetched spawns. Every creature
listed above is alive at its flagged row in the simulation. The runner tool's list of the wipe area follows the new
order: 20047757 is in the earlier fight now.

### Proposals for a future run

- **1/96** — “pull groups 39 and 40 as one fight (the 8904 of group 40 stands 6 yd off): the east stand before the
  walk over it”. Observe whether the citizen joins from home and whether the party can hold the fight on the east
  stand. Keep the full rest at 1/97 and the separate pull at 1/98 in that trial.
- **5/6** — “fix3 run 44: group 47 (patrol 20045857, respawned) NoWalk stand pull from the seq 5 via point
  750.7 -132”. Time the officer passing the stand and check whether the group engages before the party is ready.
  Use those observations to decide if the patrol needs a separate pull or a wait.
- **3/73** — “pull group 20 (seq 39 until r4: pulled before groups 16-19; brd3-e: the group 17 fight drew it)”.
  Observe whether a fleeing enemy brings in group 15. Try finishing runners at the fight point before testing a
  different order.
- **3/74** — “pull group 15”. Use the same runner check against group 16 at 3/75, starting with the two nearest
  Shadowforge Peasants.

## Gnomeregan

| Row and check | Creature and spawn | Distance and floor | Route order and reason to record |
| --- | --- | --- | --- |
| 1/7 C6 NEW | Mechanized Sentry (6233), 20030239 | 5.40 yd from Leprous Defender 20030328. Same floor near Z −211.54, with a 0.08 yd height gap. | Alive, assigned to the patrol pull at 1/8. Real risk if the patrol is at home when group 5 starts. |
| 1/7 C6 NEW | Mechanized Sentry (6233), 20030245 | 10.11 yd from the same defender. Same floor near Z −211.54, with a 0.08 yd height gap. | Alive, assigned to 1/8. At home it is within the offline assist band of 10.5 yd, including its 0.5 yd margin. The split keeps a separate patrol pull. |
| 1/12 C6 NEW | Mechanized Sentry (6233), 20030330 | 6.68 yd from the Mechanized Sentry 20030248. Same floor near Z −207.91, with a height gap under 0.01 yd. | Alive, assigned to the patrol pull at 1/13. Real risk if the patrol is at home when group 7 starts. |

The simulation counts both patrols as drawn into the earlier fights from their home positions. Patrol movement
can let the party fight them separately. The later rows are “patrol after group 5” and “patrol after group 7”.

### Proposals for a future run

- **1/7** — “pull group 5”. Observe where both sentries are when the defender engages. If a sentry joins, test
  waiting for both patrols to leave assist range before starting the defender fight.
- **1/12** — “pull group 7”. Observe the third sentry at the start of the pull. If it joins, test the same wait
  for its patrol to leave assist range.

## Shadowfang Keep

The scout counts three level 1 rats as living enemies near walks at leg and step 0/1, 3/1, 3/2 and 7/4.
The rats do not fight back, and the supplied run with the three rat walks reached all 309 steps.

## Uldaman leg 9, first pull at the Keepers' door

In the 27 December run, `uld.ev` lines 391–395 record two kills, blocked sight to spawn 20027508 from
`(13.125, 268.000, -35.784)`, a brief hold for that spawn, and a skip on the transition to step 114. The event
reports three fruitless pulls. The last logged pull order is event 385, before the two kills. The trace shows
the spawn enter combat at 2524.5 seconds on the walk to `(13.000, 247.500, -34.400)`. Lines 396–397 report one
kill, and the trace shows the same enemy dead at 2535 seconds. The 23 December proof records all 63 pulls clear
and gives no details for this spawn.

The first pull now uses the closer stand. On a live run, confirm that spawn 20027508 dies by the end of the first
pull, the south pack stays separate, and the party opens the door without a skip, pause, or player help.

## Uldaman

- The 27 December run's `uld.ev` lines 257 and 259 record cancellations at 9.2 and 9.3 yd. Line 260 records the skip.
- The tank could not shoot inside its weapon's minimum range. The melee approach guard refused the step. Leg 7/5 was a
  plain pull, so the stand leash and sweeping hold could not set a distance limit. The recorded event omits line of sight
  and the blocking spawn. Line of sight alone could not cancel this pull.
- At its home position, spawn 20027484 of the same listed pack was 13.2 to 13.6 yd from the proposed melee endpoints
  in the horizontal plane. The nearest separate creature at its home position was spawn 20027510 (entry 4855),
  27.5 to 28.6 yd from those points. These are estimates from the snapshot and rounded trace coordinates.
- Spawn 20027477 has random movement (`MovementType = 1`, no waypoint path). The trace shows it move from
  `(-18.0, 327.0, -46.6)` at 1610.5 s to `(-17.8, 328.4, -46.8)` at 1620 s while idle and at full health.
  The snapshot has no `wander_distance` column. Read `creature.MovementType` and `creature.wander_distance` for
  `map = 70 AND guid = 20027477` to confirm the radius.
- The ramp approach that worked in the earlier route is documented by `9f0ee6c2e3`. The 23 December full run cleared
  all 63 pulls with the same approach coordinates. The 24 December changes `4a2cac34ea` and `8520cc3d74` added the
  approach veto and the skip after two cancellations. The earlier run did not use that veto.
- The new approach uses the tank's recorded walk point at 1605.5 s. A live run must confirm the shot or safe opening,
  all ten scorpids dead including 20027477, and the next pack still waiting for its own pull. To identify the original
  blocker, replay the old approach with the cancellation report and check the spawn, distance and sight. A full run
  must have zero skips, including the separate 7321 skip recorded at line 395.
- Build the pinned core with the module enabled and `TORTOISEBOTS_SLICE1` set to `ON` and `OFF`. Run
  `TestUldamanScorpidDeadZoneRetries` and the two existing `TestDeadZonePullCancelled` cases before the live check.

## Baseline scope

The route evidence comes from the shipped Blackrock Depths migration dated 2026-12-26 (04) and the Gnomeregan
patrol split dated 2026-12-26 (02). Dire Maul East has moved findings after its split. Ruins of Lordaeron was
scanned as well. It already had matching scout hits and had no runner findings.

## Blackfathom Deeps step 118 in the 1.0 control run

The tank descended while fighting target 4821 during the plain group 7 pull. The [shipped route][bfd-route] puts the pull
centre at `(-373.62, 50.40, -56.83)` and the matching spawn at about the same point. The pull has no authored
stand, so this point identifies the pack and does not hold the tank there. The control samples (lines 392–396)
show the tank going from `(-337.69, 84.06, -57.21)` before combat to `(-359.74, 62.38, -62.87)` by its end,
about 19 yards from the pull centre. Events 320–327 record the kill, the stationary path refusal on step 118,
and the same refusal after resume. The next point is 6.4 yards away in three dimensions. The December 23
and 25 proof routes have the same two rows. The proof notes record passing results and give no tank position
for the end of this fight.

The [December 7 swim rows][bfd-swim] were marked from map probes. Their flags enable swim mode and the breath
watch for the map. Flagged wet approaches can aim at their own point instead of intermediate approach hops.
Ordinary swim-mode movement still checks the navmesh and normally aims at swimming height near the surface.
There are separate straight-line cases for stalled swims and short swims already handled by movement actions.
Step 118 (leg 2, sequence 9) is an unflagged `move` called “approach path”. Its order still reached the ordinary
movement judge, which rejected a path that ended at the tank's position.

On December 24 planned `direct` drops gained a 14-yard downward limit, from 8 yards, and steep crossings gained
floor-height checks. On December 25 the landing hold was limited to marked drops, and a follower already across
a plain landing had to be on its side, have a walking path to it, and have no join back to the leader. These
rules require an authored direct step with a floor and sight line. Step 118 is a plain move. Commit `9f7944d30d`
briefly gave an optional refused-move retry a straight swim. Commit `6dd917fc32` removed it on December 25,
leaving retries at the row height. The ordinary path requirement predates both proof runs, so a fight ending at
the bottom can produce this pause on either version. The control run's retries could not change the tank's start.

### Shipped post-fight water rows

The offline check replayed the SQL for all 41 shipped plans and matched plain moves after fights against water
flags, route notes and the supplied control samples. Step numbers are zero-based. The checkout has no terrain
liquid coverage for all plans, and a flag can describe water on the way. The rows below are the resulting list
with the available evidence for the fight and the destination.

| Plan | Move steps (leg/sequence) | Evidence |
| --- | --- | --- |
| Blackfathom Deeps | 17 (0/17), 20 (0/20), 118 (2/9) | Both ends of the first two transitions are marked for swimming. The control samples give the last fight position for all three. Step 118 is the recorded refusal. |
| Blackfathom Deeps | 15 (0/15), 49 (0/49), 259 (2/150) | Flagged moves after pulls. The step 48 fight ended about 45 yards from the wet point. Check the liquid at the end of pulls 14 and 258. |
| Blackfathom Deeps | 37 (0/37), 40 (0/40), 67 (0/67), 69 (0/69), 77 (0/77), 82 (0/82), 85 (0/85) | Unflagged approach points around the basin. Water flags on adjacent pull rows or low fight positions in the samples make these candidates. Probe the destinations, especially the shore points at 40, 69 and 77. |
| The Drowned City | 50 (1/29) | [The route note][drowned-swim] records a surface fight followed by about 25 yards of swimming to the ramp. Check the ramp point itself. That recorded swim exceeds the short-swim limit. |
| Wailing Caverns | 32 (4/0), 58 (6/0), 64 (6/6) | The [wet-hop probe][wc-wade] records shallow water along these post-fight routes. These use wading. |

The Shaper's Terrace marks its opening pool exit, before any fight. The Blackfathom Deeps move to the south
ledge (step 92) names a dry destination. Other plans yielded no marked deep-water move immediately after a
fight. Proving the unmarked points across all plans requires terrain reads from the pinned core.

### Release verification

Build against `forever/PINNED_CORE` with `BUILD_TORTOISEBOTS=1` and `TORTOISEBOTS_SLICE1` set to `ON` and `OFF`
in separate build directories. Run `forever/tools/test_run_liquid.cpp` as a standalone test using the command in
its header. Build the full policy test with `python3 tools/build_dungeon_run_policy.py /tmp/test_dungeon_run_policy`
and run the binary. Reproduce step 118 after the pull and check that the leader swims to it and the run advances.
Repeat with a shut door, a dry point and a point 30 yards away, and check that each uses the ordinary move rules.
Repeat the strict full route on the release build and record pauses, step completion, and clean shutdown.

[bfd-route]: ../../sql/world/2026_12_25_13_tortoisebots_plan_blackfathom_deeps_route_1225.sql
[bfd-swim]: ../../sql/world/2026_12_07_00_tortoisebots_plan_blackfathom_deeps_swim_rows.sql
[drowned-swim]: ../../sql/world/2026_12_23_36_tortoisebots_plan_the_drowned_city_pool_swim.sql
[wc-wade]: ../wc-wet-hops.tsv
