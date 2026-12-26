-- Deadmines patrol trial. Use a fresh instance for each attempt.
-- Back up the Deadmines step and unit rows before applying. Keep both fits lines.
-- A fits value of 0 leaves that pack and its later rows alone. Use the test segment only if its pack fits.
-- Apply with no active runs, then use .tb plan reload and check for swapped=yes and units_refused=0.
-- Enter and bind the party. Use .tb plan deadmines info to check the step numbers.
-- These commands assume both packs fit. The start and prekill indices are 0-based and the stop is 1-based.
--  0/12: .tb run prekill <lead> deadmines before 12
--        .tb run start <lead> deadmines from step 12 until step 17
--  6/9:  .tb run prekill <lead> deadmines before 94
--        .tb run start <lead> deadmines from step 94 until step 99
-- After prekill, bring the party to the cleared side of the approach. For 0/12 use 0/11 (-91.77, -376.14, 57.83).
-- For 6/9 use the prior pull at 6/7 (-198.93, -603.78, 19.30). Index 94 then walks the party through 6/8.
-- Patrol indices are 13 (0/13), 14 (0/14), and 96 (6/10) with both halves applied.
-- Repeat until each patrol starts its row once in range and once away. The away attempt must wait for it.
-- Pass if every walker dies by the end of its own row with no pause or skip in the segment.
-- If a walker joins an earlier fight, use a fresh instance and prekill and start at its patrol index to test that row.
-- Apply the undo file after the try and reload the plan again.

-- The 634 patrol passes 6.6 yd from the pack point. Its 37.21 s round plus 10% rounds up to 41 s.
-- The other 634 follows 1729 on an 80.20 s round. Its round plus 10% rounds up to 89 s. They come within 20.8 yd.
-- The old 634 marker at a waypoint adds no spawn. The three exact spawn rows identify the walkers.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `kind` = 'pull' AND `entries` = '4416,634,1729' AND `radius` = 5
    AND ABS(`x` - (-91.35)) < 0.00005 AND ABS(`y` - (-401.85)) < 0.00005 AND ABS(`z` - (58.26)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'pull group 11' AND `patrol_wait_s` IS NULL
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12) = 5
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 0 AND `entry` = 4416 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-87.482)) < 0.00005 AND ABS(`y` - (-404.357)) < 0.00005 AND ABS(`z` - (59.04)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 1 AND `entry` = 634 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-90.571)) < 0.00005 AND ABS(`y` - (-400.149)) < 0.00005 AND ABS(`z` - (58.475)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 2 AND `entry` = 1729 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-93.023)) < 0.00005 AND ABS(`y` - (-400.3)) < 0.00005 AND ABS(`z` - (58.047)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 3 AND `entry` = 634 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-94.328)) < 0.00005 AND ABS(`y` - (-402.581)) < 0.00005 AND ABS(`z` - (57.475)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 4 AND `entry` = 634 AND `role` = 'patrol' AND `comment` = ''
    AND ABS(`x` - (-94.8)) < 0.00005 AND ABS(`y` - (-396.2)) < 0.00005 AND ABS(`z` - (58.9)) < 0.00005) = 1;
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` >= 9998) = 0
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` >= 9998) = 0;
SELECT 'deadmines 0/12' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 13 AND 9997 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9998
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 10013 AND 19997 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 13 AND 9997 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9998
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 10013 AND 19997 AND @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `entries`, `comment`, `patrol_wait_s`)
SELECT 'deadmines', 0, 13, 'pull', -91.35, -401.85, 58.26, 10, '634', 'Patrol pull 634', 41
    FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 13, `idx` = 0
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 3 AND @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `entries`, `comment`, `patrol_wait_s`)
SELECT 'deadmines', 0, 14, 'pull', -91.35, -401.85, 58.26, 22, '634,1729', 'Patrol pull 634 and 1729', 89
    FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 14, `idx` = 0
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 1 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 14, `idx` = 1
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 2 AND @fit = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND `idx` = 4 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '4416'
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND @fit = 1;
COMMIT;

-- The 622 patrol passes within 1 yd of its pack point. Its 85.07 s round plus 10% rounds up to 94 s.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9
    AND `kind` = 'pull' AND `entries` = '1731,622' AND `radius` = 9
    AND ABS(`x` - (-233.75)) < 0.00005 AND ABS(`y` - (-572.8)) < 0.00005 AND ABS(`z` - (19.31)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'pull group 5' AND `patrol_wait_s` IS NULL
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9) = 2
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9
    AND `idx` = 0 AND `entry` = 1731 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-234.991)) < 0.00005 AND ABS(`y` - (-575.816)) < 0.00005 AND ABS(`z` - (19.306)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9
    AND `idx` = 1 AND `entry` = 622 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-232.502)) < 0.00005 AND ABS(`y` - (-569.785)) < 0.00005 AND ABS(`z` - (19.306)) < 0.00005) = 1;
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` >= 9999) = 0
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` >= 9999) = 0;
SELECT 'deadmines 6/9' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10 AND 9998 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10010 AND 19998 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10 AND 9998 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10010 AND 19998 AND @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `entries`, `comment`, `patrol_wait_s`)
SELECT 'deadmines', 6, 10, 'pull', -233.75, -572.8, 19.31, 9, '622', 'Patrol pull 622', 94
    FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 10, `idx` = 0
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9 AND `idx` = 1 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '1731'
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9 AND @fit = 1;
COMMIT;
