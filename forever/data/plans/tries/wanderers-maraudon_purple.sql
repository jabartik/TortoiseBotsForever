-- Maraudon Purple patrol trial. Use a fresh instance for each attempt.
-- 1. Save the plan's step and unit rows, then apply this file. Record `fits`. If it is 0, stop.
-- 2. Run .tb plan reload and check for swapped=yes and units_refused=0.
-- 3. Enter and bind the party, then run .tb run prekill <lead> maraudon_purple before 962.
-- 4. Bring the party along the cleared route to 3/53 (158.933, -320.0, -173.195).
-- 5. Run .tb run start <lead> maraudon_purple from step 962 until step 966.
-- Index 962 is the pack (3/54) and 963 is the patrol (3/55). Until step 966 stops before index 965.
-- Make one attempt with the patrol in range at index 963 and one with it away. The away attempt must wait for it.
-- Pass if all five walkers die by the end of 3/55 and the segment finishes with no pause or skip.
-- If the patrol joins the pack fight, use a fresh instance and prekill and start at index 963 to test the patrol row.
-- After the trial, apply wanderers-maraudon_purple-undo.sql, check `fits`, and reload the plan again.

-- All five walkers share leader spawn 20056501 and path 800565010, which passes within 2 yd of the approach.
-- Put them in one pull at the leader's spawn with a 10 yd radius. The 73.33 s round plus 10% rounds up to 81 s.
START TRANSACTION;
SET @fit := (SELECT COUNT(*) FROM `ai_dungeon_step`
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54
    AND HEX(`kind`) = HEX('pull') AND HEX(`entries`) = HEX('11789,11783,11784') AND `entry` = 0
    AND ABS(`x` - 178.690) < 0.0001 AND ABS(`y` - (-289.830)) < 0.0001 AND ABS(`z` - (-171.150)) < 0.0001
    AND `radius` = 5 AND HEX(`comment`) = HEX('pull group 6') AND `item` = 0 AND `param` = 0
    AND `flags` = 0 AND `timeout_s` = 0 AND `door` = 0 AND `vendor` = 0 AND `vendor_item` = 0
    AND `vendor_count` = 0 AND `object_state` = 0 AND `stand_leash_yd` IS NULL AND `step_off_yd` IS NULL
    AND `patrol_wait_s` IS NULL AND `patrol_clear_yd` IS NULL AND `pull_no_healer` IS NULL
    AND `rest_hp_pct` IS NULL AND `rest_mana_pct` IS NULL AND `hook` IS NULL AND `ledge` IS NULL) = 1
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54) = 10
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54
      AND HEX(`role`) = HEX('pack') AND HEX(`comment`) = HEX('') AND (
        (`idx` = 5 AND `entry` = 11783 AND ABS(`x` - 178.502) < 0.0001
          AND ABS(`y` - (-288.214)) < 0.0001 AND ABS(`z` - (-171.021)) < 0.0001) OR
        (`idx` = 6 AND `entry` = 11783 AND ABS(`x` - 180.706) < 0.0001
          AND ABS(`y` - (-289.119)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001) OR
        (`idx` = 7 AND `entry` = 11784 AND ABS(`x` - 176.570) < 0.0001
          AND ABS(`y` - (-286.029)) < 0.0001 AND ABS(`z` - (-171.042)) < 0.0001) OR
        (`idx` = 8 AND `entry` = 11783 AND ABS(`x` - 179.510) < 0.0001
          AND ABS(`y` - (-285.758)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001) OR
        (`idx` = 9 AND `entry` = 11783 AND ABS(`x` - 181.745) < 0.0001
          AND ABS(`y` - (-286.589)) < 0.0001 AND ABS(`z` - (-171.019)) < 0.0001))) = 5
  AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_step` WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000)
  AND NOT EXISTS (SELECT 1 FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND (`seq` >= 10000 OR (`seq` = 54 AND `idx` > 9)));
SELECT 'maraudon_purple 3/54' AS `row`, @fit AS `fits`;

-- Use the empty range above 10000 so the renumbering cannot collide with an existing key.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` > 54 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9999
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` > 54 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9999
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` >= 10000 AND @fit = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `radius`, `entries`, `comment`, `patrol_wait_s`)
  SELECT 'maraudon_purple', 3, 55, 'pull', 176.570, -286.029, -171.042, 10, '11783,11784', 'Patrol after group 6', 81
  FROM DUAL WHERE @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 55, `idx` = `idx` - 5
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54 AND `idx` BETWEEN 5 AND 9 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `entries` = '11789'
  WHERE `plan` = 'maraudon_purple' AND `leg` = 3 AND `seq` = 54 AND @fit = 1;
COMMIT;
