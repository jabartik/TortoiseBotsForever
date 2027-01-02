-- dire_maul_west leg 3 seq 25 (14399 Arcane Torrent and three 14400 followers at -38.51 631.68):
-- the followers now walk the leader's 803001740 patrol (about 61 s a round), so the plain pull at the
-- old spot waits 60 s and skips. The row becomes a stand pull from a stand 27 yd south of the patrol
-- point; it waits for the patrol (180 s) and keeps the other 14399 group (lane 803000000) 30 yd clear.
-- One content guard over the two step rows; one transaction. Safe to rerun.
START TRANSACTION;
SET @g_dmw_torrent := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`,
  QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` IN (24,25)) = '2:6587528149'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'dire_maul_west' AS `plan`, 3 AS `leg`, 24 AS `seq`, -32.06700134277344e0 AS `x`, 576e0 AS `y`,
    -23.218000411987305e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'dire_maul_west', 3, 25, -38.5099983215332e0, 631.6799926757812e0, -24.68000030517578e0, 5.5e0, NULL,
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
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2027_01_01_01_tortoisebots_plan_dire_maul_west_torrent_patrol.sql', 429, @g_dmw_torrent = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_dmw_torrent = 0);
SELECT @g_dmw_torrent AS guard_expect_1;
UPDATE `ai_dungeon_step` SET `x` = -35.406, `y` = 604.859, `z` = -23.218,
  `comment` = 'pull group 11 stand: 27.0 yd from the patrol point, 27.5 yd from the 803000000 lane'
  WHERE @g_dmw_torrent = 1 AND `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 24;
UPDATE `ai_dungeon_step` SET `radius` = 8, `flags` = 8192, `patrol_wait_s` = 180,
  `patrol_clear_yd` = 30,
  `comment` = 'pull group 11: stand pull waits for the 14399 patrol formation (lap about 61 s)'
  WHERE @g_dmw_torrent = 1 AND `plan` = 'dire_maul_west' AND `leg` = 3 AND `seq` = 25;
COMMIT;
