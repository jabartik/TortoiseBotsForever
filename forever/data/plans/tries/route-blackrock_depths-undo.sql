-- Undo route-blackrock_depths.sql. Checks steps and units in legs 1 and 3.
-- Can run before or after either other Blackrock Depths undo. Reload the plan when fits is 1.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` *
    1000 + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`patrol_wait_s`, 'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`),
    `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step`
    WHERE `plan` = 'blackrock_depths' AND `leg` IN (1,3)) = '497:1081672251385';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'blackrock_depths' AND `leg` IN (1,3)) = '381:819182299164';
SELECT @fit AS `fits`;

DELETE FROM `ai_dungeon_step`
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` IN (77,79) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` IN (78,80) AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = 77
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` = 78 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = 77
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` = 78 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 80 AND 101 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 10002
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 10080 AND 10101 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` + 10000
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 80 AND 101 AND @fit = 1;
UPDATE `ai_dungeon_step_unit` SET `seq` = `seq` - 10002
  WHERE `plan` = 'blackrock_depths' AND `leg` = 3 AND `seq` BETWEEN 10080 AND 10101 AND @fit = 1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `flags` = 0, `comment` = 'pull group 37 approach'
  WHERE `plan` = 'blackrock_depths' AND `leg` = 1 AND `seq` = 188 AND @fit = 1;
COMMIT;
