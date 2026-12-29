-- Undo the Deadmines patrol trial.
-- With no active runs, apply this file after the short segments in wanderers-deadmines.sql.
-- Keep both fits lines. A fits value of 0 leaves that pack and its later rows alone.
-- Pass if each applied pack reports fits=1, the backed-up Deadmines rows match, and .tb plan reload swaps them in.

-- Restore the pack at 6/9 and its original numbering.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9
    AND `kind` = 'pull' AND `entries` = '1731' AND `radius` = 9
    AND ABS(`x` - (-233.75)) < 0.00005 AND ABS(`y` - (-572.8)) < 0.00005 AND ABS(`z` - (19.31)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'pull group 5' AND `patrol_wait_s` IS NULL
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9
    AND `idx` = 0 AND `entry` = 1731 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-234.991)) < 0.00005 AND ABS(`y` - (-575.816)) < 0.00005 AND ABS(`z` - (19.306)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 10
    AND `kind` = 'pull' AND `entries` = '622' AND `radius` = 9
    AND ABS(`x` - (-233.75)) < 0.00005 AND ABS(`y` - (-572.8)) < 0.00005 AND ABS(`z` - (19.31)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'Patrol pull 622' AND `patrol_wait_s` = 94
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 10) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 10
    AND `idx` = 0 AND `entry` = 622 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-232.502)) < 0.00005 AND ABS(`y` - (-569.785)) < 0.00005 AND ABS(`z` - (19.306)) < 0.00005) = 1;
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` >= 10000) = 0
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` >= 10000) = 0;
SELECT 'undo deadmines 6/9' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step_unit` SET `seq` = 9, `idx` = 1
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 10 AND `idx` = 0 AND @fit = 1;
DELETE FROM `ai_dungeon_step`
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 10 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 11 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10001
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10011 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 11 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10001
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` BETWEEN 10011 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '1731,622'
WHERE `plan` = 'deadmines' AND `leg` = 6 AND `seq` = 9 AND @fit = 1;
COMMIT;

-- Restore the pack at 0/12 and its original numbering.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `kind` = 'pull' AND `entries` = '4416' AND `radius` = 5
    AND ABS(`x` - (-91.35)) < 0.00005 AND ABS(`y` - (-401.85)) < 0.00005 AND ABS(`z` - (58.26)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'pull group 11' AND `patrol_wait_s` IS NULL
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12
    AND `idx` = 0 AND `entry` = 4416 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-87.482)) < 0.00005 AND ABS(`y` - (-404.357)) < 0.00005 AND ABS(`z` - (59.04)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 13
    AND `kind` = 'pull' AND `entries` = '634' AND `radius` = 10
    AND ABS(`x` - (-91.35)) < 0.00005 AND ABS(`y` - (-401.85)) < 0.00005 AND ABS(`z` - (58.26)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'Patrol pull 634' AND `patrol_wait_s` = 41
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 13) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 13
    AND `idx` = 0 AND `entry` = 634 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-94.328)) < 0.00005 AND ABS(`y` - (-402.581)) < 0.00005 AND ABS(`z` - (57.475)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14
    AND `kind` = 'pull' AND `entries` = '634,1729' AND `radius` = 22
    AND ABS(`x` - (-91.35)) < 0.00005 AND ABS(`y` - (-401.85)) < 0.00005 AND ABS(`z` - (58.26)) < 0.00005
    AND `entry` = 0 AND `flags` = 0 AND `timeout_s` = 0 AND `item` = 0 AND `param` = 0 AND `door` = 0
    AND `comment` = 'Patrol pull 634 and 1729' AND `patrol_wait_s` = 89
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14) = 2
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14
    AND `idx` = 0 AND `entry` = 634 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-90.571)) < 0.00005 AND ABS(`y` - (-400.149)) < 0.00005 AND ABS(`z` - (58.475)) < 0.00005) = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14
    AND `idx` = 1 AND `entry` = 1729 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-93.023)) < 0.00005 AND ABS(`y` - (-400.3)) < 0.00005 AND ABS(`z` - (58.047)) < 0.00005) = 1;
SET @fit := @fit = 1
    AND (SELECT COUNT(*) FROM `ai_dungeon_step` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` >= 10000) = 0
    AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` >= 10000) = 0;
SELECT 'undo deadmines 0/12' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step_unit` SET `seq` = 12, `idx` = 3
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 13 AND `idx` = 0 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 12, `idx` = 1
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14 AND `idx` = 0 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 12, `idx` = 2
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 14 AND `idx` = 1 AND @fit = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`)
SELECT 'deadmines', 0, 12, 4, 634, -94.8, -396.2, 58.9, 'patrol' FROM DUAL WHERE @fit = 1;
DELETE FROM `ai_dungeon_step`
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` IN (13, 14) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 15 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10002
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 10015 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 15 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10002
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` BETWEEN 10015 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '4416,634,1729'
WHERE `plan` = 'deadmines' AND `leg` = 0 AND `seq` = 12 AND @fit = 1;
COMMIT;
