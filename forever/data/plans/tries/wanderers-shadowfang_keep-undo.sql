-- Undo the Shadowfang Keep walker trial after the run stops.
-- Record the printed fits value. If it is 0, the rows differ and the undo makes no change.
-- If it is 1, run .tb plan reload and check for swapped=yes and units_refused=0.

START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1
    AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '3875,3857,2110' AND `comment` = 'pull group 0'
    AND ABS(`x` - (-246.92999267578125)) < 0.000001 AND ABS(`y` - 2285.4599609375) < 0.000001
    AND ABS(`z` - 75.2300033569336) < 0.000001 AND ABS(`radius` - 27) < 0.000001
    AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL
    AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL);
SET @fit := @fit = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
    WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 2
      AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '3854' AND `comment` = 'pull group 1'
      AND ABS(`x` - (-246.91000366210938)) < 0.000001 AND ABS(`y` - 2293.830078125) < 0.000001
      AND ABS(`z` - 75) < 0.000001 AND ABS(`radius` - 10) < 0.000001
      AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
      AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0 AND `ledge` IS NULL
      AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` = 175 AND `patrol_clear_yd` IS NULL
      AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1) = 10
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1 AND `entry` = 3854) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 2) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 2 AND `idx` = 0 AND `entry` = 3854
      AND ABS(`x` - (-246.91099548339844)) < 0.000001 AND ABS(`y` - 2293.830078125) < 0.000001
      AND ABS(`z` - 74.9990005493164) < 0.000001
      AND `role` = 'pack' AND `comment` = '') = 1;
SELECT 'undo shadowfang_keep 2/1 and 2/2' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `entries` = '3875,3857,2110,3854'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = NULL
WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 2 AND @fit = 1;
COMMIT;
