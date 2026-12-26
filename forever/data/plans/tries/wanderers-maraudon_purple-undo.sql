-- Undo the Maraudon Purple trial after the run has stopped. Compare the restored rows with the backup.
-- Record `fits`. If it is 0, stop. If it is 1, run .tb plan reload and check for swapped=yes and units_refused=0.

START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` IN (54, 55)
    AND HEX(`kind`) = HEX('pull') AND `entry` = 0 AND `item` = 0 AND `param` = 0
    AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0
    AND `vendor_count` = 0 AND `object_state` = 0 AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL
    AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
    AND `hook` IS NULL AND `ledge` IS NULL AND (
      (`seq` = 54 AND HEX(`entries`) = HEX('11789') AND HEX(`comment`) = HEX('pull group 6')
        AND ABS(`x` - 178.690) < 0.0001 AND ABS(`y` - (-289.830)) < 0.0001 AND ABS(`z` - (-171.150)) < 0.0001
        AND `radius` = 5 AND `patrol_wait_s` IS NULL) OR
      (`seq` = 55 AND HEX(`entries`) = HEX('11783,11784') AND HEX(`comment`) = HEX('Patrol after group 6')
        AND ABS(`x` - 176.570) < 0.0001 AND ABS(`y` - (-286.029)) < 0.0001 AND ABS(`z` - (-171.042)) < 0.0001
        AND `radius` = 10 AND `patrol_wait_s` = 81))) = 2
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54) = 5
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 55) = 5
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 55
      AND HEX(`role`) = HEX('pack') AND HEX(`comment`) = HEX('') AND (
        (`idx` = 0 AND `entry` = 11783 AND ABS(`x` - 178.502) < 0.0001
          AND ABS(`y` - (-288.214)) < 0.0001 AND ABS(`z` - (-171.021)) < 0.0001) OR
        (`idx` = 1 AND `entry` = 11783 AND ABS(`x` - 180.706) < 0.0001
          AND ABS(`y` - (-289.119)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001) OR
        (`idx` = 2 AND `entry` = 11784 AND ABS(`x` - 176.570) < 0.0001
          AND ABS(`y` - (-286.029)) < 0.0001 AND ABS(`z` - (-171.042)) < 0.0001) OR
        (`idx` = 3 AND `entry` = 11783 AND ABS(`x` - 179.510) < 0.0001
          AND ABS(`y` - (-285.758)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001) OR
        (`idx` = 4 AND `entry` = 11783 AND ABS(`x` - 181.745) < 0.0001
          AND ABS(`y` - (-286.589)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001))) = 5
  AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_step` WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000)
  AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND (`seq` >= 10000 OR (`seq` = 54 AND `idx` >= 5)));
SELECT 'undo maraudon_purple 3/54' AS `row`, @fit AS `fits`;

UPDATE `ai_dungeon_step_unit` SET `seq` = 54, `idx` = `idx` + 5
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 55 AND @fit = 1;
DELETE FROM `ai_dungeon_step` WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 55 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '11789,11783,11784'
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54 AND @fit = 1;

-- Use the empty range above 10000 so the renumbering cannot collide with an existing key.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` > 55 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10001
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` > 55 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10001
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000 AND @fit = 1;
COMMIT;
