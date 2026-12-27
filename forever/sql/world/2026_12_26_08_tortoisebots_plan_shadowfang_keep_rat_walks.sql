-- shadowfang_keep: map 33, 10 legs, 309 steps, 61 pull groups, 135 unit rows
-- The level 1 rats on these steps do not fight back.

START TRANSACTION;
SET @g_sfk_rat_walks := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1) = '1:2781036272'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 0 AS `leg`, 1 AS `seq`, -232.67999267578125e0 AS `x`, 2111.820068359375e0 AS `y`,
    76.97000122070312e0 AS `z`, 10e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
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
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1) = '1:727986321'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 0 AS `leg`, 1 AS `seq`, 0 AS `idx`, -232.68299865722656e0 AS `x`,
    2111.820068359375e0 AS `y`, 76.9739990234375e0 AS `z`
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 1;
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`,
  'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))),
  0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1) = '1:72735102'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 3 AS `leg`, 1 AS `seq`, -212.1999969482422e0 AS `x`, 2295.340087890625e0 AS `y`,
    96.01000213623047e0 AS `z`, 10e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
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
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1) = '1:509163204'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 3 AS `leg`, 1 AS `seq`, 0 AS `idx`, -212.1999969482422e0 AS `x`,
    2295.340087890625e0 AS `y`, 96.01300048828125e0 AS `z`
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 1;
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`,
  `object_state`, QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`,
  'N'), IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))),
  0)) FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4) = '1:1466785071'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 7 AS `leg`, 4 AS `seq`, -179.13999938964844e0 AS `x`, 2184.820068359375e0 AS `y`,
    97.26000213623047e0 AS `z`, 10e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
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
SET @g_sfk_rat_walks := @g_sfk_rat_walks = 1 AND (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',',
  QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)), 256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4) = '1:80415449'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 7 AS `leg`, 4 AS `seq`, 0 AS `idx`, -180.9949951171875e0 AS `x`,
    2185.139892578125e0 AS `y`, 97.64900207519531e0 AS `z`
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 1;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT
  '2026_12_26_08_tortoisebots_plan_shadowfang_keep_rat_walks.sql', 33, @g_sfk_rat_walks = 0 FROM DUAL ON DUPLICATE KEY
  UPDATE `skipped` = LEAST(`skipped`, @g_sfk_rat_walks = 0);
SELECT @g_sfk_rat_walks AS guard_expect_1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 0 AND `seq` = 1 AND @g_sfk_rat_walks = 1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 3 AND `seq` = 1 AND @g_sfk_rat_walks = 1;

UPDATE `ai_dungeon_step` SET `kind` = 'move', `radius` = 0, `entries` = '', `comment` = 'walk past the rat'
WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4 AND @g_sfk_rat_walks = 1;
DELETE FROM `ai_dungeon_step_unit`
WHERE `plan` = 'shadowfang_keep' AND `leg` = 7 AND `seq` = 4 AND @g_sfk_rat_walks = 1;

COMMIT;
