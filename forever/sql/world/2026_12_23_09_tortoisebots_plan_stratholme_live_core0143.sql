-- stratholme_live: map 329, 3 legs, 274 steps, 62 pull groups, 223 unit rows
-- Stratholme (live side), rows for core 0.1.43 (TBF #1265). Never edit once applied.
-- "Step N" below is the run log's number; the row's seq in leg 0 is N + 1 from step 161 on (seq 161 does not exist).
--
-- PART A, steps 164-177 (seq 165-178): the post-boss hall in a new order (east mouth fought back at the rest point,
-- north trio by its Conjuror, hall pair at its north-east turn, middle four), and seq 178 lets go of the hall pair's
-- Conjuror 20054081. PROVEN in the three tries with the setup below (tries 3, 5, 6: 0 deaths, 0 wipes, 0 pauses;
-- 430, 390 and 358 s). The same rows FAILED in the three tries without that setup: try 1 (no potions, no wait) pause
-- at step 170, the patroller never came into shot; try 2 (no potions, 10 s) wipe at step 164; try 4 (potions, 30 s)
-- 3 deaths and a pause at step 167. In no try did the hall pair come alone and together at step 170.
--   Setup of the clean tries: level 60; 5 healing potions each and 5 mana potions for each mana user; a wait of 20 s
--   before `.tb run start` (from step 160). The wait was made by hand in the test session: no setting and no row does
--   it. It picks the point of the patrol's lap (about 39.5 s) at which the party arrives.
-- NOT PROVEN: seq 184 (step 183), the old pull of 20054081, now only a wait: the tries of part A stopped before it.
--
-- PART B, steps 211-230 (seq 212-230 of leg 0, then the first row of leg 1): groups 30 and 39. The east trio of
-- group 39 is shot first from a new stand, out of group 30's sight; then group 30 as a plain pull; full rests; then
-- the other five of group 39. PROVEN 2 of 2 (0 deaths, 0 wipes, 0 pauses, Galford dead; 631 and 585 s). Weak point: in
-- the first of the two the healer's mana ran to 0-2 % in three fights. Same level, potions and 20 s wait. The box also
-- held a new order for the hall patrollers (seq 187-198) that failed at step 187; it is NOT in this file, and the
-- tries of part B started behind it.
--
-- Keys of the tries of A and B: DungeonRunMaxMinutes = 720, DungeonRunStallGuards = 1, DungeonRunLosPull = 1,
-- DungeonRunAutoCc = 0, DungeonRunStandPullPreCc = 0, StandPullBodyAfterLap = 1, StandHoldRecallSec = 6,
-- StandPullAdoptArrival = 1, LootAheadOnDeath = 1, LootAheadInCombat = 1, RepullSharedSpawns = 1,
-- PatrollerShotGate = 0, StandPullShotLosAhead = 0.
--
-- PART C, seq 120 (step 120): flags 8192 -> 0. The stand cannot see the skeleton. NOT PROVEN: no try played it. From
-- the bundle with the stand sight check on, a stand that cannot see its target always pauses, so the row goes in.
--
-- Counts: 269 -> 274 steps (old seq 221-225 become 226-230), 61 -> 62 pull groups, 226 -> 223 unit rows.
-- All or nothing: one guard on the old state of every changed row and unit row; a box whose rows differ, and a second
-- run, change nothing. One transaction.
START TRANSACTION;
SET @sl_ok := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 165 AND `kind` = 'pull' AND ABS(`x` - 3660.93) < 0.05 AND ABS(`y` - (-3093.673)) < 0.05 AND ABS(`z` - 134.2) < 0.05 AND ABS(`radius` - 5) < 0.05 AND `entry` = 0 AND `param` = 25 AND `flags` = 16785408 AND `timeout_s` = 0 AND `entries` = '10418,10420' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL);
SET @sl_ok := @sl_ok = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live') = 269
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live') = 226
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0) = 225
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 120 AND `kind` = 'pull' AND ABS(`x` - 3698.47) < 0.05 AND ABS(`y` - (-3197.32)) < 0.05 AND ABS(`z` - 127.892) < 0.05 AND ABS(`radius` - 5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '10391' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 166 AND `kind` = 'move' AND ABS(`x` - 3652) < 0.05 AND ABS(`y` - (-3106.4)) < 0.05 AND ABS(`z` - 134.14) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 167 AND `kind` = 'rest' AND ABS(`x` - 3652) < 0.05 AND ABS(`y` - (-3106.4)) < 0.05 AND ABS(`z` - 134.14) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 168 AND `kind` = 'rest' AND ABS(`x` - 3652) < 0.05 AND ABS(`y` - (-3106.4)) < 0.05 AND ABS(`z` - 134.14) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 169 AND `kind` = 'move' AND ABS(`x` - 3652) < 0.05 AND ABS(`y` - (-3106.4)) < 0.05 AND ABS(`z` - 134.14) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND `kind` = 'pull' AND ABS(`x` - 3620.465) < 0.05 AND ABS(`y` - (-3094.97)) < 0.05 AND ABS(`z` - 134.165) < 0.05 AND ABS(`radius` - 6.5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '10418,10419' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 171 AND `kind` = 'move' AND ABS(`x` - 3659) < 0.05 AND ABS(`y` - (-3100)) < 0.05 AND ABS(`z` - 134.333) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 172 AND `kind` = 'rest' AND ABS(`x` - 3659) < 0.05 AND ABS(`y` - (-3100)) < 0.05 AND ABS(`z` - 134.333) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 173 AND `kind` = 'move' AND ABS(`x` - 3659) < 0.05 AND ABS(`y` - (-3100)) < 0.05 AND ABS(`z` - 134.333) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND `kind` = 'pull' AND ABS(`x` - 3643.977) < 0.05 AND ABS(`y` - (-3074.867)) < 0.05 AND ABS(`z` - 134.206) < 0.05 AND ABS(`radius` - 5.5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '10418,10419,10420' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `kind` = 'pull' AND ABS(`x` - 3600.59) < 0.05 AND ABS(`y` - (-3109.125)) < 0.05 AND ABS(`z` - 134.163) < 0.05 AND ABS(`radius` - 6) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '10418,10419,10420' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 184 AND `kind` = 'pull' AND ABS(`x` - 3604.93) < 0.05 AND ABS(`y` - (-3108.86)) < 0.05 AND ABS(`z` - 134.121) < 0.05 AND ABS(`radius` - 3) < 0.05 AND `entry` = 0 AND `param` = 12 AND `flags` = 83894400 AND `timeout_s` = 0 AND `entries` = '10419' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 168) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170) = 4
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND `idx` = 0 AND `entry` = 10418 AND ABS(`x` - 3623.2) < 0.05 AND ABS(`y` - (-3100.3)) < 0.05 AND ABS(`z` - 134.207) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND `idx` = 1 AND `entry` = 10418 AND ABS(`x` - 3622.81) < 0.05 AND ABS(`y` - (-3092.95)) < 0.05 AND ABS(`z` - 134.124) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND `idx` = 2 AND `entry` = 10419 AND ABS(`x` - 3616.1) < 0.05 AND ABS(`y` - (-3091.5)) < 0.05 AND ABS(`z` - 134.205) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND `idx` = 3 AND `entry` = 10419 AND ABS(`x` - 3619.75) < 0.05 AND ABS(`y` - (-3095.13)) < 0.05 AND ABS(`z` - 134.124) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 171) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174) = 3
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND `idx` = 0 AND `entry` = 10418 AND ABS(`x` - 3638.98) < 0.05 AND ABS(`y` - (-3075.01)) < 0.05 AND ABS(`z` - 134.205) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND `idx` = 1 AND `entry` = 10419 AND ABS(`x` - 3646.46) < 0.05 AND ABS(`y` - (-3076.75)) < 0.05 AND ABS(`z` - 134.205) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND `idx` = 2 AND `entry` = 10420 AND ABS(`x` - 3646.49) < 0.05 AND ABS(`y` - (-3072.84)) < 0.05 AND ABS(`z` - 134.207) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178) = 4
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 0 AND `entry` = 10418 AND ABS(`x` - 3602.04) < 0.05 AND ABS(`y` - (-3104.57)) < 0.05 AND ABS(`z` - 134.121) < 0.05 AND `role` = 'patrol') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 1 AND `entry` = 10419 AND ABS(`x` - 3604.93) < 0.05 AND ABS(`y` - (-3108.86)) < 0.05 AND ABS(`z` - 134.121) < 0.05 AND `role` = 'patrol') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 2 AND `entry` = 10420 AND ABS(`x` - 3599.28) < 0.05 AND ABS(`y` - (-3107.91)) < 0.05 AND ABS(`z` - 134.204) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 3 AND `entry` = 10420 AND ABS(`x` - 3601.9) < 0.05 AND ABS(`y` - (-3110.34)) < 0.05 AND ABS(`z` - 134.122) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 184) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 184 AND `idx` = 0 AND `entry` = 10419 AND ABS(`x` - 3604.93) < 0.05 AND ABS(`y` - (-3108.86)) < 0.05 AND ABS(`z` - 134.121) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 218 AND `kind` = 'move' AND ABS(`x` - 3518.574) < 0.05 AND ABS(`y` - (-3069.514)) < 0.05 AND ABS(`z` - 135.74) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND `kind` = 'pull' AND ABS(`x` - 3503.82) < 0.05 AND ABS(`y` - (-3094.523)) < 0.05 AND ABS(`z` - 135.751) < 0.05 AND ABS(`radius` - 5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 8192 AND `timeout_s` = 0 AND `entries` = '10424,10426' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `kind` = 'pull' AND ABS(`x` - 3482.7) < 0.05 AND ABS(`y` - (-3080.55)) < 0.05 AND ABS(`z` - 135.44) < 0.05 AND ABS(`radius` - 16.9) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '10424,10425,11043' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221 AND `kind` = 'pull' AND ABS(`x` - 3467.43) < 0.05 AND ABS(`y` - (-3070.42)) < 0.05 AND ABS(`z` - 135.06) < 0.05 AND ABS(`radius` - 5.5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '10424,10425' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 222 AND `kind` = 'rest' AND ABS(`x` - 3467.43) < 0.05 AND ABS(`y` - (-3070.42)) < 0.05 AND ABS(`z` - 135.06) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND `kind` = 'pull' AND ABS(`x` - 3439) < 0.05 AND ABS(`y` - (-3089.58)) < 0.05 AND ABS(`z` - 135.09) < 0.05 AND ABS(`radius` - 5) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '10424,10425' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 224 AND `kind` = 'boss' AND ABS(`x` - 3455.96) < 0.05 AND ABS(`y` - (-3103.41)) < 0.05 AND ABS(`z` - 136.545) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 10811 AND `param` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 225 AND `kind` = 'rest' AND ABS(`x` - 3455.96) < 0.05 AND ABS(`y` - (-3103.41)) < 0.05 AND ABS(`z` - 136.545) < 0.05 AND ABS(`radius` - 0) < 0.05 AND `entry` = 0 AND `param` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `patrol_wait_s` IS NULL AND `rest_mana_pct` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 218) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219) = 3
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND `idx` = 0 AND `entry` = 10424 AND ABS(`x` - 3500.78) < 0.05 AND ABS(`y` - (-3094.38)) < 0.05 AND ABS(`z` - 135.751) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND `idx` = 1 AND `entry` = 10424 AND ABS(`x` - 3506.84) < 0.05 AND ABS(`y` - (-3093.61)) < 0.05 AND ABS(`z` - 135.751) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND `idx` = 2 AND `entry` = 10426 AND ABS(`x` - 3503.84) < 0.05 AND ABS(`y` - (-3095.58)) < 0.05 AND ABS(`z` - 135.751) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220) = 8
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 0 AND `entry` = 10424 AND ABS(`x` - 3490.27) < 0.05 AND ABS(`y` - (-3084.98)) < 0.05 AND ABS(`z` - 135.08) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 1 AND `entry` = 10425 AND ABS(`x` - 3487.07) < 0.05 AND ABS(`y` - (-3083.6)) < 0.05 AND ABS(`z` - 134.997) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 2 AND `entry` = 10424 AND ABS(`x` - 3487.13) < 0.05 AND ABS(`y` - (-3080.12)) < 0.05 AND ABS(`z` - 135.08) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 3 AND `entry` = 11043 AND ABS(`x` - 3478.51) < 0.05 AND ABS(`y` - (-3089.73)) < 0.05 AND ABS(`z` - 136.629) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 4 AND `entry` = 11043 AND ABS(`x` - 3473.06) < 0.05 AND ABS(`y` - (-3093.76)) < 0.05 AND ABS(`z` - 136.629) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 5 AND `entry` = 10425 AND ABS(`x` - 3487.97) < 0.05 AND ABS(`y` - (-3068.89)) < 0.05 AND ABS(`z` - 135.002) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 6 AND `entry` = 10424 AND ABS(`x` - 3486.69) < 0.05 AND ABS(`y` - (-3069.45)) < 0.05 AND ABS(`z` - 135.003) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 7 AND `entry` = 10424 AND ABS(`x` - 3470.86) < 0.05 AND ABS(`y` - (-3073.86)) < 0.05 AND ABS(`z` - 135.088) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221) = 2
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221 AND `idx` = 0 AND `entry` = 10425 AND ABS(`x` - 3465.81) < 0.05 AND ABS(`y` - (-3071.69)) < 0.05 AND ABS(`z` - 135.002) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221 AND `idx` = 1 AND `entry` = 10424 AND ABS(`x` - 3465.61) < 0.05 AND ABS(`y` - (-3065.72)) < 0.05 AND ABS(`z` - 135.084) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 222) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223) = 3
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND `idx` = 0 AND `entry` = 10424 AND ABS(`x` - 3438.29) < 0.05 AND ABS(`y` - (-3086.37)) < 0.05 AND ABS(`z` - 135.085) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND `idx` = 1 AND `entry` = 10424 AND ABS(`x` - 3441.98) < 0.05 AND ABS(`y` - (-3092.17)) < 0.05 AND ABS(`z` - 135.086) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND `idx` = 2 AND `entry` = 10425 AND ABS(`x` - 3436.74) < 0.05 AND ABS(`y` - (-3090.19)) < 0.05 AND ABS(`z` - 135.085) < 0.05 AND `role` = 'pack') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 224) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 224 AND `idx` = 0 AND `entry` = 10811 AND ABS(`x` - 3455.96) < 0.05 AND ABS(`y` - (-3103.41)) < 0.05 AND ABS(`z` - 136.545) < 0.05 AND `role` = 'boss') = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 225) = 0;

