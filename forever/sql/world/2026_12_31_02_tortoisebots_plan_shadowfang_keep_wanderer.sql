-- shadowfang_keep leg 2 seq 1 names the walking 3854 in its pack list; the next pull leg 2 seq 2
-- already binds that same spawn (20300842) and kills it, so 3854 leaves the pack list here.
-- One content guard over leg 2 seq 1 (forever/tools/route_guard.py); one transaction.
START TRANSACTION;
SET @g_sfk_pack_wanderer := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1) = '1:1813875717'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'shadowfang_keep' AS `plan`, 2 AS `leg`, 1 AS `seq`, -246.92999267578125e0 AS `x`, 2285.4599609375e0 AS `y`,
    75.2300033569336e0 AS `z`, 27e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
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
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2026_12_31_02_tortoisebots_plan_shadowfang_keep_wanderer.sql', 33, @g_sfk_pack_wanderer = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_sfk_pack_wanderer = 0);
SELECT @g_sfk_pack_wanderer AS guard_expect_1;
UPDATE `ai_dungeon_step` SET `entries` = '3875,3857,2110'
  WHERE @g_sfk_pack_wanderer = 1 AND `plan` = 'shadowfang_keep' AND `leg` = 2 AND `seq` = 1
    AND `entries` = '3875,3857,2110,3854';
COMMIT;
