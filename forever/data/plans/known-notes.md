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
listed above is alive at its flagged row in the simulation. The runner tool still prints the missing historical pair
20047745 → 20047757 since the swap puts 20047757 in the earlier fight.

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

## Baseline scope

The route evidence comes from the shipped Blackrock Depths migration dated 2026-12-26 (04) and the Gnomeregan
patrol split dated 2026-12-26 (02). Dire Maul East has moved findings after its split. Ruins of Lordaeron was
scanned as well. It already had matching scout hits and had no runner findings.
