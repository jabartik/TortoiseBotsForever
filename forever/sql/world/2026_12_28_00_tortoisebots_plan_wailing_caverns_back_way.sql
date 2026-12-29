-- wailing_caverns: map 43, 31 legs, 303 steps, 87 pull groups, 193 unit rows
-- Leg 20 gets the walk point 34.8 473.7 -66.3 (the leg 5 seq 0 row) before the long point to -151.1 414.4 -72.6.
-- The approach hop cap stops before a point behind the cave loop; the party walked this way on foot.
-- The old rows of the leg move up one seq. The new hop carries the wade flag (the wet corridor); the old
-- point's hop now follows the dry leg 5 rows, so its wade flag is cleared.
-- One content guard over leg 20 (forever/tools/route_guard.py); one transaction.
START TRANSACTION;
SET @g_wc_back_way := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'wailing_caverns' AND `leg` = 20) = '11:25534512516'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'wailing_caverns' AS `plan`, 20 AS `leg`, 0 AS `seq`, -21.299999237060547e0 AS `x`,
    183.39999389648438e0 AS `y`, -103.5999984741211e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`,
    NULL AS `step_off_yd`, NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'wailing_caverns', 20, 1, -151.10000610351562e0, 414.3999938964844e0, -72.5999984741211e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 2, -125.5999984741211e0, 411.54998779296875e0, -72.6500015258789e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 3, -109.0199966430664e0, 450.7699890136719e0, -72.4000015258789e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 4, -80.02999877929688e0, 471.57000732421875e0, -66.87000274658203e0, 0e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 5, -62.88999938964844e0, 475.7200012207031e0, -59.33000183105469e0, 0e0, NULL,
    NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 6, -42.150001525878906e0, 476.29998779296875e0, -55.66999816894531e0, 0e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 7, -18.600000381469727e0, 493.6000061035156e0, -54.900001525878906e0, 0e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 8, 20.100000381469727e0, 523.0999755859375e0, -57.150001525878906e0, 0e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 9, 27.700000762939453e0, 504e0, -60.099998474121094e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'wailing_caverns', 20, 10, 34.79999923706055e0, 473.70001220703125e0, -66.30000305175781e0, 0e0,
    NULL, NULL, NULL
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
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 11;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_28_00_tortoisebots_plan_wailing_caverns_back_way.sql', 43, @g_wc_back_way = 0 FROM DUAL ON DUPLICATE
  KEY UPDATE `skipped` = LEAST(`skipped`, @g_wc_back_way = 0);
SELECT @g_wc_back_way AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `flags` = 0
  WHERE @g_wc_back_way = 1 AND `plan` = 'wailing_caverns' AND `leg` = 20 AND `seq` = 1;
UPDATE `ai_dungeon_step` SET `seq` = `seq` + 100
  WHERE @g_wc_back_way = 1 AND `plan` = 'wailing_caverns' AND `leg` = 20 AND `seq` BETWEEN 1 AND 10;
UPDATE `ai_dungeon_step` SET `seq` = `seq` - 99
  WHERE @g_wc_back_way = 1 AND `plan` = 'wailing_caverns' AND `leg` = 20 AND `seq` BETWEEN 101 AND 110;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `flags`, `timeout_s`, `entries`, `comment`)
  SELECT 'wailing_caverns', 20, 1, 'move', 0, 34.8, 473.7, -66.3, 0, 0, 0, 131072, 0, '', 'back (way round the cave on foot)'
  FROM DUAL WHERE @g_wc_back_way = 1;

COMMIT;
