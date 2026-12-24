-- deadmines: map 36, 15 legs, 184 steps, 122 pull groups, 171 unit rows
-- Deadmines: the stand before step 167 moves off the lip of the ship's stair, core 0.1.44 (TBF #1265).
-- PROVEN: old stand 2 of 2 tries paused, new stand 7 of 7 passed, then one full run on core 0.1.44: 184 of 184 steps,
-- 122 of 122 pulls, 46.9 minutes, 0 deaths, 0 wipes, 0 pauses.
-- Written from the live-edit rows by script. Was 184 steps and 171 unit rows.
--
-- All or nothing: one guard over every column of every step and unit row this file changes, over the plan's counts and the
-- changed legs' counts. A second run, or any other state, changes nothing. One transaction. Never edit once applied; add a
-- newer file.
START TRANSACTION;
SET @rows_59 := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 12 AND `seq` = 9 AND `kind` = 'move' AND `entry` = 0 AND ABS(`x` - (-89.6)) < 0.005 AND ABS(`y` - (-780.267)) < 0.005 AND ABS(`z` - (27.071)) < 0.005 AND ABS(`radius` - (0)) < 0.005 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `entries` = '' AND `comment` = 'approach path' AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @rows_59 := @rows_59 = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines') = 184
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines') = 171
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 12) = 15
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 12) = 9;
-- every row that changes is taken out and written again as played
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 12 AND `seq` = 9 AND @rows_59 = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`, `door`, `flags`, `timeout_s`, `entries`, `comment`, `vendor`, `vendor_item`, `vendor_count`, `object_state`)
  SELECT 'deadmines', 12, 9, 'move', 0, -89.6, -781.1, 26.92, 0, 0, 0, 0, 0, 0, '', 'approach path', 0, 0, 0, 0 FROM DUAL WHERE @rows_59 = 1;
COMMIT;
