-- Wailing Caverns patrol trial. Use a fresh instance for each attempt.
-- 1. Copy the route's step and unit rows, apply this file, and record fits (1 = applied, 0 = no change).
-- 2. Run .tb plan reload and check for swapped=yes and units_refused=0.
-- 3. Enter and bind the party, then run .tb run prekill <lead> wailing_caverns before 75.
-- 4. Bring the party to the cleared pull at 7/4 (-265.25, 40.55, -87.55).
-- 5. Run .tb run start <lead> wailing_caverns from step 75 until step 79.
-- Index 75 is the pack (7/5) and 76 is the patrol (7/6). Until step 79 stops before index 78.
-- Make one attempt with the walker in range at index 76 and one with it away. The away attempt must wait for it.
-- Pass if the walker dies by the end of 7/6 and the segment finishes with no pause or skip.
-- If the walker joins the pack fight, use a fresh instance and prekill and start at index 76 to test the patrol row.
-- Apply the undo file, check fits=1, and reload the plan after the trial.

-- The walker (spawn 20038116) starts 6.0 yd from the pack point. Its 82.27 s round plus 10% rounds up to 91 s.
-- The other 5761 stays with the pack, so 5761 must stay in the pack's entries.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5
  AND `kind` = 'pull' AND `entry` = 0 AND `entries` = '3840,5761' AND `comment` = 'pull group 3'
  AND ABS(`x` - (-223.4)) < 0.00001 AND ABS(`y` - 48.33) < 0.00001 AND ABS(`z` - (-82.43)) < 0.00001
  AND ABS(`radius` - 18.2) < 0.00001 AND `flags` = 0 AND `timeout_s` = 0
  AND `item` = 0 AND `param` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0 AND `vendor_count` = 0
  AND `object_state` = 0 AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL AND `patrol_wait_s` IS NULL
  AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL
  AND `hook` IS NULL AND `ledge` IS NULL);
SET @fit := @fit = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5) = 4
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5 AND `idx` = 3
    AND `entry` = 5761 AND `role` = 'pack' AND `comment` = ''
    AND ABS(`x` - (-218.221)) < 0.00001 AND ABS(`y` - 51.42) < 0.00001 AND ABS(`z` - (-82.34)) < 0.00001) = 1;
SET @fit := @fit = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` >= 10000) = 0
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` >= 10000) = 0;
SELECT 'wailing_caverns 7/5' AS `row`, @fit AS `fits`;

-- Move the later rows through unused numbers to avoid primary key collisions.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 6 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 10006 AND 19999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 6 AND 9999 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` BETWEEN 10006 AND 19999 AND @fit = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `entries`, `comment`, `patrol_wait_s`)
  SELECT 'wailing_caverns', 7, 6, 'pull', -218.221, 51.42, -82.34, 10, '5761', 'Separate patrol pull', 91
  FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 6, `idx` = 0
  WHERE `plan` = 'wailing_caverns' AND `leg` = 7 AND `seq` = 5 AND `idx` = 3 AND @fit = 1;
COMMIT;
