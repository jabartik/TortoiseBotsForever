START TRANSACTION;
SET @g_strat_boss_door := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` IN (6,7)) = '2:7175566320'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'stratholme_undead' AS `plan`, 5 AS `leg`, 6 AS `seq`, 4032.7900390625e0 AS `x`, -3333.02001953125e0 AS `y`,
    115.06099700927734e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'stratholme_undead', 5, 7, 4035.830078125e0, -3336.31005859375e0, 115.14399719238281e0, 0e0, NULL,
    NULL, NULL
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
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 2;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_04_tortoisebots_plan_stratholme_undead_boss_door.sql', 329, @g_strat_boss_door = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_strat_boss_door = 0);
SELECT @g_strat_boss_door AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `x` = 4032.7, `y` = -3360.5, `z` = 115.054
WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` = 6 AND `kind` = 'move'
  AND @g_strat_boss_door = 1;

UPDATE `ai_dungeon_step` SET `door` = 175796
WHERE `plan` = 'stratholme_undead' AND `leg` = 5 AND `seq` = 7 AND `kind` = 'boss' AND `entry` = 10440
  AND @g_strat_boss_door = 1;

COMMIT;
