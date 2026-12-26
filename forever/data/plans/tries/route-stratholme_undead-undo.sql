-- Restore the played route after the trial. A fit of 0 leaves the rows as found.
-- Reload with .tb plan reload after restoring the rows.

START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
    QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`,
    `vendor`, `vendor_item`, `vendor_count`, `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000
    + 0.5) AS SIGNED), 'N'), IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`,
    'N'), IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step` WHERE `plan` = 'stratholme_undead' AND `leg` IN (0,1,2)) =
    '365:784916402530';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
    `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED), QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
    WHERE `plan` = 'stratholme_undead' AND `leg` IN (0,1,2)) = '277:611504105339';
SELECT 'undo stratholme_undead' AS `route`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `patrol_wait_s` = NULL, `timeout_s` = 600
  WHERE `plan` = 'stratholme_undead' AND `leg` = 1 AND `seq` = 65 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `x` = 3922.77, `y` = -3547.92, `z` = 134.288
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 8 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `x` = 3922.77, `y` = -3547.92, `z` = 134.288
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 9 AND @fit = 1;
UPDATE `ai_dungeon_step` SET `flags` = 67117184, `rest_mana_pct` = NULL,
    `comment` = 'Group 0, allow fallback and fight back at seq 5, path clearance 7 yd'
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 11 AND @fit = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'stratholme_undead', 0, 77, 0, 10405, 3544.56, -3418.9, 135.078, 'patrol', ''
  FROM DUAL WHERE @fit = 1;
INSERT INTO `ai_dungeon_step_unit` (`plan`, `leg`, `seq`, `idx`, `entry`, `x`, `y`, `z`, `role`, `comment`)
  SELECT 'stratholme_undead', 0, 82, 0, 10405, 3543.17, -3421.47, 135.277, 'patrol', ''
  FROM DUAL WHERE @fit = 1;
COMMIT;
