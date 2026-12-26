-- Undo the Wailing Caverns patrol trial after the run stops.
-- Apply after the short test in wanderers-wailing_caverns.sql. Record fits (1 = restored, 0 = no change), then reload.

START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 6
  AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '5761' AND `comment` = 'Separate patrol pull'
  AND ABS(`x` - (-218.221)) < 0.00001 AND ABS(`y` - 51.42) < 0.00001 AND ABS(`z` - (-82.34)) < 0.00001
  AND `radius` = 10 AND `flags` = 0 AND `timeout_s` = 0 AND `patrol_wait_s` = 91
  AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0
  AND `object_state` = 0 AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL
  AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
  AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5
    AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '3840,5761'
    AND ABS(`x` - (-223.4)) < 0.00001 AND ABS(`y` - 48.33) < 0.00001 AND ABS(`z` - (-82.43)) < 0.00001) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5) = 3
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5 AND `idx` = 3) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 6) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 6 AND `idx` = 0
    AND `entry` = 5761 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-218.221)) < 0.00001 AND ABS(`y` - 51.42) < 0.00001 AND ABS(`z` - (-82.34)) < 0.00001) = 1;
SET @fit := @fit = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` >= 10000) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` >= 10000) = 0;
SELECT 'undo wailing_caverns 7/5' AS `row`, @fit AS `fits`;

UPDATE `ai_dungeon_step_unit` SET `seq` = 5, `idx` = 3
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 6 AND `idx` = 0 AND @fit = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 6 AND @fit = 1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 7 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10001
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 10007 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 7 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10001
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 10007 AND 19999 AND @fit = 1;
COMMIT;
