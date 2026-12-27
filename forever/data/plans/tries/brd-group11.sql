-- Blackrock Depths group 11 trial, map 230. Use a fresh instance.
-- Can run alone or with route-blackrock_depths.sql and brd-throne.sql. Apply and undo in any order.
-- This trial checks steps and units in leg 0.
-- Back up both plan tables for this route. Apply and reload the plan when fits is 1.
-- Clear through step 25 for setup and keep the later pulls alive. Gather at (345.47, -116.64, -64.87).
-- Alone or with all three, start from step 26 until step 42. It plays steps 26 to 40, then stops before step 41.
-- From counts from 0. Until counts from 1 and stops before its row.
-- At step 27, check the full party is ready and makes first contact with 9018 on the boss row.
-- At steps 28, 30, 32, 33 and 34, record the first target and any group that joins early.
-- Check all three units clear on step 36. Record the tank and party path, sight, lowest health and any skipped pull.
-- Check the party walks back through the cleared lower floor. Use until step 86 to include the whole leg through step 84.
-- Keep the full rests at steps 26, 29, 31 and 35. Watch for 10117 when leaving group 29 for the rest at the boss point.
-- Apply brd-group11-undo.sql and reload after the trial.

-- Old step | Finding | Status | Evidence | Trial change
-- 26 | Group 11 skipped | Seen | Three pulls killed none of its units | Approach from group 12.
-- 26 | Later fights started early | Seen | Steps 75, 74, 30 engaged in order | Use their own rows before group 11.
-- 30 | Party health fell to 38% | Seen | Seven kills in one fight | Rest after 29 and 15, and before group 11.
-- 27-29 | Lower approach to 11 | Unproven | Step 27 was entered from the west | Clear 13, 14 and 12 first.
-- 31-34 | Walk passes group 29 | Offline | Live spawns 7.1 to 8.1 yd from steps 32-34 | Clear 29 before this walk.
-- 35-75 | Southern loop returns to lower floor | Played rows | The return ends at 74 and 75 | Keep both as moves.
-- Offline reach matches the group 11 homes and checks distance at the pull point. Formation data and walking mesh tiles
-- are unavailable here. The 27-to-26 path, sight and separation between pulls still need a live try.
-- The group 29 rest goes back to the cleared boss point. The rest tool flags 10117 near the start of that walk.
-- Runner checks also flag possible joins from the boss to group 16, group 29 to 10117, and groups 13 and 12 to later pulls.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000
    + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
    'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 0) = '76:171357223449';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 0) = '121:260229584485';
SELECT @fit AS `fits`;

-- Move the old row numbers out of range before assigning the new ones to avoid duplicate keys.
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 26 AND 75;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 26 AND 75;

UPDATE `ai_dungeon_step` SET `seq` = 27
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10075;
UPDATE `ai_dungeon_step_unit` SET `seq` = 27
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10075;

UPDATE `ai_dungeon_step` SET `seq` = 28
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10074;
UPDATE `ai_dungeon_step_unit` SET `seq` = 28
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10074;

UPDATE `ai_dungeon_step` SET `seq` = 32
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10028;
UPDATE `ai_dungeon_step_unit` SET `seq` = 32
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10028;

UPDATE `ai_dungeon_step` SET `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10029;
UPDATE `ai_dungeon_step_unit` SET `seq` = 33
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10029;

UPDATE `ai_dungeon_step` SET `seq` = 34
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10027;
UPDATE `ai_dungeon_step_unit` SET `seq` = 34
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10027;

UPDATE `ai_dungeon_step` SET `seq` = 36
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10026;
UPDATE `ai_dungeon_step_unit` SET `seq` = 36
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10026;

UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10030;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10030;

UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9991
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 10031 AND 10073;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9991
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 10031 AND 10073;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 26, 'rest', 345.47, -116.64, -64.87, 1048640, 'full rest before the boss'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 29, 'rest', 310.558, -146.251, -70.303, 1048640, 'rest after group 29 at the boss point'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 31, 'rest', 292.87, -116.52, -69.98, 1048640, 'full rest after group 15'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 35, 'rest', 315.71, -65.77, -75.99, 1048640, 'full rest after group 12'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 37, 'move', 315.71, -65.77, -75.99, 0, 'return through cleared group 12'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 38, 'move', 287.28, -89.93, -76.25, 0, 'return through cleared group 13'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 39, 'move', 292.87, -116.52, -69.98, 0, 'return through cleared group 15'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 83, 'move', 266.98, -145.95, -72.06, 0, 'walk through cleared group 29'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 0, 84, 'move', 310.558, -146.251, -70.303, 0, 'return to the boss room before the next leg'
  FROM DUAL WHERE @fit = 1;
COMMIT;
