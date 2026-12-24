-- stratholme_live: map 329, 3 legs, 254 steps, 56 pull groups, 212 unit rows
-- Stratholme living side: the party waits for the pull of step 36 from a new spot, so a knockback no longer throws it into the next group, core 0.1.44 (TBF #1265).
-- PROOF: UNPROVEN
-- Written from the live-edit rows by script. Was 254 steps and 212 unit rows.
--
-- All or nothing: one guard over every column of every step and unit row this file changes, over the plan's counts and the
-- changed legs' counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a
-- newer file.
START TRANSACTION;
SET @rows_60 := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 33 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (3515)) < 0.005 AND ABS(`y` - (-3377)) < 0.005 AND ABS(`z` - (134.604)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'path to the pull stand' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @rows_60 := @rows_60 = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 34 AND `kind` = 'rest' AND `entry` = 0 AND ABS(`x` - (3515)) < 0.005 AND ABS(`y` - (-3377)) < 0.005 AND ABS(`z` - (134.604)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 1048576 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'rest to the full lines before the pull (no fight forward past the stand)' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 35 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (3515)) < 0.005 AND ABS(`y` - (-3377)) < 0.005 AND ABS(`z` - (134.604)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'pull stand' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 37 AND `kind` = 'wait_clear' AND `entry` = 0 AND ABS(`x` - (3515)) < 0.005 AND ABS(`y` - (-3377)) < 0.005 AND ABS(`z` - (134.604)) < 0.005 AND ABS(`radius` - (8)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 205 AND `entries` = '' AND `comment` = 'wait for the patroller 20053943 (path 800539430): its stand pull goes out within a loop; the wait holds up to 205 s' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live') = 254
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live') = 212
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0) = 210
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'stratholme_live' AND `leg` = 0) = 191;
-- every row that changes is taken out and written again as played
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 33 AND @rows_60 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 34 AND @rows_60 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 35 AND @rows_60 = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_live' AND `leg` = 0 AND `seq` = 37 AND @rows_60 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'stratholme_live', 0, 33, 'move', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 0, 0, '', 'path to the pull stand', 0, 0, 0, 0 FROM DUAL WHERE @rows_60 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'stratholme_live', 0, 34, 'rest', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 1048576, 0, '', 'rest to the full lines before the pull (no fight forward past the stand)', 0, 0, 0, 0 FROM DUAL WHERE @rows_60 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'stratholme_live', 0, 35, 'move', 0, 3512, -3401, 134.45, 0, 0, 0, 0, 0, 0, '', 'pull stand', 0, 0, 0, 0 FROM DUAL WHERE @rows_60 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'stratholme_live', 0, 37, 'wait_clear', 0, 3512, -3401, 134.45, 8, 0, 0, 0, 0, 205, '', 'wait for the patroller 20053943 (path 800539430): its stand pull goes out within a loop; the wait holds up to 205 s', 0, 0, 0, 0 FROM DUAL WHERE @rows_60 = 1;
COMMIT;
