-- the_drowned_city: map 2970, 5 legs, 159 steps, 59 pull groups, 209 unit rows (all unchanged)
-- The Drowned City: the walk out of the pool after pull group 19 (leg 1 seq 29, run step 50) carries the swim flag 524288
-- again (TBF #1265). 2026_12_23_01 removed the map's only rows with that flag, so the map lost its swim mode: the two 250187
-- of the pull before are fought on the pool's surface, and the way out (about 25 yd of deep water) was refused by the wade
-- rule (10 yd). One flag on one row.
-- NOT YET PLAYED with the flag.
--
-- All or nothing: guarded on every column of the row and the plan's step count. A second run, or any other state, changes
-- nothing. One transaction. Never edit once applied; add a newer file.
START TRANSACTION;
SET @dc_swim := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 29 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-13393.9)) < 0.005 AND ABS(`y` - (2567.2)) < 0.005 AND ABS(`z` - (-12.5)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'via: ramp start (fix1)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @dc_swim := @dc_swim = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'the_drowned_city') = 159;
UPDATE `ai_dungeon_step` SET `flags` = 524288 WHERE `plan` = 'the_drowned_city' AND `leg` = 1 AND `seq` = 29 AND @dc_swim = 1;
COMMIT;
