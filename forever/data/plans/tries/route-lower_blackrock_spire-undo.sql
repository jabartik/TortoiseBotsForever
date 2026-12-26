-- Restore the original pit B stand pull after the trial. A fit of 0 leaves the route as found.
-- Run .tb plan reload after the restore.
START TRANSACTION;
SET @fit := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
    QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`radius` * 1000 + 0.5) AS SIGNED), `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
    `object_state`, QUOTE(`ledge`), IFNULL(CAST(FLOOR(`stand_leash_yd` * 1000 + 0.5) AS SIGNED), 'N'),
    IFNULL(CAST(FLOOR(`step_off_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`patrol_wait_s`, 'N'),
    IFNULL(CAST(FLOOR(`patrol_clear_yd` * 1000 + 0.5) AS SIGNED), 'N'), IFNULL(`pull_no_healer`, 'N'),
    IFNULL(`rest_hp_pct`, 'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`),
    QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step` WHERE `plan` = 'lower_blackrock_spire') = '535:1127444733413';
SET @fit := @fit = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
    QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, CAST(FLOOR(`x` * 1000 + 0.5) AS SIGNED),
    CAST(FLOOR(`y` * 1000 + 0.5) AS SIGNED), CAST(FLOOR(`z` * 1000 + 0.5) AS SIGNED),
    QUOTE(`role`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step_unit` WHERE `plan` = 'lower_blackrock_spire') = '348:774358779876';
SELECT 'lower_blackrock_spire 1/7 undo' AS `row`, @fit AS `fits`;
UPDATE `ai_dungeon_step` SET `flags` = 67117056, `param` = 30, `step_off_yd` = 3
  WHERE `plan` = 'lower_blackrock_spire' AND `leg` = 1 AND `seq` = 7 AND @fit = 1;
COMMIT;
