-- Undo brd-group11.sql. Checks steps and units in leg 0.
-- Can run before or after either other Blackrock Depths undo. Reload the plan when fits is 1.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000
    + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
    'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 0) = '85:184403564971';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 0) = '121:247595769097';
SELECT @fit AS `fits`;

DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1
    AND `seq` IN (26, 29, 31, 35, 37, 38, 39, 83, 84);

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 27 AND 82;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 27 AND 82;

UPDATE `ai_dungeon_step` SET `seq` = 75
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10027;
UPDATE `ai_dungeon_step_unit` SET `seq` = 75
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10027;

UPDATE `ai_dungeon_step` SET `seq` = 74
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10028;
UPDATE `ai_dungeon_step_unit` SET `seq` = 74
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10028;

UPDATE `ai_dungeon_step` SET `seq` = 28
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10032;
UPDATE `ai_dungeon_step_unit` SET `seq` = 28
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10032;

UPDATE `ai_dungeon_step` SET `seq` = 29
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10033;
UPDATE `ai_dungeon_step_unit` SET `seq` = 29
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10033;

UPDATE `ai_dungeon_step` SET `seq` = 27
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10034;
UPDATE `ai_dungeon_step_unit` SET `seq` = 27
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10034;

UPDATE `ai_dungeon_step` SET `seq` = 26
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10036;
UPDATE `ai_dungeon_step_unit` SET `seq` = 26
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10036;

UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10030;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` = 10030;

UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10009
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 10040 AND 10082;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10009
  WHERE `plan` = 'blackrock_depths' AND `leg` = 0 AND @fit = 1 AND `seq` BETWEEN 10040 AND 10082;
COMMIT;
