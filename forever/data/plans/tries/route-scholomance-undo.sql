-- Undo the Scholomance trial only when all trial rows and their units match.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` =
    'scholomance') = '542:1196624373390';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
    `ai_dungeon_step_unit` WHERE `plan` = 'scholomance') = '281:602517012629';
SELECT 'scholomance' AS `route`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET
    `x` = 261.0,
    `y` = 67.0,
    `z` = 110.0,
    `comment` = 'rest to the full lines before the walker row',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 34 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 68 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 205.0,
    `y` = 150.0,
    `z` = 109.79499816894531,
    `comment` = 'rest to the full lines before group 31'
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 95 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 205.0,
    `y` = 150.0,
    `z` = 109.79499816894531,
    `comment` = 'rest to the full lines before group 32',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 98 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 0 AND `seq` = 107 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 1 AND `seq` = 8 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 115 215 115'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 9 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 115 215 115'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 14 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 115 215 115'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 19 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '196.8 103.1 209.1 118.8'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 28 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 200.0,
    `y` = 130.0,
    `z` = 109.79000091552734,
    `comment` = 'west B: fight point at the ramp mouth'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 32 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `ledge` = '190 104 215 104',
    `rest_mana_pct` = NULL,
    `comment` = 'west B: what west A left, about 2, fight at the ramp mouth'
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 34 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 174.0,
    `y` = 70.0,
    `z` = 104.8499984741211,
    `comment` = 'rest to the full lines before the third Student',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 58 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 136.0,
    `y` = 61.0,
    `z` = 102.9000015258789,
    `comment` = 'rest to the full lines at the stand before pull 48',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 64 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 114.0,
    `y` = 60.0,
    `z` = 100.51599884033203,
    `comment` = 'rest to the full lines at the stand before pull 50',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 67 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 92.0,
    `y` = 70.0,
    `z` = 98.54000091552734,
    `comment` = 'rest to the full lines at the stand before pull 54',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 73 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 100.0,
    `y` = 84.0,
    `z` = 98.53099822998047,
    `comment` = 'rest to the full lines at the stand before pull 58',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 79 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `x` = 98.0,
    `y` = 96.0,
    `z` = 98.06700134277344,
    `comment` = 'rest to the full lines at the stand before pull 61',
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 82 AND @fit = 1;
UPDATE `ai_dungeon_step` SET
    `flags` = 1048576
  WHERE `plan` = 'scholomance' AND `leg` = 2 AND `seq` = 97 AND @fit = 1;
COMMIT;
