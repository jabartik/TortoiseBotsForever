-- stratholme_undead leg 2: the Service Entrance Gate starts the magistrate (10435) on his waypoint path from
-- 3663.2 -3619.1 to its end at 4068.7 -3536.0. His script clears the not-attackable flag only for a player within
-- 10 yd, so the party clears the packs on the way and walks to within 8 yd of that path end before his boss row.
-- Step rows 71-77 are rewritten (the packs first, then the approach move and the boss row); his spawn unit row
-- moves to the boss row (he holds 3663.2 -3619.1; his own spawn id stays). One content guard over the step rows
-- 71-77 and the unit rows of seq 5 and 74-77 (forever/tools/route_guard.py); one transaction. Safe to rerun.
START TRANSACTION;
SET @g_barthilas_walk_end := (SELECT CONCAT(COUNT(*), ':', COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`,
  `seq`, QUOTE(`kind`), `entry`, `item`, `param`, `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`,
  QUOTE(`ledge`), IFNULL(`patrol_wait_s`, 'N'), IFNULL(`pull_no_healer`, 'N'), IFNULL(`rest_hp_pct`, 'N'),
  IFNULL(`rest_mana_pct`, 'N'), QUOTE(`hook`), `flags`, `timeout_s`, QUOTE(`entries`), QUOTE(`comment`)), 256))), 0))
  FROM `ai_dungeon_step`
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` IN (71,72,73,74,75,76,77)) = '7:23291407558'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step` AS a JOIN (
  SELECT 'stratholme_undead' AS `plan`, 2 AS `leg`, 71 AS `seq`, 3953e0 AS `x`, -3549e0 AS `y`,
    128.8000030517578e0 AS `z`, 0e0 AS `radius`, NULL AS `stand_leash_yd`, NULL AS `step_off_yd`,
    NULL AS `patrol_clear_yd`
  UNION ALL SELECT 'stratholme_undead', 2, 72, 3959e0, -3550e0, 129e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'stratholme_undead', 2, 73, 3995e0, -3550e0, 124.44000244140625e0, 0e0, NULL, NULL, NULL
  UNION ALL SELECT 'stratholme_undead', 2, 74, 4014.25e0, -3540.639892578125e0, 122.87000274658203e0, 5e0, NULL, NULL,
    NULL
  UNION ALL SELECT 'stratholme_undead', 2, 75, 4022.35009765625e0, -3558.360107421875e0, 126.12999725341797e0, 5e0,
    NULL, NULL, NULL
  UNION ALL SELECT 'stratholme_undead', 2, 76, 4017.72998046875e0, -3520.389892578125e0, 122.0999984741211e0,
    7.699999809265137e0, NULL, NULL, NULL
  UNION ALL SELECT 'stratholme_undead', 2, 77, 4056.419921875e0, -3516.300048828125e0, 122.2300033569336e0, 5e0, NULL,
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
    OR (a.`patrol_clear_yd` IS NULL AND e.`patrol_clear_yd` IS NULL))) = 7;
SET @g_barthilas_walk_end := @g_barthilas_walk_end = 1 AND (SELECT CONCAT(COUNT(*), ':',
  COALESCE(SUM(CRC32(SHA2(CONCAT_WS(',', QUOTE(`plan`), `leg`, `seq`, `idx`, `entry`, QUOTE(`role`), QUOTE(`comment`)),
  256))), 0)) FROM `ai_dungeon_step_unit`
  WHERE `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` IN (5,74,75,76,77)) = '11:28496532621'
  AND (SELECT COUNT(*) FROM `ai_dungeon_step_unit` AS a JOIN (
  SELECT 'stratholme_undead' AS `plan`, 2 AS `leg`, 5 AS `seq`, 0 AS `idx`, 3663.22998046875e0 AS `x`,
    -3619.139892578125e0 AS `y`, 137.98399353027344e0 AS `z`
  UNION ALL SELECT 'stratholme_undead', 2, 74, 0, 4014.25e0, -3540.639892578125e0, 122.87000274658203e0
  UNION ALL SELECT 'stratholme_undead', 2, 75, 0, 4020.85009765625e0, -3556.550048828125e0, 125.59700012207031e0
  UNION ALL SELECT 'stratholme_undead', 2, 75, 1, 4019.969970703125e0, -3561.340087890625e0, 126.62999725341797e0
  UNION ALL SELECT 'stratholme_undead', 2, 75, 2, 4026.22998046875e0, -3557.179931640625e0, 126.15699768066406e0
  UNION ALL SELECT 'stratholme_undead', 2, 76, 0, 4019.10009765625e0, -3522.989990234375e0, 122.10199737548828e0
  UNION ALL SELECT 'stratholme_undead', 2, 76, 1, 4016.60009765625e0, -3516.25e0, 122.12999725341797e0
  UNION ALL SELECT 'stratholme_undead', 2, 76, 2, 4022.909912109375e0, -3517.330078125e0, 122.10700225830078e0
  UNION ALL SELECT 'stratholme_undead', 2, 76, 3, 4012.300048828125e0, -3524.989990234375e0, 122.06199645996094e0
  UNION ALL SELECT 'stratholme_undead', 2, 77, 0, 4058.27001953125e0, -3517.760009765625e0, 122.38899993896484e0
  UNION ALL SELECT 'stratholme_undead', 2, 77, 1, 4054.570068359375e0, -3514.830078125e0, 122.06999969482422e0
) AS e ON a.`plan` = e.`plan`
  AND a.`leg` = e.`leg`
  AND a.`seq` = e.`seq`
  AND a.`idx` = e.`idx`
  AND ABS(a.`x` - e.`x`) <= 0.01
  AND ABS(a.`y` - e.`y`) <= 0.01
  AND ABS(a.`z` - e.`z`) <= 0.01) = 11;
INSERT INTO `ai_route_skip` (`file`, `map`, `skipped`) SELECT '2027_01_01_00_tortoisebots_plan_stratholme_undead_barthilas_walk_end.sql', 329, @g_barthilas_walk_end = 0 FROM DUAL ON DUPLICATE KEY UPDATE `skipped` = LEAST(`skipped`, @g_barthilas_walk_end = 0);
SELECT @g_barthilas_walk_end AS guard_expect_1;

DELETE FROM `ai_dungeon_step`
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2
    AND `seq` IN (71,72,73,74,75,76,77);

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 71, 'move', 0, 3995, -3550, 124.44, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, 64, 0, '', 'pull stand'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 72, 'pull', 0, 4014.25, -3540.64, 122.87, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 16785408, 0, '10464', 'Group 14. Shoot the banshee before entering the Ravener pack.'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 73, 'pull', 0, 4022.35, -3558.36, 126.13, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10406,10405', 'pull group 15'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 74, 'pull', 0, 4017.73, -3520.39, 122.1, 7.7, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405,10407', 'pull group 16'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 75, 'pull', 0, 4056.42, -3516.3, 122.23, 5, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '10405,10406', 'pull group 18'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 76, 'move', 0, 4067.24, -3534.06, 122.562, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '',
    'Barthilas: walk within 8 yd of the end of his walk (he is not attackable until a player is within 10 yd)'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

INSERT INTO `ai_dungeon_step` (`plan`, `leg`, `seq`, `kind`, `entry`, `x`, `y`, `z`, `radius`, `item`, `param`,
  `door`, `vendor`, `vendor_item`, `vendor_count`, `object_state`, `ledge`, `stand_leash_yd`, `step_off_yd`,
  `patrol_wait_s`, `patrol_clear_yd`, `pull_no_healer`, `rest_hp_pct`, `rest_mana_pct`, `hook`, `flags`, `timeout_s`,
  `entries`, `comment`)
  SELECT 'stratholme_undead', 2, 77, 'boss', 10435, 4068.74, -3535.97, 122.825, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0, 0, '', 'Barthilas down at the end of his walk (moved from seq 72)'
  FROM DUAL WHERE @g_barthilas_walk_end = 1;

UPDATE `ai_dungeon_step_unit` SET `seq` = 72
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 74;
UPDATE `ai_dungeon_step_unit` SET `seq` = 73
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 75;
UPDATE `ai_dungeon_step_unit` SET `seq` = 74
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 76;
UPDATE `ai_dungeon_step_unit` SET `seq` = 75
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 77;
UPDATE `ai_dungeon_step_unit` SET `seq` = 77
  WHERE @g_barthilas_walk_end = 1 AND `plan` = 'stratholme_undead' AND `leg` = 2 AND `seq` = 5
    AND `idx` = 0 AND `entry` = 10435 AND `role` = 'boss';
COMMIT;
