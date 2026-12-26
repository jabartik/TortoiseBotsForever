-- Restore the Blackrock Depths rows from before the throne approach trial.
-- Undo this trial before route-blackrock_depths-undo.sql when both are loaded.
-- Reload the plan after fits is 1.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` = 8) = '154:335315446201';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM
    `ai_dungeon_step_unit` WHERE `plan` = 'blackrock_depths' AND `leg` = 8) = '226:515834229109';
SELECT @fit AS `fits`;

UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 136 AND @fit = 1;
DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` = 135 AND @fit = 1;

UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 136 AND 153 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10001
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 10136 AND 10153 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 136 AND 153 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10001
  WHERE `plan` = 'blackrock_depths' AND `leg` = 8 AND `seq` BETWEEN 10136 AND 10153 AND @fit = 1;
COMMIT;