-- Part C. seq 120: the stand cannot see the skeleton. Old flags 8192. NOT PROVEN.
UPDATE `ai_dungeon_step` SET `flags` = 0, `comment` = 'camp east skeleton 3698 - plain pull, no stand sees it'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 120 AND @sl_ok = 1;

-- Part A. seq 165: the same shot, fought back at the rest point (seq 163), out of the hall pair's sight. Old flags 16785408.
UPDATE `ai_dungeon_step` SET `flags` = 83894272
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 165 AND @sl_ok = 1;
-- Unit rows. The trio row lists only the unit the stand can shoot; its two mates are linked and join. The middle four
-- move with their row (seq 170 to 174), the pair's unit row at seq 184 moves to seq 171.
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` IN (174, 184) AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 174 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND @sl_ok = 1;
DELETE FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 1 AND `entry` = 10419 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `idx` = 1 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND `idx` = 3 AND @sl_ok = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'stratholme_live', 0, 168, 0, 10419, 3646.46, -3076.75, 134.205, 'pack', 'north trio Conjuror' FROM DUAL WHERE @sl_ok = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'stratholme_live', 0, 171, 0, 10419, 3604.93, -3108.86, 134.121, 'pack', 'hall pair Conjuror' FROM DUAL WHERE @sl_ok = 1;
-- Steps, seq 166-174: north trio, then the hall pair, then the middle four.
UPDATE `ai_dungeon_step` SET `kind` = 'rest', `x` = 3651.671, `y` = -3116.822, `z` = 134.94, `flags` = 1048576, `comment` = 'full rest and fight point for the north trio, out of sight of the hall'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 166 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 3652, `y` = -3101.5, `z` = 134.3, `flags` = 0, `comment` = 'stand: sees 20054088 and both patrol turns, 22 yd from the nearer turn'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 167 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 3646.46, `y` = -3076.75, `z` = 134.205, `radius` = 2.5, `param` = 35, `flags` = 83894272, `entries` = '10419', `comment` = 'north trio by its Conjuror 20054088 - shot only while the hall pair walks away - fought at seq 166'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 168 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'rest', `x` = 3651.671, `y` = -3116.822, `z` = 134.94, `flags` = 1048576, `comment` = 'full rest and fight point for the hall pair'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 169 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 3652, `y` = -3101.5, `z` = 134.3, `radius` = 0, `flags` = 0, `entries` = '', `comment` = 'stand for the hall pair'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 170 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'pull', `x` = 3645.3, `y` = -3080.5, `z` = 134.1, `radius` = 7, `param` = 1, `flags` = 83894400, `entries` = '10419', `patrol_wait_s` = 120, `comment` = 'hall pair: 20054081 shot at its north-east turn, 20054053 joins - fought at seq 169'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 171 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'rest', `x` = 3651.671, `y` = -3116.822, `z` = 134.94, `flags` = 1048576, `comment` = 'full rest before the middle four'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 172 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'move', `x` = 3647, `y` = -3092, `z` = 134.5, `flags` = 0, `comment` = 'the party waits here, the middle four are out of sight'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 173 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `x` = 3620.465, `y` = -3094.97, `z` = 134.165, `radius` = 6.5, `entries` = '10418,10419', `rest_mana_pct` = 90, `comment` = 'middle four (20054068/071/084/085), plain pull, after the trio and the hall pair'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 174 AND @sl_ok = 1;
-- Later rows let go of 20054081: it is now pulled at seq 171.
UPDATE `ai_dungeon_step` SET `entries` = '10418,10420'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 178 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `kind` = 'wait_clear', `x` = 3592.46, `y` = -3086.99, `z` = 135.748, `radius` = 5, `param` = 0, `flags` = 0, `timeout_s` = 120, `entries` = '', `comment` = 'was the pull of 20054081, now pulled at seq 171'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 184 AND @sl_ok = 1;

-- Part B. Groups 30 and 39: the east trio of group 39 first, out of group 30's sight; then group 30; full rests.
-- Old seq 221-225 move to 226-230 (from the top down, so no key is taken twice).
UPDATE `ai_dungeon_step` SET `seq` = 230
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 225 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 229
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 224 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 229 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 224 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 228
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 228 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 223 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 227
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 222 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 226
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 226 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 221 AND @sl_ok = 1;
-- Old 220 (rest of group 39) to 225, old 219 (group 30) to 222, old 218 (way to group 30) to 221.
UPDATE `ai_dungeon_step_unit` SET `seq` = 222 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 225, `entries` = '10424,10425,11043', `comment` = 'rest of group 39: lap pair, two Monks, one Gallant'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 222, `flags` = 0, `comment` = 'pull group 30 - plain pull, its only opener is 8 yd from it and 11 yd from the trio killed at seq 219'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 219 AND @sl_ok = 1;
UPDATE `ai_dungeon_step` SET `seq` = 221, `comment` = 'way to group 30, no stand sees it'
  WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 218 AND @sl_ok = 1;
-- The trio's three unit rows (idx 0-2 of the old seq 220) go to their own row; the other five become idx 0-4.
UPDATE `ai_dungeon_step_unit` SET `seq` = 219 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 0 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 219 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 1 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 219 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 2 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 225, `idx` = 0 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 3 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 225, `idx` = 1 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 4 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 225, `idx` = 2 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 5 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 225, `idx` = 3 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 6 AND @sl_ok = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 225, `idx` = 4 WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 220 AND `idx` = 7 AND @sl_ok = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`, `comment`)
  SELECT 'stratholme_live', 0, 218, 'move', 3513.5, -3069, 135.08, 0, 0, 0, '', 'stand for the east trio of group 39, out of sight of group 30' FROM DUAL WHERE @sl_ok = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`, `comment`)
  SELECT 'stratholme_live', 0, 219, 'pull', 3488.157, -3082.9, 135.052, 4, 0, 83894272, '10424,10425', 'east trio of group 39 (20054223/224/231) before group 30 - fought at seq 217' FROM DUAL WHERE @sl_ok = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`, `comment`)
  SELECT 'stratholme_live', 0, 220, 'rest', 3543, -3070, 135.495, 0, 0, 1048576, '', 'full rest before group 30' FROM DUAL WHERE @sl_ok = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`, `comment`)
  SELECT 'stratholme_live', 0, 223, 'move', 3518.574, -3069.514, 135.74, 0, 0, 0, '', 'back out of the alcove' FROM DUAL WHERE @sl_ok = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `param`, `flags`, `entries`, `comment`)
  SELECT 'stratholme_live', 0, 224, 'rest', 3518.574, -3069.514, 135.74, 0, 0, 1048576, '', 'full rest before the rest of group 39' FROM DUAL WHERE @sl_ok = 1;
COMMIT;
