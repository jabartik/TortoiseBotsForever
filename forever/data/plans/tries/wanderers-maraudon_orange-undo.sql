-- Undo the Maraudon Orange trial after the run stops. Record fits and stop if it is 0.
-- Check the restored rows against the backup and run .tb plan reload. Check for swapped=yes and units_refused=0.

START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152
    AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '11784,11783' AND `comment` = 'pull group 15'
    AND ABS(`x` - 179.41) < 0.00005 AND ABS(`y` - (-287.14)) < 0.00005 AND ABS(`z` - (-171.02)) < 0.00005
    AND `radius` = 5 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` = 81 AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152) = 5
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152
      AND `role` = 'pack' AND `comment` = '' AND (
        (`idx` = 0 AND `entry` = 11784 AND ABS(`x` - 176.570) < 0.00005
          AND ABS(`y` - (-286.029)) < 0.00005 AND ABS(`z` - (-171.042)) < 0.00005) OR
        (`idx` = 1 AND `entry` = 11783 AND ABS(`x` - 178.502) < 0.00005
          AND ABS(`y` - (-288.214)) < 0.00005 AND ABS(`z` - (-171.021)) < 0.00005) OR
        (`idx` = 2 AND `entry` = 11783 AND ABS(`x` - 181.745) < 0.00005
          AND ABS(`y` - (-286.589)) < 0.00005 AND ABS(`z` - (-171.019)) < 0.00005) OR
        (`idx` = 3 AND `entry` = 11783 AND ABS(`x` - 179.510) < 0.00005
          AND ABS(`y` - (-285.758)) < 0.00005 AND ABS(`z` - (-171.019)) < 0.00005) OR
        (`idx` = 4 AND `entry` = 11783 AND ABS(`x` - 180.706) < 0.00005
          AND ABS(`y` - (-289.119)) < 0.00005 AND ABS(`z` - (-171.019)) < 0.00005))) = 5;
SELECT 'undo maraudon_orange 4/152' AS `row`, @fit AS `fits`;

UPDATE `ai_dungeon_step` SET `patrol_wait_s` = NULL
  WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152 AND @fit = 1;
COMMIT;
