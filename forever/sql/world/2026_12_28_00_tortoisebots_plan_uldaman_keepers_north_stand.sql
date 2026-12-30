-- Spawn 20027508 was out of sight at the north stand and joined combat on the walk to the next stand.
-- One content guard over leg 9 seq 9 (forever/tools/route_guard.py); one transaction.
START TRANSACTION;
SET @g_uld_keepers_north_stand := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`),
  `leg`, `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`,
  'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))),
  0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'uldaman' AND `leg` = 9 AND `seq` = 9) = '1:330352166'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'uldaman' AS `plan`, 9 AS `leg`, 9 AS `seq`, 13.125e0 AS `x`, 268e0 AS `y`, -35.784000396728516e0 AS `z`,
    0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`, NULL AS `patrol_clear_yd`
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01
  AND ABS(a.`radius` - e.`radius`) <= 0.01
  AND (ABS(a.`stand_leash_yd` - e.`stand_leash_yd`) <= 0.01
    OR (a.`stand_leash_yd` IS NULL AND e.`stand_leash_yd` IS NULL))
  AND (ABS(a.`step_off_yd` - e.`step_off_yd`) <= 0.01
    OR (a.`step_off_yd` IS NULL AND e.`step_off_yd` IS NULL))
  AND (ABS(a.`patrol_clear_yd` - e.`patrol_clear_yd`) <= 0.01
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 1;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_28_00_tortoisebots_plan_uldaman_keepers_north_stand.sql', 70, @g_uld_keepers_north_stand = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_uld_keepers_north_stand = 0);
SELECT @g_uld_keepers_north_stand AS guard_expect_1;

UPDATE `ai_dungeon_step`
SET `x` = 13.000, `y` = 247.500, `z` = -34.400
WHERE @g_uld_keepers_north_stand = 1 AND `plan` = 'uldaman' AND `leg` = 9 AND `seq` = 9 AND `kind` = 'move';

COMMIT;
