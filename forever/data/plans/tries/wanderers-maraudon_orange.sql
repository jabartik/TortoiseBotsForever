-- Maraudon Orange patrol trial. Save the step and unit rows, apply with no active runs, and stop if fits is 0.
-- Run .tb plan reload and check for swapped=yes and units_refused=0.
-- In each fresh instance enter and bind the party, then run .tb run prekill <lead> maraudon_orange before 756.
-- Bring the party along the cleared route to the approach at 154.4, -274.933, -167.328 (4/151).
-- Run .tb run start <lead> maraudon_orange from step 756 until step 759.
-- The approach is index 756 and the patrol is 757 (4/152). Until step 759 stops before index 758.
-- Make one attempt with the patrol in range at its row and one with it away at its row.
-- Pass if all five walkers die by the end of 4/152 with no pause or skip. The away attempt must wait for them.
-- Apply the undo file after the trial, check fits=1, and reload the plan.

-- The five walkers already have their own pull. The 73.33 s round of path 800565010 plus 10% rounds up to 81 s.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152
    AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '11784,11783' AND `comment` = 'pull group 15'
    AND ABS(`x` - 179.41) < 0.00005 AND ABS(`y` - (-287.14)) < 0.00005 AND ABS(`z` - (-171.02)) < 0.00005
    AND `radius` = 5 AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `flags` = 0 AND `timeout_s` = 0
    AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0 AND `object_state` = 0
    AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL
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
SELECT 'maraudon_orange 4/152' AS `row`, @fit AS `fits`;

UPDATE `ai_dungeon_step` SET `patrol_wait_s` = 81
  WHERE `plan` = 'maraudon_orange' AND `leg` = 4 AND `seq` = 152 AND @fit = 1;
COMMIT;
