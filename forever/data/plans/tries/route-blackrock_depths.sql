-- Blackrock Depths route trial, map 230. Use a fresh instance for each segment.
-- Back up the route rows, apply this file and reload the plan only when fits is 1.
-- Use the trial plan's numbered steps. Start counts from 0. Until counts from 1 and stops before its row.
-- For the rest and descent, use from step 263 until step 270. Gather at step 263 (589.9, -117.9, -39.7).
-- Watch the full rest, then record first contact, each joining group and lowest health on the descent.
-- For groups 18 and 19, use from step 590 until step 595. Gather at cleared group 17 (774.72, -310.71, -43.24).
-- Use the earlier rows for test setup. Keep groups 18, 19 and 21 alive at the start.
-- Watch shots from the two stands and where the party fights. Check that no runner brings the next group.
-- Use the undo file and reload after both trials.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` =
    'blackrock_depths') = '965:2138090751362';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
    `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths') = '928:2017185252964';
SELECT @fit AS `fits`;

UPDATE `ai_dungeon_step` SET `kind` = 'rest', `flags` = 1048640, `comment` = 'full rest before the descent'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 188 AND @fit = 1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 78 AND 99 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 9998
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 10078 AND 10099 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 78 AND 99 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 9998
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 10078 AND 10099 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 78
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` = 77 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 78
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` = 77 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 8192
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` IN (78,80) AND @fit = 1;
-- The first stand sits 30% along the line from cleared group 17 to group 18.
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 3, 77, 'move', 766.317, -300.711, -43.096, 64, 'stand for group 18'
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `x`, `y`, `z`, `flags`, `comment`)
  SELECT 'blackrock_depths', 3, 79, 'move', 746.71, -277.38, -42.76, 64, 'stand for group 19'
  FROM DUAL WHERE @fit = 1;
COMMIT;
