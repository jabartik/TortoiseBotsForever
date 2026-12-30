-- Shadowfang Keep walker trial. Use a fresh instance for each attempt.
-- Copy this plan's rows from ai_dungeon_step and ai_dungeon_step_unit before applying.
-- Record the printed fits value. If it is 0, the rows differ and the trial makes no change.
-- Run .tb plan reload and check for swapped=yes and units_refused=0.
-- Enter and bind the party, then run .tb run prekill <lead> shadowfang_keep before 42.
-- Bring the party along the cleared route to the approach to 2/0 (-229.406, 2272.550, 75.083).
-- Run .tb run start <lead> shadowfang_keep from step 42 until step 47.
-- Index 43 is the pack (2/1) and 44 is the patrol (2/2). Until step 47 stops before index 46.
-- Make one attempt with the walker in range at index 44 and one with it away. The away attempt must wait for it.
-- Pass if the walker dies by the end of 2/2, and the segment finishes with no pause or skip.
-- If the walker joins the pack fight, use a fresh instance and prekill and start at index 44 to test the patrol row.
-- After the try, apply wanderers-shadowfang_keep-undo.sql and reload the plan again.

-- Spawn 20300842 (entry 3854) passes 4.1 yd from the pack point. It already has its own pull at 2/2.
-- Remove 3854 from the pack's entries. One 158.54 s circuit plus 10%, rounded up, gives the 175 s wait at 2/2.
-- The tolerance is smaller than the difference between adjacent stored FLOAT values at these coordinates.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1
    AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '3875,3857,2110,3854' AND `comment` = 'pull group 0'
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
      AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL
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
SELECT 'shadowfang_keep 2/1 and 2/2' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `entries` = '3875,3857,2110'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 175
WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 2 AND @fit = 1;
COMMIT;
